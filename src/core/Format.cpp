#include "Format.h"

#include <charconv>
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

namespace {

// One decimal below 10 (dropped when it is 0), none from 10 up.
std::string compactDigits(double v, char point) {
  const double tenths = std::round(v * 10) / 10;
  char buf[64];
  std::to_chars_result r{};
  if (std::fabs(tenths) < 10 && tenths != std::round(tenths)) {
    r = std::to_chars(buf, buf + sizeof buf, tenths, std::chars_format::fixed, 1);
  } else {
    r = std::to_chars(buf, buf + sizeof buf, std::round(v), std::chars_format::fixed, 0);
  }
  std::string s(buf, r.ptr);
  if (s == "-0") s = "0";
  for (char& c : s) {
    if (c == '.') c = point;
  }
  return s;
}

}  // namespace

std::string formatCompact(double value, int maxChars, char point) {
  if (!std::isfinite(value)) return "-";
  static const char kSuffix[] = {'\0', 'k', 'M', 'G', 'T'};
  std::string best;
  double v = value;
  for (char suffix : kSuffix) {
    std::string s = compactDigits(v, point);
    if (suffix) s += suffix;
    if (static_cast<int>(s.size()) <= maxChars) return s;
    // Too long with a decimal: try without before scaling further.
    if (s.find(point) != std::string::npos) {
      char buf[64];
      const auto r = std::to_chars(buf, buf + sizeof buf, std::round(v), std::chars_format::fixed, 0);
      std::string whole(buf, r.ptr);
      if (whole == "-0") whole = "0";
      if (suffix) whole += suffix;
      if (static_cast<int>(whole.size()) <= maxChars) return whole;
      s = whole;
    }
    if (best.empty() || s.size() < best.size()) best = s;
    v /= 1000;
  }
  return best;
}

std::string validUtf8(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  const auto byte = [&text](size_t i) { return i < text.size() ? static_cast<unsigned char>(text[i]) : 0U; };
  for (size_t i = 0; i < text.size();) {
    const unsigned c = byte(i);
    const size_t length = c < 0x80                ? 1
                          : c >= 0xc2 && c < 0xe0 ? 2
                          : c >= 0xe0 && c < 0xf0 ? 3
                          : c >= 0xf0 && c < 0xf5 ? 4
                                                  : 0;
    bool ok = length > 0;
    for (size_t k = 1; k < length; k++) ok = ok && (byte(i + k) & 0xc0U) == 0x80U;
    // Overlong forms, surrogates, past U+10FFFF: the second byte tells.
    const unsigned second = byte(i + 1);
    if ((c == 0xe0 && second < 0xa0) || (c == 0xed && second >= 0xa0) || (c == 0xf0 && second < 0x90) ||
        (c == 0xf4 && second >= 0x90))
      ok = false;
    if (ok) {
      out.append(text, i, length);
      i += length;
    } else {
      out += "\xef\xbf\xbd";
      i++;
    }
  }
  return out;
}

}  // namespace lhw
