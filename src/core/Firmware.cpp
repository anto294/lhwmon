#include "Firmware.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <set>

#include "Hwmon.h"

namespace lhw {

namespace {

const char* const kEfiVars = "/sys/firmware/efi/efivars/";
const char* const kGlobalGuid = "8be4df61-93ca-11d2-aa0d-00e098032b8c";
// systemd's boot loader interface (systemd-boot, systemd-stub and others).
const char* const kLoaderGuid = "4a67b082-0a4c-41cf-b6c7-440b29bb8c4f";

uint16_t le16(const uint8_t* p) {
  return static_cast<uint16_t>(static_cast<unsigned>(p[0]) | (static_cast<unsigned>(p[1]) << 8U));
}
uint32_t le32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8U) | (static_cast<uint32_t>(p[2]) << 16U) |
         (static_cast<uint32_t>(p[3]) << 24U);
}

void appendUtf8(std::string& out, uint32_t cp) {
  if (cp < 0x80) {
    out += static_cast<char>(cp);
  } else if (cp < 0x800) {
    out += static_cast<char>(0xC0U | (cp >> 6U));
    out += static_cast<char>(0x80U | (cp & 0x3FU));
  } else if (cp < 0x10000) {
    out += static_cast<char>(0xE0U | (cp >> 12U));
    out += static_cast<char>(0x80U | ((cp >> 6U) & 0x3FU));
    out += static_cast<char>(0x80U | (cp & 0x3FU));
  } else {
    out += static_cast<char>(0xF0U | (cp >> 18U));
    out += static_cast<char>(0x80U | ((cp >> 12U) & 0x3FU));
    out += static_cast<char>(0x80U | ((cp >> 6U) & 0x3FU));
    out += static_cast<char>(0x80U | (cp & 0x3FU));
  }
}

// UTF-16LE up to the first NUL or `bytes`. `consumed` gets the bytes used,
// terminator included.
std::string utf16(const uint8_t* p, size_t bytes, size_t* consumed = nullptr) {
  std::string out;
  size_t i = 0;
  bool terminated = false;
  while (i + 1 < bytes) {
    uint32_t u = le16(p + i);
    i += 2;
    if (u == 0) {
      terminated = true;
      break;
    }
    if (u >= 0xD800 && u < 0xDC00 && i + 1 < bytes) {
      const uint32_t lo = le16(p + i);
      if (lo >= 0xDC00 && lo < 0xE000) {
        u = 0x10000 + ((u - 0xD800) << 10U) + (lo - 0xDC00);
        i += 2;
      }
    }
    appendUtf8(out, u);
  }
  if (consumed) *consumed = terminated ? i : bytes;
  return out;
}

// An EFI variable's data, without the 4-byte attributes efivarfs prepends.
std::optional<std::vector<uint8_t>> efiVar(const SysFs& fs, const std::string& name, const char* guid) {
  auto raw = fs.readBytes(kEfiVars + name + "-" + guid);
  if (!raw || raw->size() < 4) return std::nullopt;
  return std::vector<uint8_t>(raw->begin() + 4, raw->end());
}

std::optional<int> efiByte(const SysFs& fs, const char* name) {
  auto v = efiVar(fs, name, kGlobalGuid);
  if (!v || v->empty()) return std::nullopt;
  return (*v)[0];
}

std::string efiString(const SysFs& fs, const char* name) {
  auto v = efiVar(fs, name, kLoaderGuid);
  if (!v) return {};
  return trim(utf16(v->data(), v->size()));
}

// "Boot000A" -> 10; -1 for anything else.
int bootNumber(const std::string& varName) {
  if (varName.size() != 8 || !startsWith(varName, "Boot")) return -1;
  int n = 0;
  for (size_t i = 4; i < 8; i++) {
    const char c = varName[i];
    int d = -1;
    if (c >= '0' && c <= '9') d = c - '0';
    if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
    if (d < 0) return -1;  // BootOrder, BootCurrent, BootOptionSupport, ...
    n = n * 16 + d;
  }
  return n;
}

double nsToSeconds(const SysFs& fs, const std::string& path) {
  auto v = fs.readInt(path);
  return v ? static_cast<double>(*v) / 1e9 : -1;
}

std::string readTrimmed(const SysFs& fs, const std::string& path) { return trim(fs.readText(path).value_or("")); }

}  // namespace

std::vector<std::pair<std::string, std::string>> readDmiFields(const SysFs& fs) {
  const std::string dir = "/sys/class/dmi/id/";
  std::vector<std::pair<std::string, std::string>> out;
  for (const auto& name : fs.list(dir)) {
    if (name == "modalias" || name == "uevent" || fs.isDir(dir + name)) continue;
    auto text = fs.readText(dir + name, 4096);
    if (!text) continue;  // root-only
    out.emplace_back(name, trim(*text));
  }
  std::sort(out.begin(), out.end());
  return out;
}

bool dmiIdentifier(const std::string& field) {
  return field.find("serial") != std::string::npos || field.find("uuid") != std::string::npos ||
         field.find("asset_tag") != std::string::npos;
}

std::optional<BiosDate> parseBiosDate(const std::string& text) {
  // Three '/'-separated decimal numbers and nothing else.
  int parts[3] = {0, 0, 0};
  const char* p = text.c_str();
  for (int i = 0; i < 3; i++) {
    if (*p < '0' || *p > '9') return std::nullopt;
    char* end = nullptr;
    const long v = std::strtol(p, &end, 10);
    if (v > 9999) return std::nullopt;
    parts[i] = static_cast<int>(v);
    p = end;
    if (i < 2 && *p++ != '/') return std::nullopt;
  }
  if (*p != '\0') return std::nullopt;
  const int m = parts[0], d = parts[1];
  int y = parts[2];
  if (y < 100) y += y < 80 ? 2000 : 1900;
  if (m < 1 || m > 12 || d < 1 || d > 31 || y < 1980 || y > 2200) return std::nullopt;
  return BiosDate{y, m, d};
}

std::string formatGuid(const uint8_t* b) {
  char s[37];
  std::snprintf(s, sizeof s, "%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x", le32(b), le16(b + 4), le16(b + 6),
                b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]);
  return s;
}

std::optional<BootEntry> parseLoadOption(const std::vector<uint8_t>& data) {
  // UINT32 Attributes, UINT16 FilePathListLength, CHAR16 Description[],
  // EFI_DEVICE_PATH FilePathList[], UINT8 OptionalData[].
  if (data.size() < 8) return std::nullopt;
  BootEntry e;
  const uint32_t attributes = le32(data.data());
  e.active = (attributes & 0x1U) != 0;
  e.hidden = (attributes & 0x8U) != 0;
  const size_t pathLength = le16(data.data() + 4);
  size_t used = 0;
  e.description = utf16(data.data() + 6, data.size() - 6, &used);
  size_t at = 6 + used;
  if (at + pathLength > data.size()) return std::nullopt;
  const size_t end = at + pathLength;
  while (at + 4 <= end) {
    const uint8_t type = data[at], subtype = data[at + 1];
    const size_t len = le16(data.data() + at + 2);
    if (len < 4 || at + len > end) break;
    const uint8_t* node = data.data() + at;
    if (type == 0x7F && subtype == 0xFF) break;  // end of the path
    if (type == 4 && subtype == 1 && len >= 42) {
      // Hard drive: partition number, start, size, signature, format, signature type.
      e.partitionNumber = static_cast<int>(le32(node + 4));
      if (node[41] == 2) e.partitionGuid = formatGuid(node + 24);
    } else if (type == 4 && subtype == 4) {
      e.filePath += utf16(node + 4, len - 4);
    } else if (type == 4 && (subtype == 6 || subtype == 7)) {
      e.firmwareApp = true;  // a file inside a firmware volume
    } else if (type == 3 && (subtype == 11 || subtype == 12 || subtype == 13 || subtype == 24)) {
      e.network = true;  // MAC, IPv4, IPv6, URI
    }
    at += len;
  }
  return e;
}

FirmwareInfo readFirmware(const SysFs& fs) {
  FirmwareInfo f;
  f.uefi = fs.isDir("/sys/firmware/efi");
  if (auto bits = fs.readInt("/sys/firmware/efi/fw_platform_size")) f.uefiBits = static_cast<int>(*bits);
  if (auto v = efiByte(fs, "SecureBoot")) f.secureBoot = *v == 1;
  f.setupMode = efiByte(fs, "SetupMode").value_or(0) == 1;
  f.auditMode = efiByte(fs, "AuditMode").value_or(0) == 1;
  f.deployedMode = efiByte(fs, "DeployedMode").value_or(0) == 1;
  if (auto v = efiVar(fs, "OsIndicationsSupported", kGlobalGuid); v && !v->empty())
    f.setupRebootSupported = ((*v)[0] & 0x1U) != 0;
  if (auto v = efiVar(fs, "Timeout", kGlobalGuid); v && v->size() >= 2) f.menuTimeout = le16(v->data());

  int current = -1;
  if (auto v = efiVar(fs, "BootCurrent", kGlobalGuid); v && v->size() >= 2) current = le16(v->data());
  std::vector<int> order;
  if (auto v = efiVar(fs, "BootOrder", kGlobalGuid)) {
    for (size_t i = 0; i + 1 < v->size(); i += 2) order.push_back(le16(v->data() + i));
  }
  const std::string suffix = std::string("-") + kGlobalGuid;
  for (const auto& file : fs.list(kEfiVars)) {
    if (file.size() <= suffix.size() || file.compare(file.size() - suffix.size(), suffix.size(), suffix) != 0) continue;
    const int number = bootNumber(file.substr(0, file.size() - suffix.size()));
    if (number < 0) continue;
    auto data = efiVar(fs, file.substr(0, file.size() - suffix.size()), kGlobalGuid);
    if (!data) continue;
    auto entry = parseLoadOption(*data);
    if (!entry) continue;
    entry->number = number;
    entry->current = number == current;
    auto pos = std::find(order.begin(), order.end(), number);
    if (pos != order.end()) entry->order = static_cast<int>(pos - order.begin());
    if (!entry->partitionGuid.empty()) entry->partition = fs.linkName("/dev/disk/by-partuuid/" + entry->partitionGuid);
    f.bootEntries.push_back(std::move(*entry));
  }
  std::sort(f.bootEntries.begin(), f.bootEntries.end(), [](const BootEntry& a, const BootEntry& b) {
    const unsigned ka = a.order < 0 ? 0x10000U + static_cast<unsigned>(a.number) : static_cast<unsigned>(a.order);
    const unsigned kb = b.order < 0 ? 0x10000U + static_cast<unsigned>(b.number) : static_cast<unsigned>(b.order);
    return ka < kb;
  });

  f.loader = efiString(fs, "LoaderInfo");
  f.loaderEntry = efiString(fs, "LoaderEntrySelected");
  f.uefiVersion = efiString(fs, "LoaderFirmwareType");

  const std::string fpdt = "/sys/firmware/acpi/fpdt/";
  const double start = nsToSeconds(fs, fpdt + "boot/firmware_start_ns");
  const double launch = nsToSeconds(fs, fpdt + "boot/bootloader_launch_ns");
  const double exitEnd = nsToSeconds(fs, fpdt + "boot/exitbootservice_end_ns");
  if (launch > 0) f.firmwareTime = launch - std::max(start, 0.0);
  if (launch > 0 && exitEnd > launch) f.loaderTime = exitEnd - launch;
  if (auto n = fs.readInt(fpdt + "resume/resume_count"); n && *n > 0) {
    f.resumeCount = static_cast<int>(*n);
    f.resumeTime = nsToSeconds(fs, fpdt + "resume/resume_avg_ns");
  }
  return f;
}

std::optional<TpmInfo> readTpm(const SysFs& fs) {
  const std::string dir = "/sys/class/tpm/tpm0/";
  if (!fs.isDir(dir)) return std::nullopt;
  TpmInfo t;
  if (auto v = fs.readInt(dir + "tpm_version_major")) {
    t.version = static_cast<int>(*v);
  } else if (fs.exists(dir + "caps") || fs.exists(dir + "device/caps")) {
    t.version = 1;  // TPM 1.2 drivers expose "caps"
  }
  t.driver = fs.linkName(dir + "device/driver");
  const std::string& d = t.driver;
  if (d.find("crb") != std::string::npos) {
    t.interface = "CRB";
  } else if (d.find("spi") != std::string::npos) {
    t.interface = "SPI";
  } else if (d.find("i2c") != std::string::npos) {
    t.interface = "I²C";
  } else if (d.find("tis") != std::string::npos) {
    t.interface = "TIS";
  } else if (d.find("ftpm") != std::string::npos) {
    t.interface = "Firmware";
  }
  for (const auto& name : fs.list(dir)) {
    if (!startsWith(name, "pcr-")) continue;
    std::string bank = name.substr(4);  // "sha256"
    std::transform(bank.begin(), bank.end(), bank.begin(), [](unsigned char c) { return std::toupper(c); });
    if (startsWith(bank, "SHA")) bank.insert(3, "-");  // "SHA-256"
    t.banks.push_back(bank);
  }
  return t;
}

std::vector<SuperIoChip> readSuperIo(const SysFs& fs) {
  std::vector<SuperIoChip> out;
  std::set<std::string> seen;
  for (const auto& h : fs.list("/sys/class/hwmon")) {
    const std::string dir = "/sys/class/hwmon/" + h + "/";
    SuperIoChip c;
    c.name = readTrimmed(fs, dir + "name");
    c.model = superIoModel(c.name);
    if (c.model.empty()) continue;
    const std::string device = fs.linkTarget(dir + "device");
    if (!seen.insert(device.empty() ? dir : device).second) continue;
    c.driver = fs.linkName(dir + "device/driver");
    // Platform devices are named after the driver and the I/O base: "nct6775.656".
    const std::string base = device.substr(device.find_last_of('/') + 1);
    const auto dot = base.rfind('.');
    if (dot != std::string::npos && dot + 1 < base.size()) {
      char* endp = nullptr;
      const long v = std::strtol(base.c_str() + dot + 1, &endp, 10);
      if (endp && *endp == '\0' && v > 0 && v < 0x10000) c.ioBase = static_cast<int>(v);
    }
    out.push_back(std::move(c));
  }
  return out;
}

PlatformInfo readPlatform(const SysFs& fs) {
  PlatformInfo p;
  if (auto v = fs.readInt("/sys/firmware/acpi/pm_profile")) p.acpiPmProfile = static_cast<int>(*v);
  const std::string tables = "/sys/firmware/acpi/tables/";
  for (const auto& name : fs.list(tables)) {
    if (!fs.isDir(tables + name)) p.acpiTables.push_back(name);
  }
  const std::string rtc = readTrimmed(fs, "/sys/class/rtc/rtc0/name");  // "rtc_cmos PNP0B00:00"
  p.rtc = rtc.substr(0, rtc.find(' '));
  p.watchdog = readTrimmed(fs, "/sys/class/watchdog/watchdog0/identity");
  return p;
}

}  // namespace lhw
