#include "Format.h"

#include <cmath>
#include <cstdio>

namespace lhw {

namespace {

std::string scaled(uint64_t bytes, double base, const char* const* units, int count, int decimals) {
  double v = static_cast<double>(bytes);
  int u = 0;
  while (v >= base && u < count - 1) {
    v /= base;
    u++;
  }
  if (u == 0) return std::to_string(bytes) + " " + units[0];
  return formatNumber(v, decimals) + " " + units[u];
}

}  // namespace

std::string formatBytes(uint64_t bytes, int decimals) {
  static const char* const kUnits[] = {"B", "KiB", "MiB", "GiB", "TiB", "PiB"};
  return scaled(bytes, 1024.0, kUnits, 6, decimals);
}

std::string formatBytesDecimal(uint64_t bytes, int decimals) {
  static const char* const kUnits[] = {"B", "kB", "MB", "GB", "TB", "PB"};
  return scaled(bytes, 1000.0, kUnits, 6, decimals);
}

std::string formatDuration(double seconds) {
  if (!(seconds >= 0)) seconds = 0;  // also catches NaN
  const auto total = static_cast<long long>(seconds);
  const long long d = total / 86400, h = total / 3600 % 24, m = total / 60 % 60, s = total % 60;
  char buf[64];
  if (d > 0)
    std::snprintf(buf, sizeof buf, "%lldd %lldh %02lldm", d, h, m);
  else if (h > 0)
    std::snprintf(buf, sizeof buf, "%lldh %02lldm", h, m);
  else
    std::snprintf(buf, sizeof buf, "%lldm %02llds", m, s);
  return buf;
}

std::string formatNumber(double value, int decimals) {
  if (!std::isfinite(value)) return "-";
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.*f", decimals < 0 ? 0 : decimals, value);
  return buf;
}

}  // namespace lhw
