#pragma once

#include <QMetaType>
#include <QObject>
#include <QVector>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#include "Gpu.h"
#include "Hwmon.h"
#include "Memory.h"
#include "ProcStats.h"
#include "Rapl.h"
#include "SysFs.h"

class QTimer;
namespace lhw::priv {
class HelperClient;
}

// One round of live readings. Sensor values are flat, in the order of
// Sampler::chips() (chip by chip, sensor by sensor); NaN = read failed.
struct Snapshot {
  qint64 msecsSinceEpoch = 0;
  double cpuTotal = qQNaN();
  QVector<double> cpuCores;  // per logical CPU, 0..100
  QVector<double> cpuMhz;    // per logical CPU
  std::optional<lhw::MemInfo> mem;
  std::vector<std::pair<std::string, uint64_t>> memFields;  // all of /proc/meminfo
  std::vector<lhw::SwapDevice> swaps;
  std::vector<lhw::ZramDevice> zram;
  std::optional<lhw::ZswapInfo> zswap;
  std::optional<lhw::LoadAvg> load;
  double uptime = qQNaN();
  // CPU package power from RAPL; NaN when unknown. powerLocked: the
  // counters exist but need administrator access to read.
  double cpuPowerW = qQNaN();
  bool cpuPowerLocked = false;
  QVector<double> sensors;
  // Per GPU, in the order of SystemProfile::gpus.
  std::vector<lhw::GpuSample> gpus;
};
Q_DECLARE_METATYPE(Snapshot)

// Position of the CPU package temperature in Snapshot::sensors, if any.
std::optional<int> cpuTemperatureIndex(const std::vector<lhw::Chip>& chips);

// Reads every live value on its own thread and hands the result to the UI
// as a queued signal: some hwmon drivers (Super I/O over LPC, i2c DIMM
// sensors, sleeping drives) take milliseconds per read, which must not
// stall painting or input.
//
// Construct it on the UI thread, call start(), and it moves itself onto a
// worker thread; the destructor stops and joins that thread.
class Sampler : public QObject {
  Q_OBJECT
 public:
  explicit Sampler(lhw::SysFs fs, std::vector<lhw::Chip> chips);
  ~Sampler() override;

  // Topology discovered at startup (never changes while running; read-only,
  // so safe to share with the UI thread).
  const std::vector<lhw::Chip>& chips() const { return chips_; }
  int sensorCount() const { return sensorCount_; }

  void start(int intervalMs);
  // Thread-safe: takes effect on the next tick.
  void setInterval(int intervalMs);
  // Before start(): the GPUs to sample (SystemProfile::gpuDetails). NVIDIA
  // cards get NVML started here and their static facts (memory, clocks,
  // firmware, driver version) filled into `gpus`. Returns NVML's status
  // (NotTried when there is no NVIDIA card, or with a synthetic root).
  lhw::Nvml::Status attachGpus(std::vector<lhw::GpuDetails>& gpus);

  // Thread-safe: the helper used for root-only readings (RAPL), or null.
  void setHelper(std::shared_ptr<lhw::priv::HelperClient> helper);

 signals:
  void sampled(const Snapshot& snapshot);

 private:
  void tick();

  const lhw::SysFs fs_;
  const std::vector<lhw::Chip> chips_;
  int sensorCount_ = 0;
  std::unique_ptr<QThread> thread_;
  QTimer* timer_ = nullptr;  // lives on the worker thread
  std::optional<lhw::ProcStat> prevStat_;
  lhw::RaplMeter rapl_;
  std::vector<lhw::GpuDetails> gpus_;
  std::vector<lhw::GpuSysfsSampler> gpuSamplers_;
  lhw::Nvml nvml_;
  std::mutex helperMutex_;
  std::shared_ptr<lhw::priv::HelperClient> helper_;
};
