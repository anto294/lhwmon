#include "SysFs.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <locale>
#include <sstream>

namespace fs = std::filesystem;

namespace lhw {

SysFs::SysFs(std::string root) : root_(std::move(root)) {
  while (!root_.empty() && root_.back() == '/') root_.pop_back();
  if (root_.empty() && inFlatpak()) hostRoot_ = "/run/host";
}

bool SysFs::inFlatpak() {
  static const bool flatpak = ::access("/.flatpak-info", F_OK) == 0;
  return flatpak;
}

std::string SysFs::resolve(const std::string& path) const {
  if (!hostRoot_.empty()) {
    if (path == "/etc/os-release") return root_ + hostRoot_ + "/os-release";
    if (startsWith(path, "/usr/") || startsWith(path, "/lib/") || startsWith(path, "/lib64/") ||
        startsWith(path, "/etc/")) {
      std::string host = root_ + hostRoot_ + path;
      std::error_code ec;
      if (fs::exists(host, ec)) return host;
    }
  }
  return root_ + path;
}

std::optional<std::string> SysFs::readText(const std::string& path, size_t maxBytes) const {
  std::ifstream in(resolve(path), std::ios::binary);
  if (!in) return std::nullopt;
  std::string data(maxBytes, '\0');
  in.read(data.data(), static_cast<std::streamsize>(maxBytes));
  // A sysfs attribute whose driver read fails (EIO, ENODATA, ...) sets
  // badbit; a short read just sets eof/fail, which is the normal case here.
  if (in.bad()) return std::nullopt;
  data.resize(static_cast<size_t>(in.gcount()));
  while (!data.empty() && std::isspace(static_cast<unsigned char>(data.back()))) data.pop_back();
  return data;
}

std::optional<int64_t> SysFs::readInt(const std::string& path) const {
  auto text = readText(path, 128);
  if (!text) return std::nullopt;
  std::string s = trim(text->substr(0, text->find('\n')));
  if (s.empty()) return std::nullopt;
  errno = 0;
  char* end = nullptr;
  // Decimal unless it says 0x: base 0 would read a leading 0 as octal ("010" = 8).
  const bool hex = s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X');
  const long long v = std::strtoll(s.c_str(), &end, hex ? 16 : 10);
  if (errno != 0 || end == s.c_str() || *end != '\0') return std::nullopt;
  return static_cast<int64_t>(v);
}

std::optional<std::vector<uint8_t>> SysFs::readBytes(const std::string& path, size_t maxBytes) const {
  std::ifstream in(resolve(path), std::ios::binary);
  if (!in) return std::nullopt;
  std::vector<uint8_t> data(maxBytes);
  in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(maxBytes));
  if (in.bad()) return std::nullopt;
  data.resize(static_cast<size_t>(in.gcount()));
  return data;
}

std::optional<std::vector<uint8_t>> SysFs::readBytesAt(const std::string& path, size_t offset, size_t count) const {
  // pread, not a stream: a stream fills its whole buffer, and on an SPD
  // EEPROM every byte read costs milliseconds.
  const int fd = ::open(resolve(path).c_str(), O_RDONLY | O_CLOEXEC);
  if (fd < 0) return std::nullopt;
  std::vector<uint8_t> data(count);
  size_t got = 0;
  while (got < count) {
    const ssize_t n = ::pread(fd, data.data() + got, count - got, static_cast<off_t>(offset + got));
    if (n < 0 && errno == EINTR) continue;
    if (n < 0) {
      ::close(fd);
      return std::nullopt;
    }
    if (n == 0) break;
    got += static_cast<size_t>(n);
  }
  ::close(fd);
  data.resize(got);
  return data;
}

bool SysFs::writable(const std::string& path) const {
  struct stat st{};
  return ::stat(resolve(path).c_str(), &st) == 0 && (st.st_mode & (S_IWUSR | S_IWGRP | S_IWOTH)) != 0;
}

bool SysFs::exists(const std::string& path) const {
  std::error_code ec;
  return fs::exists(resolve(path), ec);
}

bool SysFs::isDir(const std::string& path) const {
  std::error_code ec;
  return fs::is_directory(resolve(path), ec);
}

std::vector<std::string> SysFs::list(const std::string& path) const {
  std::vector<std::string> out;
  std::error_code ec;
  fs::directory_iterator it(resolve(path), ec);
  // Not a range-for: that one throws when the kernel fails halfway (a device
  // going away while its folder is being read).
  for (; !ec && it != fs::directory_iterator(); it.increment(ec)) out.push_back(it->path().filename().string());
  std::sort(out.begin(), out.end(), naturalLess);
  return out;
}

std::string SysFs::linkTarget(const std::string& path) const {
  std::error_code ec;
  const fs::path full = resolve(path);
  if (!fs::is_symlink(full, ec)) return {};
  // canonical(), not lexical normalisation: sysfs links are relative and
  // usually sit inside directories that are themselves links
  // (/sys/class/hwmon/hwmon0 -> ../../devices/..., then hwmon0/device -> ../../nvme0).
  const fs::path target = fs::canonical(full, ec);
  if (ec) return {};
  std::string s = target.string();
  if (!root_.empty()) {
    const std::string root = fs::canonical(root_, ec).string();
    if (ec || !startsWith(s, root + "/")) return {};
    s = s.substr(root.size());
  }
  return s;
}

std::string SysFs::readLink(const std::string& path) const {
  char target[4096];
  const ssize_t n = ::readlink(resolve(path).c_str(), target, sizeof target);
  return n > 0 && static_cast<size_t>(n) < sizeof target ? std::string(target, static_cast<size_t>(n)) : std::string();
}

std::string SysFs::linkName(const std::string& path) const {
  const std::string t = linkTarget(path);
  if (t.empty()) return {};
  return fs::path(t).filename().string();
}

bool naturalLess(const std::string& a, const std::string& b) {
  size_t i = 0, j = 0;
  while (i < a.size() && j < b.size()) {
    const bool da = std::isdigit(static_cast<unsigned char>(a[i])) != 0;
    const bool db = std::isdigit(static_cast<unsigned char>(b[j])) != 0;
    if (da && db) {
      size_t ie = i, je = j;
      while (ie < a.size() && std::isdigit(static_cast<unsigned char>(a[ie]))) ie++;
      while (je < b.size() && std::isdigit(static_cast<unsigned char>(b[je]))) je++;
      // Compare by value without overflow: strip leading zeros, then length, then digits.
      size_t is = i, js = j;
      while (is + 1 < ie && a[is] == '0') is++;
      while (js + 1 < je && b[js] == '0') js++;
      if (ie - is != je - js) return ie - is < je - js;
      const int c = a.compare(is, ie - is, b, js, je - js);
      if (c != 0) return c < 0;
      i = ie;
      j = je;
    } else {
      if (a[i] != b[j]) return a[i] < b[j];
      i++;
      j++;
    }
  }
  return a.size() - i < b.size() - j;
}

std::string trim(const std::string& s) {
  size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) b++;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) e--;
  return s.substr(b, e - b);
}

std::vector<std::string> splitLines(const std::string& s) {
  std::vector<std::string> out;
  size_t start = 0;
  while (start <= s.size()) {
    const size_t nl = s.find('\n', start);
    if (nl == std::string::npos) {
      if (start < s.size()) out.push_back(s.substr(start));
      break;
    }
    out.push_back(s.substr(start, nl - start));
    start = nl + 1;
  }
  return out;
}

bool startsWith(const std::string& s, const std::string& prefix) { return s.compare(0, prefix.size(), prefix) == 0; }

double parseDouble(const char* text, const char** end) {
  const char* p = text;
  while (*p == ' ' || *p == '\t' || *p == '\n') p++;
  std::istringstream in{std::string(p)};
  in.imbue(std::locale::classic());
  double v = 0;
  in >> v;
  if (in.fail()) {
    if (end) *end = text;
    return 0;
  }
  if (end) {
    const auto pos = in.tellg();
    *end = in.eof() || pos < 0 ? p + std::char_traits<char>::length(p) : p + static_cast<std::ptrdiff_t>(pos);
  }
  return v;
}

namespace {

// strerror_r is the GNU one (returns the text) or the POSIX one (fills buf).
[[maybe_unused]] std::string strerrorResult(const char* text, const char*) { return text ? text : ""; }
[[maybe_unused]] std::string strerrorResult(int rc, const char* buf) { return rc == 0 ? buf : ""; }

}  // namespace

std::string errnoText(int error) {
  char buf[256] = {};
  std::string text = strerrorResult(strerror_r(error, buf, sizeof buf), buf);
  return text.empty() ? "error " + std::to_string(error) : text;
}

}  // namespace lhw
