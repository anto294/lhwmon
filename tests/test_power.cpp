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
