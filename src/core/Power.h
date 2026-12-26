#pragma once

#include <optional>
#include <string>
#include <vector>

#include "CpuDetails.h"
#include "Devices.h"
#include "SysFs.h"

// Batteries, power adapters and UPS units the kernel knows about
// (/sys/class/power_supply), and the power-saving settings in effect:
// platform profile, CPU frequency governor and energy preference, sleep
// mode, PCIe, USB and audio power saving. Everything here is readable
// without root.
namespace lhw {

struct PowerSupply {
  std::string name;   // "BAT0", "AC", "ucsi-source-psy-USBC000:001", "hidpp_battery_0"
  std::string type;   // "Battery", "Mains", "UPS", "USB", "Wireless"
  std::string scope;  // "System", "Device" (a mouse or a headset), "" unknown
  std::string manufacturer, model, serial, technology;
  bool present = true;
  int online = -1;            // adapters: 1 plugged in, 0 not, -1 unknown
  std::string status;         // "Charging", "Discharging", "Full", "Not charging", "Unknown"
  double capacity = kNaN;     // % charged
  std::string capacityLevel;  // "Normal", "Low", "Critical", "Full": devices without a percentage
  // Energy in Wh; from charge (Ah) times the design voltage when the
  // battery reports charge instead of energy.
  double energyNow = kNaN, energyFull = kNaN, energyDesign = kNaN;
  double powerW = kNaN;  // charge or discharge rate, always positive
  double voltage = kNaN, voltageDesign = kNaN;
  int cycles = -1;                               // charge cycles, -1 unknown
  double timeToEmpty = kNaN, timeToFull = kNaN;  // seconds, as the kernel reports them
  int chargeStart = -1, chargeEnd = -1;          // charge limits, %
  std::string chargeBehaviour;                   // "auto", "inhibit-charge", "force-discharge"
  std::string health;                            // "Good", "Overheat", "Dead", ...
  double temperature = kNaN;                     // °C
  std::string usbType;                           // USB adapters: "C", "PD", "PD_PPS", ...
  double maxPowerW = kNaN;                       // adapters: voltage_max × current_max

  bool isBattery() const { return type == "Battery"; }
  bool isUps() const { return type == "UPS"; }
  bool isAdapter() const { return type == "Mains" || type == "USB" || type == "Wireless"; }
  // A mouse, keyboard, headset or game pad battery rather than the computer's.
  bool isPeripheral() const { return scope == "Device"; }
  // The battery's own wear: how much of its design capacity it has lost, %.
  double wearPercent() const;
  bool charging() const { return status == "Charging"; }
  bool discharging() const { return status == "Discharging"; }
  // Seconds until empty (discharging) or full (charging): the kernel's own
  // figure, or worked out from energy and rate. NaN when unknown.
  double remainingSeconds() const;
};

PowerSupply readPowerSupply(const SysFs& fs, const std::string& name);
// Every power supply, system ones first (batteries, then adapters), then
// peripherals; absent batteries (an empty second bay) are left out.
std::vector<PowerSupply> readPowerSupplies(const SysFs& fs);

// The computer's own batteries as one: some laptops have two (one built in,
// one that can be taken out) and drain them one after the other, so that
// either may be resting while the other works. Charge, energy and power are
// their sum; nullopt when there is none.
std::optional<PowerSupply> computerBattery(const std::vector<PowerSupply>& supplies);

// "s2idle [deep]" -> selected "deep", options {"s2idle", "deep"}.
struct Choices {
  std::string selected;
  std::vector<std::string> options;
};
Choices parseChoices(const std::string& text);

struct PowerSettings {
  Choices platformProfile;               // "low-power", "balanced", "performance": the firmware's power mode
  CpuPower cpu;                          // frequency driver, governor, energy preference, boost (live: a power
                                         // profile daemon changes them)
  Choices sleepMode;                     // /sys/power/mem_sleep: "s2idle" (modern standby) or "deep" (S3)
  std::vector<std::string> sleepStates;  // /sys/power/state: "freeze", "mem", "disk"
  Choices hibernateMode;                 // /sys/power/disk
  bool hibernateResume = false;          // a resume device is set, so hibernation can come back
  Choices aspmPolicy;                    // PCIe link power saving: "default", "powersave", ...
  std::optional<int> usbAutosuspend;     // seconds before an idle USB device sleeps, -1 never
  std::optional<int> audioPowerSave;     // seconds before an idle sound card sleeps, 0 never
};
PowerSettings readPowerSettings(const SysFs& fs);

}  // namespace lhw
