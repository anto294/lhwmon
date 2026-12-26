#include "Hwmon.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

// hwmonN living under `deviceDir`, linked from /sys/class/hwmon.
void makeChip(const test::FakeRoot& r, const std::string& hw, const std::string& name, const std::string& deviceDir) {
  const std::string real = deviceDir.empty() ? "/sys/devices/virtual/hwmon/" + hw : deviceDir + "/hwmon/" + hw;
  r.put(real + "/name", name);
  if (!deviceDir.empty()) r.link(real + "/device", "/" + deviceDir.substr(1));
  r.link("/sys/class/hwmon/" + hw, real);
}

}  // namespace

TEST(hwmon_discovers_and_scales) {
  test::FakeRoot r;
  makeChip(r, "hwmon0", "k10temp", "/sys/devices/pci0000:00/0000:00:18.3");
  const std::string k = "/sys/devices/pci0000:00/0000:00:18.3/hwmon/hwmon0";
  r.put(k + "/temp1_input", "42375");
  r.put(k + "/temp1_label", "Tctl");
  r.put(k + "/temp3_input", "39250");
  r.put(k + "/temp3_label", "Tccd1");

  makeChip(r, "hwmon1", "nct6798", "/sys/devices/platform/nct6775.656");
  const std::string n = "/sys/devices/platform/nct6775.656/hwmon/hwmon1";
  r.put(n + "/fan1_input", "530");
  r.put(n + "/fan1_min", "0");
  r.put(n + "/in0_input", "1032");
  r.put(n + "/in10_input", "672");
  r.put(n + "/in2_input", "3392");
  r.put(n + "/temp1_input", "28000");
  r.put(n + "/temp1_label", "SYSTIN");
  r.put(n + "/temp1_max", "80000");
  r.put(n + "/pwm1", "255");
  r.put(n + "/pwm1_enable", "5");
  r.put(n + "/intrusion0_alarm", "0");
  r.put(n + "/power1_input", "15500000");

  SysFs fs(r.root());
  auto chips = discoverHwmon(fs);
  CHECK_EQ(chips.size(), size_t(2));
  CHECK_EQ(chips[0].name, std::string("k10temp"));  // CPU sorts first
  CHECK_EQ(chips[0].displayName, std::string("AMD CPU"));
  CHECK_EQ(chips[0].id, std::string("k10temp@0000:00:18.3"));
  CHECK_EQ(chips[0].sensors.size(), size_t(2));
  CHECK_EQ(chips[0].sensors[0].label, std::string("Tctl"));
  CHECK_NEAR(readSensor(fs, chips[0].sensors[0]).value(), 42.375, 1e-9);

  const Chip& sio = chips[1];
  CHECK_EQ(sio.displayName, std::string("Nuvoton NCT6798"));
  CHECK(sio.chipClass == ChipClass::Motherboard);
  // temp, fan, in0, in2, in10 (natural order), power, pwm. intrusion skipped.
  CHECK_EQ(sio.sensors.size(), size_t(7));
  CHECK(sio.sensors[0].kind == SensorKind::Temperature);
  CHECK_NEAR(sio.sensors[0].max.value(), 80.0, 1e-9);
  CHECK(sio.sensors[1].kind == SensorKind::Fan);
  CHECK_EQ(sio.sensors[2].attr, std::string("in0"));
  CHECK_EQ(sio.sensors[3].attr, std::string("in2"));
  CHECK_EQ(sio.sensors[4].attr, std::string("in10"));
  CHECK_EQ(sio.sensors[4].label, std::string("Voltage 10"));
  CHECK(!sio.sensors[4].hasLabel);
  CHECK_NEAR(readSensor(fs, sio.sensors[2]).value(), 1.032, 1e-9);
  CHECK(sio.sensors[5].kind == SensorKind::Power);
  CHECK_NEAR(readSensor(fs, sio.sensors[5]).value(), 15.5, 1e-9);
  CHECK(sio.sensors[6].kind == SensorKind::Pwm);
  CHECK_NEAR(readSensor(fs, sio.sensors[6]).value(), 100.0, 1e-9);

  auto cpu = findCpuTemperature(chips);
  CHECK(cpu.has_value());
  CHECK_EQ(chips[cpu->chip].sensors[cpu->sensor].label, std::string("Tctl"));
}

// The first Ryzen X and Threadrippers: Tctl is 10 to 27 °C above the real
// temperature, which the driver then gives as Tdie.
TEST(hwmon_cpu_temperature_without_the_offset) {
  test::FakeRoot r;
  makeChip(r, "hwmon0", "k10temp", "/sys/devices/pci0000:00/0000:00:18.3");
  const std::string k = "/sys/devices/pci0000:00/0000:00:18.3/hwmon/hwmon0";
  r.put(k + "/temp1_input", "85000");
  r.put(k + "/temp1_label", "Tctl");
  r.put(k + "/temp2_input", "65000");
  r.put(k + "/temp2_label", "Tdie");
  const SysFs fs(r.root());
  const auto chips = discoverHwmon(fs);
  const auto cpu = findCpuTemperature(chips);
  CHECK(cpu.has_value());
  CHECK_NEAR(readSensor(fs, chips[cpu->chip].sensors[cpu->sensor]).value(), 65, 1e-9);
}

// AMD graphics cards give their power as an average, some as an input too.
TEST(hwmon_power_given_as_an_average) {
  test::FakeRoot r;
  makeChip(r, "hwmon0", "amdgpu", "/sys/devices/pci0000:00/0000:03:00.0");
  const std::string g = "/sys/devices/pci0000:00/0000:03:00.0/hwmon/hwmon0";
  r.put(g + "/power1_average", "35000000");
  r.put(g + "/power1_label", "PPT");
  r.put(g + "/power2_average", "1000000");
  r.put(g + "/power2_input", "2000000");
  r.put(g + "/fan1_average", "3");  // no such thing
  const SysFs fs(r.root());
  const auto chips = discoverHwmon(fs);
  CHECK_EQ(chips.size(), size_t(1));
  CHECK_EQ(chips[0].sensors.size(), size_t(2));
  CHECK_EQ(chips[0].sensors[0].label, std::string("PPT"));
  CHECK(chips[0].sensors[0].kind == SensorKind::Power);
  CHECK_NEAR(readSensor(fs, chips[0].sensors[0]).value(), 35, 1e-9);
  CHECK_NEAR(readSensor(fs, chips[0].sensors[1]).value(), 2, 1e-9);
}

// A laptop's embedded controller: its fans are the computer's.
TEST(hwmon_laptop_controllers) {
  test::FakeRoot r;
  makeChip(r, "hwmon0", "thinkpad", "/sys/devices/platform/thinkpad_hwmon");
  const std::string t = "/sys/devices/platform/thinkpad_hwmon/hwmon/hwmon0";
  r.put(t + "/fan1_input", "2900");
  r.put(t + "/pwm1", "128");
  r.put(t + "/pwm1_enable", "2");
  makeChip(r, "hwmon1", "dell_smm", "/sys/devices/platform/dell_smm_hwmon");
  const std::string d = "/sys/devices/platform/dell_smm_hwmon/hwmon/hwmon1";
  r.put(d + "/fan1_input", "2400");
  r.put(d + "/pwm1", "128");
  r.put(d + "/pwm1_enable", "2");
  r.put(d + "/pwm2", "128");
  const auto chips = discoverHwmon(SysFs(r.root()));
  CHECK_EQ(chips.size(), size_t(2));
  CHECK(chips[0].chipClass == ChipClass::Motherboard && chips[1].chipClass == ChipClass::Motherboard);
  CHECK_EQ(chips[0].displayName, std::string("ThinkPad"));
  CHECK_EQ(chips[1].displayName, std::string("Dell SMM"));
  CHECK(chips[0].sensors[1].kind == SensorKind::Pwm && chips[0].sensors[1].hasEnable);
  // Only the first of the two outputs has the switch.
  CHECK(chips[1].sensors[1].kind == SensorKind::Pwm && chips[1].sensors[1].hasEnable);
  CHECK(chips[1].sensors[2].kind == SensorKind::Pwm && !chips[1].sensors[2].hasEnable);
}

TEST(hwmon_names_nvme_and_dimms) {
  test::FakeRoot r;
  const std::string ctrl = "/sys/devices/pci0000:00/0000:00:01.1/0000:01:00.0/nvme/nvme0";
  r.put(ctrl + "/model", "CT500P2SSD8                             ");
  makeChip(r, "hwmon0", "nvme", ctrl);
  r.put(ctrl + "/hwmon/hwmon0/temp1_input", "32850");
  r.put(ctrl + "/hwmon/hwmon0/temp1_label", "Composite");
  const std::string dimm = "/sys/devices/pci0000:00/0000:00:14.0/i2c-1/1-001a";
  makeChip(r, "hwmon1", "jc42", dimm);
  r.put(dimm + "/hwmon/hwmon1/temp1_input", "35250");

  SysFs fs(r.root());
  auto chips = discoverHwmon(fs);
  CHECK_EQ(chips.size(), size_t(2));
  CHECK_EQ(chips[0].displayName, std::string("DIMM 3"));  // memory sorts before storage
  CHECK_EQ(chips[1].displayName, std::string("NVMe CT500P2SSD8"));
  CHECK_EQ(chips[1].id, std::string("nvme@0000:01:00.0"));  // stable PCI key, not nvme0
  CHECK_EQ(chips[1].sensors[0].id, std::string("nvme@0000:01:00.0/temp1"));
}

TEST(hwmon_skips_empty_chips_and_unreadable_values) {
  test::FakeRoot r;
  makeChip(r, "hwmon0", "asus", "/sys/devices/platform/eeepc-wmi");
  r.put("/sys/devices/platform/eeepc-wmi/hwmon/hwmon0/pwm1_enable", "2");
  makeChip(r, "hwmon1", "acpitz", "");
  r.put("/sys/devices/virtual/hwmon/hwmon1/temp1_input", "garbage");
  SysFs fs(r.root());
  auto chips = discoverHwmon(fs);
  CHECK_EQ(chips.size(), size_t(1));
  CHECK_EQ(chips[0].name, std::string("acpitz"));
  CHECK(!readSensor(fs, chips[0].sensors[0]));
}

TEST(hwmon_duplicate_virtual_chips_get_unique_ids) {
  test::FakeRoot r;
  makeChip(r, "hwmon0", "acpitz", "");
  r.put("/sys/devices/virtual/hwmon/hwmon0/temp1_input", "40000");
  makeChip(r, "hwmon1", "acpitz", "");
  r.put("/sys/devices/virtual/hwmon/hwmon1/temp1_input", "41000");
  auto chips = discoverHwmon(SysFs(r.root()));
  CHECK_EQ(chips.size(), size_t(2));
  CHECK(chips[0].id != chips[1].id);
}

TEST(hwmon_plausibility) {
  CHECK(looksConnected(SensorKind::Temperature, 42.0));
  CHECK(!looksConnected(SensorKind::Temperature, -59.0));
  CHECK(!looksConnected(SensorKind::Temperature, 0.0));
  CHECK(!looksConnected(SensorKind::Temperature, 127.0));
  CHECK(!looksConnected(SensorKind::Fan, 0.0));
  CHECK(looksConnected(SensorKind::Fan, 530.0));
  CHECK(looksConnected(SensorKind::Power, 0.0));
}

// "When this boolean has value 1, the measurement for that channel should
// not be trusted" (sysfs-interface.rst). A fan's says that it has failed,
// and the 0 it reads is true.
TEST(hwmon_broken_probes) {
  test::FakeRoot r;
  const std::string h = "/sys/class/hwmon/hwmon0/";
  r.put(h + "name", "lm90");
  r.put(h + "temp1_input", "41000");
  r.put(h + "temp1_fault", "0");
  r.put(h + "temp2_input", "-128000");
  r.put(h + "temp2_fault", "1");
  r.put(h + "fan1_input", "0");
  r.put(h + "fan1_fault", "1");
  const SysFs fs(r.root());
  const auto chips = discoverHwmon(fs);
  const auto& s = chips[0].sensors;
  CHECK_EQ(s.size(), size_t(3));
  CHECK_NEAR(readSensor(fs, s[0]).value(), 41.0, 1e-9);
  CHECK(!readSensor(fs, s[1]));
  CHECK_NEAR(readSensor(fs, s[2]).value(), 0.0, 1e-9);
  r.put(h + "temp2_fault", "0");
  r.put(h + "temp2_input", "55000");
  CHECK_NEAR(readSensor(fs, s[1]).value(), 55.0, 1e-9);
}

// What a chip holds when nobody has set a limit is not one.
TEST(hwmon_limits_never_set) {
  test::FakeRoot r;
  const std::string h = "/sys/class/hwmon/hwmon0/";
  r.put(h + "name", "nvme");
  r.put(h + "temp1_input", "41000");
  r.put(h + "temp1_min", "-150");
  r.put(h + "temp1_max", "84850");
  r.put(h + "temp1_crit", "94850");
  r.put(h + "temp2_input", "60000");
  r.put(h + "temp2_min", "-273150");
  r.put(h + "temp2_max", "65261850");
  r.put(h + "in0_input", "1000");
  r.put(h + "in0_min", "0");
  r.put(h + "in0_max", "0");
  const auto chips = discoverHwmon(SysFs(r.root()));
  const auto& s = chips[0].sensors;
  CHECK_NEAR(s[0].min.value(), -0.15, 1e-9);
  CHECK_NEAR(s[0].max.value(), 84.85, 1e-9);
  CHECK_NEAR(s[0].crit.value(), 94.85, 1e-9);
  CHECK(!s[1].min && !s[1].max && !s[1].crit);
  CHECK(!s[2].min && !s[2].max);
}

TEST(hwmon_ignores_pathological_channel_names) {
  test::FakeRoot r;
  makeChip(r, "hwmon0", "weird", "");
  r.put("/sys/devices/virtual/hwmon/hwmon0/temp99999999999999_input", "1");
  r.put("/sys/devices/virtual/hwmon/hwmon0/temp_input", "1");
  r.put("/sys/devices/virtual/hwmon/hwmon0/bogus1_input", "1");
  CHECK(discoverHwmon(SysFs(r.root())).empty());
}
