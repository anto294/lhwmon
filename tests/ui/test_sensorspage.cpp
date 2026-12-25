#include "SensorPrefs.h"
#include "SensorsPage.h"
#include "UiTestSupport.h"

using test::Machine;

namespace {

bool active(const SensorModel& model, const lhw::Chip& chip, const std::string& attr) {
  for (int g = 0; g < model.rowCount(); g++) {
    const QModelIndex parent = model.index(g, 0);
    for (int r = 0; r < model.rowCount(parent); r++) {
      const QModelIndex row = model.index(r, 0, parent);
      const int sensor = row.data(SensorModel::SensorRole).toInt();
      if (row.data(SensorModel::ChipNameRole).toString().toStdString() == chip.displayName &&
          chip.sensors[static_cast<size_t>(sensor)].attr == attr)
        return row.data(SensorModel::ActiveRole).toBool();
    }
  }
  throw test::Failure{"no sensor " + attr};
}

}  // namespace

// A fan that stands still when lhwmon starts looks like an empty header: it
// must appear once it turns.
TEST(sensors_that_start_later_appear) {
  Machine m;
  const std::string board = Machine::kBoard;
  m.root.put(board + "fan1_input", "0");
  m.root.put(board + "temp1_input", "-62000");  // nothing on this one
  m.chips = lhw::discoverHwmon(m.fs);
  const auto chip =
      std::find_if(m.chips.begin(), m.chips.end(), [](const lhw::Chip& c) { return c.name == "nct6798"; });
  SensorPrefs prefs(QStringLiteral("test"));
  SensorModel model(m.chips, &prefs);
  int appeared = 0;
  bool chipIsNew = false;
  QObject::connect(&model, &SensorModel::sensorAppeared, [&](const QModelIndex&, bool first) {
    appeared++;
    chipIsNew = first;
  });
  model.update(m.snapshot());
  CHECK(!active(model, *chip, "fan1"));
  CHECK(active(model, *chip, "fan2"));
  CHECK(!active(model, *chip, "temp1"));
  m.root.put(board + "fan1_input", "820");
  m.root.put(board + "temp1_input", "31000");  // drifting: still nothing on it
  model.update(m.snapshot());
  CHECK(active(model, *chip, "fan1"));
  CHECK(!active(model, *chip, "temp1"));
  CHECK_EQ(appeared, 1);
  CHECK(!chipIsNew);
  // Stopped again: it stays.
  m.root.put(board + "fan1_input", "0");
  model.update(m.snapshot());
  CHECK(active(model, *chip, "fan1"));
  CHECK_EQ(appeared, 1);
}
