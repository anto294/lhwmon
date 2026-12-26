#include <cmath>

#include "SensorSettings.h"
#include "TestSupport.h"

using lhw::Chip;
using lhw::Sensor;
using lhw::SensorCustom;
using lhw::SensorSettings;

namespace {

Chip makeChip(const std::string& id, std::initializer_list<const char*> attrs) {
  Chip c;
  c.id = id;
  c.displayName = "Chip " + id;
  for (const char* a : attrs) {
    Sensor s;
    s.attr = a;
    s.id = id + "/" + a;
    s.label = std::string("Label ") + a;
    c.sensors.push_back(s);
  }
  return c;
}

}  // namespace

TEST(sensor_settings_order_by) {
  const std::vector<std::string> ids{"a", "b", "c", "d"};
  CHECK((lhw::orderBy(ids, {}) == std::vector<size_t>{0, 1, 2, 3}));
  // Listed ids first, unknown ones skipped, the rest in detected order.
  CHECK((lhw::orderBy(ids, {"c", "gone", "a"}) == std::vector<size_t>{2, 0, 1, 3}));
  CHECK((lhw::orderBy(ids, {"d", "c", "b", "a"}) == std::vector<size_t>{3, 2, 1, 0}));
}

TEST(sensor_settings_names_and_corrections) {
  const Chip chip = makeChip("nct@isa", {"temp1", "in4"});
  SensorSettings s;
  CHECK_EQ(s.sensorName(chip.sensors[0]), std::string("Label temp1"));
  CHECK_EQ(s.chipName(chip), std::string("Chip nct@isa"));
  CHECK_NEAR(s.apply("nct@isa/in4", 1.5), 1.5, 0);

  SensorCustom v;
  v.name = "+12V";
  v.scale = 8.0;  // a divider the driver does not know about
  s.setSensor("nct@isa/in4", v);
  SensorCustom t;
  t.offset = -2.5;
  s.setSensor("nct@isa/temp1", t);
  s.setChip("nct@isa", {"Motherboard", false});
  CHECK_EQ(s.sensorName(chip.sensors[1]), std::string("+12V"));
  CHECK_EQ(s.sensorName(chip.sensors[0]), std::string("Label temp1"));
  CHECK_EQ(s.chipName(chip), std::string("Motherboard"));
  CHECK_NEAR(s.apply("nct@isa/in4", 1.5), 12.0, 1e-12);
  CHECK_NEAR(s.apply("nct@isa/temp1", 40.0), 37.5, 1e-12);
  CHECK(std::isnan(s.apply("nct@isa/temp1", std::nan(""))));

  // Back to the defaults: the entry goes away.
  s.setSensor("nct@isa/temp1", SensorCustom{});
  CHECK_EQ(s.sensors.count("nct@isa/temp1"), size_t(0));
  CHECK_EQ(s.hiddenCount(), size_t(0));
  SensorCustom h;
  h.hidden = true;
  s.setSensor("nct@isa/temp1", h);
  s.setChip("nvme@x", {"", true});
  CHECK_EQ(s.hiddenCount(), size_t(2));
  CHECK(!s.empty());
}

TEST(sensor_settings_move) {
  const std::vector<Chip> chips{makeChip("a", {"temp1"}), makeChip("b", {"temp1"}), makeChip("c", {"temp1"})};
  SensorSettings s;
  CHECK(!s.moveChip(chips, "a", -1));  // already first
  CHECK(!s.moveChip(chips, "c", +1));  // already last
  CHECK(!s.moveChip(chips, "zz", +1));
  CHECK(s.moveChip(chips, "c", -1));
  CHECK((s.chipIndexes(chips) == std::vector<size_t>{0, 2, 1}));
  CHECK(s.moveChip(chips, "c", -1));
  CHECK((s.chipIndexes(chips) == std::vector<size_t>{2, 0, 1}));

  const Chip chip = makeChip("k10", {"temp1", "temp2", "temp3"});
  CHECK(s.moveSensor(chip, "k10/temp1", +1));
  CHECK(s.moveSensor(chip, "k10/temp1", +1));
  CHECK(!s.moveSensor(chip, "k10/temp1", +1));
  CHECK((s.sensorIndexes(chip) == std::vector<size_t>{1, 2, 0}));
  // A channel the saved order does not know yet (new driver) goes last.
  Chip grown = chip;
  grown.sensors.push_back(makeChip("k10", {"temp4"}).sensors[0]);
  CHECK((s.sensorIndexes(grown) == std::vector<size_t>{1, 2, 0, 3}));
}

// A device that is not plugged in while others are moved is back where it was.
TEST(sensor_order_keeps_the_place_of_what_is_unplugged) {
  const auto chip = [](const char* id) {
    Chip c;
    c.id = id;
    return c;
  };
  SensorSettings s;
  s.chipOrder = {"usb", "a", "b", "other"};
  std::vector<Chip> chips{chip("a"), chip("b"), chip("new")};
  CHECK(s.moveChip(chips, "b", -1));
  CHECK((s.chipOrder == std::vector<std::string>{"usb", "b", "a", "other", "new"}));
  CHECK(s.moveChip(chips, "new", -1));
  CHECK((s.chipOrder == std::vector<std::string>{"usb", "b", "new", "other", "a"}));
  chips.push_back(chip("usb"));
  CHECK_EQ(s.chipIndexes(chips).front(), size_t(3));
}

TEST(sensor_settings_temperature_units) {
  using lhw::TemperatureUnit;
  CHECK_NEAR(lhw::toFahrenheit(0), 32.0, 1e-12);
  CHECK_NEAR(lhw::toFahrenheit(100), 212.0, 1e-12);
  CHECK_NEAR(lhw::fromCelsius(37, TemperatureUnit::Fahrenheit), 98.6, 1e-9);
  CHECK_NEAR(lhw::fromCelsius(37, TemperatureUnit::Celsius), 37.0, 0);
  CHECK_NEAR(lhw::deltaFromCelsius(5, TemperatureUnit::Fahrenheit), 9.0, 1e-12);
  CHECK_NEAR(lhw::deltaToCelsius(9, TemperatureUnit::Fahrenheit), 5.0, 1e-12);
  CHECK_NEAR(lhw::deltaToCelsius(9, TemperatureUnit::Celsius), 9.0, 0);
}
