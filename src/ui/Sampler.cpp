#include "Sampler.h"

#include <QDateTime>
#include <QThread>
#include <QTimer>
#include <algorithm>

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

Sampler::~Sampler() {
  if (thread_) {
    // The timer belongs to the worker thread: delete it there, then stop.
    QMetaObject::invokeMethod(
        this,
        [this] {
          delete timer_;
          timer_ = nullptr;
        },
        Qt::BlockingQueuedConnection);
    thread_->quit();
    thread_->wait();
  }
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
  return nvml_.status();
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

void Sampler::setHelper(std::shared_ptr<lhw::priv::HelperClient> helper) {
  std::lock_guard<std::mutex> lock(helperMutex_);
  helper_ = std::move(helper);
}

void Sampler::tick() {
  Snapshot s;
  s.msecsSinceEpoch = QDateTime::currentMSecsSinceEpoch();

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
  if (auto w = rapl_.packageWatts(zones, energy, static_cast<double>(s.msecsSinceEpoch) / 1000.0)) s.cpuPowerW = *w;
  s.cpuPowerLocked = locked;

  s.sensors.reserve(sensorCount_);
  for (const auto& chip : chips_) {
    for (const auto& sensor : chip.sensors) {
      auto v = lhw::readSensor(fs_, sensor);
      s.sensors.push_back(v ? *v : qQNaN());
    }
  }
  const double now = static_cast<double>(s.msecsSinceEpoch) / 1000.0;
  s.gpus.reserve(gpus_.size());
  for (size_t i = 0; i < gpus_.size(); i++) {
    const auto& g = gpus_[i];
    std::optional<lhw::GpuSample> nv;
    if (g.driver == "nvidia") nv = nvml_.sample(g.slot);
    s.gpus.push_back(nv ? *nv : gpuSamplers_[i].sample(fs_, g, now));
  }
  emit sampled(s);
}
