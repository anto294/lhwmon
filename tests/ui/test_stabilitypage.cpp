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
