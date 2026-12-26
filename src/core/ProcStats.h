#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "SysFs.h"

namespace lhw {

// One "cpu"/"cpuN" line of /proc/stat, in USER_HZ ticks.
struct CpuTimes {
  uint64_t busy = 0;  // user+nice+system+irq+softirq+steal
  uint64_t idle = 0;  // idle+iowait
  uint64_t total() const { return busy + idle; }
};

struct ProcStat {
  CpuTimes all;
  std::vector<CpuTimes> cores;  // the logical CPUs that are online, by number
  std::vector<int> numbers;     // which ones: 3 for "cpu3"
};

ProcStat parseProcStat(const std::string& text);
std::optional<ProcStat> readProcStat(const SysFs& fs);

// Busy share between two samples, 0..100. nullopt if no time elapsed or the
// counters went backwards (CPU hot-unplugged and back, counter reset).
std::optional<double> cpuUsage(const CpuTimes& before, const CpuTimes& after);

// What everything but this program used between the two samples, in % of
// the whole processor, given the processor time this program used meanwhile.
std::optional<double> othersUsage(const CpuTimes& before, const CpuTimes& after, double ownSeconds,
                                  double ticksPerSecond);

// /proc/meminfo, in bytes.
struct MemInfo {
  uint64_t total = 0;
  uint64_t available = 0;
  uint64_t free = 0;
  uint64_t buffers = 0;
  uint64_t cached = 0;
  uint64_t swapTotal = 0;
  uint64_t swapFree = 0;
  uint64_t used() const { return total > available ? total - available : 0; }
  uint64_t swapUsed() const { return swapTotal > swapFree ? swapTotal - swapFree : 0; }
};

MemInfo parseMemInfo(const std::string& text);
std::optional<MemInfo> readMemInfo(const SysFs& fs);

// Seconds since boot (first field of /proc/uptime).
std::optional<double> readUptime(const SysFs& fs);

struct LoadAvg {
  double one = 0, five = 0, fifteen = 0;
  int running = 0, total = 0;  // runnable / total scheduling entities
};
std::optional<LoadAvg> readLoadAvg(const SysFs& fs);

// Number and current frequency (MHz) of each online logical CPU: scaling_cur_freq,
// falling back to "cpu MHz" in /proc/cpuinfo when cpufreq is not available.
std::vector<std::pair<int, double>> readCpuFrequencies(const SysFs& fs);

}  // namespace lhw
