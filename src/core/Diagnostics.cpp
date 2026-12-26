#include "Diagnostics.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <set>

#include "FanControl.h"
#include "Hwmon.h"
#include "Rapl.h"
#include "SystemInfo.h"

namespace lhw {

namespace {

std::string lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

bool contains(const std::string& haystack, const std::string& needle) {
  return haystack.find(needle) != std::string::npos;
}

// Module names use '_' in /sys/module and either '_' or '-' in file names.
std::string underscored(std::string s) {
  std::replace(s.begin(), s.end(), '-', '_');
  return s;
}

std::vector<std::string> words(const std::string& s) {
  std::vector<std::string> out;
  std::string w;
  for (char c : s) {
    if (std::isspace(static_cast<unsigned char>(c))) {
      if (!w.empty()) out.push_back(std::move(w));
      w.clear();
    } else {
      w += c;
    }
  }
  if (!w.empty()) out.push_back(std::move(w));
  return out;
}

std::set<std::string> hwmonNames(const SysFs& fs) {
  std::set<std::string> out;
  for (const auto& h : fs.list("/sys/class/hwmon")) {
    if (auto n = fs.readText("/sys/class/hwmon/" + h + "/name")) out.insert(*n);
  }
  return out;
}

std::vector<std::string> loadCommands(const std::string& module) {
  return {"sudo modprobe " + module, "echo " + module + " | sudo tee /etc/modules-load.d/" + module + ".conf"};
}

// SMBIOS chassis types of desktops, towers and servers: the machines whose
// fans and voltages sit on a Super I/O chip. Laptops, tablets, all-in-ones
// and mini PCs use an embedded controller instead.
bool desktopChassis(int type) {
  switch (type) {
    case 3:   // Desktop
    case 4:   // Low profile desktop
    case 5:   // Pizza box
    case 6:   // Mini tower
    case 7:   // Tower
    case 15:  // Space-saving
    case 16:  // Lunch box
    case 17:  // Main server chassis
    case 23:  // Rack mount
    case 24:  // Sealed-case PC
      return true;
    default:
      return false;
  }
}

// Drivers of Super I/O hardware monitors (mainline and the common
// out-of-tree ones), and of other board sensors that replace them.
const std::vector<std::string>& superIoDrivers() {
  static const std::vector<std::string> d = {"nct6775", "it87",    "f71882fg", "w83627ehf", "w83627hf",
                                             "nct6683", "nct6687", "sch5627",  "sch5636",   "f71805f",
                                             "pc87360", "pc87427", "smsc47m1", "vt1211",    "w83793"};
  return d;
}
bool boardSensorChip(const std::string& hwmonName) {
  static const std::set<std::string> others = {"nct6683", "nct6687", "asus_wmi_sensors", "asusec", "gigabyte_wmi",
                                               "sch5627", "sch5636", "dell_smm",         "w83793"};
  return !superIoModel(hwmonName).empty() || others.count(hwmonName) > 0;
}

Diagnosis cpuTemperature(const SysFs& fs, const std::set<std::string>& chips) {
  Diagnosis d;
  d.area = DiagArea::CpuTemperature;
  const CpuInfo cpu = parseCpuInfoText(fs.readText("/proc/cpuinfo", 4 * 1024 * 1024).value_or(""));
  std::vector<std::string> drivers;
  if (cpu.vendor == "AuthenticAMD" || cpu.vendor == "HygonGenuine")
    drivers = {"k10temp", "zenpower"};
  else if (cpu.vendor == "GenuineIntel")
    drivers = {"coretemp"};
  else
    return d;  // ARM and the rest report through thermal zones
  for (const auto& drv : drivers) {
    if (chips.count(drv)) {
      d.state = DiagState::Ok;
      d.module = drv;
      return d;
    }
  }
  d.module = drivers.front();
  if (moduleLoaded(fs, d.module)) {
    // Loaded and bound to nothing: a CPU newer than the kernel.
    d.state = DiagState::Info;
    d.code = "cpu-unsupported";
  } else {
    d.state = DiagState::Problem;
    d.code = "cpu-no-driver";
    d.commands = loadCommands(d.module);
  }
  return d;
}

Diagnosis motherboard(const SysFs& fs, const std::set<std::string>& chips) {
  Diagnosis d;
  d.area = DiagArea::Motherboard;
  if (!fs.exists("/sys/class/dmi/id")) return d;  // no SMBIOS: not a PC board
  const DmiInfo dmi = readDmi(fs);
  for (const auto& c : chips) {
    if (boardSensorChip(c)) {
      d.state = DiagState::Ok;
      d.subjects.push_back(c);
    }
  }
  if (d.state == DiagState::Ok || !desktopChassis(dmi.chassisType)) return d;

  for (const auto& w : words(fs.readText("/proc/cmdline").value_or(""))) {
    if (w == "acpi_enforce_resources=lax") d.acpiLax = true;
  }
  for (const auto& drv : superIoDrivers()) {
    if (moduleLoaded(fs, drv)) d.module = drv;
  }
  if (!d.module.empty()) {
    // The driver is there and found no chip: the firmware's ACPI tables
    // claim its ports, or the chip is newer than the driver.
    d.state = DiagState::Problem;
    d.code = "superio-not-found";
    if (d.module == "it87") {
      d.commands = {"sudo modprobe -r it87", "sudo modprobe it87 ignore_resource_conflict=1",
                    "echo 'options it87 ignore_resource_conflict=1' | sudo tee /etc/modprobe.d/it87.conf"};
    } else if (d.acpiLax) {
      d.commands = {"sudo sensors-detect"};  // conflicts allowed already: the chip is not one it knows
    }
    return d;
  }
  d.state = DiagState::Problem;
  d.module = superIoDriverFor(dmi.boardVendor);
  if (!d.module.empty() && moduleAvailable(fs, d.module)) {
    d.code = "superio-no-driver";
    d.commands = loadCommands(d.module);
  } else {
    d.code = "superio-unknown";
    d.module.clear();
    d.commands = {"sudo sensors-detect"};
  }
  return d;
}

Diagnosis drives(const SysFs& fs, const std::set<std::string>& chips) {
  Diagnosis d;
  d.area = DiagArea::Drives;
  d.module = "drivetemp";
  for (const auto& dev : fs.list("/sys/block")) {
    if (!startsWith(dev, "sd")) continue;
    // SATA only: USB bridges rarely pass the temperature through.
    if (!contains(fs.linkTarget("/sys/block/" + dev), "/ata")) continue;
    const std::string model = fs.readText("/sys/block/" + dev + "/device/model").value_or("");
    d.subjects.push_back(model.empty() ? dev : dev + " " + model);
  }
  if (d.subjects.empty()) return d;
  if (chips.count("drivetemp")) {
    d.state = DiagState::Ok;
  } else if (moduleLoaded(fs, "drivetemp")) {
    d.state = DiagState::Info;  // the drives do not report a temperature
    d.code = "drivetemp-no-sensor";
  } else if (moduleAvailable(fs, "drivetemp")) {
    d.state = DiagState::Problem;
    d.code = "drivetemp-not-loaded";
    d.commands = loadCommands("drivetemp");
  } else {
    d.state = DiagState::Info;
    d.code = "drivetemp-unavailable";
  }
  return d;
}

Diagnosis cpuPower(const SysFs& fs, const DiagnosticsInput& input) {
  Diagnosis d;
  d.area = DiagArea::CpuPower;
  bool package = false, readable = false;
  for (const auto& z : readRaplZones(fs)) {
    if (!z.isPackage()) continue;
    package = true;
    if (z.energyUj) readable = true;
  }
  if (!package) return d;
  if (readable) {
    d.state = DiagState::Ok;
  } else if (input.elevated) {
    d.state = DiagState::Ok;
    d.code = "rapl-helper";
  } else if (const auto chips = fs.list("/sys/class/hwmon"); std::any_of(chips.begin(), chips.end(), [&](auto& chip) {
               return measuresWholeChip(fs, "/sys/class/hwmon/" + chip);
             })) {
    d.state = DiagState::Ok;
    d.code = "rapl-graphics";
  } else {
    d.state = DiagState::Info;
    d.code = "rapl-root-only";
  }
  return d;
}

Diagnosis nvidia(const SysFs& fs, const DiagnosticsInput& input) {
  Diagnosis d;
  d.area = DiagArea::Nvidia;
  const std::string pci = "/sys/bus/pci/devices/";
  std::string driver;
  bool found = false;
  for (const auto& dev : fs.list(pci)) {
    if (fs.readInt(pci + dev + "/vendor").value_or(0) != 0x10de) continue;
    if ((fs.readInt(pci + dev + "/class").value_or(0) >> 16) != 0x03) continue;  // display controllers
    found = true;
    const std::string drv = fs.linkName(pci + dev + "/driver");
    if (driver.empty() || drv == "nvidia") driver = drv;
  }
  if (!found) return d;
  d.module = driver;
  if (driver == "nouveau") {
    d.state = DiagState::Info;
    d.code = "nvidia-nouveau";
    return d;
  }
  if (driver.empty()) {
    d.state = DiagState::Problem;
    d.code = "nvidia-no-driver";
    return d;
  }
  if (driver != "nvidia") return d;  // vfio-pci and the like: lent to a virtual machine
  using S = Nvml::Status;
  d.state = DiagState::Problem;
  switch (input.nvml) {
    case S::Ready:
    case S::NotTried:
      d.state = DiagState::Ok;
      break;
    case S::NoLibrary: {
      d.code = "nvidia-no-library";
      const OsRelease os = readOsRelease(fs);
      const std::string version = fs.readText("/sys/module/nvidia/version").value_or("");
      if (auto cmd = nvmlInstallCommand(os.id, os.idLike, version); !cmd.empty()) d.commands = {cmd};
      break;
    }
    case S::VersionMismatch:
      d.code = "nvidia-reboot";
      d.commands = {"systemctl reboot"};
      break;
    case S::NoDriver:
      d.code = "nvidia-no-driver";
      break;
    case S::NoPermission:
      d.code = "nvidia-permission";
      break;
    case S::Failed:
      d.code = "nvidia-failed";
      break;
  }
  return d;
}

// Radeon RX 9000: pwm1 is there to be read only, and the curve that takes its
// place comes with overdrive, which the driver leaves off by default.
Diagnosis amdFan(const SysFs& fs) {
  constexpr int64_t kOverdrive = 0x4000;
  Diagnosis d;
  d.area = DiagArea::AmdFan;
  for (const auto& h : fs.list("/sys/class/hwmon")) {
    const std::string dir = "/sys/class/hwmon/" + h;
    if (fs.readText(dir + "/name").value_or("") != "amdgpu" || !fs.exists(dir + "/pwm1")) continue;
    const bool curve = fs.exists(dir + fan::kCardCurveFile);
    if (fs.writable(dir + "/pwm1") || curve) {
      // Its way or the other, this one can be set; one that cannot counts more.
      if (d.state == DiagState::NotApplicable) d.state = DiagState::Ok;
      continue;
    }
    const auto mask = fs.readInt("/sys/module/amdgpu/parameters/ppfeaturemask");
    d.state = DiagState::Info;
    if (mask && (*mask & kOverdrive) != 0) {
      if (d.code == "ok") d.code = "amd-no-curve";
      continue;
    }
    d.code = "amd-overdrive-off";
    char option[64];
    std::snprintf(option, sizeof option, "amdgpu.ppfeaturemask=0x%llx",
                  static_cast<unsigned long long>(static_cast<uint32_t>(mask.value_or(0xfff7bfff)) | kOverdrive));
    d.option = option;
  }
  return d;
}

}  // namespace

bool moduleLoaded(const SysFs& fs, const std::string& module) { return fs.isDir("/sys/module/" + underscored(module)); }

bool moduleAvailable(const SysFs& fs, const std::string& module) {
  if (moduleLoaded(fs, module)) return true;
  const std::string release = fs.readText("/proc/sys/kernel/osrelease").value_or("");
  if (release.empty()) return true;
  const std::string want = underscored(module);
  bool listed = false;
  for (const char* base : {"/lib/modules/", "/usr/lib/modules/"}) {
    for (const char* list : {"/modules.dep", "/modules.builtin"}) {
      auto text = fs.readText(std::string(base) + release + list, 16 * 1024 * 1024);
      if (!text) continue;
      listed = true;
      // Lines start with the module's path: "kernel/drivers/hwmon/it87.ko.zst: ...".
      for (const auto& line : splitLines(*text)) {
        const std::string path = line.substr(0, line.find(':'));
        const auto slash = path.rfind('/');
        std::string file = path.substr(slash == std::string::npos ? 0 : slash + 1);
        file = file.substr(0, file.find(".ko"));
        if (underscored(file) == want) return true;
      }
    }
    if (listed) return false;
  }
  return true;
}

std::string superIoDriverFor(const std::string& boardVendor) {
  const std::string v = lower(boardVendor);
  if (contains(v, "gigabyte")) return "it87";
  for (const char* maker : {"asustek", "asus", "micro-star", "msi", "asrock", "biostar"}) {
    if (contains(v, maker)) return "nct6775";
  }
  return {};
}

std::string nvmlInstallCommand(const std::string& osId, const std::string& osIdLike, const std::string& driverVersion) {
  const std::vector<std::string> like = words(osId + " " + osIdLike);
  const auto is = [&like](const char* id) { return std::find(like.begin(), like.end(), id) != like.end(); };
  if (is("arch")) return "sudo pacman -S nvidia-utils";
  if (is("ubuntu")) {
    const std::string major = driverVersion.substr(0, driverVersion.find('.'));
    if (major.empty() || !std::all_of(major.begin(), major.end(), [](unsigned char c) { return std::isdigit(c); }))
      return {};
    return "sudo apt install libnvidia-compute-" + major;
  }
  if (is("debian")) return "sudo apt install libnvidia-ml1";
  if (is("fedora")) return "sudo dnf install xorg-x11-drv-nvidia-cuda-libs";
  return {};
}

std::vector<Diagnosis> diagnose(const SysFs& fs, const DiagnosticsInput& input) {
  const auto chips = hwmonNames(fs);
  return {cpuTemperature(fs, chips), motherboard(fs, chips), drives(fs, chips),
          cpuPower(fs, input),       nvidia(fs, input),      amdFan(fs)};
}

}  // namespace lhw
