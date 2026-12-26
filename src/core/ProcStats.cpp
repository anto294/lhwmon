#include "ProcStats.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <sstream>

namespace lhw {

namespace {

bool parseCpuLine(const std::string& line, CpuTimes& out) {
  std::istringstream in(line);
  std::string tag;
  in >> tag;
  // user nice system idle iowait irq softirq steal (guest/guest_nice are
  // already included in user/nice, so adding them would count them twice).
  uint64_t f[8] = {};
  int n = 0;
  while (n < 8 && in >> f[n]) n++;
  if (n < 4) return false;
  out.idle = f[3] + f[4];
  out.busy = f[0] + f[1] + f[2] + f[5] + f[6] + f[7];
  return true;
}

}  // namespace

ProcStat parseProcStat(const std::string& text) {
  ProcStat st;
  for (const std::string& line : splitLines(text)) {
    if (!startsWith(line, "cpu")) continue;
    CpuTimes t;
    if (!parseCpuLine(line, t)) continue;
    if (line.size() > 3 && std::isdigit(static_cast<unsigned char>(line[3]))) {
      st.cores.push_back(t);
      st.numbers.push_back(static_cast<int>(std::strtol(line.c_str() + 3, nullptr, 10)));
    } else if (line.size() > 3 && line[3] == ' ') {
      st.all = t;
    }
  }
  return st;
}

std::optional<ProcStat> readProcStat(const SysFs& fs) {
  auto text = fs.readText("/proc/stat", 1024 * 1024);
  if (!text) return std::nullopt;
  return parseProcStat(*text);
}

std::optional<double> cpuUsage(const CpuTimes& before, const CpuTimes& after) {
  if (after.busy < before.busy || after.idle < before.idle) return std::nullopt;
  const uint64_t dt = after.total() - before.total();
  if (dt == 0) return std::nullopt;
  return 100.0 * static_cast<double>(after.busy - before.busy) / static_cast<double>(dt);
}

std::optional<double> othersUsage(const CpuTimes& before, const CpuTimes& after, double ownSeconds,
                                  double ticksPerSecond) {
  const auto all = cpuUsage(before, after);
  if (!all || ticksPerSecond <= 0) return std::nullopt;
  const double total = static_cast<double>(after.total() - before.total()) / ticksPerSecond;
  return std::clamp(*all - 100.0 * ownSeconds / total, 0.0, 100.0);
}

MemInfo parseMemInfo(const std::string& text) {
  MemInfo m;
  bool haveAvailable = false;
  for (const std::string& line : splitLines(text)) {
    const auto colon = line.find(':');
    if (colon == std::string::npos) continue;
    const std::string key = line.substr(0, colon);
    std::istringstream in(line.substr(colon + 1));
    uint64_t v = 0;
    if (!(in >> v)) continue;
    std::string unit;
    in >> unit;
    if (unit == "kB") v *= 1024;
    if (key == "MemTotal")
      m.total = v;
    else if (key == "MemAvailable") {
      m.available = v;
      haveAvailable = true;
    } else if (key == "MemFree")
      m.free = v;
    else if (key == "Buffers")
      m.buffers = v;
    else if (key == "Cached")
      m.cached = v;
    else if (key == "SwapTotal")
      m.swapTotal = v;
    else if (key == "SwapFree")
      m.swapFree = v;
  }
  // Kernels before 3.14 have no MemAvailable: approximate it.
  if (!haveAvailable) m.available = m.free + m.buffers + m.cached;
  return m;
}

std::optional<MemInfo> readMemInfo(const SysFs& fs) {
  auto text = fs.readText("/proc/meminfo");
  if (!text) return std::nullopt;
  MemInfo m = parseMemInfo(*text);
  if (m.total == 0) return std::nullopt;
  return m;
}

std::optional<double> readUptime(const SysFs& fs) {
  auto text = fs.readText("/proc/uptime");
  if (!text) return std::nullopt;
  std::istringstream in(*text);
  double up = 0;
  if (!(in >> up) || up < 0) return std::nullopt;
  return up;
}

std::optional<LoadAvg> readLoadAvg(const SysFs& fs) {
  auto text = fs.readText("/proc/loadavg");
  if (!text) return std::nullopt;
  std::istringstream in(*text);
  LoadAvg l;
  char slash = 0;
  if (!(in >> l.one >> l.five >> l.fifteen >> l.running >> slash >> l.total) || slash != '/') return std::nullopt;
  return l;
}

std::vector<std::pair<int, double>> readCpuFrequencies(const SysFs& fs) {
  std::vector<std::pair<int, double>> out;
  for (const std::string& e : fs.list("/sys/devices/system/cpu")) {
    if (!startsWith(e, "cpu") || e.size() < 4 || !std::isdigit(static_cast<unsigned char>(e[3]))) continue;
    if (fs.readInt("/sys/devices/system/cpu/" + e + "/online").value_or(1) == 0) continue;
    auto khz = fs.readInt("/sys/devices/system/cpu/" + e + "/cpufreq/scaling_cur_freq");
    if (!khz) {
      out.clear();
      break;
    }
    out.emplace_back(static_cast<int>(std::strtol(e.c_str() + 3, nullptr, 10)), static_cast<double>(*khz) / 1000.0);
  }
  if (!out.empty()) return out;
  // No cpufreq (VMs, some ARM boards): /proc/cpuinfo "cpu MHz" lines.
  if (auto text = fs.readText("/proc/cpuinfo", 4 * 1024 * 1024)) {
    int number = -1;
    for (const std::string& line : splitLines(*text)) {
      const auto colon = line.find(':');
      if (colon == std::string::npos) continue;
      const std::string value = line.substr(colon + 1);
      if (startsWith(line, "processor")) number = static_cast<int>(std::strtol(value.c_str(), nullptr, 10));
      if (!startsWith(line, "cpu MHz") || number < 0) continue;
      const char* end = nullptr;
      const double mhz = parseDouble(value.c_str(), &end);
      if (end != value.c_str()) out.emplace_back(number, mhz);
    }
  }
  return out;
}

}  // namespace lhw
