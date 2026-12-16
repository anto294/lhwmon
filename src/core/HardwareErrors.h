#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace lhw {

class SysFs;

// Errors the hardware itself noticed and the kernel counts since boot:
// machine checks (processor, caches, bus), ECC memory and PCI Express
// links. They can go up well before a calculation comes out wrong, so the
// stability test watches them. Readable by any user; a machine without a
// counter simply reads 0.
struct HardwareErrors {
  uint64_t machineChecks = 0;      // exceptions and deferred errors, all processors
  uint64_t memoryCorrected = 0;    // ECC memory: put right on the fly
  uint64_t memoryUncorrected = 0;  // ECC memory: data lost
  struct Link {
    uint64_t corrected = 0;    // sent again, no harm but for the speed
    uint64_t uncorrected = 0;  // fatal and non-fatal ones
  };
  std::map<std::string, Link> links;  // PCI address -> its AER counters, only those above 0
};

HardwareErrors readHardwareErrors(const SysFs& fs);

// What went up from `before` to `now`.
struct HardwareErrorEvent {
  enum class Kind { MachineCheck, MemoryCorrected, MemoryUncorrected, LinkCorrected, LinkUncorrected };
  Kind kind = Kind::MachineCheck;
  uint64_t count = 0;
  std::string device;  // links: the PCI address
  // Corrected ones are a warning; the others mean wrong or lost data.
  bool serious() const { return kind != Kind::MemoryCorrected && kind != Kind::LinkCorrected; }
};
std::vector<HardwareErrorEvent> hardwareErrorsSince(const HardwareErrors& before, const HardwareErrors& now);

// The sum of the per-processor counters of line `name` ("MCE") in the text
// of /proc/interrupts; 0 without such a line.
uint64_t interruptCount(const std::string& interrupts, const std::string& name);

}  // namespace lhw
