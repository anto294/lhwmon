#pragma once

#include <functional>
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

// "s2idle [deep]" -> selected "deep", options {"s2idle", "deep"}.
struct Choices {
  std::string selected;
  std::vector<std::string> options;
};
Choices parseChoices(const std::string& text);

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
  // How it is charged, where that can be chosen: "Standard", "Long_Life", ...
  // Where one of them is "Custom" (Dell), the limits count with that alone.
  Choices chargeTypes;
  std::string chargeBehaviour;  // "auto", "inhibit-charge", "force-discharge"
  std::string health;           // "Good", "Overheat", "Dead", ...
  double temperature = kNaN;    // °C
  std::string usbType;          // USB adapters: "C", "PD", "PD_PPS", ...
  double maxPowerW = kNaN;      // adapters: voltage_max × current_max

  bool isBattery() const { return type == "Battery"; }
  bool isUps() const { return type == "UPS"; }
  bool isAdapter() const { return type == "Mains" || type == "USB" || type == "Wireless"; }
  // A mouse, keyboard, headset or game pad battery rather than the computer's.
  bool isPeripheral() const { return scope == "Device"; }
  bool offersChargeType(const std::string& name) const;
  // The battery is kept below full: its limits are in use, and say so.
  bool chargeLimited() const;
  // There is something to choose about its charge: see ChargePlan.
  bool chargeSettable() const;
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

// How a battery is to be charged. What is left out stays as it is.
struct ChargePlan {
  std::string type;          // one of its chargeTypes; "" left out
  int start = -1, end = -1;  // %, -1 left out
  bool operator==(const ChargePlan& o) const { return type == o.type && start == o.start && end == o.end; }
};
// "Custom 75 80", "- - 80": "-" for what is left out. Parsing takes nothing
// but the name of a type, a start below its end, and percentages.
std::string formatChargePlan(const ChargePlan& plan);
std::optional<ChargePlan> parseChargePlan(const std::string& text);

// "BAT0", "macsmc-battery": what the kernel may call a battery; never a path.
bool validSupplyName(const std::string& name);

// The limits of a battery, as its driver takes them.
struct ChargeLimitFiles {
  std::function<int(bool end)> read;  // %, -1 none
  std::function<bool(bool end, int percent, std::string* error)> write;
};
// Sets the limits asked for. Every driver has rules of its own: each limit is
// checked against the other as it is at that moment (ThinkPad), moved away
// from it (Dell), or both are one (MSI); some round, or take two values only.
// False, with all as it was, where one is refused.
bool setChargeLimits(const ChargeLimitFiles& files, int start, int end, std::string* error);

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
