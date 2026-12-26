#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "Devices.h"

// Drive health. The bytes come from the drive itself through the helper
// (root only): the NVMe "SMART / Health Information" log page, or the ATA
// SMART data and threshold sectors. Decoding them is done here, unprivileged.
namespace lhw {

// NVMe log page 02h (512 bytes). Counters are as the drive keeps them;
// the helpers below turn them into bytes and the like.
struct NvmeHealth {
  uint8_t criticalWarning = 0;  // bit 0 spare, 1 temperature, 2 reliability, 3 read-only, 4 backup, 5 PMR
  double temperature = kNaN;    // composite, °C
  int availableSpare = 0;       // %
  int spareThreshold = 0;       // %
  int percentUsed = 0;          // of the rated endurance, may exceed 100
  double dataUnitsRead = 0, dataUnitsWritten = 0;  // units of 512 000 bytes
  double hostReads = 0, hostWrites = 0;            // commands
  double busyMinutes = 0;
  double powerCycles = 0, powerOnHours = 0, unsafeShutdowns = 0;
  double mediaErrors = 0, errorLogEntries = 0;
  uint32_t warningTempMinutes = 0, criticalTempMinutes = 0;
  std::vector<double> sensors;  // temperature sensors 1..8 the drive implements, °C
  double bytesRead() const { return dataUnitsRead * 512000.0; }
  double bytesWritten() const { return dataUnitsWritten * 512000.0; }
};
std::optional<NvmeHealth> parseNvmeHealth(const std::vector<uint8_t>& page);

struct AtaAttribute {
  int id = 0;
  uint16_t flags = 0;
  int value = 0, worst = 0, threshold = 0;
  uint64_t raw = 0;  // 48 bits
  bool prefail() const { return (flags & 1U) != 0; }
  // The normalised value is at or below its threshold now / was once.
  bool failingNow() const { return threshold > 0 && threshold < 0xfe && value <= threshold; }
  bool failedInPast() const { return threshold > 0 && threshold < 0xfe && worst <= threshold; }
};
struct AtaSmart {
  std::vector<AtaAttribute> attributes;
  int selfTestStatus = 0;     // high nibble of byte 363: 0 passed / never run, 15 running, else a failure
  int selfTestRemaining = 0;  // % left while running
  bool checksumOk = true;
};
// `data` is the SMART READ DATA sector, `thresholds` the READ THRESHOLDS one
// (may be empty: thresholds stay 0).
std::optional<AtaSmart> parseAtaSmart(const std::vector<uint8_t>& data, const std::vector<uint8_t>& thresholds);
// Common name of an attribute ("Reallocated sectors"), "" for vendor-specific ones.
std::string ataAttributeName(int id);
// The raw value as the drive means it: temperatures in °C (low byte), hours
// without the minutes some drives pack in the high bytes.
uint64_t ataRawValue(const AtaAttribute& a);

// What the UI shows first: a verdict and the few numbers people look for.
struct DriveHealth {
  enum class Level { Unknown, Good, Warning, Bad };
  Level level = Level::Unknown;
  // English keys: "spare low", "temperature", "reliability", "read only",
  // "backup failed", "persistent memory", "media errors", "endurance used", "failing attribute",
  // "failed in the past", "reallocated sectors", "pending sectors",
  // "uncorrectable sectors", "self-test failed".
  std::vector<std::string> reasons;
  double wearPercent = kNaN;  // share of the rated endurance used
  double powerOnHours = kNaN;
  double temperature = kNaN;
  double powerCycles = kNaN;
  double unsafeShutdowns = kNaN;
  double bytesRead = kNaN, bytesWritten = kNaN;
};
DriveHealth summarize(const NvmeHealth& h);
// `solidState`: wear indicators only make sense on SSDs.
DriveHealth summarize(const AtaSmart& s, bool solidState);

// The ATA "count" register an ATA PASS-THROUGH command returned in its
// sense data (descriptor or fixed format); nullopt when it is not there.
// CHECK POWER MODE answers in it: 0x00 standby, 0x80 idle, 0xff active.
std::optional<int> ataSenseCount(const std::vector<uint8_t>& sense);

// Hex of a byte block for the helper protocol, and back (nullopt on junk).
std::string toHex(const std::vector<uint8_t>& bytes);
std::optional<std::vector<uint8_t>> fromHex(const std::string& hex);

}  // namespace lhw
