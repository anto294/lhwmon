#include <QApplication>
#include <QHeaderView>
#include <QKeyEvent>
#include <QTreeView>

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

// A chip plugged in later: the others keep their minimum and maximum, and
// what the user closed stays closed. Unplugged, it is not listed any more;
// back, it is as it was.
TEST(sensors_of_chips_that_come_and_go) {
  Machine m;
  SensorPrefs prefs(QStringLiteral("test"));
  std::vector<lhw::Chip> chips = m.chips;
  SensorsPage page(chips, &prefs);
  page.setExpert(true);
  auto* view = page.findChild<QTreeView*>();
  const QAbstractItemModel& rows = *view->model();
  const auto row = [&rows](const QString& chip) {
    for (int i = 0; i < rows.rowCount(); i++)
      if (rows.index(i, 0).data().toString() == chip) return rows.index(i, 0);
    return QModelIndex();
  };
  const auto cell = [&](const QString& chip, int r, int column) {
    const QModelIndex parent = row(chip);
    return rows.index(r, column, parent).data().toString();
  };
  // What the sampler hands over: where each chip is, "" when it is gone.
  const auto sample = [&](bool there) {
    m.chips = chips;
    Snapshot s = m.snapshot();
    for (size_t c = 0; c < chips.size(); c++) s.hwmon.push_back(there || c < 3 ? "hwmonX" : "");
    page.onSnapshot(s);
  };
  const QString cpu = QStringLiteral("AMD CPU"), board = QStringLiteral("Nuvoton NCT6798"),
                added = QStringLiteral("Corsaircpro");
  CHECK_EQ(chips.size(), size_t(3));
  m.cpuTemp(70);
  sample(true);
  m.cpuTemp(40);
  sample(true);
  const QString hottest = cell(cpu, 0, SensorModel::Max);
  CHECK(hottest.startsWith(QStringLiteral("70")));
  CHECK_EQ(rows.rowCount(), 3);
  view->collapse(row(board));

  m.root.put("/sys/class/hwmon/hwmon7/name", "corsaircpro");
  m.root.put("/sys/class/hwmon/hwmon7/fan1_input", "1234");
  m.root.put("/sys/class/hwmon/hwmon7/fan2_input", "0");
  for (const auto& chip : lhw::discoverHwmon(m.fs))
    if (chip.name == "corsaircpro") chips.push_back(chip);
  page.chipsAdded();
  sample(true);
  CHECK_EQ(rows.rowCount(), 4);
  CHECK(cell(cpu, 0, SensorModel::Max) == hottest);
  CHECK(view->isExpanded(row(cpu)));
  CHECK(!view->isExpanded(row(board)));
  CHECK(view->isExpanded(row(added)));
  CHECK_EQ(rows.rowCount(row(added)), 1);  // nothing on the other input
  const int shown = page.visibleSensorCount();

  sample(false);
  CHECK_EQ(rows.rowCount(), 3);
  CHECK_EQ(page.visibleSensorCount(), shown - 1);
  CHECK(!view->isExpanded(row(board)));
  sample(true);
  CHECK_EQ(rows.rowCount(), 4);
  CHECK(view->isExpanded(row(added)));
  CHECK(cell(added, 0, SensorModel::Max).startsWith(QStringLiteral("1")));
}

// The columns follow the window until someone sizes one, and the table is
// gone through with the arrows alone.
TEST(sensors_table_widths_and_keyboard) {
  Machine m;
  SensorPrefs prefs(QStringLiteral("test"));
  SensorsPage page(m.chips, &prefs);
  page.resize(1100, 500);
  page.show();
  page.onSnapshot(m.snapshot());
  QCoreApplication::processEvents();
  auto* view = page.findChild<QTreeView*>();
  QHeaderView* header = view->header();
  const auto name = [header] { return header->sectionSize(SensorModel::Name); };
  const int wide = name();
  page.resize(700, 500);
  QCoreApplication::processEvents();
  CHECK(name() < wide);
  header->resizeSection(SensorModel::Name, 240);  // by hand
  page.resize(1100, 500);
  QCoreApplication::processEvents();
  CHECK_EQ(name(), 240);

  page.setFocus(Qt::OtherFocusReason);
  CHECK(QApplication::focusWidget() == view);
  view->setCurrentIndex(view->model()->index(0, 0));
  const QModelIndex before = view->currentIndex();
  QKeyEvent down(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier);
  QApplication::sendEvent(view, &down);
  CHECK(view->currentIndex().isValid() && view->currentIndex() != before);
}
