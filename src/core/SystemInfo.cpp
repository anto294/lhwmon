#include "SystemInfo.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>
#include <tuple>

#include "CpuDetails.h"

namespace lhw {

namespace {

std::string readTrim(const SysFs& fs, const std::string& path) { return trim(fs.readText(path).value_or("")); }

int toInt(const std::string& s, int fallback = -1) {
  try {
    size_t used = 0;
    const int v = std::stoi(s, &used, 0);
    return used == 0 ? fallback : v;
  } catch (...) {
    return fallback;
  }
}

// "32K" / "512K" / "32768K" / "1M" (sysfs cache size) -> bytes.
uint64_t parseCacheSize(const std::string& s) {
  if (s.empty()) return 0;
  uint64_t v = 0;
  size_t i = 0;
  while (i < s.size() && std::isdigit(static_cast<unsigned char>(s[i]))) {
    v = v * 10 + static_cast<uint64_t>(s[i] - '0');
    if (v > (1ULL << 40)) return 0;
    i++;
  }
  if (i < s.size()) {
    switch (std::toupper(static_cast<unsigned char>(s[i]))) {
      case 'K':
        v *= 1024;
        break;
      case 'M':
        v *= 1024 * 1024;
        break;
      case 'G':
        v *= 1024ULL * 1024 * 1024;
        break;
      default:
        break;
    }
  }
  return v;
}

std::string unquote(std::string v) {
  v = trim(v);
  if (v.size() >= 2 && (v.front() == '"' || v.front() == '\'') && v.back() == v.front()) {
    v = v.substr(1, v.size() - 2);
    // Shell-style escapes allowed by os-release(5).
    std::string out;
    for (size_t i = 0; i < v.size(); i++) {
      if (v[i] == '\\' && i + 1 < v.size()) i++;
      out += v[i];
    }
    return out;
  }
  return v;
}

}  // namespace

std::map<std::string, std::string> parseOsReleaseText(const std::string& text) {
  std::map<std::string, std::string> kv;
  for (const std::string& raw : splitLines(text)) {
    const std::string line = trim(raw);
    if (line.empty() || line[0] == '#') continue;
    const auto eq = line.find('=');
    if (eq == std::string::npos || eq == 0) continue;
    kv[line.substr(0, eq)] = unquote(line.substr(eq + 1));
  }
  return kv;
}

OsRelease readOsRelease(const SysFs& fs) {
  auto text = fs.readText("/etc/os-release");
  if (!text) text = fs.readText("/usr/lib/os-release");
  OsRelease os;
  if (!text) {
    os.prettyName = "Linux";
    return os;
  }
  auto kv = parseOsReleaseText(*text);
  os.name = kv["NAME"];
  os.version = kv["VERSION"];
  os.id = kv["ID"];
  os.versionId = kv["VERSION_ID"];
  os.buildId = kv["BUILD_ID"];
  os.prettyName = kv["PRETTY_NAME"];
  os.idLike = kv["ID_LIKE"];
  os.versionCodename = kv["VERSION_CODENAME"];
  os.variant = kv["VARIANT"];
  os.homeUrl = kv["HOME_URL"];
  os.documentationUrl = kv["DOCUMENTATION_URL"];
  os.supportUrl = kv["SUPPORT_URL"];
  os.bugReportUrl = kv["BUG_REPORT_URL"];
  os.ansiColor = kv["ANSI_COLOR"];
  os.logo = kv["LOGO"];
  if (os.prettyName.empty()) os.prettyName = trim(os.name + " " + os.version);
  if (os.prettyName.empty()) os.prettyName = "Linux";
  return os;
}

KernelInfo readKernelInfo(const SysFs& fs) {
  KernelInfo k;
  k.release = readTrim(fs, "/proc/sys/kernel/osrelease");
  k.version = readTrim(fs, "/proc/sys/kernel/version");
  k.hostname = readTrim(fs, "/proc/sys/kernel/hostname");
  return k;
}

DmiInfo readDmi(const SysFs& fs) {
  const std::string d = "/sys/class/dmi/id/";
  DmiInfo i;
  i.sysVendor = readTrim(fs, d + "sys_vendor");
  i.productName = readTrim(fs, d + "product_name");
  i.productVersion = readTrim(fs, d + "product_version");
  i.productFamily = readTrim(fs, d + "product_family");
  i.productSku = readTrim(fs, d + "product_sku");
  i.boardVendor = readTrim(fs, d + "board_vendor");
  i.boardName = readTrim(fs, d + "board_name");
  i.boardVersion = readTrim(fs, d + "board_version");
  i.biosVendor = readTrim(fs, d + "bios_vendor");
  i.biosVersion = readTrim(fs, d + "bios_version");
  i.biosDate = readTrim(fs, d + "bios_date");
  i.biosRelease = readTrim(fs, d + "bios_release");
  i.chassisVendor = readTrim(fs, d + "chassis_vendor");
  i.chassisVersion = readTrim(fs, d + "chassis_version");
  i.chassisType = toInt(readTrim(fs, d + "chassis_type"), 0);
  return i;
}

const char* chassisTypeName(int type) {
  // SMBIOS 3.x, table 17.
  switch (type) {
    case 1:
      return "Other";
    case 3:
      return "Desktop";
    case 4:
      return "Low Profile Desktop";
    case 5:
      return "Pizza Box";
    case 6:
      return "Mini Tower";
    case 7:
      return "Tower";
    case 8:
      return "Portable";
    case 9:
      return "Laptop";
    case 10:
      return "Notebook";
    case 11:
      return "Hand Held";
    case 12:
      return "Docking Station";
    case 13:
      return "All in One";
    case 14:
      return "Sub Notebook";
    case 15:
      return "Space-saving";
    case 16:
      return "Lunch Box";
    case 17:
      return "Main Server Chassis";
    case 23:
      return "Rack Mount Chassis";
    case 24:
      return "Sealed-case PC";
    case 30:
      return "Tablet";
    case 31:
      return "Convertible";
    case 32:
      return "Detachable";
    case 33:
      return "IoT Gateway";
    case 34:
      return "Embedded PC";
    case 35:
      return "Mini PC";
    case 36:
      return "Stick PC";
    default:
      return "";
  }
}

bool isPlaceholder(const std::string& value) {
  std::string v = trim(value);
  std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c) { return std::tolower(c); });
  if (v.empty()) return true;
  static const char* const kJunk[] = {"to be filled by o.e.m.",
                                      "to be filled by oem",
                                      "system product name",
                                      "system version",
                                      "system manufacturer",
                                      "default string",
                                      "not applicable",
                                      "not specified",
                                      "none",
                                      "o.e.m.",
                                      "oem",
                                      "0123456789",
                                      "x.x",
                                      "type1productconfigid",
                                      "sku",
                                      "unknown"};
  if (std::find(std::begin(kJunk), std::end(kJunk), v) != std::end(kJunk)) return true;
  // Unfilled revision templates: "Rev X.0x", "Rev 1.xx", "x.x".
  return v.find("x.0x") != std::string::npos || v.find(".xx") != std::string::npos;
}

CpuInfo parseCpuInfoText(const std::string& text) {
  CpuInfo c;
  std::set<std::pair<int, int>> coreIds;  // (physical id, core id)
  std::set<int> packages;
  int processors = 0;
  int curPhys = 0;
  std::string armImplementer, armHardware;
  // Distinct ARM core parts in order of appearance, with their CPU counts
  // (big.LITTLE parts list two or three kinds of core).
  std::vector<std::pair<int, int>> armParts;  // (part, count)
  int curImpl = -1;
  for (const std::string& line : splitLines(text)) {
    const auto colon = line.find(':');
    if (colon == std::string::npos) continue;
    const std::string key = trim(line.substr(0, colon));
    const std::string val = trim(line.substr(colon + 1));
    if (key == "processor") {
      processors++;
      curPhys = 0;
    } else if (key == "model name" && c.model.empty())
      c.model = val;
    else if (key == "vendor_id" && c.vendor.empty())
      c.vendor = val;
    else if (key == "cpu family" && c.family < 0)
      c.family = toInt(val);
    else if (key == "model" && c.modelNumber < 0)
      c.modelNumber = toInt(val);
    else if (key == "stepping" && c.stepping < 0)
      c.stepping = toInt(val);
    else if (key == "microcode" && c.microcode.empty())
      c.microcode = val;
    else if (key == "physical id") {
      curPhys = toInt(val, 0);
      packages.insert(curPhys);
    } else if (key == "core id")
      coreIds.insert({curPhys, toInt(val, 0)});
    else if ((key == "flags" || key == "Features") && c.flags.empty()) {
      std::istringstream in(val);
      std::string f;
      while (in >> f) c.flags.push_back(f);
    } else if (key == "bugs" && c.bugs.empty())
      c.bugs = val;
    else if (key == "CPU implementer") {
      if (armImplementer.empty()) armImplementer = val;
      curImpl = toInt(val);
    } else if (key == "CPU part") {
      const int part = toInt(val);
      // 8 and 12 bits in the processor's own register.
      if (part >= 0 && part <= 0xffff && curImpl >= 0 && curImpl <= 0xff) {
        const int key2 = (curImpl << 16) | part;
        auto it = std::find_if(armParts.begin(), armParts.end(), [&](const auto& p) { return p.first == key2; });
        if (it == armParts.end())
          armParts.push_back({key2, 1});
        else
          it->second++;
      }
    } else if (key == "Hardware" && armHardware.empty())
      armHardware = val;
    else if (key == "Model" && c.machine.empty())
      c.machine = val;  // Raspberry Pi
  }
  c.threads = processors;
  c.packages = packages.empty() ? (processors > 0 ? 1 : 0) : static_cast<int>(packages.size());
  c.cores = coreIds.empty() ? processors : static_cast<int>(coreIds.size());
  if (c.vendor.empty() && !armImplementer.empty()) {
    const std::string name = armImplementerName(toInt(armImplementer));
    c.vendor = name.empty() ? "ARM implementer " + armImplementer : name;
  }
  if (c.model.empty() && !armParts.empty()) {
    // "Cortex-A76 + Cortex-A55" ("4x" counts only when there are several kinds).
    std::string model;
    bool allKnown = true;
    for (const auto& [key, count] : armParts) {
      const std::string part = armPartName(key >> 16, key & 0xffff);
      if (part.empty()) {
        allKnown = false;
        break;
      }
      if (!model.empty()) model += " + ";
      if (armParts.size() > 1) model += std::to_string(count) + "× ";
      model += part;
    }
    if (allKnown) {
      const std::string impl = armImplementerName(armParts.front().first >> 16);
      c.model = impl.empty() || armParts.size() > 1 ? model : impl + " " + model;
    }
  }
  if (c.model.empty()) c.model = c.machine;
  if (c.model.empty()) c.model = armHardware;
  return c;
}

namespace {

// Every cache of every CPU: the kinds of core of a hybrid processor differ.
std::vector<CacheInfo> readCaches(const SysFs& fs, const std::vector<LogicalCpu>& cpus) {
  std::vector<CacheInfo> out;
  std::set<std::pair<std::string, std::string>> seen;  // index folder, CPUs on it: one real cache
  for (const LogicalCpu& cpu : cpus) {
    const std::string dir = "/sys/devices/system/cpu/cpu" + std::to_string(cpu.index) + "/cache";
    for (const std::string& index : fs.list(dir)) {
      if (!startsWith(index, "index")) continue;
      const std::string base = dir + "/" + index + "/";
      // Without the list nothing tells one from the next: taken for one each.
      const std::string shared = readTrim(fs, base + "shared_cpu_list");
      const std::string who = shared.empty() ? "cpu" + std::to_string(cpu.index) : shared;
      if (!seen.insert({index, who}).second) continue;
      CacheInfo ci;
      ci.level = static_cast<int>(fs.readInt(base + "level").value_or(0));
      ci.type = readTrim(fs, base + "type");
      ci.sizeBytes = parseCacheSize(readTrim(fs, base + "size"));
      ci.ways = static_cast<int>(fs.readInt(base + "ways_of_associativity").value_or(0));
      ci.lineSize = static_cast<int>(fs.readInt(base + "coherency_line_size").value_or(0));
      if (ci.level == 0 || ci.sizeBytes == 0) continue;
      ci.cpus = parseCpuList(shared);
      if (ci.cpus.empty()) ci.cpus = {cpu.index};
      ci.sharing = static_cast<int>(ci.cpus.size());
      const auto same = std::find_if(out.begin(), out.end(), [&ci](const CacheInfo& k) {
        return k.level == ci.level && k.type == ci.type && k.sizeBytes == ci.sizeBytes && k.ways == ci.ways &&
               k.lineSize == ci.lineSize;
      });
      if (same == out.end()) {
        ci.instances = 1;
        out.push_back(std::move(ci));
      } else {
        same->instances++;
        same->sharing = std::max(same->sharing, ci.sharing);
        same->cpus.insert(same->cpus.end(), ci.cpus.begin(), ci.cpus.end());
      }
    }
  }
  for (CacheInfo& ci : out) std::sort(ci.cpus.begin(), ci.cpus.end());
  // cpu0's first within each kind; "Data", "Instruction", "Unified" sort as they should.
  std::stable_sort(out.begin(), out.end(), [](const CacheInfo& a, const CacheInfo& b) {
    return std::tie(a.level, a.type) < std::tie(b.level, b.type);
  });
  return out;
}

}  // namespace

CpuInfo readCpuInfo(const SysFs& fs) {
  CpuInfo c = parseCpuInfoText(fs.readText("/proc/cpuinfo", 4 * 1024 * 1024).value_or(""));
  const std::string cpu0 = "/sys/devices/system/cpu/cpu0";
  if (auto v = fs.readInt(cpu0 + "/cpufreq/cpuinfo_min_freq")) c.minMhz = static_cast<double>(*v) / 1000.0;
  if (auto v = fs.readInt(cpu0 + "/cpufreq/cpuinfo_max_freq")) c.maxMhz = static_cast<double>(*v) / 1000.0;
  if (auto v = fs.readInt(cpu0 + "/cpufreq/base_frequency")) c.baseMhz = static_cast<double>(*v) / 1000.0;
  c.scalingDriver = readTrim(fs, cpu0 + "/cpufreq/scaling_driver");
  c.governor = readTrim(fs, cpu0 + "/cpufreq/scaling_governor");

  // Topology from sysfs is more reliable than cpuinfo (ARM has no core id).
  const std::vector<LogicalCpu> cpus = readLogicalCpus(fs);
  for (const LogicalCpu& cpu : cpus) c.maxMhz = std::max(c.maxMhz, cpu.maxMhz);
  if (fs.exists(cpu0 + "/topology/core_id")) {
    std::set<int> packages;
    for (const LogicalCpu& cpu : cpus) packages.insert(cpu.package);
    c.threads = std::max(c.threads, static_cast<int>(cpus.size()));
    c.packages = static_cast<int>(packages.size());
    c.cores = static_cast<int>(groupCores(cpus).size());
  }
  c.caches = readCaches(fs, cpus);
  return c;
}

std::string armImplementerName(int implementer) {
  switch (implementer) {
    case 0x41:
      return "ARM";
    case 0x42:
      return "Broadcom";
    case 0x43:
      return "Cavium";
    case 0x46:
      return "Fujitsu";
    case 0x48:
      return "HiSilicon";
    case 0x4e:
      return "NVIDIA";
    case 0x51:
      return "Qualcomm";
    case 0x53:
      return "Samsung";
    case 0x61:
      return "Apple";
    case 0x6d:
      return "Microsoft";
    case 0xc0:
      return "Ampere";
    default:
      return "";
  }
}

std::string armPartName(int implementer, int part) {
  if (implementer == 0x41) {
    switch (part) {
      case 0xd03:
        return "Cortex-A53";
      case 0xd04:
        return "Cortex-A35";
      case 0xd05:
        return "Cortex-A55";
      case 0xd07:
        return "Cortex-A57";
      case 0xd08:
        return "Cortex-A72";
      case 0xd09:
        return "Cortex-A73";
      case 0xd0a:
        return "Cortex-A75";
      case 0xd0b:
        return "Cortex-A76";
      case 0xd0c:
        return "Neoverse N1";
      case 0xd0d:
        return "Cortex-A77";
      case 0xd40:
        return "Neoverse V1";
      case 0xd41:
        return "Cortex-A78";
      case 0xd44:
        return "Cortex-X1";
      case 0xd46:
        return "Cortex-A510";
      case 0xd47:
        return "Cortex-A710";
      case 0xd48:
        return "Cortex-X2";
      case 0xd49:
        return "Neoverse N2";
      case 0xd4a:
        return "Neoverse E1";
      case 0xd4b:
        return "Cortex-A78C";
      case 0xd4d:
        return "Cortex-A715";
      case 0xd4e:
        return "Cortex-X3";
      case 0xd4f:
        return "Neoverse V2";
      case 0xd80:
        return "Cortex-A520";
      case 0xd81:
        return "Cortex-A720";
      case 0xd82:
        return "Cortex-X4";
      case 0xd84:
        return "Neoverse V3";
      case 0xd85:
        return "Cortex-X925";
      case 0xd87:
        return "Cortex-A725";
      case 0xd8e:
        return "Neoverse N3";
      default:
        return "";
    }
  }
  if (implementer == 0xc0 && part == 0xac3) return "AmpereOne";
  if (implementer == 0x51 && part == 0x001) return "Oryon";
  return "";
}

std::string cpuVendorName(const std::string& vendorId) {
  if (vendorId == "AuthenticAMD") return "AMD";
  if (vendorId == "GenuineIntel") return "Intel";
  if (vendorId == "CentaurHauls") return "Centaur";
  if (vendorId == "HygonGenuine") return "Hygon";
  if (vendorId == "  Shanghai  " || vendorId == "Shanghai") return "Zhaoxin";
  return vendorId;
}

}  // namespace lhw
