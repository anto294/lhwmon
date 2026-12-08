#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace lhw {

// Read-only access to the kernel's pseudo-filesystems (/sys, /proc) and a
// few plain files under /etc and /usr/share, all resolved against a root
// prefix. The app uses "" (the real system); the unit tests point it at a
// synthetic tree in a temp dir, so every reader in lhwcore is testable
// without the hardware it describes.
//
// Every read is bounded and never throws: a missing file, a permission
// error or a driver that fails the read (EIO from a sleeping sensor, ...)
// all come back as std::nullopt / an empty list.
class SysFs {
 public:
  explicit SysFs(std::string root = "");

  const std::string& root() const { return root_; }
  // `path` is absolute ("/sys/class/hwmon"); the result has the root prefix.
  std::string resolve(const std::string& path) const;

  // Whole file (at most `maxBytes`), trailing whitespace/newlines trimmed.
  std::optional<std::string> readText(const std::string& path, size_t maxBytes = 64 * 1024) const;
  // First line parsed as a base-10 (or 0x-prefixed hex) integer.
  std::optional<int64_t> readInt(const std::string& path) const;
  // Raw bytes (EDID blobs and the like), at most `maxBytes`.
  std::optional<std::vector<uint8_t>> readBytes(const std::string& path, size_t maxBytes = 64 * 1024) const;
  // `count` bytes from `offset` (fewer at the end of the file).
  std::optional<std::vector<uint8_t>> readBytesAt(const std::string& path, size_t offset, size_t count) const;

  bool exists(const std::string& path) const;
  bool isDir(const std::string& path) const;
  // Entry names of a directory (no "." / ".."), sorted naturally (hwmon2 < hwmon10).
  std::vector<std::string> list(const std::string& path) const;
  // Target of a symlink, fully resolved (canonical), with the root prefix
  // stripped again (so it can be fed back into the other calls). Empty when
  // `path` is not a resolvable link.
  std::string linkTarget(const std::string& path) const;
  // Last component of linkTarget() ("../../bus/pci/drivers/amdgpu" -> "amdgpu").
  std::string linkName(const std::string& path) const;

 private:
  std::string root_;
};

// "hwmon2" < "hwmon10", "cpu9" < "cpu10": digit runs compare by value.
bool naturalLess(const std::string& a, const std::string& b);

std::string trim(const std::string& s);
std::vector<std::string> splitLines(const std::string& s);
bool startsWith(const std::string& s, const std::string& prefix);
// strtod that always takes '.' as the decimal point. The C library follows
// the process locale, which Qt sets from the environment: in Italian
// "2.5 GT/s" would otherwise read as 2. `end` (optional) gets the first
// character not used; it is `text` when there is no number.
double parseDouble(const char* text, const char** end = nullptr);
inline double parseDouble(const std::string& text) { return parseDouble(text.c_str()); }

}  // namespace lhw
