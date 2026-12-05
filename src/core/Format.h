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

}  // namespace lhw
