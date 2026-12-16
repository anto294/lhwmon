#pragma once

#include <cstdint>
#include <string>

namespace lhw {

// Binary units ("15.6 GiB"), as the kernel and most Linux tools report memory.
std::string formatBytes(uint64_t bytes, int decimals = 1);
// Decimal units ("500.1 GB"), as drive makers label capacity.
std::string formatBytesDecimal(uint64_t bytes, int decimals = 1);
// Compact duration: "3d 4h 12m", "4h 05m", "12m 30s".
std::string formatDuration(double seconds);
// Fixed decimals without trailing locale surprises ("42.4").
std::string formatNumber(double value, int decimals);

// A reading squeezed into at most `maxChars` characters, for a tray icon:
// "45", "3.5", "1.2k", "12k", "1.5M". One decimal below 10, none above;
// past `maxChars` digits it scales by 1000 with k, M, G, T. `point` is the
// decimal separator. Non-finite values give "-".
std::string formatCompact(double value, int maxChars, char point = '.');

// The text with every byte that is not part of valid UTF-8 replaced by
// U+FFFD: names of mount points and drives are plain bytes to the kernel,
// but JSON and Prometheus refuse a whole document over one.
std::string validUtf8(const std::string& text);

}  // namespace lhw
