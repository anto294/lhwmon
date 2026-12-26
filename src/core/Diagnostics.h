#pragma once

#include <string>
#include <vector>

#include "Gpu.h"
#include "SysFs.h"

// "Why is this sensor missing?": looks for the usual reasons a machine
// shows fewer sensors than it has, without root, and says how to fix each
// one. Everything comes from /sys, /proc and the kernel's module lists:
//
//  - the CPU temperature driver (k10temp, coretemp) is not loaded;
//  - a desktop board shows no Super I/O chip: its driver is not loaded, or
//    it is loaded and found nothing, usually because the firmware's ACPI
//    tables claim the chip's ports (an ACPI resource conflict);
//  - SATA drives are present but drivetemp is not loaded;
//  - the CPU energy counters (RAPL) are root-only;
//  - an NVIDIA card has no NVML, the driver was updated and needs a
//    reboot, or it runs on nouveau;
//  - the fan of a recent Radeon can only be set along a curve, which its
//    driver takes with the overdrive option alone.
//
// The UI turns the codes into sentences; commands are shell lines the user
// can copy, never run by lhwmon.
namespace lhw {

enum class DiagArea { CpuTemperature, Motherboard, Drives, CpuPower, Nvidia, AmdFan };
enum class DiagState {
  NotApplicable,  // nothing of this kind in the machine
  Ok,
  Info,    // works with limits, or there is nothing to fix
  Problem  // sensors are missing and the fix is known
};

struct Diagnosis {
  DiagArea area = DiagArea::CpuTemperature;
  DiagState state = DiagState::NotApplicable;
  // What was found, for the UI's text:
  //  ok, cpu-no-driver, cpu-unsupported,
  //  superio-no-driver, superio-not-found, superio-unknown,
  //  drivetemp-not-loaded, drivetemp-no-sensor, drivetemp-unavailable,
  //  rapl-root-only, rapl-helper, rapl-graphics,
  //  nvidia-no-library, nvidia-reboot, nvidia-no-driver, nvidia-permission, nvidia-failed, nvidia-nouveau,
  //  amd-overdrive-off, amd-no-curve
  std::string code = "ok";
  std::string module;                 // the driver it is about: "k10temp", "nct6775", "it87", ...
  std::vector<std::string> subjects;  // what it applies to: drives ("sda Samsung SSD 870"), drivers in use
  std::vector<std::string> commands;  // shell lines that fix it, to copy
  bool acpiLax = false;               // acpi_enforce_resources=lax is already on the command line
  std::string option;                 // what to add to the kernel command line
};

struct DiagnosticsInput {
  Nvml::Status nvml = Nvml::Status::NotTried;
  bool elevated = false;  // lhwmon-helper is running: root-only counters are read through it
};

// One diagnosis per area, in DiagArea order.
std::vector<Diagnosis> diagnose(const SysFs& fs, const DiagnosticsInput& input);

// True when the kernel running now can load `module` (a .ko under
// /lib/modules/<release>, or built in). Also true when the module lists
// cannot be read, so a fix is never hidden on a guess.
bool moduleAvailable(const SysFs& fs, const std::string& module);
// True when `module` is loaded (or built in): /sys/module/<module>.
bool moduleLoaded(const SysFs& fs, const std::string& module);

// The Super I/O driver that usually fits a board maker: "it87" for
// Gigabyte, "nct6775" for ASUS, MSI, ASRock and Biostar; "" otherwise.
std::string superIoDriverFor(const std::string& boardVendor);

// The command that installs NVML on a distribution (os-release ID and
// ID_LIKE), for the running driver version; "" when not known.
std::string nvmlInstallCommand(const std::string& osId, const std::string& osIdLike, const std::string& driverVersion);

}  // namespace lhw
