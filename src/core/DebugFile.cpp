#include "DebugFile.h"

#include <fnmatch.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <numeric>
#include <regex>
#include <set>

#include "Smart.h"

namespace lhw {

namespace {

constexpr const char* kHeader = "lhwmon debug file 1";
constexpr size_t kLargest = size_t{4} * 1024 * 1024;  // one file in it
constexpr size_t kMostEntries = 200000;

bool matches(const std::string& name, std::initializer_list<const char*> globs) {
  return std::any_of(globs.begin(), globs.end(),
                     [&name](const char* g) { return ::fnmatch(g, name.c_str(), FNM_PERIOD) == 0; });
}

// Readable as it is: UTF-8 without control characters.
bool plainText(const std::string& s) {
  size_t follow = 0;
  for (const char ch : s) {
    const auto c = static_cast<unsigned char>(ch);
    if (follow > 0) {
      if ((c & 0xC0U) != 0x80U) return false;
      follow--;
    } else if (c >= 0xF0 && c < 0xF5) {
      follow = 3;
    } else if (c >= 0xE0 && c < 0xF0) {
      follow = 2;
    } else if (c >= 0xC2 && c < 0xE0) {
      follow = 1;
    } else if (c >= 0x7F || (c < 0x20 && c != '\n' && c != '\t')) {
      return false;
    }
  }
  return follow == 0;
}

// Walks the parts of /sys and /proc that describe the hardware. Device
// folders are entered by their real path, once, and the class links that
// lead to them are kept as links: the same shape as the real tree.
class Collector {
 public:
  explicit Collector(const SysFs& fs) : fs_(fs) {}

  void file(const std::string& path, std::string (*clean)(const std::string&) = nullptr,
            size_t most = size_t{64} * 1024) {
    if (!fs_.exists(path) || fs_.isDir(path) || !seen_.insert(path).second) return;
    auto text = fs_.readText(path, most);
    if (!text) return add(DebugEntry::Kind::Failed, path, {});
    if (clean) text = clean(*text);
    if (plainText(*text)) return add(DebugEntry::Kind::Text, path, debugfile::scrub(*text));
    add(DebugEntry::Kind::Binary, path, *text);
  }

  void binary(const std::string& path, std::vector<uint8_t> (*clean)(std::vector<uint8_t>), size_t most) {
    if (!fs_.exists(path) || !seen_.insert(path).second) return;
    auto bytes = fs_.readBytes(path, most);
    if (!bytes) return add(DebugEntry::Kind::Failed, path, {});
    if (clean) bytes = clean(std::move(*bytes));
    add(DebugEntry::Kind::Binary, path, std::string(bytes->begin(), bytes->end()));
  }

  // The files of `dir` whose names match.
  void files(const std::string& dir, std::initializer_list<const char*> globs) {
    for (const std::string& name : fs_.list(dir))
      if (matches(name, globs)) file(dir + "/" + name);
  }

  // Links kept for the name they lead to ("driver", "subsystem").
  void links(const std::string& dir, std::initializer_list<const char*> names) {
    for (const char* name : names) link(dir + "/" + name);
  }

  // Follows a link: keeps it, and returns where it leads (or `path` itself
  // when it is a folder of its own).
  std::string enter(const std::string& path) {
    std::string target = link(path);
    return target.empty() ? path : target;
  }

  void folder(const std::string& path) {
    if (fs_.isDir(path) && seen_.insert(path).second) add(DebugEntry::Kind::Folder, path, {});
  }

  // True the first time a device folder is met.
  bool first(const std::string& dir) { return entered_.insert(dir).second; }

  const SysFs& fs() const { return fs_; }
  DebugFile take() { return std::move(out_); }

 private:
  std::string link(const std::string& path) {
    const std::string target = fs_.linkTarget(path);
    if (target.empty() || !debugfile::pathAllowed(target)) return {};
    if (seen_.insert(path).second) add(DebugEntry::Kind::Link, path, debugfile::scrub(target));
    return target;
  }
  void add(DebugEntry::Kind kind, const std::string& path, std::string data) {
    out_.entries.push_back({kind, debugfile::scrub(path), std::move(data)});
  }

  const SysFs& fs_;
  DebugFile out_;
  std::set<std::string> seen_, entered_;
};

// Power state first: some other files wake a sleeping device up.
bool asleep(Collector& c, const std::string& dir) {
  c.files(dir + "/power", {"control", "runtime_status", "autosuspend_delay_ms", "runtime_usage"});
  const std::string status = trim(c.fs().readText(dir + "/power/runtime_status").value_or(""));
  return status == "suspended" || status == "suspending";
}

void systemFiles(Collector& c) {
  c.file("/etc/os-release");
  c.file("/usr/lib/os-release");
  c.file("/proc/sys/kernel/osrelease");
  c.file("/proc/sys/kernel/tainted");
  c.file("/proc/cmdline", debugfile::scrubCommandLine);
  c.file("/proc/stat");
  c.file("/proc/meminfo");
  c.file("/proc/loadavg");
  // Without the column of addresses and the users of each module.
  c.file("/proc/modules", [](const std::string& text) {
    std::string out;
    for (const std::string& line : splitLines(text)) {
      const size_t end = line.rfind(" 0x");
      out += line.substr(0, end) + (end == std::string::npos ? "\n" : " 0x0000000000000000\n");
    }
    return out;
  });
  // Only the counters of hardware faults: the rest names every device.
  c.file(
      "/proc/interrupts",
      [](const std::string& text) {
        std::string out;
        const auto lines = splitLines(text);
        for (size_t i = 0; i < lines.size(); i++) {
          const std::string name = trim(lines[i].substr(0, lines[i].find(':')));
          if (i == 0 || matches(name, {"MCE", "MCP", "DFR", "THR", "TRM", "NMI"})) out += lines[i] + "\n";
        }
        return out;
      },
      kLargest);
  c.files("/sys/power", {"state", "mem_sleep", "disk"});
  c.files("/sys/kernel/security", {"lockdown", "lsm"});
  for (const std::string& m : c.fs().list("/sys/module")) c.folder("/sys/module/" + m);
  c.file("/sys/module/nvidia/version");
  c.file("/sys/module/amdgpu/parameters/ppfeaturemask");
  c.file("/sys/module/pcie_aspm/parameters/policy");
  c.file("/sys/module/usbcore/parameters/autosuspend");
  c.file("/sys/module/snd_hda_intel/parameters/power_save");
  c.files("/sys/module/zswap/parameters", {"enabled", "compressor", "zpool", "max_pool_percent"});
}

void firmware(Collector& c) {
  // The serial numbers, the UUID and the asset tags have files of their own,
  // which are not on this list.
  c.files(c.enter("/sys/class/dmi/id"),
          {"sys_vendor", "product_name", "product_version", "product_family", "product_sku", "board_vendor",
           "board_name", "board_version", "bios_vendor", "bios_version", "bios_date", "bios_release",
           "ec_firmware_release", "chassis_vendor", "chassis_type"});
  c.folder("/sys/firmware/efi");
  c.file("/sys/firmware/efi/fw_platform_size");
  c.files("/sys/firmware/acpi", {"pm_profile", "platform_profile", "platform_profile_choices"});
  c.files("/sys/firmware/acpi/fpdt/boot", {"*_ns", "*_ms"});
  if (c.fs().exists("/sys/class/tpm/tpm0")) {
    const std::string tpm = c.enter("/sys/class/tpm/tpm0");
    c.files(tpm, {"tpm_version_major"});
    const std::string device = c.enter(tpm + "/device");
    c.files(device, {"description"});
    c.links(device, {"driver"});
  }
}

void processor(Collector& c) {
  c.file(
      "/proc/cpuinfo",
      [](const std::string& text) {
        std::string out;
        // ARM boards end it with their serial number.
        for (const std::string& line : splitLines(text))
          if (!startsWith(line, "Serial")) out += line + "\n";
        return out;
      },
      kLargest);
  const std::string base = "/sys/devices/system/cpu";
  c.files(base, {"online", "possible", "present"});
  c.files(base + "/smt", {"active", "control"});
  c.files(base + "/vulnerabilities", {"*"});
  c.files(base + "/cpufreq", {"boost"});
  c.files(base + "/intel_pstate", {"status", "no_turbo", "turbo_pct", "num_pstates", "max_perf_pct", "min_perf_pct"});
  c.files(base + "/amd_pstate", {"status", "prefcore"});
  c.file("/sys/devices/cpu_core/cpus");
  c.file("/sys/devices/cpu_atom/cpus");
  c.file("/sys/devices/cpu_lowpower/cpus");
  for (const std::string& name : c.fs().list(base)) {
    if (!matches(name, {"cpu[0-9]*"})) continue;
    const std::string cpu = base + "/" + name;
    c.files(cpu, {"online"});
    c.files(cpu + "/topology",
            {"physical_package_id", "die_id", "core_id", "cluster_id", "core_cpus_list", "thread_siblings_list"});
    // The rest lives in the policy folder the link leads to.
    const std::string freq = c.enter(cpu + "/cpufreq");
    if (c.first(freq))
      c.files(freq, {"*_freq", "base_frequency", "boost", "scaling_driver", "scaling_governor",
                     "scaling_available_governors", "scaling_available_frequencies", "energy_performance_*",
                     "amd_pstate_*", "affected_cpus", "related_cpus"});
    c.files(cpu + "/acpi_cppc", {"highest_perf", "nominal_perf", "nominal_freq", "lowest_perf", "lowest_freq"});
    for (const std::string& index : c.fs().list(cpu + "/cache"))
      c.files(cpu + "/cache/" + index,
              {"level", "type", "size", "ways_of_associativity", "coherency_line_size", "shared_cpu_list"});
    if (name != "cpu0") continue;  // the same on every other one
    c.files(cpu + "/microcode", {"version"});
    for (const std::string& state : c.fs().list(cpu + "/cpuidle"))
      c.files(cpu + "/cpuidle/" + state, {"name", "desc", "latency", "residency", "disable"});
  }
  for (const std::string& zone : c.fs().list("/sys/class/powercap")) {
    if (!matches(zone, {"intel-rapl*"})) continue;
    c.files(c.enter("/sys/class/powercap/" + zone),
            {"name", "energy_uj", "max_energy_range_uj", "constraint_*_name", "constraint_*_power_limit_uw"});
  }
  for (const std::string& mc : c.fs().list("/sys/devices/system/edac/mc")) {
    if (matches(mc, {"mc[0-9]*"}))
      c.files("/sys/devices/system/edac/mc/" + mc, {"mc_name", "size_mb", "ce_count", "ue_count"});
  }
}

void sensors(Collector& c) {
  const std::initializer_list<const char*> attributes = {"name",       "label",      "temp[0-9]*",     "fan[0-9]*",
                                                         "in[0-9]*",   "curr[0-9]*", "power[0-9]*",    "energy[0-9]*",
                                                         "freq[0-9]*", "pwm[0-9]*",  "humidity[0-9]*", "intrusion*"};
  for (const std::string& name : c.fs().list("/sys/class/hwmon")) {
    const std::string hw = c.enter("/sys/class/hwmon/" + name);
    const std::string link = hw + "/device";
    const std::string device = c.enter(link);
    c.links(device, {"driver", "subsystem"});
    // A graphics card that sleeps would be woken up by its sensors.
    if (asleep(c, device)) {
      c.files(hw, {"name"});
      continue;
    }
    c.files(hw, attributes);
    // Older drivers put everything here instead.
    const auto own = c.fs().list(hw);
    if (device != link &&
        std::none_of(own.begin(), own.end(), [](const std::string& f) { return matches(f, {"*_input"}); }))
      c.files(device, attributes);
  }
  for (const std::string& zone : c.fs().list("/sys/class/thermal")) {
    if (matches(zone, {"thermal_zone*"}))
      c.files(c.enter("/sys/class/thermal/" + zone), {"type", "temp", "trip_point_*_temp", "trip_point_*_type"});
  }
  for (const std::string& name : c.fs().list("/sys/bus/i2c/devices")) {
    const std::string device = c.enter("/sys/bus/i2c/devices/" + name);
    c.files(device, {"name"});
    const std::string kind = trim(c.fs().readText(device + "/name").value_or(""));
    if (kind == "ee1004" || kind == "spd5118") c.binary(device + "/eeprom", debugfile::scrubSpd, 1024);
  }
}

void devices(Collector& c) {
  for (const std::string& slot : c.fs().list("/sys/bus/pci/devices")) {
    const std::string dev = c.enter("/sys/bus/pci/devices/" + slot);
    c.files(dev, {"vendor", "device", "subsystem_vendor", "subsystem_device", "class", "revision", "power_state",
                  "boot_vga", "resource", "resource*_resize", "aer_dev_*", "numa_node"});
    c.links(dev, {"driver", "iommu_group", "subsystem"});
    if (asleep(c, dev)) continue;
    c.files(dev, {"max_link_*", "current_link_*"});
    c.files(dev + "/link", {"*_aspm", "clkpm"});
  }
  for (const std::string& name : c.fs().list("/sys/bus/usb/devices")) {
    const std::string dev = c.enter("/sys/bus/usb/devices/" + name);
    // Not the names and the serial number the device gives itself: phones
    // and tablets put their owner's name there.
    c.files(dev, {"idVendor", "idProduct", "bcdDevice", "bDevice*", "bInterface*", "bNum*", "bMaxPower",
                  "bConfigurationValue", "version", "speed", "busnum", "devnum", "maxchild", "removable", "rx_lanes",
                  "tx_lanes"});
    c.binary(dev + "/bos_descriptors", debugfile::scrubBos, 4096);
    c.files(dev + "/power", {"control", "runtime_status"});
    c.links(dev, {"driver", "subsystem"});
  }
}

void graphics(Collector& c) {
  for (const std::string& name : c.fs().list("/sys/class/drm")) {
    if (!matches(name, {"card[0-9]*"})) continue;
    const std::string card = c.enter("/sys/class/drm/" + name);
    const std::string device = c.enter(card + "/device");
    if (name.find('-') != std::string::npos) {  // a connector
      c.files(card, {"status", "enabled", "dpms", "modes"});
      c.binary(card + "/edid", debugfile::scrubEdid, size_t{32} * 1024);
      continue;
    }
    if (asleep(c, device)) continue;
    c.files(card, {"gt_*_mhz"});
    c.files(device, {"gpu_busy_percent", "mem_busy_percent", "mem_info_*", "pp_dpm_*", "pp_od_clk_voltage",
                     "pp_power_profile_mode", "power_dpm_*", "vbios_version", "gpu_metrics"});
    c.files(device + "/gpu_od/fan_ctrl", {"fan_*", "acoustic_*"});
    c.files(device + "/tile0/gt0/freq0", {"*_freq"});
  }
  for (const std::string& slot : c.fs().list("/proc/driver/nvidia/gpus")) {
    c.file("/proc/driver/nvidia/gpus/" + slot + "/information", [](const std::string& text) {
      std::string out;
      for (const std::string& line : splitLines(text))
        if (matches(line, {"Model:*", "Video BIOS:*", "Bus Type:*", "Bus Location:*", "GPU Firmware:*"}))
          out += line + "\n";
      return out;
    });
  }
}

void storage(Collector& c) {
  for (const std::string& name : c.fs().list("/sys/block")) {
    // Not device-mapper: its names are the ones given to the volumes.
    if (!matches(name, {"nvme*", "sd*", "mmcblk*", "vd*", "sr*", "zram*", "md*"})) continue;
    const std::string block = c.enter("/sys/block/" + name);
    c.files(block, {"size", "removable", "ro", "dev", "hidden", "stat", "disksize", "comp_algorithm", "mm_stat"});
    c.files(block + "/queue", {"rotational", "logical_block_size", "physical_block_size", "scheduler", "write_cache"});
    for (const std::string& part : c.fs().list(block)) {
      if (c.fs().exists(block + "/" + part + "/partition"))
        c.files(block + "/" + part, {"partition", "start", "size", "dev"});
    }
    if (!c.fs().exists(block + "/device")) continue;
    const std::string device = c.enter(block + "/device");
    c.files(device, {"model", "vendor", "rev", "type", "name"});
    c.links(device, {"driver", "subsystem"});
  }
  for (const std::string& name : c.fs().list("/sys/class/nvme")) {
    const std::string nvme = c.enter("/sys/class/nvme/" + name);
    if (trim(c.fs().readText(nvme + "/transport").value_or("pcie")) != "pcie") continue;
    c.files(nvme, {"model", "firmware_rev", "transport", "state", "cntrltype"});
    c.enter(nvme + "/device");
  }
  for (const std::string& name : c.fs().list("/sys/class/ata_link"))
    c.files(c.enter("/sys/class/ata_link/" + name), {"sata_spd", "sata_spd_limit", "hw_sata_spd_limit"});
}

void network(Collector& c) {
  for (const std::string& name : c.fs().list("/sys/class/net")) {
    // Physical ones only: the others carry the names of VPNs and containers.
    const std::string path = "/sys/class/net/" + name;
    if (!c.fs().exists(path + "/device")) continue;
    const std::string net = c.enter(path);
    c.files(net, {"type", "operstate", "carrier", "speed", "duplex", "mtu", "flags", "ifindex"});
    c.files(net + "/statistics",
            {"rx_bytes", "tx_bytes", "rx_packets", "tx_packets", "rx_errors", "tx_errors", "rx_dropped", "tx_dropped"});
    c.folder(net + "/wireless");
    const std::string device = c.enter(net + "/device");
    c.links(device, {"driver", "subsystem"});
  }
}

void power(Collector& c) {
  for (const std::string& name : c.fs().list("/sys/class/power_supply")) {
    const std::string supply = c.enter("/sys/class/power_supply/" + name);
    c.files(supply,
            {"type", "scope", "online", "present", "status", "capacity", "capacity_level", "technology", "cycle_count",
             "energy_*", "charge_*", "voltage_*", "current_*", "power_now", "temp", "time_to_*", "usb_type"});
    // Mice and headsets: the name can be the one their owner gave them.
    if (trim(c.fs().readText(supply + "/scope").value_or("")) != "Device")
      c.files(supply, {"manufacturer", "model_name"});
  }
}

std::string lower(std::string s) {
  for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  return s;
}

void fixChecksum(std::vector<uint8_t>& b, size_t block) {
  const auto from = b.begin() + static_cast<std::ptrdiff_t>(block * 128);
  const unsigned sum = std::accumulate(from, from + 127, 0U);
  b[block * 128 + 127] = static_cast<uint8_t>((256U - sum % 256U) % 256U);
}

bool isEntryKind(const std::string& word, DebugEntry::Kind* kind) {
  static const std::pair<const char*, DebugEntry::Kind> kKinds[] = {{"text", DebugEntry::Kind::Text},
                                                                    {"hex", DebugEntry::Kind::Binary},
                                                                    {"link", DebugEntry::Kind::Link},
                                                                    {"dir", DebugEntry::Kind::Folder},
                                                                    {"unreadable", DebugEntry::Kind::Failed}};
  for (const auto& [name, k] : kKinds) {
    if (word != name) continue;
    *kind = k;
    return true;
  }
  return false;
}

}  // namespace

namespace debugfile {

bool pathAllowed(const std::string& path) {
  if (path.empty() || path.size() > 1024 || path.find("//") != std::string::npos || path.back() == '/') return false;
  for (const char ch : path)
    if (static_cast<unsigned char>(ch) < 0x20 || ch == 0x7F) return false;
  for (size_t at = path.find("/."); at != std::string::npos; at = path.find("/.", at + 1)) {
    const std::string part = path.substr(at + 1, path.find('/', at + 1) - at - 1);
    if (part == "." || part == "..") return false;
  }
  return path == "/etc/os-release" || path == "/usr/lib/os-release" || startsWith(path, "/sys/") ||
         startsWith(path, "/proc/");
}

std::string scrub(const std::string& text) {
  static const std::regex mac("(^|[^0-9a-fA-F])(?:[0-9a-fA-F]{2}[:_-]){5}[0-9a-fA-F]{2}(?![0-9a-fA-F])");
  static const std::regex name("((?:en|wl|ww|sl|ib)x)[0-9a-fA-F]{12}(?![0-9a-fA-F])");
  static const std::regex uuid("[0-9a-fA-F]{8}-(?:[0-9a-fA-F]{4}-){3}[0-9a-fA-F]{12}");
  // None of them has a space in it: word by word, most are too short.
  std::string out;
  out.reserve(text.size());
  for (size_t at = 0; at < text.size();) {
    size_t end = std::min(text.find_first_of(" \t\n", at), text.size());
    std::string word = text.substr(at, end - at);
    if (word.size() > 4096) word.clear();  // nothing the hardware says is that long
    if (word.size() >= 15) {
      word = std::regex_replace(word, uuid, "00000000-0000-0000-0000-000000000000");
      word = std::regex_replace(word, mac,
                                "$01"
                                "00:00:00:00:00:00");
      word = std::regex_replace(word, name,
                                "$01"
                                "000000000000");
    }
    out += word;
    while (end < text.size() && (text[end] == ' ' || text[end] == '\t' || text[end] == '\n')) out += text[end++];
    at = end;
  }
  return out;
}

std::vector<uint8_t> scrubEdid(std::vector<uint8_t> b) {
  static constexpr std::array<uint8_t, 8> kMagic = {0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00};
  if (b.size() < 128 || !std::equal(kMagic.begin(), kMagic.end(), b.begin())) return {};
  std::fill(b.begin() + 12, b.begin() + 16, uint8_t{0});
  for (const size_t at : {size_t{54}, size_t{72}, size_t{90}, size_t{108}}) {
    const bool text = b[at] == 0 && b[at + 1] == 0 && (b[at + 3] == 0xFF || b[at + 3] == 0xFE);
    if (!text) continue;
    std::fill_n(b.begin() + static_cast<std::ptrdiff_t>(at), 18, uint8_t{0});
    b[at + 3] = 0x10;  // "unused"
  }
  std::vector<uint8_t> out(b.begin(), b.begin() + 128);
  for (size_t block = 1; (block + 1) * 128 <= b.size(); block++) {
    const auto from = b.begin() + static_cast<std::ptrdiff_t>(block * 128);
    if (*from == 0x02) out.insert(out.end(), from, from + 128);
  }
  out[126] = static_cast<uint8_t>(out.size() / 128 - 1);
  fixChecksum(out, 0);
  return out;
}

std::vector<uint8_t> scrubSpd(std::vector<uint8_t> spd) {
  if (spd.size() < 128) return {};
  size_t from = 0, count = 0;
  switch (spd[2]) {
    case 0x0B:  // DDR3: place, date, serial
      from = 119, count = 7;
      break;
    case 0x0C:  // DDR4
      from = 322, count = 7;
      break;
    case 0x12:  // DDR5
      from = 514, count = 7;
      break;
    default:
      return {};  // not known where: leave it all out
  }
  for (size_t i = from; i < from + count && i < spd.size(); i++) spd[i] = 0;
  return spd;
}

std::vector<uint8_t> scrubBos(std::vector<uint8_t> bos) {
  constexpr uint8_t kCapability = 0x10, kContainer = 0x04;
  for (size_t at = 5; at + 3 <= bos.size() && bos[at] >= 3; at += bos[at]) {
    if (bos[at + 1] != kCapability || bos[at + 2] != kContainer) continue;
    for (size_t i = at + 3; i < at + bos[at] && i < bos.size(); i++) bos[i] = 0;
  }
  return bos;
}

std::string scrubCommandLine(const std::string& text) {
  std::string out;
  size_t at = 0;
  while (at < text.size()) {
    const size_t end = std::min(text.find_first_of(" \n\t", at), text.size());
    const std::string word = text.substr(at, end - at);
    at = end + 1;
    const std::string key = lower(word.substr(0, word.find('=')));
    if (!matches(key, {"acpi",
                       "acpi_*",
                       "amd_*",
                       "intel_*",
                       "iommu",
                       "iommu.*",
                       "mitigations",
                       "pcie_*",
                       "pci",
                       "pcie_aspm.*",
                       "processor.*",
                       "nvidia*",
                       "amdgpu.*",
                       "i915.*",
                       "xe.*",
                       "radeon.*",
                       "nouveau.*",
                       "nvme*",
                       "snd_*",
                       "usbcore.*",
                       "mem_sleep_*",
                       "preempt",
                       "threadirqs",
                       "zswap.*",
                       "tsc",
                       "clocksource",
                       "idle",
                       "nowatchdog",
                       "nmi_watchdog",
                       "module_blacklist",
                       "modprobe.blacklist",
                       "lockdown",
                       "lsm",
                       "isolcpus",
                       "nohz_full",
                       "rcu_nocbs",
                       "cpufreq.*",
                       "cpuidle.*",
                       "split_lock_detect",
                       "nomodeset",
                       "nosmt",
                       "quiet",
                       "splash",
                       "ro",
                       "rw",
                       "libata.*",
                       "ahci.*",
                       "it87.*",
                       "nct6775.*",
                       "drivetemp.*"}))
      continue;
    if (!out.empty()) out += ' ';
    out += word;
  }
  return out;
}

}  // namespace debugfile

DebugFile collectDebugFile(const SysFs& fs) {
  Collector c(fs);
  systemFiles(c);
  firmware(c);
  processor(c);
  // Before the sensors: what a sleeping device says of itself is enough.
  devices(c);
  sensors(c);
  graphics(c);
  storage(c);
  network(c);
  power(c);
  return c.take();
}

std::string formatDebugFile(const DebugFile& file, const std::string& version) {
  std::string out = std::string(kHeader) + "\n";
  out += "# Written by lhwmon " + version + ": what the kernel says about this machine's hardware.\n";
  out += "# Left out: serial numbers, MAC addresses, UUIDs, the host name, network\n";
  out += "# addresses, mount points, names of USB and wireless devices. Read it before\n";
  out += "# sharing it, and delete any entry you would rather keep to yourself.\n";
  out += "# To open it: lhwmon --sysroot <this file>\n";
  for (const DebugEntry& e : file.entries) {
    switch (e.kind) {
      case DebugEntry::Kind::Text: {
        out += "text " + e.path + "\n";
        for (const std::string& line : splitLines(e.data)) out += "|" + line + "\n";
        break;
      }
      case DebugEntry::Kind::Binary: {
        out += "hex " + e.path + "\n";
        const std::string hex = toHex(std::vector<uint8_t>(e.data.begin(), e.data.end()));
        for (size_t at = 0; at < hex.size(); at += 64) out += "|" + hex.substr(at, 64) + "\n";
        break;
      }
      case DebugEntry::Kind::Link:
        out += "link " + e.path + "\n|" + e.data + "\n";
        break;
      case DebugEntry::Kind::Folder:
        out += "dir " + e.path + "\n";
        break;
      case DebugEntry::Kind::Failed:
        out += "unreadable " + e.path + "\n";
        break;
    }
  }
  return out;
}

std::optional<DebugFile> parseDebugFile(const std::string& text, std::string* error) {
  const auto fail = [error](size_t line, const std::string& what) {
    if (error) *error = line > 0 ? "line " + std::to_string(line) + ": " + what : what;
    return std::nullopt;
  };
  DebugFile file;
  std::vector<std::string> body;
  size_t bodyBytes = 0;
  // Gives the last entry the lines that followed it.
  const auto finish = [&]() -> std::string {
    if (file.entries.empty()) return body.empty() ? "" : "content before the first entry";
    DebugEntry& e = file.entries.back();
    std::string joined;
    joined.reserve(bodyBytes + body.size());
    for (size_t i = 0; i < body.size(); i++) {
      if (i > 0 && e.kind == DebugEntry::Kind::Text) joined += '\n';
      joined += body[i];
    }
    const bool any = !body.empty();
    body.clear();
    bodyBytes = 0;
    switch (e.kind) {
      case DebugEntry::Kind::Text:
        e.data = std::move(joined);
        return {};
      case DebugEntry::Kind::Binary: {
        const auto bytes = fromHex(joined);
        if (!bytes) return "not hexadecimal: " + e.path;
        e.data.assign(bytes->begin(), bytes->end());
        return {};
      }
      case DebugEntry::Kind::Link:
        if (!debugfile::pathAllowed(joined)) return "a link outside /sys and /proc: " + e.path;
        e.data = std::move(joined);
        return {};
      case DebugEntry::Kind::Folder:
      case DebugEntry::Kind::Failed:
        return any ? "unexpected content: " + e.path : "";
    }
    return {};
  };

  size_t number = 0;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find('\n', at), text.size());
    std::string line = text.substr(at, end - at);
    at = end + 1;
    number++;
    // Sites and editors may turn the line ends into CR LF.
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (number == 1) {
      if (line != kHeader) return fail(0, "not an lhwmon debug file");
      continue;
    }
    if (line.empty() || line[0] == '#') continue;
    if (line[0] == '|') {
      bodyBytes += line.size();
      if (bodyBytes > 2 * kLargest + kLargest / 16) return fail(number, "too large");
      body.push_back(line.substr(1));
      continue;
    }
    if (const std::string problem = finish(); !problem.empty()) return fail(number, problem);
    const size_t space = line.find(' ');
    DebugEntry e;
    if (space == std::string::npos || !isEntryKind(line.substr(0, space), &e.kind))
      return fail(number, "unknown entry");
    e.path = line.substr(space + 1);
    if (e.path.empty() || !debugfile::pathAllowed(e.path)) return fail(number, "a path outside /sys and /proc");
    if (file.entries.size() >= kMostEntries) return fail(number, "too many entries");
    file.entries.push_back(std::move(e));
  }
  if (number == 0) return fail(0, "not an lhwmon debug file");
  if (const std::string problem = finish(); !problem.empty()) return fail(number, problem);
  return file;
}

bool unpackDebugFile(const DebugFile& file, const std::string& directory, std::string* error) {
  namespace sfs = std::filesystem;
  std::error_code ec;
  const std::string root = sfs::canonical(directory, ec).string();
  const auto fail = [error](const std::string& what) {
    if (error) *error = what;
    return false;
  };
  if (ec) return fail(directory + ": " + ec.message());
  // Files and folders first, under their real paths; the links, which could
  // otherwise lead a later entry somewhere else, last. One entry that does
  // not fit (a file where another needs a folder) is left out.
  for (const DebugEntry& e : file.entries) {
    if (!debugfile::pathAllowed(e.path)) return fail("a path outside /sys and /proc");
    const sfs::path full = root + e.path;
    if (e.kind == DebugEntry::Kind::Folder) sfs::create_directories(full, ec);
    if (e.kind != DebugEntry::Kind::Text && e.kind != DebugEntry::Kind::Binary) continue;
    sfs::create_directories(full.parent_path(), ec);
    if (sfs::is_directory(full, ec)) continue;
    std::ofstream out(full, std::ios::binary | std::ios::trunc);
    out << e.data;
    if (e.kind == DebugEntry::Kind::Text) out << '\n';
    if (!out && sfs::is_directory(full.parent_path(), ec)) return fail(full.string() + ": cannot write");
  }
  for (const DebugEntry& e : file.entries) {
    if (e.kind != DebugEntry::Kind::Link) continue;
    if (!debugfile::pathAllowed(e.data)) return fail("a link outside /sys and /proc");
    const sfs::path full = root + e.path, target = root + e.data;
    // Nothing is written from here on but folders and links, all inside.
    if (!sfs::exists(target, ec)) sfs::create_directories(target, ec);
    sfs::create_directories(full.parent_path(), ec);
    if (!sfs::exists(sfs::symlink_status(full, ec))) sfs::create_symlink(target, full, ec);
  }
  return true;
}

}  // namespace lhw
