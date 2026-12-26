#include <algorithm>
#include <functional>

#include "Power.h"
#include "TestSupport.h"

using namespace lhw;

TEST(power_choices) {
  auto c = parseChoices("s2idle [deep]");
  CHECK_EQ(c.selected, std::string("deep"));
  CHECK_EQ(c.options.size(), size_t(2));
  CHECK_EQ(c.options[0], std::string("s2idle"));
  CHECK_EQ(c.options[1], std::string("deep"));
  c = parseChoices("low-power balanced performance");
  CHECK(c.selected.empty());
  CHECK_EQ(c.options.size(), size_t(3));
  CHECK(parseChoices("").options.empty());
}

TEST(power_two_batteries_as_one) {
  const auto battery = [](const char* name, const char* status, double now, double full, double watts) {
    PowerSupply p;
    p.name = name;
    p.type = "Battery";
    p.status = status;
    p.energyNow = now;
    p.energyFull = full;
    p.energyDesign = full + 2;
    p.powerW = watts;
    p.capacity = 100 * now / full;
    return p;
  };
  // The one that can be taken out works, the built-in one rests.
  const PowerSupply inside = battery("BAT0", "Not charging", 20, 24, 0);
  const PowerSupply outside = battery("BAT1", "Discharging", 10, 48, 12);
  PowerSupply mouse = battery("hidpp_battery_0", "Discharging", 1, 1, 0.1);
  mouse.scope = "Device";
  PowerSupply adapter;
  adapter.type = "Mains";
  adapter.online = 0;
  auto all = computerBattery({inside, outside, adapter, mouse});
  CHECK(all.has_value());
  CHECK(all->discharging());
  CHECK_NEAR(all->powerW, 12, 1e-9);
  CHECK_NEAR(all->energyNow, 30, 1e-9);
  CHECK_NEAR(all->capacity, 100 * 30 / 72.0, 1e-9);
  CHECK_NEAR(all->remainingSeconds(), 30 / 12.0 * 3600, 1e-6);
  // Charging, one full already; then both.
  all = computerBattery({battery("BAT0", "Full", 24, 24, 0), battery("BAT1", "Charging", 28, 48, 20)});
  CHECK(all->charging());
  CHECK_NEAR(all->remainingSeconds(), 3600, 1e-6);
  all = computerBattery({battery("BAT0", "Full", 24, 24, 0), battery("BAT1", "Full", 48, 48, 0)});
  CHECK_EQ(all->status, std::string("Full"));
  CHECK_NEAR(all->capacity, 100, 1e-9);
  // Without energies the charges are averaged, and no time is made up.
  PowerSupply a = battery("BAT0", "Discharging", 1, 1, 5), b = a;
  a.energyNow = a.energyFull = kNaN;
  a.capacity = 40;
  b.capacity = 80;
  all = computerBattery({a, b});
  CHECK_NEAR(all->capacity, 60, 1e-9);
  CHECK_NEAR(all->powerW, 10, 1e-9);
  CHECK(!std::isfinite(all->remainingSeconds()));
  // One battery is itself, untouched; none is none.
  a.timeToEmpty = 1234;
  CHECK_NEAR(computerBattery({mouse, a})->remainingSeconds(), 1234, 1e-9);
  CHECK(!computerBattery({mouse, adapter}).has_value());
}

TEST(power_energy_battery) {
  test::FakeRoot r;
  const std::string d = "/sys/class/power_supply/BAT0/";
  r.put(d + "type", "Battery");
  r.put(d + "present", "1");
  r.put(d + "status", "Discharging");
  r.put(d + "capacity", "80");
  r.put(d + "energy_now", "40000000");
  r.put(d + "energy_full", "50000000");
  r.put(d + "energy_full_design", "57000000");
  r.put(d + "power_now", "10000000");
  r.put(d + "voltage_now", "11800000");
  r.put(d + "cycle_count", "312");
  r.put(d + "technology", "Li-ion");
  r.put(d + "model_name", "5B10W13930");
  r.put(d + "charge_control_end_threshold", "80");
  r.put(d + "charge_behaviour", "[auto] inhibit-charge force-discharge");
  r.put("/sys/class/power_supply/AC/type", "Mains");
  r.put("/sys/class/power_supply/AC/online", "0");
  // An empty second bay is left out.
  r.put("/sys/class/power_supply/BAT1/type", "Battery");
  r.put("/sys/class/power_supply/BAT1/present", "0");
  // A mouse goes last.
  r.put("/sys/class/power_supply/hidpp_battery_0/type", "Battery");
  r.put("/sys/class/power_supply/hidpp_battery_0/scope", "Device");
  r.put("/sys/class/power_supply/hidpp_battery_0/capacity_level", "Normal");
  r.put("/sys/class/power_supply/hidpp_battery_0/status", "Discharging");
  r.put("/sys/class/power_supply/hidpp_battery_0/model_name", "MX Master 3");

  auto list = readPowerSupplies(SysFs(r.root()));
  CHECK_EQ(list.size(), size_t(3));
  CHECK_EQ(list[0].name, std::string("BAT0"));
  CHECK_EQ(list[1].name, std::string("AC"));
  CHECK_EQ(list[2].name, std::string("hidpp_battery_0"));

  const PowerSupply& b = list[0];
  CHECK(b.isBattery());
  CHECK(!b.isPeripheral());
  CHECK(b.discharging());
  CHECK_NEAR(b.capacity, 80, 1e-9);
  CHECK_NEAR(b.energyNow, 40, 1e-9);
  CHECK_NEAR(b.energyFull, 50, 1e-9);
  CHECK_NEAR(b.wearPercent(), 100.0 * (1 - 50.0 / 57.0), 1e-9);
  CHECK_NEAR(b.powerW, 10, 1e-9);
  CHECK_NEAR(b.remainingSeconds(), 4 * 3600, 1e-6);  // 40 Wh at 10 W
  CHECK_EQ(b.cycles, 312);
  CHECK_EQ(b.chargeEnd, 80);
  CHECK_EQ(b.chargeStart, -1);
  CHECK_EQ(b.chargeBehaviour, std::string("auto"));

  CHECK(list[1].isAdapter());
  CHECK_EQ(list[1].online, 0);

  const PowerSupply& m = list[2];
  CHECK(m.isPeripheral());
  CHECK(std::isnan(m.capacity));
  CHECK_EQ(m.capacityLevel, std::string("Normal"));
  CHECK_EQ(m.model, std::string("MX Master 3"));
}

TEST(power_charge_plan) {
  CHECK_EQ(formatChargePlan({"Custom", 75, 80}), std::string("Custom 75 80"));
  CHECK_EQ(formatChargePlan({"", -1, 80}), std::string("- - 80"));
  CHECK_EQ(formatChargePlan({"Long_Life", -1, -1}), std::string("Long_Life - -"));
  for (const char* text : {"Custom 75 80", "- - 80", "Long_Life - -", "- 0 100", "- - -"}) {
    const auto plan = parseChargePlan(text);
    CHECK(plan.has_value());
    CHECK_EQ(formatChargePlan(*plan), std::string(text));
  }
  for (const char* bad :
       {"", "- 80", "- 75 80 85", "- 80 75", "- 80 80", "- - 0", "- - 101", "- - 1000", "- -1 80", "- +5 80",
        "- 0x5 80", "../type - -", "Long Life - -", "[Custom] - -", "ABCDEFGHIJKLMNOPQRSTU - -"})
    CHECK(!parseChargePlan(bad).has_value());

  for (const char* good :
       {"BAT0", "macsmc-battery", "qcom-battmgr-bat", "sbs-5-000b", "hid-0018:04F3:2A1C.0001-battery"})
    CHECK(validSupplyName(good));
  for (const char* bad : {"", ".", "..", "../BAT0", "BAT0/device", "-BAT0", "BAT 0", "BAT0\n"})
    CHECK(!validSupplyName(bad));
  CHECK(!validSupplyName(std::string(65, 'a')));
}

namespace {

// The two limits of a battery behind the rules of one maker's driver.
struct Limits {
  int start, end;
  std::function<bool(Limits&, bool end, int percent)> rule;
  std::string error;
  bool set(int newStart, int newEnd) {
    const ChargeLimitFiles files{[this](bool e) { return e ? end : start; },
                                 [this](bool e, int percent, std::string* why) {
                                   if (rule(*this, e, percent)) return true;
                                   if (why) *why = "refused";
                                   return false;
                                 }};
    return setChargeLimits(files, newStart, newEnd, &error);
  }
  bool are(int s, int e) const { return start == s && end == e; }
};

}  // namespace

TEST(power_charge_limits_by_every_rule) {
  // Refuses a start above the end, and an end below the start (ThinkPad).
  const auto thinkpad = [](Limits& l, bool end, int percent) {
    if (end ? percent < 1 || percent > 100 || percent < l.start : percent > 99 || percent > l.end) return false;
    (end ? l.end : l.start) = percent;
    return true;
  };
  // Moves one five points away from the other, whatever was asked (Dell).
  const auto dell = [](Limits& l, bool end, int percent) {
    if (end)
      l.end = std::max(std::clamp(percent, 55, 100), l.start + 5);
    else
      l.start = std::min(std::clamp(percent, 50, 95), l.end - 5);
    return true;
  };
  for (const auto& [from, to] :
       std::vector<std::pair<std::pair<int, int>, std::pair<int, int>>>{{{0, 100}, {75, 80}},
                                                                        {{75, 80}, {0, 100}},
                                                                        {{40, 50}, {75, 80}},
                                                                        {{75, 80}, {40, 50}},
                                                                        {{60, 80}, {78, 85}},
                                                                        {{79, 80}, {76, 78}},
                                                                        {{75, 80}, {75, 80}},
                                                                        {{95, 100}, {55, 60}},
                                                                        {{55, 60}, {95, 100}}}) {
    Limits l{from.first, from.second, thinkpad, {}};
    CHECK(l.set(to.first, to.second));
    CHECK(l.are(to.first, to.second));
    if (from.first < 50 || to.first < 50 || from.second - from.first < 5 || to.second - to.first < 5) continue;
    l = {from.first, from.second, dell, {}};
    CHECK(l.set(to.first, to.second));
    CHECK(l.are(to.first, to.second));
  }
  // One limit, the other ten points below (MSI): the end is what was asked.
  const auto msi = [](Limits& l, bool end, int percent) {
    l.end = end ? percent : percent + 10;
    l.start = l.end - 10;
    return true;
  };
  Limits l{90, 100, msi, {}};
  CHECK(l.set(75, 80));
  CHECK(l.are(70, 80));
  CHECK(l.set(85, 90));
  CHECK(l.are(80, 90));
  CHECK(l.set(0, 100));
  CHECK(l.are(90, 100));
  // Two values only and no start (LG), or rounded to them (Toshiba).
  const auto lg = [](Limits& l, bool, int percent) {
    if (percent != 80 && percent != 100) return false;
    l.end = percent;
    return true;
  };
  l = {-1, 100, lg, {}};
  CHECK(!l.set(-1, 85));
  CHECK_EQ(l.error, std::string("refused"));
  CHECK(l.are(-1, 100));
  CHECK(l.set(-1, 80));
  CHECK(l.are(-1, 80));
  l = {-1,
       100,
       [](Limits& t, bool, int percent) {
         t.end = percent < 90 ? 80 : 100;
         return true;
       },
       {}};
  CHECK(l.set(-1, 85));
  CHECK(l.are(-1, 80));
  // The end refused: the start goes back to where it was.
  l = {40,
       100,
       [&](Limits& t, bool end, int percent) { return !(end && percent == 85) && thinkpad(t, end, percent); },
       {}};
  CHECK(!l.set(75, 85));
  CHECK(l.are(40, 100));
}

TEST(power_charge_profiles) {
  test::FakeRoot r;
  const std::string d = "/sys/class/power_supply/BAT0/";
  r.put(d + "type", "Battery");
  r.put(d + "charge_types", "Trickle Fast Standard [Adaptive] Custom");
  r.put(d + "charge_control_start_threshold", "75");
  r.put(d + "charge_control_end_threshold", "80");
  const SysFs fs(r.root());
  PowerSupply b = readPowerSupply(fs, "BAT0");
  CHECK_EQ(b.chargeTypes.selected, std::string("Adaptive"));
  CHECK_EQ(b.chargeTypes.options.size(), size_t(5));
  CHECK(b.offersChargeType("Custom") && !b.offersChargeType("Long_Life"));
  // Its limits count with "Custom" alone.
  CHECK(!b.chargeLimited());
  CHECK(b.chargeSettable());
  r.put(d + "charge_types", "Trickle Fast Standard Adaptive [Custom]");
  CHECK(readPowerSupply(fs, "BAT0").chargeLimited());
  // Limits without any type; types without any limit; neither.
  std::filesystem::remove(r.root() + d + "charge_types");
  b = readPowerSupply(fs, "BAT0");
  CHECK(b.chargeLimited() && b.chargeSettable());
  b.chargeEnd = 100;
  CHECK(!b.chargeLimited() && b.chargeSettable());
  b.chargeEnd = -1;
  CHECK(!b.chargeLimited() && !b.chargeSettable());
  b.chargeTypes = parseChoices("[Standard] Long_Life");
  CHECK(!b.chargeLimited() && b.chargeSettable());
  b.scope = "Device";
  CHECK(!b.chargeSettable());
}

TEST(power_charge_battery) {
  // Charge-based (µAh) with a negative current while charging the other way
  // round: some firmware signs it.
  test::FakeRoot r;
  const std::string d = "/sys/class/power_supply/BAT1/";
  r.put(d + "type", "Battery");
  r.put(d + "status", "Charging");
  r.put(d + "charge_now", "2000000");
  r.put(d + "charge_full", "4000000");
  r.put(d + "charge_full_design", "5000000");
  r.put(d + "voltage_min_design", "10000000");
  r.put(d + "voltage_now", "12000000");
  r.put(d + "current_now", "-1500000");
  r.put(d + "time_to_full_now", "3600");
  auto b = readPowerSupply(SysFs(r.root()), "BAT1");
  CHECK_NEAR(b.energyNow, 20, 1e-9);  // 2 Ah × 10 V design
  CHECK_NEAR(b.energyFull, 40, 1e-9);
  CHECK_NEAR(b.energyDesign, 50, 1e-9);
  CHECK_NEAR(b.capacity, 50, 1e-9);  // worked out: no capacity file
  CHECK_NEAR(b.wearPercent(), 20, 1e-9);
  CHECK_NEAR(b.powerW, 18, 1e-9);                // 1.5 A × 12 V
  CHECK_NEAR(b.remainingSeconds(), 3600, 1e-9);  // the kernel's own figure wins
}

TEST(power_design_voltage_of_zero) {
  test::FakeRoot r;
  const std::string d = "/sys/class/power_supply/BAT0/";
  r.put(d + "type", "Battery");
  r.put(d + "charge_now", "2000000");
  r.put(d + "charge_full", "4000000");
  r.put(d + "voltage_min_design", "0");
  r.put(d + "voltage_now", "12000000");
  const auto b = readPowerSupply(SysFs(r.root()), "BAT0");
  CHECK_NEAR(b.energyNow, 24, 1e-9);  // the voltage now, for want of the design one
  CHECK_NEAR(b.energyFull, 48, 1e-9);
}

TEST(power_idle_battery_and_usb_adapter) {
  test::FakeRoot r;
  const std::string d = "/sys/class/power_supply/BAT0/";
  r.put(d + "type", "Battery");
  r.put(d + "status", "Not charging");
  r.put(d + "power_now", "0");
  r.put(d + "capacity", "80");
  const std::string u = "/sys/class/power_supply/ucsi-source-psy-USBC000:001/";
  r.put(u + "type", "USB");
  r.put(u + "online", "1");
  r.put(u + "usb_type", "C [PD] PD_PPS");
  r.put(u + "voltage_max", "20000000");
  r.put(u + "current_max", "3250000");
  const SysFs fs(r.root());
  auto b = readPowerSupply(fs, "BAT0");
  CHECK(std::isnan(b.powerW));
  CHECK(std::isnan(b.remainingSeconds()));
  auto a = readPowerSupply(fs, "ucsi-source-psy-USBC000:001");
  CHECK(a.isAdapter());
  CHECK_EQ(a.online, 1);
  CHECK_EQ(a.usbType, std::string("PD"));
  CHECK_NEAR(a.maxPowerW, 65, 1e-9);
  // "Online Programmable": the voltage is being adjusted (PPS).
  r.put(u + "online", "2");
  CHECK_EQ(readPowerSupply(fs, "ucsi-source-psy-USBC000:001").online, 1);
  // "Integer = 0: cycle_count info is not available".
  CHECK_EQ(b.cycles, -1);
  r.put(d + "cycle_count", "0");
  CHECK_EQ(readPowerSupply(fs, "BAT0").cycles, -1);
  r.put(d + "cycle_count", "7");
  CHECK_EQ(readPowerSupply(fs, "BAT0").cycles, 7);
}

TEST(power_settings) {
  test::FakeRoot r;
  r.put("/sys/firmware/acpi/platform_profile", "balanced");
  r.put("/sys/firmware/acpi/platform_profile_choices", "low-power balanced performance");
  r.put("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor", "powersave");
  r.put("/sys/devices/system/cpu/cpu0/cpufreq/energy_performance_preference", "balance_performance");
  r.put("/sys/power/mem_sleep", "s2idle [deep]");
  r.put("/sys/power/state", "freeze mem disk");
  r.put("/sys/power/disk", "[platform] shutdown reboot suspend test_resume");
  r.put("/sys/power/resume", "259:3");
  r.put("/sys/module/pcie_aspm/parameters/policy", "[default] performance powersave powersupersave");
  r.put("/sys/module/usbcore/parameters/autosuspend", "2");
  r.put("/sys/module/snd_hda_intel/parameters/power_save", "10");

  auto s = readPowerSettings(SysFs(r.root()));
  CHECK_EQ(s.platformProfile.selected, std::string("balanced"));
  CHECK_EQ(s.platformProfile.options.size(), size_t(3));
  CHECK_EQ(s.cpu.governor, std::string("powersave"));
  CHECK_EQ(s.cpu.epp, std::string("balance_performance"));
  CHECK_EQ(s.sleepMode.selected, std::string("deep"));
  CHECK_EQ(s.sleepStates.size(), size_t(3));
  CHECK_EQ(s.hibernateMode.selected, std::string("platform"));
  CHECK(s.hibernateResume);
  CHECK_EQ(s.aspmPolicy.selected, std::string("default"));
  CHECK(s.usbAutosuspend && *s.usbAutosuspend == 2);
  CHECK(s.audioPowerSave && *s.audioPowerSave == 10);

  // Nothing at all.
  test::FakeRoot e;
  auto none = readPowerSettings(SysFs(e.root()));
  CHECK(none.platformProfile.selected.empty());
  CHECK(!none.hibernateResume);
  CHECK(!none.usbAutosuspend);
}
