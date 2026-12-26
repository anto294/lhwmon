#include "Gpu.h"

#include <dlfcn.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <map>
#include <mutex>

namespace lhw {

namespace {

std::string readTrim(const SysFs& fs, const std::string& path) { return trim(fs.readText(path).value_or("")); }

double readNumber(const SysFs& fs, const std::string& path, double scale = 1) {
  auto v = fs.readInt(path);
  return v ? static_cast<double>(*v) * scale : kNaN;
}

// "Video BIOS: \t 94.06.25.00.58" from /proc/driver/nvidia/gpus/<slot>/information.
std::string nvidiaProcField(const SysFs& fs, const std::string& slot, const std::string& key) {
  const auto text = fs.readText("/proc/driver/nvidia/gpus/" + slot + "/information");
  if (!text) return {};
  for (const auto& line : splitLines(*text)) {
    if (!startsWith(line, key + ":")) continue;
    return trim(line.substr(key.size() + 1));
  }
  return {};
}

double gtsForGeneration(unsigned gen) {
  static const double kRates[] = {0, 2.5, 5, 8, 16, 32, 64, 128};
  return gen < sizeof kRates / sizeof kRates[0] ? kRates[gen] : 0;
}

}  // namespace

double parseDpmTable(const std::string& text, bool highest) {
  double result = kNaN;
  for (const auto& line : splitLines(text)) {
    // "1: 2581Mhz *"; levels may be numbered or "S:" (sleep).
    const auto colon = line.find(':');
    if (colon == std::string::npos) continue;
    const char* end = nullptr;
    const char* start = line.c_str() + colon + 1;
    const double mhz = parseDouble(start, &end);
    if (end == start) continue;
    if (highest) {
      if (std::isnan(result) || mhz > result) result = mhz;
    } else if (line.find('*') != std::string::npos) {
      return mhz;
    }
  }
  return result;
}

std::vector<std::string> throttleReasons(uint64_t mask) {
  static const std::pair<uint64_t, const char*> kBits[] = {
      {0x1, "idle"},
      {0x2, "application clocks"},
      {0x4, "power cap"},
      {0x8, "hardware slowdown"},
      {0x10, "sync boost"},
      {0x20, "thermal"},
      {0x40, "hardware thermal"},
      {0x80, "power brake"},
      {0x100, "display clocks"},
  };
  std::vector<std::string> out;
  for (const auto& [bit, name] : kBits) {
    if ((mask & bit) != 0) out.emplace_back(name);
  }
  return out;
}

bool measuresWholeChip(const SysFs& fs, const std::string& hwmonPath) {
  // The voltage of a northbridge: only they have one.
  return readTrim(fs, hwmonPath + "/name") == "amdgpu" && readTrim(fs, hwmonPath + "/in1_label") == "vddnb";
}

GpuDetails readGpuDetails(const SysFs& fs, const GpuInfo& gpu) {
  GpuDetails d;
  d.drmPath = "/sys/class/drm/" + gpu.card;
  d.devicePath = fs.linkTarget(d.drmPath + "/device");
  d.slot = gpu.pci.slot;
  d.driver = gpu.pci.driver;
  const std::string dev = d.devicePath;
  if (!d.driver.empty()) d.driverVersion = readTrim(fs, "/sys/module/" + d.driver + "/version");
  d.vbios = readTrim(fs, dev + "/vbios_version");
  if (d.vbios.empty() && d.driver == "nvidia") d.vbios = nvidiaProcField(fs, d.slot, "Video BIOS");
  for (const auto& h : fs.list(dev + "/hwmon")) {
    if (startsWith(h, "hwmon")) {
      d.hwmonPath = dev;
      d.hwmonPath += "/hwmon/" + h;
      break;
    }
  }
  d.chipPower = !d.hwmonPath.empty() && measuresWholeChip(fs, d.hwmonPath);
  d.linkMax = readPcieLink(fs, dev, true);
  d.bootVga = fs.readInt(dev + "/boot_vga").value_or(0) == 1;
  d.vramVendor = readTrim(fs, dev + "/mem_info_vram_vendor");
  if (auto v = fs.readInt(dev + "/mem_info_vram_total"); v && *v > 0) d.vramTotal = static_cast<uint64_t>(*v);
  if (auto t = fs.readText(dev + "/pp_dpm_sclk")) d.maxCoreMhz = parseDpmTable(*t, true);
  if (auto t = fs.readText(dev + "/pp_dpm_mclk")) d.maxMemMhz = parseDpmTable(*t, true);
  if (std::isnan(d.maxCoreMhz) || d.maxCoreMhz <= 0) {
    double mhz = readNumber(fs, d.drmPath + "/gt_RP0_freq_mhz");                   // i915: hardware maximum
    if (std::isnan(mhz)) mhz = readNumber(fs, dev + "/tile0/gt0/freq0/rp0_freq");  // xe
    d.maxCoreMhz = std::isnan(mhz) ? 0 : mhz;
  }
  if (std::isnan(d.maxMemMhz)) d.maxMemMhz = 0;
  return d;
}

GpuSample GpuSysfsSampler::sample(const SysFs& fs, const GpuDetails& gpu, double now) {
  GpuSample s;
  const std::string& dev = gpu.devicePath;
  s.load = readNumber(fs, dev + "/gpu_busy_percent");
  s.memLoad = readNumber(fs, dev + "/mem_busy_percent");
  if (auto v = fs.readInt(dev + "/mem_info_vram_used")) s.vramUsed = static_cast<uint64_t>(std::max<int64_t>(*v, 0));
  if (auto v = fs.readInt(dev + "/mem_info_vram_total")) s.vramTotal = static_cast<uint64_t>(std::max<int64_t>(*v, 0));
  if (auto t = fs.readText(dev + "/pp_dpm_sclk")) s.coreMhz = parseDpmTable(*t);
  if (auto t = fs.readText(dev + "/pp_dpm_mclk")) s.memMhz = parseDpmTable(*t);
  if (std::isnan(s.coreMhz)) s.coreMhz = readNumber(fs, gpu.drmPath + "/gt_act_freq_mhz");   // i915
  if (std::isnan(s.coreMhz)) s.coreMhz = readNumber(fs, dev + "/tile0/gt0/freq0/act_freq");  // xe
  s.link = readPcieLink(fs, dev, false);

  if (!gpu.hwmonPath.empty()) {
    const std::string h = gpu.hwmonPath + "/";
    for (int i = 1; i <= 4; i++) {
      const std::string base = h + "temp" + std::to_string(i);
      const double c = readNumber(fs, base + "_input", 0.001);
      if (std::isnan(c)) continue;
      std::string label = readTrim(fs, base + "_label");
      for (auto& ch : label) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
      if (label == "junction" || label == "hotspot")
        s.hotspot = c;
      else if (label == "mem" || label == "vram")
        s.memTemp = c;
      else if (std::isnan(s.temp))
        s.temp = c;  // "edge", "gpu", "pkg" or unlabelled
    }
    s.power = readNumber(fs, h + "power1_average", 1e-6);
    if (std::isnan(s.power)) s.power = readNumber(fs, h + "power1_input", 1e-6);
    // Sustained before burst (what "cap" is for Intel's xe), the card before
    // its chip (their number 2, all that the older cards have). 0: no limit.
    for (const char* limit : {"power1_max", "power1_cap", "power2_max"}) {
      const double w = readNumber(fs, h + limit, 1e-6);
      if (!(w > 0)) continue;
      s.powerLimit = w;
      break;
    }
    if (std::isnan(s.power)) {
      const char* meter = fs.exists(h + "energy1_input") ? "energy1_input" : "energy2_input";
      const double joules = readNumber(fs, h + meter, 1e-6);
      if (!std::isnan(joules)) {
        if (lastEnergyJ_ >= 0 && now > lastTime_ && joules >= lastEnergyJ_)
          s.power = (joules - lastEnergyJ_) / (now - lastTime_);
        lastEnergyJ_ = joules;
        lastTime_ = now;
      }
    }
    s.fanRpm = readNumber(fs, h + "fan1_input");
    const double pwm = readNumber(fs, h + "pwm1");
    if (!std::isnan(pwm)) s.fanPercent = pwm * 100.0 / 255.0;
    if (std::isnan(s.coreMhz)) s.coreMhz = readNumber(fs, h + "freq1_input", 1e-6);
    if (std::isnan(s.memMhz)) s.memMhz = readNumber(fs, h + "freq2_input", 1e-6);
  }
  return s;
}

// ---- NVML ---------------------------------------------------------------------

namespace {

using nvmlDevice = void*;
struct NvmlMemory {
  unsigned long long total, free, used;
};
struct NvmlUtilization {
  unsigned gpu, memory;
};

constexpr int kSuccess = 0;
constexpr int kNoPermission = 4;
constexpr int kDriverNotLoaded = 9;
constexpr int kLibraryNotFound = 12;
constexpr int kVersionMismatch = 18;
constexpr int kClockGraphics = 0;
constexpr int kClockMem = 2;

}  // namespace

struct Nvml::Api {
  void* lib = nullptr;
  int (*init)() = nullptr;
  int (*shutdown)() = nullptr;
  int (*driverVersion)(char*, unsigned) = nullptr;
  int (*byBusId)(const char*, nvmlDevice*) = nullptr;
  int (*name)(nvmlDevice, char*, unsigned) = nullptr;
  int (*vbios)(nvmlDevice, char*, unsigned) = nullptr;
  int (*memory)(nvmlDevice, NvmlMemory*) = nullptr;
  int (*utilization)(nvmlDevice, NvmlUtilization*) = nullptr;
  int (*temperature)(nvmlDevice, int, unsigned*) = nullptr;
  int (*power)(nvmlDevice, unsigned*) = nullptr;
  int (*powerLimit)(nvmlDevice, unsigned*) = nullptr;
  int (*defaultPowerLimit)(nvmlDevice, unsigned*) = nullptr;
  int (*clock)(nvmlDevice, int, unsigned*) = nullptr;
  int (*maxClock)(nvmlDevice, int, unsigned*) = nullptr;
  int (*fan)(nvmlDevice, unsigned*) = nullptr;
  int (*linkGen)(nvmlDevice, unsigned*) = nullptr;
  int (*linkWidth)(nvmlDevice, unsigned*) = nullptr;
  int (*maxLinkGen)(nvmlDevice, unsigned*) = nullptr;
  int (*maxLinkWidth)(nvmlDevice, unsigned*) = nullptr;
  int (*pstate)(nvmlDevice, int*) = nullptr;
  int (*throttle)(nvmlDevice, unsigned long long*) = nullptr;
  int (*encoder)(nvmlDevice, unsigned*, unsigned*) = nullptr;
  int (*decoder)(nvmlDevice, unsigned*, unsigned*) = nullptr;
  std::mutex mutex;
  std::map<std::string, nvmlDevice> devices;
  std::map<std::string, Static> statics;

  template <typename F>
  void bind(F& fn, const char* symbol) {
    fn = reinterpret_cast<F>(dlsym(lib, symbol));  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
  }

  nvmlDevice device(const std::string& slot) {
    auto it = devices.find(slot);
    if (it != devices.end()) return it->second;
    nvmlDevice d = nullptr;
    if (byBusId(slot.c_str(), &d) != kSuccess) d = nullptr;
    devices[slot] = d;
    return d;
  }
};

Nvml::Nvml() = default;

// The library stays loaded: unloading it is not worth the risk of a driver
// thread still running inside it.
Nvml::~Nvml() {
  if (api_ && status_ == Status::Ready && api_->shutdown) api_->shutdown();
}

void Nvml::release() {
  if (status_ != Status::Ready) return;
  std::lock_guard<std::mutex> lock(api_->mutex);
  api_->shutdown();
  api_->devices.clear();  // the handles end with the connection
  status_ = Status::NotTried;
}

Nvml::Status Nvml::init() {
  if (status_ != Status::NotTried) return status_;
  if (!api_) api_ = std::make_unique<Api>();
  Api& a = *api_;
  a.lib = dlopen("libnvidia-ml.so.1", RTLD_NOW | RTLD_LOCAL);
  if (!a.lib) return status_ = Status::NoLibrary;
  a.bind(a.init, "nvmlInit_v2");
  a.bind(a.shutdown, "nvmlShutdown");
  a.bind(a.driverVersion, "nvmlSystemGetDriverVersion");
  a.bind(a.byBusId, "nvmlDeviceGetHandleByPciBusId_v2");
  a.bind(a.name, "nvmlDeviceGetName");
  a.bind(a.vbios, "nvmlDeviceGetVbiosVersion");
  a.bind(a.memory, "nvmlDeviceGetMemoryInfo");
  a.bind(a.utilization, "nvmlDeviceGetUtilizationRates");
  a.bind(a.temperature, "nvmlDeviceGetTemperature");
  a.bind(a.power, "nvmlDeviceGetPowerUsage");
  a.bind(a.powerLimit, "nvmlDeviceGetEnforcedPowerLimit");
  a.bind(a.defaultPowerLimit, "nvmlDeviceGetPowerManagementDefaultLimit");
  a.bind(a.clock, "nvmlDeviceGetClockInfo");
  a.bind(a.maxClock, "nvmlDeviceGetMaxClockInfo");
  a.bind(a.fan, "nvmlDeviceGetFanSpeed");
  a.bind(a.linkGen, "nvmlDeviceGetCurrPcieLinkGeneration");
  a.bind(a.linkWidth, "nvmlDeviceGetCurrPcieLinkWidth");
  a.bind(a.maxLinkGen, "nvmlDeviceGetMaxPcieLinkGeneration");
  a.bind(a.maxLinkWidth, "nvmlDeviceGetMaxPcieLinkWidth");
  a.bind(a.pstate, "nvmlDeviceGetPerformanceState");
  a.bind(a.throttle, "nvmlDeviceGetCurrentClocksThrottleReasons");
  a.bind(a.encoder, "nvmlDeviceGetEncoderUtilization");
  a.bind(a.decoder, "nvmlDeviceGetDecoderUtilization");
  if (!a.init || !a.shutdown || !a.byBusId) return status_ = Status::Failed;
  switch (a.init()) {
    case kSuccess:
      return status_ = Status::Ready;
    case kDriverNotLoaded:
      return status_ = Status::NoDriver;
    case kVersionMismatch:
      return status_ = Status::VersionMismatch;
    case kNoPermission:
      return status_ = Status::NoPermission;
    case kLibraryNotFound:
      return status_ = Status::NoLibrary;
    default:
      return status_ = Status::Failed;
  }
}

std::string Nvml::driverVersion() {
  if (init() != Status::Ready || !api_->driverVersion) return {};
  char buf[96] = {};
  return api_->driverVersion(buf, sizeof buf) == kSuccess ? std::string(buf) : std::string();
}

std::optional<Nvml::Static> Nvml::info(const std::string& slot) {
  if (init() != Status::Ready) return std::nullopt;
  Api& a = *api_;
  std::lock_guard<std::mutex> lock(a.mutex);
  if (auto it = a.statics.find(slot); it != a.statics.end()) return it->second;
  nvmlDevice d = a.device(slot);
  if (!d) return std::nullopt;
  Static st;
  char buf[96] = {};
  if (a.name && a.name(d, buf, sizeof buf) == kSuccess) st.name = buf;
  buf[0] = 0;
  if (a.vbios && a.vbios(d, buf, sizeof buf) == kSuccess) st.vbios = buf;
  NvmlMemory mem{};
  if (a.memory && a.memory(d, &mem) == kSuccess) st.vramTotal = mem.total;
  unsigned v = 0;
  if (a.maxClock && a.maxClock(d, kClockGraphics, &v) == kSuccess) st.maxCoreMhz = v;
  if (a.maxClock && a.maxClock(d, kClockMem, &v) == kSuccess) st.maxMemMhz = v;
  if (a.defaultPowerLimit && a.defaultPowerLimit(d, &v) == kSuccess) st.defaultPowerLimit = v / 1000.0;
  if (a.maxLinkGen && a.maxLinkGen(d, &v) == kSuccess) st.linkMax.gts = gtsForGeneration(v);
  if (a.maxLinkWidth && a.maxLinkWidth(d, &v) == kSuccess) st.linkMax.width = static_cast<int>(v);
  a.statics[slot] = st;
  return st;
}

std::optional<GpuSample> Nvml::sample(const std::string& slot) {
  if (init() != Status::Ready) return std::nullopt;
  Api& a = *api_;
  std::lock_guard<std::mutex> lock(a.mutex);
  nvmlDevice d = a.device(slot);
  if (!d) return std::nullopt;
  GpuSample s;
  unsigned v = 0, period = 0;
  NvmlUtilization u{};
  if (a.utilization && a.utilization(d, &u) == kSuccess) {
    s.load = u.gpu;
    s.memLoad = u.memory;
  }
  NvmlMemory mem{};
  if (a.memory && a.memory(d, &mem) == kSuccess) {
    s.vramUsed = mem.used;
    s.vramTotal = mem.total;
  }
  if (a.clock && a.clock(d, kClockGraphics, &v) == kSuccess) s.coreMhz = v;
  if (a.clock && a.clock(d, kClockMem, &v) == kSuccess) s.memMhz = v;
  if (a.temperature && a.temperature(d, 0, &v) == kSuccess) s.temp = v;
  if (a.power && a.power(d, &v) == kSuccess) s.power = v / 1000.0;
  if (a.powerLimit && a.powerLimit(d, &v) == kSuccess) s.powerLimit = v / 1000.0;
  if (a.fan && a.fan(d, &v) == kSuccess) s.fanPercent = v;
  if (a.linkGen && a.linkGen(d, &v) == kSuccess) s.link.gts = gtsForGeneration(v);
  if (a.linkWidth && a.linkWidth(d, &v) == kSuccess) s.link.width = static_cast<int>(v);
  int p = -1;
  if (a.pstate && a.pstate(d, &p) == kSuccess && p >= 0 && p < 32) s.pstate = p;
  unsigned long long mask = 0;
  if (a.throttle && a.throttle(d, &mask) == kSuccess) {
    s.throttle = mask;
    s.hasThrottle = true;
  }
  if (a.encoder && a.encoder(d, &v, &period) == kSuccess) s.encoder = v;
  if (a.decoder && a.decoder(d, &v, &period) == kSuccess) s.decoder = v;
  return s;
}

}  // namespace lhw
