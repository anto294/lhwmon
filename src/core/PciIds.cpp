#include "PciIds.h"

#include <cctype>

namespace lhw {

namespace {

bool parseHex4(const std::string& s, size_t pos, uint16_t& out) {
  if (pos + 4 > s.size()) return false;
  uint16_t v = 0;
  for (size_t i = pos; i < pos + 4; i++) {
    const char c = s[i];
    v = static_cast<uint16_t>(v << 4);
    if (c >= '0' && c <= '9')
      v = static_cast<uint16_t>(v | (c - '0'));
    else if (c >= 'a' && c <= 'f')
      v = static_cast<uint16_t>(v | (c - 'a' + 10));
    else if (c >= 'A' && c <= 'F')
      v = static_cast<uint16_t>(v | (c - 'A' + 10));
    else
      return false;
  }
  out = v;
  return true;
}

std::string nameAfter(const std::string& line, size_t pos) { return trim(line.substr(std::min(pos, line.size()))); }

}  // namespace

void IdDatabase::parse(const std::string& text) {
  uint16_t curVendor = 0, curDevice = 0;
  bool inVendor = false, inDevice = false;
  for (const std::string& line : splitLines(text)) {
    if (line.empty() || line[0] == '#') continue;
    if (line[0] == 'C' && line.size() > 1 && line[1] == ' ') break;  // device classes: not needed
    if (line[0] != '\t') {
      uint16_t v = 0;
      inDevice = false;
      inVendor = parseHex4(line, 0, v) && line.size() > 4 && std::isspace(static_cast<unsigned char>(line[4]));
      if (!inVendor) continue;
      curVendor = v;
      vendors_[v] = nameAfter(line, 4);
    } else if (line.size() > 1 && line[1] != '\t') {
      if (!inVendor) continue;
      uint16_t d = 0;
      inDevice = parseHex4(line, 1, d);
      if (!inDevice) continue;
      curDevice = d;
      devices_[(static_cast<uint32_t>(curVendor) << 16) | d] = nameAfter(line, 5);
    } else if (line.size() > 2 && inDevice) {
      uint16_t sv = 0, sd = 0;
      if (!parseHex4(line, 2, sv) || !parseHex4(line, 7, sd)) continue;
      const uint64_t key = (static_cast<uint64_t>((static_cast<uint32_t>(curVendor) << 16) | curDevice) << 32) |
                           (static_cast<uint32_t>(sv) << 16) | sd;
      subsystems_[key] = nameAfter(line, 11);
    }
  }
}

bool IdDatabase::loadFirst(const SysFs& fs, const std::vector<std::string>& paths) {
  for (const std::string& p : paths) {
    auto text = fs.readText(p, 16 * 1024 * 1024);
    if (text && !text->empty()) {
      parse(*text);
      if (!empty()) return true;
    }
  }
  return false;
}

std::string IdDatabase::vendor(uint16_t vendor) const {
  auto it = vendors_.find(vendor);
  return it == vendors_.end() ? std::string() : it->second;
}

std::string IdDatabase::device(uint16_t vendor, uint16_t device) const {
  auto it = devices_.find((static_cast<uint32_t>(vendor) << 16) | device);
  return it == devices_.end() ? std::string() : it->second;
}

std::string IdDatabase::subsystem(uint16_t vendor, uint16_t device, uint16_t subVendor, uint16_t subDevice) const {
  const uint64_t key = (static_cast<uint64_t>((static_cast<uint32_t>(vendor) << 16) | device) << 32) |
                       (static_cast<uint32_t>(subVendor) << 16) | subDevice;
  auto it = subsystems_.find(key);
  return it == subsystems_.end() ? std::string() : it->second;
}

std::vector<std::string> defaultPciIdsPaths() {
  return {"/usr/share/hwdata/pci.ids", "/usr/share/misc/pci.ids", "/usr/share/pci.ids", "/usr/local/share/pci.ids"};
}

std::vector<std::string> defaultUsbIdsPaths() {
  return {"/usr/share/hwdata/usb.ids", "/usr/share/misc/usb.ids", "/usr/share/usb.ids", "/var/lib/usbutils/usb.ids",
          "/usr/local/share/usb.ids"};
}

std::string marketingName(const std::string& name) {
  const auto open = name.rfind('[');
  const auto close = name.rfind(']');
  if (open == std::string::npos || close == std::string::npos || close < open + 2) return name;
  return trim(name.substr(open + 1, close - open - 1));
}

std::string vendorShortName(const std::string& name) {
  std::string s = trim(name);
  if (!s.empty() && s.back() == ']') {
    const auto open = s.rfind('[');
    if (open != std::string::npos && open + 2 < s.size()) return trim(s.substr(open + 1, s.size() - open - 2));
  }
  if (const auto comma = s.find(','); comma != std::string::npos) s = trim(s.substr(0, comma));
  static const char* const kNoise[] = {"Corporation", "Corp.",         "Corp",       "Incorporated", "Inc.",
                                       "Inc",         "Co.",           "Co",         "Ltd.",         "Ltd",
                                       "Limited",     "LLC",           "GmbH",       "AG",           "S.A.",
                                       "B.V.",        "Company",       "Technology", "Technologies", "Semiconductor",
                                       "Electronics", "International", "Computer"};
  for (;;) {
    const auto space = s.rfind(' ');
    if (space == std::string::npos) break;
    const std::string last = s.substr(space + 1);
    bool noise = false;
    for (const char* n : kNoise) noise = noise || last == n;
    if (!noise) break;
    s = trim(s.substr(0, space));
  }
  return s;
}

}  // namespace lhw
