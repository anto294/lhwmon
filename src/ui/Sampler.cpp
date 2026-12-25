#include "Sampler.h"

#include <unistd.h>

#include <QDateTime>
#include <QDeadlineTimer>
#include <QThread>
#include <QTimer>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>

#include "Privileged.h"

std::optional<int> cpuTemperatureIndex(const std::vector<lhw::Chip>& chips) {
  auto ref = lhw::findCpuTemperature(chips);
  if (!ref) return std::nullopt;
  int flat = 0;
  for (size_t i = 0; i < ref->chip; i++) flat += static_cast<int>(chips[i].sensors.size());
  return flat + static_cast<int>(ref->sensor);
}

Sampler::Sampler(lhw::SysFs fs, std::vector<lhw::Chip> chips) : fs_(std::move(fs)), chips_(std::move(chips)) {
  for (const auto& c : chips_) sensorCount_ += static_cast<int>(c.sensors.size());
  qRegisterMetaType<Snapshot>();
}

Sampler::~Sampler() { stop(-1); }

bool Sampler::stop(int ms) {
  if (!thread_) return true;
  // The timer belongs to the worker thread: deleted there, then the thread ends.
  QMetaObject::invokeMethod(
      this,
      [this] {
        delete timer_;
        timer_ = nullptr;
        QThread::currentThread()->quit();
      },
      Qt::QueuedConnection);
  if (!thread_->wait(ms < 0 ? QDeadlineTimer(QDeadlineTimer::Forever) : QDeadlineTimer(ms))) return false;
  thread_.reset();
  return true;
}

void leaveSampler(std::unique_ptr<Sampler> sampler) {
  if (!sampler || sampler->stop(3000)) return;
  [[maybe_unused]] const Sampler* left = sampler.release();
#ifdef __GLIBC__
  // Its thread may wake up while the process takes itself apart.
  ::on_exit(
      [](int status, void*) {
        std::fflush(nullptr);
        ::_exit(status);
      },
      nullptr);
#endif
}

void Sampler::findChips() {
  auto entries = fs_.list("/sys/class/hwmon");
  const bool first = places_.empty();
  if (first) {
    for (const auto& chip : chips_) places_.push_back({chip.hwmonPath, fs_.readLink(chip.hwmonPath)});
  } else {
    const bool same = entries == entries_ && std::all_of(places_.begin(), places_.end(), [this](const ChipPlace& p) {
                        return p.path.empty() || fs_.readLink(p.path) == p.link;
                      });
    if (!same) {
      std::map<std::string, std::string> now;
      for (const auto& chip : lhw::discoverHwmon(fs_)) now[chip.id] = chip.hwmonPath;
      for (size_t c = 0; c < chips_.size(); c++) {
        const auto it = now.find(chips_[c].id);
        places_[c].path = it == now.end() ? std::string() : it->second;
        places_[c].link = places_[c].path.empty() ? std::string() : fs_.readLink(places_[c].path);
      }
    }
  }
  entries_ = std::move(entries);
}

lhw::Nvml::Status Sampler::attachGpus(std::vector<lhw::GpuDetails>& gpus) {
  // A synthetic root (--sysroot, tests) must not pick up this machine's GPU.
  const bool nvidia = fs_.root().empty() && std::any_of(gpus.begin(), gpus.end(),
                                                        [](const lhw::GpuDetails& g) { return g.driver == "nvidia"; });
  if (nvidia && nvml_.init() == lhw::Nvml::Status::Ready) {
    const std::string version = nvml_.driverVersion();
    for (auto& g : gpus) {
      if (g.driver != "nvidia") continue;
      if (!version.empty()) g.driverVersion = version;
      if (auto st = nvml_.info(g.slot)) {
        if (!st->vbios.empty()) g.vbios = st->vbios;
        g.vramTotal = st->vramTotal;
        g.maxCoreMhz = st->maxCoreMhz;
        g.maxMemMhz = st->maxMemMhz;
        if (st->linkMax.known()) g.linkMax = st->linkMax;
      }
    }
  }
  gpus_ = gpus;
  gpuSamplers_.assign(gpus_.size(), lhw::GpuSysfsSampler());
  gpuSleep_.assign(gpus_.size(), lhw::GpuSleep());
  lastGpus_.assign(gpus_.size(), lhw::GpuSample());
  chipGpu_.assign(chips_.size(), -1);
  for (size_t c = 0; c < chips_.size(); c++) {
    for (size_t i = 0; i < gpus_.size(); i++)
      if (!gpus_[i].devicePath.empty() && chips_[c].devicePath == gpus_[i].devicePath)
        chipGpu_[c] = static_cast<int>(i);
  }
  return nvml_.status();
}

void Sampler::attachNetworks(std::vector<lhw::NetInterface> interfaces) {
  nets_ = std::move(interfaces);
  netMeters_.assign(nets_.size(), lhw::NetRateMeter());
  netModes_.assign(nets_.size(), AskedModes());
  if (std::any_of(nets_.begin(), nets_.end(), [](const lhw::NetInterface& n) { return n.wireless; }))
    nl80211_ = std::make_unique<lhw::Nl80211>();
}

void Sampler::attachDevices(std::vector<std::string> pciSlots, std::vector<lhw::UsbDevice> usb,
                            std::shared_ptr<const lhw::IdDatabase> usbIds) {
  pciSlots_ = std::move(pciSlots);
  usb_ = std::move(usb);
  usbIds_ = std::move(usbIds);
  usbEntries_ = fs_.list("/sys/bus/usb/devices");
  // A card's other functions (sound, USB-C) are powered with it: match on
  // the address without the function number.
  const auto device = [](const std::string& slot) { return slot.substr(0, slot.rfind('.')); };
  pciGpu_.assign(pciSlots_.size(), -1);
  for (size_t p = 0; p < pciSlots_.size(); p++) {
    for (size_t i = 0; i < gpus_.size(); i++)
      if (!gpus_[i].slot.empty() && device(pciSlots_[p]) == device(gpus_[i].slot)) pciGpu_[p] = static_cast<int>(i);
  }
}

std::vector<lhw::GpuSleep::Read> Sampler::planGpus(double now) {
  using Read = lhw::GpuSleep::Read;
  std::vector<Read> plan;
  bool nvidia = false, readsNvidia = false;
  for (size_t i = 0; i < gpus_.size(); i++) {
    plan.push_back(gpuSleep_[i].next(fs_, gpus_[i], now, gpuPauses_));
    if (gpus_[i].driver != "nvidia") continue;
    nvidia = true;
    readsNvidia = readsNvidia || plan.back() == Read::Now;
  }
  if (nvidia && !readsNvidia) nvml_.release();
  return plan;
}

void Sampler::attachDrives(std::vector<lhw::Drive> drives, std::vector<lhw::MountedFs> filesystems) {
  drives_ = std::move(drives);
  filesystems_ = std::move(filesystems);
  driveMeters_.assign(drives_.size(), lhw::DriveActivityMeter());
  health_.assign(drives_.size(), DriveHealthReading());
  healthNext_ = drives_.size();
  for (size_t i = 0; i < drives_.size(); i++) {
    const auto& d = drives_[i];
    health_[i].supported = !d.controller.empty() ||
                           (lhw::priv::validScsiDiskName(d.name) && (d.transport == "SATA" || d.transport == "USB"));
  }
}

void Sampler::refreshHealth() { healthDue_ = true; }

void Sampler::readHealth(lhw::priv::HelperClient& helper, qint64 monotonicMs, qint64 now) {
  // One drive after the other. Most answer within milliseconds; one that
  // takes longer (waking up, failing) is asked again at the next tick, so
  // it never holds up the other readings, nor the fans that follow them.
  const qint64 budgetEnd = lhw::bootClockMs() + 300;
  for (; healthNext_ < drives_.size(); healthNext_++) {
    DriveHealthReading& r = health_[healthNext_];
    if (!r.supported) continue;
    const auto& d = drives_[healthNext_];
    lhw::priv::HelperClient::JobAnswer answer;
    if (!healthJob_) {
      healthJob_ =
          helper.submit(d.controller.empty() ? "ata-smart " + d.name : "nvme-health " + d.controller, &answer.error);
      healthAsked_ = monotonicMs;
      answer.done = !healthJob_;
    }
    while (!answer.done) {
      answer = helper.poll(*healthJob_);
      if (answer.done) break;
      if (monotonicMs - healthAsked_ > 30000) {
        answer.done = true;
        answer.error = "the drive did not answer";
        break;
      }
      if (lhw::bootClockMs() >= budgetEnd) return;
      QThread::msleep(5);
    }
    healthJob_.reset();
    storeHealth(r, d, answer.payload, std::move(answer.error), now);
  }
}

void Sampler::storeHealth(DriveHealthReading& r, const lhw::Drive& d, const std::optional<std::string>& payload,
                          std::string error, qint64 now) {
  r.read = true;
  if (!d.controller.empty()) {
    const auto bytes = payload ? lhw::fromHex(*payload) : std::nullopt;
    r.nvme = bytes ? lhw::parseNvmeHealth(*bytes) : std::nullopt;
    if (payload && !r.nvme) error = "unreadable answer";
  } else {
    if (!payload && error == "standby") {
      r.error = r.hasData() ? std::string() : error;  // asleep: keep what was read before
      return;
    }
    if (payload) {
      const auto space = payload->find(' ');
      const auto data = lhw::fromHex(payload->substr(0, space));
      const auto thresholds = space == std::string::npos ? std::nullopt : lhw::fromHex(payload->substr(space + 1));
      r.ata = data ? lhw::parseAtaSmart(*data, thresholds.value_or(std::vector<uint8_t>{})) : std::nullopt;
      if (!r.ata) error = "unreadable answer";
    } else {
      r.ata.reset();
    }
  }
  r.error = r.hasData() ? std::string() : error;
  if (r.hasData()) r.msecsSinceEpoch = now;
}

void Sampler::start(int intervalMs) {
  if (thread_) return;
  thread_ = std::make_unique<QThread>();
  thread_->setObjectName(QStringLiteral("lhwmon-sampler"));
  moveToThread(thread_.get());
  thread_->start();
  QMetaObject::invokeMethod(this, [this, intervalMs] {
    timer_ = new QTimer;
    timer_->setTimerType(Qt::PreciseTimer);
    connect(timer_, &QTimer::timeout, this, &Sampler::tick);
    timer_->start(qMax(100, intervalMs));
    tick();  // first values right away, not after one interval
  });
}

void Sampler::setInterval(int intervalMs) {
  QMetaObject::invokeMethod(this, [this, intervalMs] {
    if (timer_) timer_->setInterval(qMax(100, intervalMs));
  });
}

void Sampler::setCorrections(const lhw::SensorSettings& settings) {
  std::vector<std::pair<double, double>> flat;
  bool any = false;
  for (const auto& chip : chips_) {
    for (const auto& sensor : chip.sensors) {
      const lhw::SensorCustom c = settings.sensor(sensor.id);
      flat.emplace_back(c.scale, c.offset);
      any = any || c.corrects();
    }
  }
  if (!any) flat.clear();
  std::lock_guard lock(correctionsMutex_);
  corrections_ = std::move(flat);
}

void Sampler::setHelper(std::shared_ptr<lhw::priv::HelperClient> helper) {
  std::lock_guard<std::mutex> lock(helperMutex_);
  helper_ = std::move(helper);
}

void Sampler::tick() {
  Snapshot s;
  s.monotonicMs = lhw::bootClockMs();
  s.msecsSinceEpoch = wallClock_.map(QDateTime::currentMSecsSinceEpoch(), s.monotonicMs);

  if (auto st = lhw::readProcStat(fs_)) {
    if (prevStat_) {
      if (auto u = lhw::cpuUsage(prevStat_->all, st->all)) s.cpuTotal = *u;
      // CPUs can go offline between samples: only compare when the count matches.
      if (prevStat_->cores.size() == st->cores.size()) {
        s.cpuCores.reserve(static_cast<int>(st->cores.size()));
        for (size_t i = 0; i < st->cores.size(); i++) {
          auto u = lhw::cpuUsage(prevStat_->cores[i], st->cores[i]);
          s.cpuCores.push_back(u ? *u : qQNaN());
        }
      }
    }
    prevStat_ = std::move(st);
  }
  for (double mhz : lhw::readCpuFrequencies(fs_)) s.cpuMhz.push_back(mhz);
  if (auto text = fs_.readText("/proc/meminfo")) {
    const lhw::MemInfo m = lhw::parseMemInfo(*text);
    if (m.total > 0) s.mem = m;
    s.memFields = lhw::parseMemInfoFields(*text);
  }
  s.swaps = lhw::readSwaps(fs_);
  s.zram = lhw::readZram(fs_);
  s.zswap = lhw::readZswap(fs_);
  s.load = lhw::readLoadAvg(fs_);
  if (auto up = lhw::readUptime(fs_)) s.uptime = *up;

  // RAPL: straight from sysfs where the distro allows it, else through the helper.
  const auto zones = lhw::readRaplZones(fs_);
  std::map<std::string, uint64_t> energy;
  bool locked = false;
  for (const auto& z : zones) {
    if (!z.isPackage()) continue;
    if (z.energyUj)
      energy[z.id] = *z.energyUj;
    else
      locked = true;
  }
  if (locked) {
    std::shared_ptr<lhw::priv::HelperClient> helper;
    {
      std::lock_guard<std::mutex> lock(helperMutex_);
      helper = helper_;
    }
    if (helper && helper->running()) {
      if (auto payload = helper->request("rapl", 1000)) {
        energy = lhw::priv::parseRapl(*payload);
        locked = false;
      }
    }
  }
  if (auto w = rapl_.packageWatts(zones, energy, static_cast<double>(s.monotonicMs) / 1000.0)) s.cpuPowerW = *w;
  s.cpuPowerLocked = locked;

  using Read = lhw::GpuSleep::Read;
  const double now = static_cast<double>(s.monotonicMs) / 1000.0;
  const std::vector<Read> plan = planGpus(now);
  const auto planned = [&plan](const std::vector<int>& owner, size_t i) {
    return i < owner.size() && owner[i] >= 0 ? plan[static_cast<size_t>(owner[i])] : Read::Now;
  };

  findChips();
  s.rawSensors.reserve(sensorCount_);
  for (size_t c = 0; c < chips_.size(); c++) {
    const Read read = planned(chipGpu_, c);
    const std::string& path = places_[c].path;
    s.hwmon.push_back(path.substr(path.rfind('/') + 1));
    for (const auto& sensor : chips_[c].sensors) {
      if (path.empty()) {
        s.rawSensors.push_back(qQNaN());
      } else if (read == Read::Now) {
        std::optional<double> v;
        if (path == chips_[c].hwmonPath) {
          v = lhw::readSensor(fs_, sensor);
        } else {
          lhw::Sensor moved = sensor;
          moved.inputPath = path + sensor.inputPath.substr(chips_[c].hwmonPath.size());
          v = lhw::readSensor(fs_, moved);
        }
        s.rawSensors.push_back(v ? *v : qQNaN());
      } else {
        s.rawSensors.push_back(read == Read::Hold ? lastSensors_.value(s.rawSensors.size(), qQNaN()) : qQNaN());
      }
    }
  }
  lastSensors_ = s.rawSensors;
  s.sensors = s.rawSensors;
  {
    std::lock_guard lock(correctionsMutex_);
    if (corrections_.size() == static_cast<size_t>(s.sensors.size())) {
      for (int i = 0; i < s.sensors.size(); i++) {
        const auto& [scale, offset] = corrections_[static_cast<size_t>(i)];
        s.sensors[i] = s.sensors[i] * scale + offset;
      }
    }
  }
  s.gpus.reserve(gpus_.size());
  for (size_t i = 0; i < gpus_.size(); i++) {
    const auto& g = gpus_[i];
    if (plan[i] == Read::Now) {
      std::optional<lhw::GpuSample> nv;
      if (g.driver == "nvidia") nv = nvml_.sample(g.slot);
      lastGpus_[i] = nv ? *nv : gpuSamplers_[i].sample(fs_, g, now);
      gpuSleep_[i].seen(lastGpus_[i], now);
    } else if (plan[i] == Read::Asleep) {
      lastGpus_[i] = lhw::GpuSample();
      lastGpus_[i].asleep = true;
    }
    s.gpus.push_back(lastGpus_[i]);
  }

  s.drives.reserve(drives_.size());
  for (size_t i = 0; i < drives_.size(); i++) {
    DriveSample d;
    if (auto st = lhw::parseBlockStat(fs_.readText("/sys/block/" + drives_[i].name + "/stat").value_or(""))) {
      d.io = driveMeters_[i].update(*st, now);
      d.readBytes = st->readBytes();
      d.writeBytes = st->writeBytes();
      d.discardBytes = st->discardSectors * 512;
      d.ioTicksMs = st->ioTicksMs;
    }
    d.temp = lhw::readDriveTemperature(fs_, drives_[i]);
    s.drives.push_back(d);
  }
  if (!filesystems_.empty()) {
    const std::set<std::string> mounted = lhw::mountPoints(fs_);
    s.filesystems.reserve(filesystems_.size());
    for (const auto& f : filesystems_) {
      const bool there = mounted.empty() || mounted.count(f.mountpoints.front()) > 0;
      s.filesystems.push_back(there ? lhw::readFsUsage(fs_, f.mountpoints.front()) : std::nullopt);
    }
  }

  // Drive health: once a minute (the counters move slowly), and right away
  // when administrator access arrives or the page asks.
  const bool anySupported =
      std::any_of(health_.begin(), health_.end(), [](const DriveHealthReading& r) { return r.supported; });
  if (anySupported) {
    std::shared_ptr<lhw::priv::HelperClient> helper;
    {
      std::lock_guard<std::mutex> lock(helperMutex_);
      helper = helper_;
    }
    const bool running = helper && helper->running();
    if (!running) {
      healthDue_ = true;  // read as soon as access is granted
      healthJob_.reset();
      healthNext_ = drives_.size();
    } else {
      if (healthNext_ >= drives_.size() && (healthDue_.exchange(false) || s.monotonicMs - lastHealth_ >= 60000)) {
        lastHealth_ = s.monotonicMs;
        healthNext_ = 0;
      }
      readHealth(*helper, s.monotonicMs, s.msecsSinceEpoch);
    }
    s.healthNeedsAccess = !running;
  }
  s.health = health_;

  // Network: counters, link state, addresses; Wi-Fi from nl80211 (falling
  // back to /proc/net/wireless for the signal), wired link modes from ethtool.
  if (!nets_.empty()) {
    auto addresses = lhw::readAddresses();
    std::optional<std::string> procWireless;
    s.nets.reserve(nets_.size());
    for (size_t i = 0; i < nets_.size(); i++) {
      const lhw::NetInterface& n = nets_[i];
      NetSample x;
      x.link = lhw::readLinkState(fs_, n.name);
      x.total = lhw::readNetCounters(fs_, n.name);
      if (x.total) x.rate = netMeters_[i].update(*x.total, now);
      if (auto it = addresses.find(n.name); it != addresses.end()) x.addresses = std::move(it->second);
      if (n.wireless) {
        if (nl80211_ && nl80211_->available()) x.wifi = nl80211_->query(n.ifindex);
        if (!x.wifi && x.link.up()) {
          if (!procWireless) procWireless = fs_.readText("/proc/net/wireless").value_or("");
          if (auto dbm = lhw::parseProcWireless(*procWireless, n.name)) {
            x.wifi = lhw::WifiLink();
            x.wifi->connected = true;
            x.wifi->signalDbm = *dbm;
          }
        }
      } else if (n.physical && fs_.root().empty()) {
        AskedModes& last = netModes_[i];
        if (!last.asked || last.up != x.link.up() || last.changes != x.link.carrierChanges)
          last = {true, x.link.up(), x.link.carrierChanges, lhw::readLinkModes(n.name)};
        x.modes = last.modes;
      }
      s.nets.push_back(std::move(x));
    }
    s.routes = lhw::readDefaultRoutes(fs_);
    s.dns = lhw::readDnsServers(fs_);
    s.tunnels = lhw::activeTunnels(fs_);
  }

  // Devices: PCI power state and link; USB read again when something was
  // plugged in or removed, otherwise only whether each device is asleep.
  s.pci.reserve(pciSlots_.size());
  for (size_t i = 0; i < pciSlots_.size(); i++) {
    const bool hold = planned(pciGpu_, i) == Read::Hold && i < lastPci_.size();
    s.pci.push_back(hold ? lastPci_[i] : lhw::readPciLiveState(fs_, pciSlots_[i]));
  }
  lastPci_ = s.pci;
  if (usbIds_) {
    auto entries = fs_.list("/sys/bus/usb/devices");
    if (entries != usbEntries_) {
      usbEntries_ = std::move(entries);
      usb_ = lhw::readUsbDevices(fs_, *usbIds_);
    } else {
      for (auto& d : usb_)
        d.runtimeStatus =
            lhw::trim(fs_.readText("/sys/bus/usb/devices/" + d.id + "/power/runtime_status").value_or(""));
    }
    s.usb = usb_;
  }
  s.supplies = lhw::readPowerSupplies(fs_);
  s.power = lhw::readPowerSettings(fs_);
  if (modules_.empty() || ++moduleTicks_ >= 5) {
    moduleTicks_ = 0;
    modules_ = lhw::readModules(fs_);
  }
  s.modules = modules_;
  if (auto t = fs_.readInt("/proc/sys/kernel/tainted")) s.taint = static_cast<uint64_t>(*t);
  s.suspend = lhw::readSuspendStats(fs_);
  if (fs_.root().empty()) s.clockSync = lhw::clockSynchronized();
  emit sampled(s);
}
