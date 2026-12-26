#include <QApplication>
#include <QScrollBar>
#include <QSpinBox>
#include <QTreeWidget>

#include "Channels.h"
#include "SensorPrefs.h"
#include "StabilityPage.h"
#include "SystemProfile.h"
#include "UiTestSupport.h"

using test::Machine;

namespace {

struct Stability {
  Machine m;
  SystemProfile profile = SystemProfile::read(m.fs, lhw::IdDatabase(), lhw::IdDatabase());
  SensorPrefs prefs{QStringLiteral("test")};
  ChannelCatalog catalog{profile, m.chips, &prefs};
  StabilityPage page{&catalog, profile, m.fs};
  int result = -1;

  Stability() {
    QObject::connect(&page, &StabilityPage::finished, [this](int r) { result = r; });
    sample();
  }
  void sample() {
    Snapshot s = m.snapshot();
    lhw::MemInfo memory;
    memory.total = memory.available = uint64_t{256} << 20;
    s.mem = memory;
    catalog.update(s);
    page.onSnapshot(s);
  }
};

}  // namespace

// The readings stop (a drive or a sensor hangs whoever asks it) while the
// processor is at full load: nobody would see it overheat.
TEST(stability_stops_without_readings) {
  Stability t;
  t.page.setSilenceLimit(600);
  CHECK(t.page.setPreset(QStringLiteral("heat")));
  t.page.startTest(60);
  CHECK(t.page.running());
  t.sample();
  CHECK(test::waitFor([&] { return t.result >= 0; }, 8000));
  CHECK_EQ(t.result, 3);
  CHECK(!t.page.running());
}

// The peaks are written again at each reading: whoever is looking at them
// further down is left there.
TEST(stability_peaks_stay_where_they_are_scrolled_to) {
  Stability t;
  t.page.setExpert(true);
  t.page.setCurrent(1);
  t.page.resize(800, 700);
  t.page.show();
  CHECK(t.page.setPreset(QStringLiteral("heat")));
  t.page.startTest(60);
  t.sample();
  QTreeWidget* peaks = nullptr;
  for (auto* tree : t.page.findChildren<QTreeWidget*>())
    if (tree->headerItem()->text(3) == QLatin1String("Maximum")) peaks = tree;
  CHECK(peaks != nullptr);
  if (!peaks) return;
  peaks->setFixedHeight(90);
  QApplication::processEvents();
  peaks->verticalScrollBar()->setValue(3);
  CHECK_EQ(peaks->verticalScrollBar()->value(), 3);
  t.sample();
  QApplication::processEvents();
  CHECK_EQ(peaks->verticalScrollBar()->value(), 3);
}

// Not all of it ran: the result must not read as a pass, from a script too.
TEST(stability_incomplete_is_no_pass) {
  Stability t;
  CHECK(t.page.setPreset(QStringLiteral("system")));  // the graphics card too: there is none here
  t.page.startTest(1);
  for (int i = 0; i < 40 && t.result < 0; i++) {
    t.sample();
    test::waitFor([&] { return t.result >= 0; }, 200);
  }
  CHECK_EQ(t.result, 2);
}

// A limit nobody chose follows the processor; one somebody did, never. The
// graphics card's has nothing to do with either.
TEST(stability_limit_follows_the_processor) {
  const auto limits = [](const char* cpuinfo) {
    Machine m;
    m.root.put("/proc/cpuinfo", cpuinfo);
    const SystemProfile profile = SystemProfile::read(m.fs, lhw::IdDatabase(), lhw::IdDatabase());
    SensorPrefs prefs(QStringLiteral("test"));
    ChannelCatalog catalog(profile, m.chips, &prefs);
    StabilityPage page(&catalog, profile, m.fs);
    // Any other choice on the page saves them all.
    page.setPreset(QStringLiteral("memory"));
    page.findChild<QSpinBox*>(QStringLiteral("GpuLimit"))->setValue(94);
    page.findChild<QSpinBox*>(QStringLiteral("GpuLimit"))->setValue(95);
    return std::pair(page.findChild<QSpinBox*>(QStringLiteral("CpuLimit"))->value(),
                     page.findChild<QSpinBox*>(QStringLiteral("GpuLimit"))->value());
  };
  const char* ryzen5000 =
      "processor\t: 0\nvendor_id\t: AuthenticAMD\ncpu family\t: 25\nmodel\t\t: 33\n"
      "model name\t: AMD Ryzen 5 5600X 6-Core Processor\n";
  const char* ryzen7000 =
      "processor\t: 0\nvendor_id\t: AuthenticAMD\ncpu family\t: 25\nmodel\t\t: 97\n"
      "model name\t: AMD Ryzen 9 7950X 16-Core Processor\n";
  const auto saved = [](const char* key) { return QSettings().value(QLatin1String(key)); };

  test::clearSettings();
  CHECK(limits(ryzen5000) == std::pair(95, 95));
  CHECK(!saved("stability/cpuLimit").isValid());
  // The same settings after a new processor.
  CHECK(limits(ryzen7000) == std::pair(100, 95));

  // Saved by 0.8.1 without anybody choosing it.
  test::clearSettings();
  QSettings().setValue(QStringLiteral("stability/limit"), 95);
  CHECK(limits(ryzen7000) == std::pair(100, 95));
  CHECK(!saved("stability/limit").isValid());

  // Chosen with 0.8.1.
  test::clearSettings();
  QSettings().setValue(QStringLiteral("stability/limit"), 85);
  CHECK(limits(ryzen7000) == std::pair(85, 95));
  CHECK_EQ(saved("stability/cpuLimit").toInt(), 85);
  CHECK(limits(ryzen7000) == std::pair(85, 95));

  // Chosen now, though it is what other processors start from.
  test::clearSettings();
  QSettings().setValue(QStringLiteral("stability/cpuLimit"), 95);
  CHECK(limits(ryzen7000) == std::pair(95, 95));
  CHECK(limits(ryzen7000) == std::pair(95, 95));
  test::clearSettings();
}
