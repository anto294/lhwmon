#pragma once

#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Devices.h"
#include "SysFs.h"

// Graphics cards beyond the identity in Devices.h: driver, firmware, PCIe
// link, and live load / clocks / memory / temperatures / power / fan.
// amdgpu, i915, xe, nouveau and radeon are read from sysfs; the NVIDIA
// driver exposes none of that there, so it goes through NVML, loaded at
// runtime when the NVIDIA utilities are installed.
namespace lhw {

// Facts about a GPU that do not change while running.
struct GpuDetails {
  std::string devicePath;     // canonical PCI device dir
  std::string drmPath;        // "/sys/class/drm/card1"
  std::string slot;           // PCI address, "0000:08:00.0"
  std::string driver;         // "amdgpu", "i915", "nvidia", ...
  std::string driverVersion;  // module version where the driver has one
  std::string vbios;          // video BIOS version
  std::string hwmonPath;      // the driver's hwmon dir, "" if none
  PcieLink linkMax;
  bool bootVga = false;    // the card the firmware showed its screens on
  bool chipPower = false;  // its power is the whole chip's, processor included (AMD processors with graphics)
  std::string vramVendor;  // memory chip maker (amdgpu), "samsung"
  uint64_t vramTotal = 0;  // bytes, 0 unknown
  double maxCoreMhz = 0, maxMemMhz = 0;
};
GpuDetails readGpuDetails(const SysFs& fs, const GpuInfo& gpu);
// Whether an hwmon chip is that of graphics built into an AMD processor.
// What they give as their power is the whole chip's, and anyone may read it.
bool measuresWholeChip(const SysFs& fs, const std::string& hwmonPath);

// One round of live readings; NaN / 0 / -1 where the driver does not say.
struct GpuSample {
  double load = kNaN;     // %, graphics engine busy
  double memLoad = kNaN;  // %, memory controller busy
  double coreMhz = kNaN, memMhz = kNaN;
  double temp = kNaN;     // °C, edge / GPU
  double hotspot = kNaN;  // °C, junction
  double memTemp = kNaN;  // °C, memory
  double power = kNaN;    // W
  double powerLimit = kNaN;
  double fanRpm = kNaN;
  double fanPercent = kNaN;
  double encoder = kNaN, decoder = kNaN;  // video engines, %
  double video = kNaN;                    // %, one engine for both (Intel)
  // The load is what the user's own programs take, the others not being
  // readable (DrmUsage.h).
  bool ownPrograms = false;
  uint64_t vramUsed = 0, vramTotal = 0;  // bytes, 0 unknown
  PcieLink link;                         // current: drops while idle to save power
  int pstate = -1;                       // NVIDIA performance state, P0 (fastest) .. P15
  uint64_t throttle = 0;                 // NVIDIA clock limit reasons (bit set), see throttleReasons()
  bool hasThrottle = false;
  bool asleep = false;  // powered off by the kernel: nothing was read (GpuSleep.h)
};

// Live readings from sysfs. Keeps the previous energy counter to turn it
// into watts (i915 / xe report energy only).
class GpuSysfsSampler {
 public:
  GpuSample sample(const SysFs& fs, const GpuDetails& gpu, double nowSeconds);

 private:
  double lastEnergyJ_ = -1, lastTime_ = 0;
};

// "2581" from an amdgpu pp_dpm_* table: the active ("*") level's MHz, or
// the highest level's with `highest`. NaN when not parseable.
double parseDpmTable(const std::string& text, bool highest = false);

// NVIDIA clock limit reasons as short English keys, for the UI to translate:
// "idle", "power cap", "thermal", ...
std::vector<std::string> throttleReasons(uint64_t mask);

// NVML, the NVIDIA management library, opened with dlopen on first use.
class Nvml {
 public:
  enum class Status {
    NotTried,
    NoLibrary,        // libnvidia-ml.so.1 not installed
    NoDriver,         // library present, kernel driver not loaded
    VersionMismatch,  // driver updated, the running module is the old one: reboot
    NoPermission,
    Failed,
    Ready
  };
  Nvml();
  ~Nvml();
  Nvml(const Nvml&) = delete;
  Nvml& operator=(const Nvml&) = delete;

  // Loads and initialises once; later calls return the same status.
  Status init();
  Status status() const { return status_; }
  // Closes the connection to the driver: an open one can keep a card that
  // is not in use from powering down. The next reading opens it again.
  void release();
  std::string driverVersion();
  // Readings of the GPU at PCI address `slot` ("0000:08:00.0"), with its
  // static facts cached. nullopt when NVML is not ready or does not know it.
  std::optional<GpuSample> sample(const std::string& slot);
  struct Static {
    std::string name, vbios;
    uint64_t vramTotal = 0;
    double maxCoreMhz = 0, maxMemMhz = 0;
    double defaultPowerLimit = 0;
    PcieLink linkMax;
  };
  std::optional<Static> info(const std::string& slot);

 private:
  struct Api;
  std::unique_ptr<Api> api_;
  Status status_ = Status::NotTried;
};

}  // namespace lhw
