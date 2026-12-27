#include "Sampler.h"

#include <unistd.h>

#include <QCoreApplication>
#include <QDateTime>
#include <QDeadlineTimer>
#include <QThread>
#include <QTimer>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <map>
#include <set>

#include "Privileged.h"

namespace {

// Some wireless devices are another chip at every connection, and none is
// ever taken out of the list: this ends it, far from any real machine.
constexpr size_t kMostChips = 500;

}  // namespace

// The core names a sensor its driver left unlabelled in English
// ("Temperature 1"): put those names in the user's language, once, before
// anything shows or keeps them.
void localizeGeneratedLabels(std::vector<lhw::Chip>& chips) {
  for (auto& chip : chips) {
    for (auto& s : chip.sensors) {
      if (s.hasLabel) continue;
      const size_t digits = s.attr.find_last_not_of("0123456789") + 1;
      if (digits >= s.attr.size()) continue;
      const char* kind = nullptr;
      switch (s.kind) {
        case lhw::SensorKind::Temperature:
          kind = QT_TRANSLATE_NOOP("Sensors", "Temperature %1");
          break;
        case lhw::SensorKind::Fan:
          kind = QT_TRANSLATE_NOOP("Sensors", "Fan %1");
          break;
        case lhw::SensorKind::Voltage:
          kind = QT_TRANSLATE_NOOP("Sensors", "Voltage %1");
          break;
        case lhw::SensorKind::Current:
          kind = QT_TRANSLATE_NOOP("Sensors", "Current %1");
          break;
        case lhw::SensorKind::Power:
          kind = QT_TRANSLATE_NOOP("Sensors", "Power %1");
          break;
        case lhw::SensorKind::Energy:
          kind = QT_TRANSLATE_NOOP("Sensors", "Energy %1");
          break;
        case lhw::SensorKind::Humidity:
          kind = QT_TRANSLATE_NOOP("Sensors", "Humidity %1");
          break;
        case lhw::SensorKind::Pwm:
          kind = QT_TRANSLATE_NOOP("Sensors", "Fan control %1");
          break;
        case lhw::SensorKind::Frequency:
          kind = QT_TRANSLATE_NOOP("Sensors", "Frequency %1");
          break;
      }
      if (!kind) continue;
      s.label =
          QCoreApplication::translate("Sensors", kind).arg(QString::fromStdString(s.attr.substr(digits))).toStdString();
    }
  }
}

std::optional<int> cpuTemperatureIndex(const std::vector<lhw::Chip>& chips) {
  auto ref = lhw::findCpuTemperature(chips);
  if (!ref) return std::nullopt;
  int flat = 0;
  for (size_t i = 0; i < ref->chip; i++) flat += static_cast<int>(chips[i].sensors.size());
  return flat + static_cast<int>(ref->sensor);
}

Sampler::Sampler(lhw::SysFs fs, std::vector<lhw::Chip> chips)
    : fs_(std::move(fs)),
      chips_([&chips] {
        localizeGeneratedLabels(chips);
        return std::move(chips);
      }()),
      all_(chips_),
      chipGpu_(all_.size(), -1),
      programMeter_(static_cast<double>(::sysconf(_SC_CLK_TCK)), static_cast<uint64_t>(::sysconf(_SC_PAGESIZE))) {
  for (const auto& chip : all_) places_.push_back(chip.hwmonPath);
  watch_.check(fs_, static_cast<double>(lhw::bootClockMs()) / 1000.0);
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

void Sampler::followDevices(lhw::DeviceWatch watch, const SystemProfile& profile,
                            std::function<lhw::IdDatabase()> pciIds) {
  watch_ = std::move(watch);
  pci_ = profile.pciDevices;
  monitors_ = profile.monitors;
  cpus_ = profile.cpus;
  cpuPower_ = profile.cpuPower;
  cpuNumbers_.clear();
  for (const auto& cpu : cpus_) cpuNumbers_.push_back(cpu.index);
  pciIds_ = std::move(pciIds);
  follow_ = true;
}

void Sampler::findChanges(double now, DeviceChanges& changes) {
  const lhw::DeviceWatch::Due due = watch_.check(fs_, now);
  if (due.chips) findChips(changes);
  if (follow_) {
    std::optional<lhw::IdDatabase> ids;
    const PciNames names = [this, &ids]() -> const lhw::IdDatabase& {
      if (!ids) ids = pciIds_ ? pciIds_() : lhw::IdDatabase();
      return *ids;
    };
    if (due.drives) {
      StorageLists lists = readStorage(fs_, names, drives_);
      if (!drivesIncomplete(lists.drives))
        drivesHeldSince_ = -1;
      else if (drivesHeldSince_ < 0)
        drivesHeldSince_ = now;
      const bool wait = drivesHeldSince_ >= 0 && now - drivesHeldSince_ < 2.5;  // not for ever
      if (!wait && !lhw::sameDrives(lists.drives, drives_)) {
        setDrives(lists.drives, lists.filesystems);
        changes.storage = std::move(lists);
      }
    }
    if (due.networks) {
      NetworkLists lists = readNetworks(fs_, names, nets_);
      if (!lhw::sameInterfaces(lists.networks, nets_)) {
        setNetworks(lists.networks);
        changes.networks = std::move(lists);
      }
    }
    if (due.pci) {
      std::vector<lhw::PciDevice> devices = lhw::readPciDevices(fs_, names());
      if (!lhw::samePciDevices(devices, pci_)) {
        pci_ = devices;
        std::vector<std::string> addresses;
        addresses.reserve(devices.size());
        for (const auto& d : devices) addresses.push_back(d.addr.slot);
        setPciSlots(std::move(addresses));
        changes.pciDevices = std::move(devices);
      }
    }
    if (due.monitors) {
      std::vector<lhw::Monitor> monitors = lhw::readMonitors(fs_);
      if (!lhw::sameMonitors(monitors, monitors_)) {
        monitors_ = monitors;
        changes.monitors = std::move(monitors);
      }
    }
  }
}

void Sampler::findChips(DeviceChanges& changes) {
  std::map<std::string, size_t> known;
  for (size_t c = 0; c < all_.size(); c++) known[all_[c].id] = c;
  places_.assign(all_.size(), std::string());
  std::map<std::string, size_t> arriving;
  for (auto& chip : lhw::discoverHwmon(fs_)) {
    if (const auto it = known.find(chip.id); it != known.end()) {
      places_[it->second] = chip.hwmonPath;
    } else if (follow_ && all_.size() < kMostChips) {
      const auto before = arriving_.find(chip.id);
      if (before != arriving_.end() && before->second == chip.sensors.size())
        changes.newChips.push_back(std::move(chip));
      else
        arriving[chip.id] = chip.sensors.size();  // complete? the next look will tell
    }
  }
  arriving_ = std::move(arriving);
  if (changes.newChips.empty()) return;

  localizeGeneratedLabels(changes.newChips);
  bool superIo = false;
  for (const auto& chip : changes.newChips) {
    all_.push_back(chip);
    places_.push_back(chip.hwmonPath);
    chipGpu_.push_back(gpuOf(chip));
    superIo = superIo || !lhw::superIoModel(chip.name).empty();
  }
  if (superIo) changes.superIo = lhw::readSuperIo(fs_);
  const std::lock_guard lock(correctionsMutex_);
  correctionsDue_ = true;
}

bool Sampler::drivesIncomplete(const std::vector<lhw::Drive>& drives) const {
  if (!fs_.isDir("/run/udev/data")) return false;  // there is none, or it cannot be seen
  return std::any_of(drives.begin(), drives.end(), [this](const lhw::Drive& d) {
    const bool known = std::any_of(drives_.begin(), drives_.end(),
                                   [&d](const lhw::Drive& k) { return k.name == d.name && k.devNum == d.devNum; });
    return !known && !fs_.exists("/run/udev/data/b" + d.devNum);
  });
}

int Sampler::gpuOf(const lhw::Chip& chip) const {
  for (size_t i = 0; i < gpus_.size(); i++)
    if (!gpus_[i].devicePath.empty() && chip.devicePath == gpus_[i].devicePath) return static_cast<int>(i);
  return -1;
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
  drm_.clear();
  drm_.resize(gpus_.size());
  gpuSleep_.assign(gpus_.size(), lhw::GpuSleep());
  lastGpus_.assign(gpus_.size(), lhw::GpuSample());
  for (size_t c = 0; c < all_.size(); c++) chipGpu_[c] = gpuOf(all_[c]);
  return nvml_.status();
}

void Sampler::attachNetworks(std::vector<lhw::NetInterface> interfaces) { setNetworks(std::move(interfaces)); }

void Sampler::setNetworks(std::vector<lhw::NetInterface> interfaces) {
  std::vector<lhw::NetRateMeter> meters(interfaces.size());
  std::vector<AskedModes> modes(interfaces.size());
  for (size_t i = 0; i < interfaces.size(); i++) {
    for (size_t k = 0; k < nets_.size(); k++) {
      if (nets_[k].name != interfaces[i].name || nets_[k].ifindex != interfaces[i].ifindex) continue;
      meters[i] = netMeters_[k];
      modes[i] = netModes_[k];
    }
  }
  nets_ = std::move(interfaces);
  netMeters_ = std::move(meters);
  netModes_ = std::move(modes);
  if (!nl80211_ && std::any_of(nets_.begin(), nets_.end(), [](const lhw::NetInterface& n) { return n.wireless; }))
    nl80211_ = std::make_unique<lhw::Nl80211>();
}

void Sampler::attachDevices(std::vector<std::string> pciSlots, std::vector<lhw::UsbDevice> usb,
                            std::shared_ptr<const lhw::IdDatabase> usbIds) {
  setPciSlots(std::move(pciSlots));
  usb_ = std::move(usb);
  usbIds_ = std::move(usbIds);
  usbEntries_ = fs_.list("/sys/bus/usb/devices");
}

void Sampler::setPciSlots(std::vector<std::string> pciSlots) {
  pciSlots_ = std::move(pciSlots);
  lastPci_.clear();  // in the order of before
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
  setDrives(std::move(drives), std::move(filesystems));
}

void Sampler::setDrives(std::vector<lhw::Drive> drives, std::vector<lhw::MountedFs> filesystems) {
  std::vector<lhw::DriveActivityMeter> meters(drives.size());
  std::vector<DriveHealthReading> health(drives.size());
  // A round of health requests goes by the places of before: begun again.
  bool again = healthNext_ < drives_.size();
  for (size_t i = 0; i < drives.size(); i++) {
    const auto& d = drives[i];
    const auto same = std::find_if(drives_.begin(), drives_.end(), [id = lhw::driveIdentity(d)](const lhw::Drive& k) {
      return lhw::driveIdentity(k) == id;
    });
    if (same != drives_.end()) {
      const auto before = static_cast<size_t>(same - drives_.begin());
      meters[i] = driveMeters_[before];
      health[i] = health_[before];
    } else {
      again = true;
    }
    // Not a USB stick or a card in a reader: they have no such data, and some
    // get stuck on the question. udev, too, asks only the drives in enclosures.
    const bool ata = d.transport == "SATA" || (d.transport == "USB" && !d.removable);
    health[i].supported = !d.controller.empty() || (ata && lhw::priv::validScsiDiskName(d.name));
  }
  drives_ = std::move(drives);
  filesystems_ = std::move(filesystems);
  driveMeters_ = std::move(meters);
  health_ = std::move(health);
  healthNext_ = drives_.size();
  healthJob_.reset();
  if (again) healthDue_ = true;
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
    // The helper is still waiting for it since an earlier round: nothing new.
    if (!answer.payload && answer.error == "busy") continue;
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
  const std::lock_guard lock(correctionsMutex_);
  settings_ = settings;
  correctionsDue_ = true;
}

void Sampler::readCpus(Snapshot& s, DeviceChanges& changes) {
  // By number: one taken offline (a game mode that parks cores) must not
  // hand its place to the next.
  const auto place = [](const std::vector<int>& numbers, int number) -> std::optional<int> {
    const auto it = std::lower_bound(numbers.begin(), numbers.end(), number);
    if (it == numbers.end() || *it != number) return std::nullopt;
    return static_cast<int>(it - numbers.begin());
  };
  if (auto st = lhw::readProcStat(fs_)) {
    if (cpuNumbers_.empty()) cpuNumbers_ = st->numbers;
    if (follow_) findCpus(st->numbers, changes);
    if (prevStat_) {
      if (auto u = lhw::cpuUsage(prevStat_->all, st->all)) s.cpuTotal = *u;
      s.cpuCores.fill(qQNaN(), static_cast<qsizetype>(cpuNumbers_.size()));
      for (size_t i = 0; i < st->cores.size(); i++) {
        const auto at = place(cpuNumbers_, st->numbers[i]), before = place(prevStat_->numbers, st->numbers[i]);
        if (!at || !before) continue;
        if (auto u = lhw::cpuUsage(prevStat_->cores[static_cast<size_t>(*before)], st->cores[i])) s.cpuCores[*at] = *u;
      }
    }
    prevStat_ = std::move(st);
  }
  for (const auto& [number, mhz] : lhw::readCpuFrequencies(fs_)) {
    const auto at = place(cpuNumbers_, number);
    if (!at) continue;
    if (s.cpuMhz.isEmpty()) s.cpuMhz.fill(qQNaN(), static_cast<qsizetype>(cpuNumbers_.size()));
    s.cpuMhz[*at] = mhz;
  }
}

void Sampler::findCpus(const std::vector<int>& online, DeviceChanges& changes) {
  std::vector<int> unknown;
  std::set_difference(online.begin(), online.end(), cpuNumbers_.begin(), cpuNumbers_.end(),
                      std::back_inserter(unknown));
  const bool settled = !unknown.empty() && unknown == newCpus_;
  newCpus_ = settled ? std::vector<int>() : unknown;
  if (!settled) return;

  // The ones online as they are now (who shares a core with whom); the others
  // as they were.
  std::map<int, lhw::LogicalCpu> all;
  for (const int n : unknown) all[n].index = all[n].core = n;  // should it have no details
  for (const auto& cpu : cpus_) all[cpu.index] = cpu;
  for (const auto& cpu : lhw::readLogicalCpus(fs_)) all[cpu.index] = cpu;
  cpus_.clear();
  cpuNumbers_.clear();
  for (const auto& [number, cpu] : all) {
    cpus_.push_back(cpu);
    cpuNumbers_.push_back(number);
  }
  changes.cpus = cpus_;
}

void Sampler::readDrmLoad(size_t gpu, lhw::GpuSample& sample, double now) {
  if (fs_.sandboxed()) return;  // its processes are not the computer's
  DrmReading& r = drm_[gpu];
  const std::string& slot = gpus_[gpu].slot;
  std::shared_ptr<lhw::priv::HelperClient> helper;
  {
    const std::lock_guard<std::mutex> lock(helperMutex_);
    helper = helper_;
  }
  const bool all = helper && helper->running();
  if (!all && wholeLoads_ && ::geteuid() != 0) return;
  if (all) {
    // Asked for at one tick, taken at the next: it goes through every
    // process, and must not hold up the other readings.
    if (r.job) {
      const auto answer = helper->poll(*r.job);
      if (answer.done) {
        r.job.reset();
        const char* end = nullptr;
        const double ms = answer.payload ? lhw::parseDouble(answer.payload->c_str(), &end) : 0;
        if (ms > 0) r.busy = r.load.update(lhw::parseDrmClients(end), ms / 1000);
        if (ms > 0 && r.busy.empty()) r.busy["render"] = 0;  // only those that work are told
      }
    }
    if (!r.job) r.job = helper->submit("gpu-clients " + slot);
  } else {
    r.job.reset();
    r.busy = r.load.update(drmClients_.read(fs_, slot, now), now);
  }
  const auto busy = [&r](const char* engine) {
    const auto it = r.busy.find(engine);
    return it == r.busy.end() ? 0.0 : it->second;
  };
  if (r.busy.empty()) return;
  sample.load = std::max(busy("render"), busy("compute"));
  sample.video = std::max(busy("video"), busy("video-enhance"));
  sample.ownPrograms = !all && ::geteuid() != 0;
}

void Sampler::setHelper(std::shared_ptr<lhw::priv::HelperClient> helper) {
  std::lock_guard<std::mutex> lock(helperMutex_);
  helper_ = std::move(helper);
}

void Sampler::readPrograms(Snapshot& s, double now) {
  if (!programsWanted_) {
    programs_.reset();
    return;
  }
  // Loads need two readings: soon after the first, then every few seconds.
  constexpr double kEvery = 3, kSecond = 0.9;
  const bool first = !programs_;
  const bool loads = !first && std::any_of(programs_->programs.begin(), programs_->programs.end(),
                                           [](const lhw::Program& p) { return std::isfinite(p.cpu); });
  if (first || now - programsRead_ >= (loads ? kEvery : kSecond) || now < programsRead_) {
    if (first) programMeter_.reset();
    const int cpus = prevStat_ ? static_cast<int>(prevStat_->cores.size()) : 0;
    programs_ = std::make_shared<const lhw::ProgramList>(programMeter_.read(fs_, now, cpus));
    programsRead_ = now;
  }
  s.programs = programs_;
}

void Sampler::tick() {
  Snapshot s;
  s.monotonicMs = lhw::bootClockMs();
  s.msecsSinceEpoch = wallClock_.map(QDateTime::currentMSecsSinceEpoch(), s.monotonicMs);
  const auto changes = std::make_shared<DeviceChanges>();
  findChanges(static_cast<double>(s.monotonicMs) / 1000.0, *changes);

  readCpus(s, *changes);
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

  s.rawSensors.reserve(lastSensors_.size());
  for (size_t c = 0; c < all_.size(); c++) {
    const Read read = planned(chipGpu_, c);
    const std::string& path = places_[c];
    s.hwmon.push_back(path.substr(path.rfind('/') + 1));
    for (const auto& sensor : all_[c].sensors) {
      if (path.empty()) {
        s.rawSensors.push_back(qQNaN());
      } else if (read == Read::Now) {
        std::optional<double> v;
        if (path == all_[c].hwmonPath) {
          v = lhw::readSensor(fs_, sensor);
        } else {
          lhw::Sensor moved = sensor;
          moved.inputPath = path + sensor.inputPath.substr(all_[c].hwmonPath.size());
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
    const std::lock_guard lock(correctionsMutex_);
    if (correctionsDue_) {
      correctionsDue_ = false;
      corrections_.clear();
      bool any = false;
      for (const auto& chip : all_) {
        for (const auto& sensor : chip.sensors) {
          const lhw::SensorCustom c = settings_.sensor(sensor.id);
          corrections_.emplace_back(c.scale, c.offset);
          any = any || c.corrects();
        }
      }
      if (!any) corrections_.clear();
    }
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
      if (g.driver == "i915" || g.driver == "xe") readDrmLoad(i, lastGpus_[i], now);
      gpuSleep_[i].seen(lastGpus_[i], now);
    } else if (plan[i] == Read::Asleep) {
      lastGpus_[i] = lhw::GpuSample();
      lastGpus_[i].asleep = true;
    }
    s.gpus.push_back(lastGpus_[i]);
  }
  // The graphics of an AMD processor measure the whole chip, and anyone may
  // read them, while the processor's own meter takes administrator access.
  for (size_t i = 0; i < gpus_.size() && std::isnan(s.cpuPowerW); i++)
    if (gpus_[i].chipPower) s.cpuPowerW = s.gpus[i].power;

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
      x.name = n.name;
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
  if (follow_ && !lhw::sameCpuPower(s.power.cpu, cpuPower_)) {
    cpuPower_ = s.power.cpu;
    changes->cpuPower = cpuPower_;
  }
  if (modules_.empty() || ++moduleTicks_ >= 5) {
    moduleTicks_ = 0;
    modules_ = lhw::readModules(fs_);
  }
  s.modules = modules_;
  if (auto t = fs_.readInt("/proc/sys/kernel/tainted")) s.taint = static_cast<uint64_t>(*t);
  s.suspend = lhw::readSuspendStats(fs_);
  if (fs_.root().empty()) s.clockSync = lhw::clockSynchronized();
  readPrograms(s, now);
  if (!changes->empty()) s.changes = changes;
  emit sampled(s);
}
