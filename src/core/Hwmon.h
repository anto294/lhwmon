#pragma once

#include <optional>
#include <string>
#include <vector>

#include "SysFs.h"

namespace lhw {

// Kinds of hwmon channel (Documentation/hwmon/sysfs-interface.rst), each
// read back already scaled to the unit given by unitOf().
enum class SensorKind { Temperature, Fan, Voltage, Current, Power, Energy, Humidity, Pwm, Frequency };

// "°C", "RPM", "V", "A", "W", "J", "%RH", "%", "MHz".
const char* unitOf(SensorKind kind);

// What the chip measures, for grouping and picking an icon in the UI.
enum class ChipClass { Cpu, Gpu, Storage, Memory, Motherboard, Network, Battery, Other };

struct Sensor {
  // Stable across reboots (hwmonN numbering is not): "<chip id>/<attr>".
  std::string id;
  std::string attr;   // "temp1", "fan2", "in0", ...
  std::string label;  // tempN_label, or a generated "Temperature 1"
  bool hasLabel = false;
  SensorKind kind = SensorKind::Temperature;
  std::string inputPath;  // absolute (pre-root) path of the *_input file
  // Limits from the driver, in the same unit as the value (nullopt = none).
  std::optional<double> min, max, crit;
  // From the board profile (BoardProfiles.h): reading = raw * factor + shift.
  double factor = 1.0, shift = 0.0;
  bool ignoredByProfile = false;  // not wired on this board: shown like an unused channel
  bool hasEnable = false;         // Pwm: an automatic / manual switch of its own (pwmN_enable)
  bool readOnly = false;          // Pwm: the driver shows it and takes no other value
  bool cardCurve = false;         // Pwm: a graphics card that takes a fan curve (CardCurve of FanControl.h)
  bool hasFault = false;          // Temperature, Humidity: the chip tells when the probe is broken (tempN_fault)
};

struct Chip {
  // Stable id: driver name plus the device it hangs off ("nvme@0000:01:00.0").
  std::string id;
  std::string name;         // hwmonN/name ("k10temp", "nct6798", ...)
  std::string hwmonPath;    // "/sys/class/hwmon/hwmon3"
  std::string devicePath;   // canonical device dir, "" for virtual chips
  std::string displayName;  // human name ("NVMe CT500P2SSD8", "AMD CPU", ...)
  ChipClass chipClass = ChipClass::Other;
  std::string profile;  // board profile its labels come from ("Asus/PRIME-Z370-A.conf"), "" none
  std::vector<Sensor> sensors;
};

// Every /sys/class/hwmon chip with at least one readable channel, with the
// board profile of the motherboard (DMI) applied to its Super I/O chips.
std::vector<Chip> discoverHwmon(const SysFs& fs);

// Current value of a channel, scaled (°C, V, W, ...). nullopt when the driver
// fails the read (sleeping disk, unplugged probe, permission, ...) or says
// that the probe is broken: what it reads then means nothing.
std::optional<double> readSensor(const SysFs& fs, const Sensor& sensor);

// Converts a raw sysfs integer to the channel's unit.
double scaleRaw(SensorKind kind, long long raw);

// False for readings that are physically implausible and mean "nothing
// connected" on Super I/O chips: temperatures outside -40..125 °C or exactly
// 0, a fan at 0 RPM, a voltage of exactly 0. Used to hide unused channels
// at startup (the UI can show them again).
bool looksConnected(SensorKind kind, double value);

// "Nuvoton NCT6798" for the hwmon name of a Super I/O chip ("nct6798",
// "it8686", "f71882fg", ...), "" for anything else.
std::string superIoModel(const std::string& name);

// The chip+sensor best describing the CPU package temperature (k10temp Tdie
// / Tctl, coretemp "Package id 0", zenpower, ...). nullopt if none.
struct SensorRef {
  size_t chip = 0;
  size_t sensor = 0;
};
std::optional<SensorRef> findCpuTemperature(const std::vector<Chip>& chips);

}  // namespace lhw
