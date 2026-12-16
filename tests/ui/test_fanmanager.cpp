#include <unistd.h>

#include <algorithm>
#include <cmath>

#include "FanManager.h"
#include "Privileged.h"
#include "Privileges.h"
#include "UiTestSupport.h"

using lhw::fan::ChannelConfig;
using lhw::fan::Mode;
using test::Machine;
using Profile = FanManager::Profile;

namespace {

const std::string kBoard = Machine::kBoard;

// As root (package builders in a container) the helper refuses a test
// tree: those builds skip what needs it.
bool root() { return ::geteuid() == 0; }

struct Fans {
  Machine m;
  Privileges privileges;
  FanManager fans{m.chips, &privileges, QStringLiteral("test")};

  void unlock() {
    privileges.startHelper({LHWMON_HELPER_PATH, "--root", m.root.root()});
    CHECK(test::waitFor([this] { return privileges.state() == Privileges::State::Elevated; }));
  }
  int channel(const char* id) const {
    for (int i = 0; i < fans.channels().size(); i++)
      if (fans.channels()[i].id.endsWith(QLatin1String(id)) && fans.channels()[i].motherboard) return i;
    throw test::Failure{std::string("no channel ") + id};
  }
  int gpuChannel() const {
    for (int i = 0; i < fans.channels().size(); i++)
      if (!fans.channels()[i].motherboard) return i;
    throw test::Failure{"no graphics card fan"};
  }
  int64_t board(const char* name) const { return m.file(kBoard + name); }
  void run(int seconds) {
    for (int i = 0; i < seconds; i++) fans.onSnapshot(m.snapshot());
  }
};

}  // namespace

TEST(fans_found_and_paired) {
  const Fans f;
  CHECK_EQ(f.fans.channels().size(), 3);
  const FanChannel& one = f.fans.channels()[f.channel("/pwm1")];
  CHECK_EQ(one.number, 1);
  CHECK_EQ(one.hwmon.toStdString(), std::string("hwmon2"));
  CHECK(one.fanIndex >= 0);
  CHECK_EQ(f.fans.channels()[f.gpuChannel()].hwmon.toStdString(), std::string("hwmon3"));
  // The case fans follow the processor, the card's fan the card.
  CHECK(one.sourceIndex != f.fans.channels()[f.gpuChannel()].sourceIndex);
}

TEST(fans_without_access_only_watch) {
  Fans f;
  f.fans.applyProfile(Profile::FullSpeed);
  f.run(5);
  CHECK(!f.fans.canControl());
  CHECK_EQ(f.board("pwm1"), int64_t(77));
  CHECK_EQ(f.board("pwm1_enable"), int64_t(5));
  const FanChannel& ch = f.fans.channels()[f.channel("/pwm1")];
  CHECK(!ch.controlled);
  CHECK_NEAR(ch.rpm, 900, 0.1);
  CHECK_NEAR(ch.temp, 40, 0.1);
  CHECK_NEAR(ch.duty, 77 * 100 / 255.0, 0.5);
}

TEST(fans_settings_are_kept) {
  {
    Fans f;
    f.fans.applyProfile(Profile::Silent);
  }
  Fans f;
  CHECK(f.fans.profile() == Profile::Silent);
  const int i = f.channel("/pwm2");
  CHECK(f.fans.channels()[i].config.mode == Mode::Curve);
  ChannelConfig c = f.fans.channels()[i].config;
  c.mode = Mode::Fixed;
  c.fixedDuty = 42;
  f.fans.setConfig(i, c);
  CHECK(f.fans.profile() == Profile::Custom);
  const Fans again;
  CHECK(again.fans.profile() == Profile::Custom);
  CHECK(again.fans.channels()[i].config.mode == Mode::Fixed);
  CHECK_NEAR(again.fans.channels()[i].config.fixedDuty, 42, 1e-9);
}

TEST(fans_damaged_settings_are_harmless) {
  QSettings().setValue(QStringLiteral("fans/test"),
                       QByteArray(R"({"profile":"nonsense","channels":{"x":3,"nct6798/pwm1":{"config":{"mode":99,
                                  "fixed":-5,"minDuty":1e9,"points":[[1],"a",[50,900]]}}}})"));
  const Fans f;
  CHECK(f.fans.profile() == Profile::Firmware);
  for (const auto& ch : f.fans.channels()) {
    CHECK(ch.config.fixedDuty >= 0 && ch.config.fixedDuty <= 100);
    CHECK(ch.config.minDuty >= 0 && ch.config.minDuty <= 100);
    CHECK(ch.config.mode != Mode::Curve || ch.config.points.size() >= 2);
    for (const auto& p : ch.config.points) CHECK(p.duty >= 0 && p.duty <= 100);
  }
}

TEST(fans_follow_the_temperature) {
  if (root()) return;
  Fans f;
  f.unlock();
  f.fans.applyProfile(Profile::Balanced);
  f.run(30);
  const int64_t cool = f.board("pwm1");
  CHECK_EQ(f.board("pwm1_enable"), int64_t(1));
  CHECK(f.fans.channels()[f.channel("/pwm1")].controlled);
  f.m.cpuTemp(78);
  f.run(30);
  CHECK(f.board("pwm1") > cool + 40);
  // The card's own fan is not part of the profiles.
  CHECK_EQ(f.m.file("/sys/class/hwmon/hwmon3/pwm1_enable"), int64_t(2));
  // Back to the firmware: each output as it was found.
  f.fans.applyProfile(Profile::Firmware);
  f.run(1);
  CHECK_EQ(f.board("pwm1_enable"), int64_t(5));
  CHECK_EQ(f.board("pwm2"), int64_t(120));
}

TEST(fans_lost_temperature_goes_back_to_the_firmware) {
  if (root()) return;
  Fans f;
  f.unlock();
  f.fans.applyProfile(Profile::Balanced);
  f.run(5);
  const int i = f.channel("/pwm1");
  f.m.removeCpuTemp();
  f.run(1);
  CHECK(!f.fans.channels()[i].controlled);
  CHECK(!f.fans.channels()[i].problem.isEmpty());
  CHECK_EQ(f.board("pwm1_enable"), int64_t(5));
  // The sensor answers again: so does the curve.
  f.m.cpuTemp(50);
  f.run(1);
  CHECK(f.fans.channels()[i].controlled);
  CHECK(f.fans.channels()[i].problem.isEmpty());
  CHECK_EQ(f.board("pwm1_enable"), int64_t(1));
}

TEST(fans_emergency_covers_a_fixed_speed) {
  if (root()) return;
  Fans f;
  f.unlock();
  const int i = f.channel("/pwm1");
  ChannelConfig c = f.fans.channels()[i].config;
  c.mode = Mode::Fixed;
  c.fixedDuty = 30;
  c.spinUpSeconds = 0;
  f.fans.setConfig(i, c);
  f.run(3);
  CHECK_EQ(f.board("pwm1"), int64_t(lhw::fan::toRaw(30)));
  f.m.cpuTemp(93);
  f.run(1);
  CHECK_EQ(f.board("pwm1"), int64_t(255));
  // Not over yet just below the limit, nor if the sensor goes silent.
  f.m.cpuTemp(88);
  f.run(5);
  CHECK_EQ(f.board("pwm1"), int64_t(255));
  f.m.removeCpuTemp();
  f.run(5);
  CHECK_EQ(f.board("pwm1"), int64_t(255));
  f.m.cpuTemp(70);
  f.run(1);
  CHECK_EQ(f.board("pwm1"), int64_t(lhw::fan::toRaw(30)));
}

// A fan that follows the graphics card still saves the processor.
TEST(fans_emergency_watches_the_processor_too) {
  if (root()) return;
  Fans f;
  f.unlock();
  const int i = f.channel("/pwm1");
  ChannelConfig c = f.fans.channels()[i].config;
  c.mode = Mode::Curve;
  c.points = {{30, 25}, {80, 60}};
  c.sourceId = f.fans.channels()[f.gpuChannel()].config.sourceId;
  f.fans.setConfig(i, c);
  f.run(30);
  CHECK(f.board("pwm1") < 130);
  f.m.cpuTemp(92);
  f.run(1);
  CHECK_EQ(f.board("pwm1"), int64_t(255));
}

TEST(fans_go_back_when_access_ends) {
  if (root()) return;
  Fans f;
  f.unlock();
  f.fans.applyProfile(Profile::FullSpeed);
  f.run(3);
  CHECK_EQ(f.board("pwm2"), int64_t(255));
  f.privileges.lock();
  CHECK_EQ(f.board("pwm1_enable"), int64_t(5));
  CHECK_EQ(f.board("pwm2"), int64_t(120));
  CHECK(!f.fans.channels()[f.channel("/pwm1")].controlled);
  f.run(2);
  CHECK_EQ(f.board("pwm2"), int64_t(120));
}

// What a fan does at a given duty: stands still below 20 %.
static void turn(const Fans& f) {
  const double duty = static_cast<double>(f.board("pwm1")) * 100 / 255;
  f.m.root.put(kBoard + "fan2_input", std::to_string(duty < 20 ? 0 : std::lround(duty * 15)));
}

TEST(fans_calibration_measures_and_pairs) {
  if (root()) return;
  Fans f;
  f.unlock();
  const int i = f.channel("/pwm1");
  int finished = 0;
  bool ok = false;
  QObject::connect(&f.fans, &FanManager::calibrationFinished, [&](int channel, bool good, const QString&) {
    finished += channel == i ? 1 : 100;
    ok = good;
  });
  f.fans.startCalibration(i);
  for (int s = 0; s < 600 && finished == 0; s++) {
    f.run(1);
    turn(f);
  }
  CHECK_EQ(finished, 1);
  CHECK(ok);
  CHECK_EQ(f.fans.calibratingChannel(), -1);
  const FanChannel& ch = f.fans.channels()[i];
  CHECK(ch.calibration && ch.calibration->ok);
  CHECK_NEAR(ch.calibration->maxRpm, 1500, 10);
  CHECK(ch.calibration->stopDuty >= 20 && ch.calibration->stopDuty <= 30);
  // This output drives the fan read on fan2, not fan1; and it is the
  // firmware's again.
  CHECK_NEAR(ch.rpm, 0, 1e4);
  CHECK_EQ(ch.fanIndex, ch.candidateFans[1]);
  CHECK_EQ(f.board("pwm1_enable"), int64_t(5));
  const Fans again;
  CHECK(again.fans.channels()[i].calibration.has_value());
  CHECK_EQ(again.fans.channels()[i].fanIndex, ch.fanIndex);
}

TEST(fans_calibration_ends_with_the_access) {
  if (root()) return;
  Fans f;
  f.unlock();
  const int i = f.channel("/pwm1");
  int finished = 0;
  bool ok = true;
  QObject::connect(&f.fans, &FanManager::calibrationFinished, [&](int, bool good, const QString&) {
    finished++;
    ok = good;
  });
  f.fans.startCalibration(i);
  f.run(3);
  CHECK_EQ(f.fans.calibratingChannel(), i);
  f.privileges.lock();
  CHECK_EQ(finished, 1);
  CHECK(!ok);
  CHECK_EQ(f.fans.calibratingChannel(), -1);
  CHECK_EQ(f.board("pwm1_enable"), int64_t(5));
}

TEST(fans_tell_when_they_follow_the_graphics_card) {
  if (root()) return;
  Fans f;
  f.unlock();
  f.fans.applyProfile(Profile::Balanced);
  f.run(2);
  CHECK(!f.fans.followsGraphicsCard());
  const int i = f.channel("/pwm2");
  ChannelConfig c = f.fans.channels()[i].config;
  c.sourceId = f.fans.channels()[f.gpuChannel()].config.sourceId;
  f.fans.setConfig(i, c);
  f.run(2);
  CHECK(f.fans.followsGraphicsCard());
  f.privileges.lock();
  CHECK(!f.fans.followsGraphicsCard());
}

TEST(privileges_helper_that_cannot_start) {
  if (root()) return;
  Privileges p;
  QString message;
  QObject::connect(&p, &Privileges::failed, [&message](const QString& m) { message = m; });
  p.startHelper({"/nonexistent/lhwmon-helper"});
  CHECK(p.state() == Privileges::State::Starting);
  CHECK(test::waitFor([&p] { return p.state() == Privileges::State::Standard; }));
  CHECK(!message.isEmpty());
}
