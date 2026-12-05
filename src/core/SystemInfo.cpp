#include "SystemInfo.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>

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
  i.boardVendor = readTrim(fs, d + "board_vendor");
  i.boardName = readTrim(fs, d + "board_name");
  i.boardVersion = readTrim(fs, d + "board_version");
  i.biosVendor = readTrim(fs, d + "bios_vendor");
  i.biosVersion = readTrim(fs, d + "bios_version");
  i.biosDate = readTrim(fs, d + "bios_date");
  i.biosRelease = readTrim(fs, d + "bios_release");
  i.chassisVendor = readTrim(fs, d + "chassis_vendor");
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
    else if (key == "CPU implementer" && armImplementer.empty())
      armImplementer = val;
    else if (key == "Hardware" && armHardware.empty())
      armHardware = val;
    else if (key == "Model" && c.model.empty())
      c.model = val;  // Raspberry Pi
  }
  c.threads = processors;
  c.packages = packages.empty() ? (processors > 0 ? 1 : 0) : static_cast<int>(packages.size());
  c.cores = coreIds.empty() ? processors : static_cast<int>(coreIds.size());
  if (c.vendor.empty() && !armImplementer.empty()) c.vendor = "ARM implementer " + armImplementer;
  if (c.model.empty()) c.model = armHardware;
  return c;
}

CpuInfo readCpuInfo(const SysFs& fs) {
  CpuInfo c = parseCpuInfoText(fs.readText("/proc/cpuinfo", 4 * 1024 * 1024).value_or(""));
  const std::string cpu0 = "/sys/devices/system/cpu/cpu0";
  if (auto v = fs.readInt(cpu0 + "/cpufreq/cpuinfo_min_freq")) c.minMhz = static_cast<double>(*v) / 1000.0;
  if (auto v = fs.readInt(cpu0 + "/cpufreq/cpuinfo_max_freq")) c.maxMhz = static_cast<double>(*v) / 1000.0;
  if (auto v = fs.readInt(cpu0 + "/cpufreq/base_frequency")) c.baseMhz = static_cast<double>(*v) / 1000.0;
  c.scalingDriver = readTrim(fs, cpu0 + "/cpufreq/scaling_driver");
  c.governor = readTrim(fs, cpu0 + "/cpufreq/scaling_governor");

  // Topology from sysfs is more reliable than cpuinfo (ARM has no core id).
  std::set<std::pair<int, int>> cores;
  std::set<int> pkgs;
  int online = 0;
  for (const std::string& e : fs.list("/sys/devices/system/cpu")) {
    if (!startsWith(e, "cpu") || e.size() < 4 || !std::isdigit(static_cast<unsigned char>(e[3]))) continue;
    const std::string topo = "/sys/devices/system/cpu/" + e + "/topology/";
    auto pkg = fs.readInt(topo + "physical_package_id");
    auto core = fs.readInt(topo + "core_id");
    if (!pkg || !core) continue;
    online++;
    pkgs.insert(static_cast<int>(*pkg));
    cores.insert({static_cast<int>(*pkg), static_cast<int>(*core)});
  }
  if (online > 0) {
    c.threads = std::max(c.threads, online);
    c.packages = static_cast<int>(pkgs.size());
    c.cores = static_cast<int>(cores.size());
  }

  // Caches: cpu0's view, then count distinct instances of each over all CPUs.
  for (const std::string& idx : fs.list(cpu0 + "/cache")) {
    if (!startsWith(idx, "index")) continue;
    const std::string base = cpu0 + "/cache/" + idx + "/";
    CacheInfo ci;
    ci.level = static_cast<int>(fs.readInt(base + "level").value_or(0));
    ci.type = readTrim(fs, base + "type");
    ci.sizeBytes = parseCacheSize(readTrim(fs, base + "size"));
    ci.ways = static_cast<int>(fs.readInt(base + "ways_of_associativity").value_or(0));
    ci.lineSize = static_cast<int>(fs.readInt(base + "coherency_line_size").value_or(0));
    if (ci.level == 0 || ci.sizeBytes == 0) continue;
    std::set<std::string> shared;
    for (const std::string& e : fs.list("/sys/devices/system/cpu")) {
      if (!startsWith(e, "cpu") || e.size() < 4 || !std::isdigit(static_cast<unsigned char>(e[3]))) continue;
      auto list = fs.readText("/sys/devices/system/cpu/" + e + "/cache/" + idx + "/shared_cpu_list");
      if (list) shared.insert(trim(*list));
    }
    ci.instances = std::max<int>(1, static_cast<int>(shared.size()));
    c.caches.push_back(ci);
  }
  return c;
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
