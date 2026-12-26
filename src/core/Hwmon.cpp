#include "Hwmon.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>

#include "BoardProfiles.h"
#include "FanControl.h"
#include "SystemInfo.h"

namespace lhw {

namespace {

struct Prefix {
  const char* prefix;
  SensorKind kind;
  const char* generatedLabel;
};

// Order matters only for readability; prefixes are matched exactly up to
// the channel number ("in" must not swallow "intrusion": the number check
// below rejects it).
constexpr Prefix kPrefixes[] = {
    {"temp", SensorKind::Temperature, "Temperature"},
    {"fan", SensorKind::Fan, "Fan"},
    {"in", SensorKind::Voltage, "Voltage"},
    {"curr", SensorKind::Current, "Current"},
    {"power", SensorKind::Power, "Power"},
    {"energy", SensorKind::Energy, "Energy"},
    {"humidity", SensorKind::Humidity, "Humidity"},
    {"freq", SensorKind::Frequency, "Frequency"},
};

// "temp12_input" -> ("temp", 12). Returns false for anything else.
bool parseChannel(const std::string& file, const char* suffix, std::string& prefixOut, int& numberOut) {
  const std::string sfx = suffix;
  if (file.size() <= sfx.size() || file.compare(file.size() - sfx.size(), sfx.size(), sfx) != 0) return false;
  const std::string base = file.substr(0, file.size() - sfx.size());
  size_t d = base.size();
  while (d > 0 && std::isdigit(static_cast<unsigned char>(base[d - 1]))) d--;
  // At most 6 digits: no real driver has more channels, and it keeps
  // std::stoi from throwing on a pathological name.
  if (d == 0 || d == base.size() || base.size() - d > 6) return false;
  prefixOut = base.substr(0, d);
  numberOut = std::stoi(base.substr(d));
  return true;
}

std::string readModel(const SysFs& fs, const std::string& dev) {
  for (const char* f : {"/model", "/device/model", "/name"}) {
    if (auto m = fs.readText(dev + f)) {
      const std::string t = trim(*m);
      if (!t.empty()) return t;
    }
  }
  return {};
}

// Last path component of the device dir: "0000:01:00.0", "nct6775.656", "1-0018".
std::string deviceKey(const std::string& devicePath) {
  if (devicePath.empty()) return {};
  return std::filesystem::path(devicePath).filename().string();
}

// For an NVMe controller (.../nvme/nvme0) the stable key is its PCI address.
std::string stableDeviceKey(const std::string& devicePath) {
  const std::filesystem::path p(devicePath);
  if (p.parent_path().filename() == "nvme") return p.parent_path().parent_path().filename().string();
  return deviceKey(devicePath);
}

ChipClass classify(const std::string& name) {
  static const std::map<std::string, ChipClass> known = {
      {"k10temp", ChipClass::Cpu},
      {"zenpower", ChipClass::Cpu},
      {"coretemp", ChipClass::Cpu},
      {"cpu_thermal", ChipClass::Cpu},
      {"k8temp", ChipClass::Cpu},
      {"fam15h_power", ChipClass::Cpu},
      {"via_cputemp", ChipClass::Cpu},
      {"amdgpu", ChipClass::Gpu},
      {"radeon", ChipClass::Gpu},
      {"nouveau", ChipClass::Gpu},
      {"i915", ChipClass::Gpu},
      {"xe", ChipClass::Gpu},
      {"nvme", ChipClass::Storage},
      {"drivetemp", ChipClass::Storage},
      {"jc42", ChipClass::Memory},
      {"spd5118", ChipClass::Memory},
      {"ee1004", ChipClass::Memory},
      {"acpitz", ChipClass::Motherboard},
      {"asus", ChipClass::Motherboard},
      {"asus_wmi_sensors", ChipClass::Motherboard},
      {"asusec", ChipClass::Motherboard},
      {"pch_cannonlake", ChipClass::Motherboard},
      {"gigabyte_wmi", ChipClass::Motherboard},
      // The embedded controllers of laptops: their fans are the computer's own.
      {"thinkpad", ChipClass::Motherboard},
      {"dell_smm", ChipClass::Motherboard},
      {"dell_ddv", ChipClass::Motherboard},
      {"hp", ChipClass::Motherboard},
      {"hp_wmi_sensors", ChipClass::Motherboard},
      {"acer", ChipClass::Motherboard},
      {"cros_ec", ChipClass::Motherboard},
      {"gpdfan", ChipClass::Motherboard},
      {"lenovo_wmi_other", ChipClass::Motherboard},
      {"msi_wmi_platform", ChipClass::Motherboard},
      {"oxp_ec", ChipClass::Motherboard},
      {"surface_fan", ChipClass::Motherboard},
      {"uniwill", ChipClass::Motherboard},
      {"applesmc", ChipClass::Motherboard},
      {"macsmc_hwmon", ChipClass::Motherboard},
  };
  auto it = known.find(name);
  if (it != known.end()) return it->second;
  // Super I/O families: nct6775/6798/..., it87xx, f71882fg, w83627ehf, ...
  for (const char* p : {"nct6", "nct7", "it8", "f71", "f81", "w83", "sch5"}) {
    if (startsWith(name, p)) return ChipClass::Motherboard;
  }
  if (startsWith(name, "iwlwifi") || startsWith(name, "mt7") || startsWith(name, "ath") || startsWith(name, "r8169") ||
      startsWith(name, "phy"))
    return ChipClass::Network;
  if (startsWith(name, "pch_")) return ChipClass::Motherboard;
  if (startsWith(name, "BAT")) return ChipClass::Battery;
  return ChipClass::Other;
}

std::string upperFirst(std::string s) {
  if (!s.empty()) s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
  return s;
}

std::string displayNameFor(const SysFs& fs, const std::string& name, const std::string& devicePath) {
  if (name == "k10temp" || name == "zenpower" || name == "k8temp" || name == "fam15h_power") return "AMD CPU";
  if (name == "coretemp") return "Intel CPU";
  if (name == "via_cputemp") return "VIA CPU";
  if (name == "nvme") {
    const std::string m = devicePath.empty() ? std::string() : readModel(fs, devicePath);
    return m.empty() ? "NVMe SSD" : "NVMe " + m;
  }
  if (name == "drivetemp") {
    const std::string m = devicePath.empty() ? std::string() : readModel(fs, devicePath);
    return m.empty() ? "SATA drive" : m;
  }
  if (name == "jc42" || name == "spd5118") {
    // i2c address 0x18..0x1f maps to DIMM slots on SPD hubs.
    const std::string key = deviceKey(devicePath);  // "1-0018"
    const auto dash = key.find('-');
    if (dash != std::string::npos) {
      try {
        const int addr = std::stoi(key.substr(dash + 1), nullptr, 16);
        if (addr >= 0x18 && addr <= 0x1f) return "DIMM " + std::to_string(addr - 0x18 + 1);
        if (addr >= 0x50 && addr <= 0x57) return "DIMM " + std::to_string(addr - 0x50 + 1);
      } catch (...) {
      }
    }
    return "DIMM";
  }
  if (name == "amdgpu") return "AMD GPU";
  if (name == "radeon") return "AMD Radeon GPU";
  if (name == "nouveau") return "NVIDIA GPU";
  if (name == "i915" || name == "xe") return "Intel GPU";
  if (name == "acpitz") return "ACPI thermal zone";
  static const std::map<std::string, std::string> laptops = {
      {"thinkpad", "ThinkPad"},           {"dell_smm", "Dell SMM"},
      {"dell_ddv", "Dell DDV"},           {"hp", "HP"},
      {"hp_wmi_sensors", "HP WMI"},       {"acer", "Acer"},
      {"cros_ec", "ChromeOS EC"},         {"gpdfan", "GPD"},
      {"lenovo_wmi_other", "Lenovo WMI"}, {"msi_wmi_platform", "MSI WMI"},
      {"oxp_ec", "OneXPlayer EC"},        {"surface_fan", "Surface"},
      {"uniwill", "Uniwill EC"},          {"applesmc", "Apple SMC"},
      {"macsmc_hwmon", "Apple SMC"}};
  if (const auto it = laptops.find(name); it != laptops.end()) return it->second;
  if (std::string sio = superIoModel(name); !sio.empty()) return sio;
  if (classify(name) == ChipClass::Motherboard && name.find('_') == std::string::npos && name != "asus") {
    std::string upper = name;
    std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return std::toupper(c); });
    return upper;
  }
  return upperFirst(name);
}

// Drivers give what the chip holds, and a limit nobody has set is 0 or the
// end of its scale (65261 °C for the second sensor of an NVMe drive): none.
std::optional<double> readLimit(const SysFs& fs, const std::string& base, const char* which, SensorKind kind) {
  const auto raw = fs.readInt(base + "_" + which);
  if (!raw || *raw == 0) return std::nullopt;
  const double v = scaleRaw(kind, *raw);
  if (kind == SensorKind::Temperature && (v <= -127.0 || v >= 127.0)) return std::nullopt;
  return v;
}

const std::string kInput = "_input";

}  // namespace

std::string superIoModel(const std::string& name) {
  if (name.find('_') != std::string::npos) return {};
  struct Family {
    const char* prefix;
    const char* vendor;
  };
  static const Family kFamilies[] = {{"nct6", "Nuvoton"}, {"nct7", "Nuvoton"}, {"it8", "ITE"},  {"f71", "Fintek"},
                                     {"f81", "Fintek"},   {"w83", "Winbond"},  {"sch5", "SMSC"}};
  for (const auto& f : kFamilies) {
    if (!startsWith(name, f.prefix)) continue;
    std::string upper = name;
    std::transform(upper.begin(), upper.end(), upper.begin(), [](unsigned char c) { return std::toupper(c); });
    return std::string(f.vendor) + " " + upper;
  }
  return {};
}

const char* unitOf(SensorKind kind) {
  switch (kind) {
    case SensorKind::Temperature:
      return "°C";
    case SensorKind::Fan:
      return "RPM";
    case SensorKind::Voltage:
      return "V";
    case SensorKind::Current:
      return "A";
    case SensorKind::Power:
      return "W";
    case SensorKind::Energy:
      return "J";
    case SensorKind::Humidity:
      return "%RH";
    case SensorKind::Pwm:
      return "%";
    case SensorKind::Frequency:
      return "MHz";
  }
  return "";
}

double scaleRaw(SensorKind kind, long long raw) {
  const double v = static_cast<double>(raw);
  switch (kind) {
    case SensorKind::Temperature:
    case SensorKind::Voltage:
    case SensorKind::Current:
    case SensorKind::Humidity:
      return v / 1000.0;
    case SensorKind::Power:
    case SensorKind::Energy:
      return v / 1e6;
    case SensorKind::Fan:
      return v;
    case SensorKind::Pwm:
      return v * 100.0 / 255.0;
    case SensorKind::Frequency:
      return v / 1e6;
  }
  return v;
}

bool looksConnected(SensorKind kind, double value) {
  switch (kind) {
    case SensorKind::Temperature:
      return value > -40.0 && value < 125.0 && value != 0.0;
    case SensorKind::Fan:
      return value > 0.0;
    case SensorKind::Voltage:
      return value != 0.0;
    default:
      return true;
  }
}

std::vector<Chip> discoverHwmon(const SysFs& fs) {
  std::vector<Chip> chips;
  std::map<std::string, int> idCount;
  for (const std::string& entry : fs.list("/sys/class/hwmon")) {
    const std::string hw = "/sys/class/hwmon/" + entry;
    Chip chip;
    chip.hwmonPath = hw;
    chip.name = trim(fs.readText(hw + "/name").value_or(entry));
    chip.devicePath = fs.linkTarget(hw + "/device");
    chip.chipClass = classify(chip.name);
    chip.displayName = displayNameFor(fs, chip.name, chip.devicePath);
    const std::string key = stableDeviceKey(chip.devicePath);
    chip.id = key.empty() ? chip.name : chip.name + "@" + key;
    // Two identical virtual chips (no device): keep ids unique.
    if (const int n = idCount[chip.id]++; n > 0) chip.id += "#" + std::to_string(n);

    // Older drivers put the attributes in hwmonN/device/ instead.
    std::string dir = hw;
    std::vector<std::string> files = fs.list(dir);
    if (std::none_of(files.begin(), files.end(),
                     [](const std::string& f) { return f.find(kInput) != std::string::npos; })) {
      std::vector<std::string> devFiles = fs.list(hw + "/device");
      if (std::any_of(devFiles.begin(), devFiles.end(),
                      [](const std::string& f) { return f.find(kInput) != std::string::npos; })) {
        dir = hw + "/device";
        files = std::move(devFiles);
      }
    }

    for (const std::string& f : files) {
      std::string prefix;
      int number = 0;
      SensorKind kind{};
      const char* generated = nullptr;
      std::string attr;
      if (parseChannel(f, kInput.c_str(), prefix, number)) {
        const auto* p = std::find_if(std::begin(kPrefixes), std::end(kPrefixes),
                                     [&](const Prefix& x) { return prefix == x.prefix; });
        if (p == std::end(kPrefixes)) continue;
        kind = p->kind;
        generated = p->generatedLabel;
        attr = prefix + std::to_string(number);
      } else if (parseChannel(f, "_average", prefix, number) && prefix == "power" &&
                 std::find(files.begin(), files.end(), prefix + std::to_string(number) + kInput) == files.end()) {
        // Some meters only give an average (AMD graphics cards).
        kind = SensorKind::Power;
        generated = "Power";
        attr = prefix + std::to_string(number);
      } else if (parseChannel(f, "", prefix, number) && prefix == "pwm") {
        // pwmN carries the value itself (0..255), no _input suffix.
        kind = SensorKind::Pwm;
        generated = "Fan control";
        attr = f;
      } else {
        continue;
      }
      Sensor s;
      s.attr = attr;
      s.kind = kind;
      s.id = chip.id + "/" + attr;
      s.inputPath = dir + "/" + f;
      const std::string base = dir + "/" + attr;
      if (auto label = fs.readText(base + "_label"); label && !trim(*label).empty()) {
        s.label = trim(*label);
        s.hasLabel = true;
      } else {
        // Keeps the driver's numbering (voltages start at in0).
        s.label = std::string(generated) + " " + std::to_string(number);
      }
      if (kind == SensorKind::Pwm) {
        s.hasEnable = std::find(files.begin(), files.end(), attr + "_enable") != files.end();
        s.readOnly = !fs.writable(s.inputPath);
        s.cardCurve = number == 1 && fs.exists(dir + fan::kCardCurveFile);
      } else {
        if (kind == SensorKind::Temperature || kind == SensorKind::Humidity)
          s.hasFault = std::find(files.begin(), files.end(), attr + "_fault") != files.end();
        s.min = readLimit(fs, base, "min", kind);
        s.max = readLimit(fs, base, "max", kind);
        s.crit = readLimit(fs, base, "crit", kind);
      }
      chip.sensors.push_back(std::move(s));
    }
    if (chip.sensors.empty()) continue;
    // Group by kind (temperatures first, then fans, voltages, ...), keeping
    // the driver's natural channel order within each kind.
    std::stable_sort(chip.sensors.begin(), chip.sensors.end(), [](const Sensor& a, const Sensor& b) {
      if (a.kind != b.kind) return static_cast<int>(a.kind) < static_cast<int>(b.kind);
      return naturalLess(a.attr, b.attr);
    });
    chips.push_back(std::move(chip));
  }

  // Sort: CPU, GPU, motherboard, memory, storage, network, battery, other.
  auto rank = [](ChipClass c) {
    switch (c) {
      case ChipClass::Cpu:
        return 0;
      case ChipClass::Gpu:
        return 1;
      case ChipClass::Motherboard:
        return 2;
      case ChipClass::Memory:
        return 3;
      case ChipClass::Storage:
        return 4;
      case ChipClass::Network:
        return 5;
      case ChipClass::Battery:
        return 6;
      case ChipClass::Other:
        return 7;
    }
    return 7;
  };
  std::stable_sort(chips.begin(), chips.end(),
                   [&](const Chip& a, const Chip& b) { return rank(a.chipClass) < rank(b.chipClass); });
  const DmiInfo dmi = readDmi(fs);
  applyBoardProfiles(dmi.boardVendor, dmi.boardName, chips);
  return chips;
}

std::optional<double> readSensor(const SysFs& fs, const Sensor& sensor) {
  if (sensor.hasFault) {
    const std::string base = sensor.inputPath.substr(0, sensor.inputPath.size() - kInput.size());
    if (fs.readInt(base + "_fault").value_or(0) == 1) return std::nullopt;
  }
  auto raw = fs.readInt(sensor.inputPath);
  if (!raw) return std::nullopt;
  return scaleRaw(sensor.kind, *raw) * sensor.factor + sensor.shift;
}

std::optional<SensorRef> findCpuTemperature(const std::vector<Chip>& chips) {
  // Preferred labels, best first. Tctl is the real temperature (Tdie) plus an
  // offset on the Ryzen X of the first two generations and the Threadrippers
  // of the time (10 to 27 °C): Tdie is there exactly where the two differ.
  static const char* const kLabels[] = {"Tdie", "Tctl", "Package id 0", "CPU", "SoC"};
  for (const char* wanted : kLabels) {
    for (size_t c = 0; c < chips.size(); c++) {
      if (chips[c].chipClass != ChipClass::Cpu) continue;
      for (size_t s = 0; s < chips[c].sensors.size(); s++) {
        const Sensor& sn = chips[c].sensors[s];
        if (sn.kind == SensorKind::Temperature && sn.label == wanted) return SensorRef{c, s};
      }
    }
  }
  for (size_t c = 0; c < chips.size(); c++) {
    if (chips[c].chipClass != ChipClass::Cpu) continue;
    for (size_t s = 0; s < chips[c].sensors.size(); s++) {
      if (chips[c].sensors[s].kind == SensorKind::Temperature) return SensorRef{c, s};
    }
  }
  return std::nullopt;
}

}  // namespace lhw
