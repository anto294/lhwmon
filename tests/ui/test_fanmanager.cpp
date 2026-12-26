#include <sys/stat.h>
#include <unistd.h>

#include <QComboBox>
#include <QLabel>
#include <QSlider>
#include <algorithm>
#include <cmath>

#include "FanManager.h"
#include "FansPage.h"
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

template <class Computer>
struct FansOn {
  Computer m;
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
  void mode(const char* name, mode_t permissions) const {
    CHECK_EQ(::chmod((m.root.root() + kBoard + name).c_str(), permissions), 0);
  }
  void run(int seconds) {
    for (int i = 0; i < seconds; i++) fans.onSnapshot(m.snapshot());
  }
};
using Fans = FansOn<Machine>;

// A Dell laptop whose BIOS keeps every fan or none: pwm1_enable, which only
// root can write and nobody can read, is the switch of both.
struct Dell : Machine {
  Dell() {
    const std::string board = kBoard;
    root.put(board + "name", "dell_smm");
    root.put(board + "pwm1_enable", "2");
    std::filesystem::remove(root.root() + board + "pwm2_enable");
    CHECK_EQ(::chmod((root.root() + board + "pwm1_enable").c_str(), 0200), 0);
    chips = lhw::discoverHwmon(fs);
  }
  int64_t biosSwitch() const {
    const std::string path = root.root() + kBoard + "pwm1_enable";
    ::chmod(path.c_str(), 0600);
    const int64_t v = file(std::string(kBoard) + "pwm1_enable");
    ::chmod(path.c_str(), 0200);
    return v;
  }
};

// A second graphics card whose fan takes no duty, only a curve that the card
// then follows by itself (Radeon RX 9000).
struct Radeon : Machine {
  static constexpr const char* kFan = "/sys/class/hwmon/hwmon3/";
  std::string curve = std::string(kGpu) + "/gpu_od/fan_ctrl/fan_curve";
  explicit Radeon(bool overdrive = true) {
    const std::string fan = kFan;
    root.put(fan + "temp2_label", "junction");
    root.put(fan + "temp2_input", "55000");
    std::filesystem::remove(root.root() + fan + "pwm1_enable");
    CHECK_EQ(::chmod((root.root() + fan + "pwm1").c_str(), 0444), 0);
    if (overdrive) untouched();
    chips = lhw::discoverHwmon(fs);
  }
  void untouched() const {
    root.put(curve,
             "OD_FAN_CURVE:\n0: 0C 0%\n1: 0C 0%\n2: 0C 0%\n3: 0C 0%\n4: 0C 0%\nOD_RANGE:\n"
             "FAN_CURVE(hotspot temp): 25C 100C\nFAN_CURVE(fan speed): 15% 100%");
  }
  std::string written() const { return lhw::trim(fs.readText(curve).value_or("")); }
};
struct PlainRadeon : Radeon {
  PlainRadeon() : Radeon(false) {}
};
// One that has both, and whose firmware refuses the first (RX 7000).
struct StubbornRadeon : Radeon {
  StubbornRadeon() {
    const std::string fan = kFan;
    CHECK_EQ(::chmod((root.root() + fan + "pwm1").c_str(), 0644), 0);
    root.put(fan + "pwm1_enable", "2");
    CHECK_EQ(::chmod((root.root() + fan + "pwm1_enable").c_str(), 0444), 0);
    chips = lhw::discoverHwmon(fs);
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

namespace {

// A fan controller on USB with a temperature of its own, as the sampler
// tells of it when it is plugged in.
std::vector<lhw::Chip> plugController(Machine& m) {
  const std::string hwmon = "/sys/class/hwmon/hwmon7/";
  m.root.put(hwmon + "name", "corsaircpro");
  m.root.put(hwmon + "temp1_input", "31000");
  m.root.put(hwmon + "fan1_input", "1234");
  m.root.put(hwmon + "pwm1", "100");
  m.root.put(hwmon + "pwm1_enable", "2");
  std::vector<lhw::Chip> added;
  for (const auto& chip : lhw::discoverHwmon(m.fs))
    if (chip.name == "corsaircpro") added.push_back(chip);
  CHECK_EQ(added.size(), size_t(1));
  m.chips.push_back(added[0]);
  return added;
}

}  // namespace

// Plugged in while lhwmon runs, a controller has the settings of last time,
// also when they were saved again without it in between.
TEST(fans_of_a_controller_plugged_in_later) {
  {
    FansOn<Machine> before;
    before.fans.addChips(plugController(before.m));
    CHECK_EQ(before.fans.channels().size(), 4);
    ChannelConfig c = before.fans.channels()[3].config;
    CHECK_EQ(c.sourceId, std::string("corsaircpro/temp1"));  // its own temperature
    c.mode = Mode::Fixed;
    c.fixedDuty = 60;
    before.fans.setConfig(3, c);
  }
  Fans f;
  CHECK_EQ(f.fans.channels().size(), 3);
  int grew = 0;
  QObject::connect(&f.fans, &FanManager::grew, [&grew] { grew++; });
  // A case fan that follows the controller's temperature: the processor's
  // until that is there.
  const int one = f.channel("/pwm1");
  ChannelConfig follows = f.fans.channels()[one].config;
  follows.mode = Mode::Curve;
  follows.points = {{20, 20}, {60, 100}};
  follows.sourceId = "corsaircpro/temp1";
  f.fans.setConfig(one, follows);
  const int cpu = f.fans.channels()[one].sourceIndex;
  f.run(1);
  CHECK_NEAR(f.fans.channels()[one].temp, 40, 0.1);

  const QVector<FanChannel> known = f.fans.channels();
  const auto sensors = f.m.snapshot().rawSensors.size();
  f.fans.addChips(plugController(f.m));
  CHECK_EQ(grew, 1);
  CHECK_EQ(f.fans.channels().size(), 4);
  for (int i = 0; i < known.size(); i++) {
    CHECK(f.fans.channels()[i].id == known[i].id);
    CHECK_EQ(f.fans.channels()[i].pwmIndex, known[i].pwmIndex);
    CHECK_EQ(f.fans.channels()[i].fanIndex, known[i].fanIndex);
  }
  const FanChannel& added = f.fans.channels()[3];
  CHECK(added.config.mode == Mode::Fixed);
  CHECK_NEAR(added.config.fixedDuty, 60, 1e-9);
  CHECK(added.pwmIndex >= sensors);
  CHECK(f.fans.channels()[one].sourceIndex != cpu);
  f.run(1);
  CHECK_NEAR(f.fans.channels()[one].temp, 31, 0.1);
  CHECK_NEAR(added.rpm, 1234, 0.1);

  if (root()) return;
  f.unlock();
  f.run(3);
  CHECK(f.fans.channels()[3].controlled);
  CHECK_EQ(f.m.file("/sys/class/hwmon/hwmon7/pwm1"), int64_t(lhw::fan::toRaw(60)));
  CHECK_EQ(f.m.file("/sys/class/hwmon/hwmon7/pwm1_enable"), int64_t(1));
  f.privileges.lock();
  CHECK(test::waitFor([&f] { return f.m.file("/sys/class/hwmon/hwmon7/pwm1_enable") == 2; }));
}

// The page has a card and an editor for it, though there were no fans at all.
TEST(fans_page_grows) {
  Machine m;
  m.chips.erase(m.chips.begin() + 1, m.chips.end());  // the processor alone
  Privileges privileges;
  FanManager fans(m.chips, &privileges, QStringLiteral("test"));
  FansPage page(&fans, &privileges);
  page.setExpert(true);
  CHECK(page.findChildren<FanCard*>().isEmpty());
  CHECK(!page.showTab(QStringLiteral("tuning")));
  fans.addChips(plugController(m));
  fans.onSnapshot(m.snapshot());
  CHECK_EQ(page.findChildren<FanCard*>().size(), 1);
  CHECK(page.showTab(QStringLiteral("tuning")));
  fans.addChips({});
  CHECK_EQ(page.findChildren<FanCard*>().size(), 1);
}

// The fan follows a sensor of a device that is not plugged in: a change to
// something else does not make it follow the processor from then on.
TEST(fans_page_keeps_a_source_that_is_not_there) {
  Fans f;
  const int i = f.channel("/pwm2");
  ChannelConfig c = f.fans.channels()[i].config;
  c.mode = Mode::Fixed;
  c.sourceId = "corsaircpro-usb/temp1";
  f.fans.setConfig(i, c);
  FansPage page(&f.fans, &f.privileges);
  page.setExpert(true);
  QComboBox* channels = nullptr;
  QComboBox* sources = nullptr;
  for (auto* box : page.findChildren<QComboBox*>()) (box->itemData(0).isValid() ? sources : channels) = box;
  CHECK(channels != nullptr && sources != nullptr);
  if (!channels || !sources) return;
  channels->setCurrentIndex(i);
  page.findChild<QSlider*>()->setValue(37);
  CHECK_NEAR(f.fans.channels()[i].config.fixedDuty, 37, 1e-9);
  CHECK_EQ(f.fans.channels()[i].config.sourceId, c.sourceId);
  sources->setCurrentIndex(1);
  CHECK_EQ(f.fans.channels()[i].config.sourceId, sources->itemData(1).toString().toStdString());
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

// What a probe reads once it has come loose would keep the fan at its slowest.
TEST(fans_loose_probe_goes_back_to_the_firmware) {
  if (root()) return;
  Fans f;
  f.unlock();
  f.fans.applyProfile(Profile::Balanced);
  f.run(5);
  const int i = f.channel("/pwm1");
  for (const double loose : {-62.0, 0.0}) {
    f.m.cpuTemp(loose);
    f.run(1);
    CHECK(!f.fans.channels()[i].controlled);
    CHECK(!f.fans.channels()[i].problem.isEmpty());
    CHECK_EQ(f.board("pwm1_enable"), int64_t(5));
    f.m.cpuTemp(50);
    f.run(1);
    CHECK(f.fans.channels()[i].controlled);
  }
}

// A drive or a sensor hangs the sampler: no more snapshots, while the
// helper is kept happy by the pings.
TEST(fans_without_readings_go_back_to_the_firmware) {
  if (root()) return;
  Fans f;
  f.unlock();
  f.fans.setSilenceLimit(300);
  f.fans.applyProfile(Profile::Silent);
  f.run(3);
  const int i = f.channel("/pwm1");
  CHECK(f.fans.channels()[i].controlled);
  CHECK_EQ(f.board("pwm1_enable"), int64_t(1));
  CHECK(test::waitFor([&] { return f.board("pwm1_enable") == 5; }));
  CHECK(!f.fans.channels()[i].controlled);
  CHECK(!f.fans.channels()[i].problem.isEmpty());
  CHECK_EQ(f.board("pwm2"), int64_t(120));
  // They are back: so is the profile.
  f.run(1);
  CHECK(f.fans.channels()[i].controlled);
  CHECK(f.fans.channels()[i].problem.isEmpty());
  CHECK_EQ(f.board("pwm1_enable"), int64_t(1));
}

// Unplugged and plugged in again, a controller has another number: nothing
// may be written to whatever has its old one.
TEST(fans_of_a_chip_that_changes_number) {
  if (root()) return;
  Fans f;
  f.unlock();
  f.fans.applyProfile(Profile::FullSpeed);
  const int i = f.channel("/pwm1");
  const auto sample = [&f](const char* now) {
    Snapshot s = f.m.snapshot();
    for (const auto& chip : f.m.chips) s.hwmon.push_back(chip.name == "nct6798" ? now : chip.hwmonPath.substr(17));
    f.fans.onSnapshot(s);
  };
  sample("hwmon2");
  CHECK_EQ(f.board("pwm1"), int64_t(255));
  const std::string hwmon = f.m.root.root() + "/sys/class/hwmon/";
  std::filesystem::rename(hwmon + "hwmon2", hwmon + "hwmon9");
  f.m.root.put(kBoard + "pwm1", "50");  // another chip
  f.m.root.put(kBoard + "pwm1_enable", "2");
  sample("");
  CHECK(!f.fans.channels()[i].controlled);
  CHECK(!f.fans.channels()[i].problem.isEmpty());
  CHECK_EQ(f.board("pwm1"), int64_t(50));
  // The chip starts again as its driver finds it.
  f.m.root.put("/sys/class/hwmon/hwmon9/pwm1", "77");
  f.m.root.put("/sys/class/hwmon/hwmon9/pwm1_enable", "5");
  sample("hwmon9");
  CHECK(f.fans.channels()[i].controlled);
  CHECK(f.fans.channels()[i].problem.isEmpty());
  CHECK_EQ(f.m.file("/sys/class/hwmon/hwmon9/pwm1"), int64_t(255));
  CHECK_EQ(f.m.file("/sys/class/hwmon/hwmon9/pwm1_enable"), int64_t(1));
  CHECK_EQ(f.board("pwm1"), int64_t(50));
  CHECK_EQ(f.board("pwm1_enable"), int64_t(2));
}

TEST(fans_refused_release_is_tried_again) {
  if (root()) return;
  Fans f;
  f.unlock();
  f.fans.applyProfile(Profile::Silent);
  f.run(3);
  const int i = f.channel("/pwm1");
  f.mode("pwm1_enable", 0444);
  f.fans.applyProfile(Profile::Firmware);
  f.run(2);
  // Not the firmware's yet, and the card says so; full speed meanwhile.
  CHECK(f.fans.channels()[i].controlled);
  CHECK(!f.fans.channels()[i].problem.isEmpty());
  CHECK_EQ(f.board("pwm1"), int64_t(255));
  f.mode("pwm1_enable", 0644);
  f.run(1);
  CHECK(!f.fans.channels()[i].controlled);
  CHECK(f.fans.channels()[i].problem.isEmpty());
  CHECK_EQ(f.board("pwm1_enable"), int64_t(5));
}

TEST(fans_refused_speed_goes_back_to_the_firmware) {
  if (root()) return;
  Fans f;
  f.unlock();
  f.fans.applyProfile(Profile::Silent);
  f.run(3);
  const int i = f.channel("/pwm1");
  f.mode("pwm1", 0444);
  f.run(1);
  CHECK(!f.fans.channels()[i].controlled);
  CHECK(!f.fans.channels()[i].problem.isEmpty());
  CHECK_EQ(f.board("pwm1_enable"), int64_t(5));
  // Left alone for a while, not taken and given back every second.
  f.mode("pwm1", 0644);
  f.run(5);
  CHECK_EQ(f.board("pwm1_enable"), int64_t(5));
  CHECK(!f.fans.channels()[i].problem.isEmpty());
  f.run(10);
  CHECK(f.fans.channels()[i].controlled);
  CHECK(f.fans.channels()[i].problem.isEmpty());
  CHECK_EQ(f.board("pwm1_enable"), int64_t(1));
}

TEST(fans_that_the_firmware_has_all_or_none) {
  if (root()) return;
  FansOn<Dell> f;
  f.unlock();
  const int one = f.channel("/pwm1"), two = f.channel("/pwm2");
  CHECK(f.fans.channels()[one].sharedSwitch && f.fans.channels()[two].sharedSwitch);
  // Nothing asked for: the BIOS keeps them.
  f.run(2);
  CHECK_EQ(f.m.biosSwitch(), int64_t(2));
  CHECK(!f.fans.channels()[one].controlled && !f.fans.channels()[two].controlled);
  // The second fan alone: the BIOS lets go of both, so both are driven.
  ChannelConfig c = f.fans.channels()[two].config;
  c.mode = Mode::Fixed;
  c.fixedDuty = 60;
  c.spinUpSeconds = 0;
  f.fans.setConfig(two, c);
  f.run(30);
  CHECK_EQ(f.m.biosSwitch(), int64_t(1));
  CHECK_EQ(f.board("pwm2"), int64_t(lhw::fan::toRaw(60)));
  CHECK(f.fans.channels()[one].controlled);
  CHECK(!f.fans.channels()[one].problem.isEmpty());
  const int64_t cool = f.board("pwm1");
  f.m.cpuTemp(78);
  f.run(30);
  CHECK(f.board("pwm1") > cool + 40);
  // The BIOS cannot take back just the one without a temperature.
  f.m.removeCpuTemp();
  f.run(1);
  CHECK_EQ(f.board("pwm1"), int64_t(255));
  CHECK_EQ(f.m.biosSwitch(), int64_t(1));
  f.m.cpuTemp(50);
  // After a sleep the BIOS may have them again, and does not say.
  f.m.root.put(kBoard + "pwm1_enable", "2");
  f.fans.onSnapshot(f.m.snapshot(3600));
  CHECK_EQ(f.m.biosSwitch(), int64_t(1));
  // Both back to the firmware.
  c.mode = Mode::Firmware;
  f.fans.setConfig(two, c);
  f.run(1);
  CHECK_EQ(f.m.biosSwitch(), int64_t(2));
  CHECK(!f.fans.channels()[one].controlled && f.fans.channels()[one].problem.isEmpty());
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

// It stops the card's fan: the card's temperature counts, not only the
// processor's.
TEST(fans_calibration_watches_what_the_fan_cools) {
  if (root()) return;
  Fans f;
  f.unlock();
  int finished = 0;
  bool ok = true;
  QObject::connect(&f.fans, &FanManager::calibrationFinished, [&](int, bool good, const QString&) {
    finished++;
    ok = good;
  });
  f.fans.startCalibration(f.gpuChannel());
  f.run(3);
  CHECK_EQ(finished, 0);
  CHECK_EQ(f.m.file("/sys/class/hwmon/hwmon3/pwm1_enable"), int64_t(1));
  f.m.root.put("/sys/class/hwmon/hwmon3/temp1_input", "88000");
  f.run(1);
  CHECK_EQ(finished, 1);
  CHECK(!ok);
  CHECK_EQ(f.m.file("/sys/class/hwmon/hwmon3/pwm1_enable"), int64_t(2));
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

TEST(fans_card_that_follows_a_curve_by_itself) {
  if (root()) return;
  FansOn<Radeon> f;
  const int gpu = f.gpuChannel();
  CHECK(f.fans.channels()[gpu].drive == FanChannel::Drive::CardCurve);
  f.unlock();
  f.run(2);
  CHECK(!f.fans.channels()[gpu].controlled);
  ChannelConfig c = f.fans.channels()[gpu].config;
  c.mode = Mode::Curve;
  c.points = {{40, 20}, {70, 50.4}};
  c.sourceId = "somewhere else";
  f.fans.setConfig(gpu, c);
  f.run(1);
  const FanChannel& ch = f.fans.channels()[gpu];
  CHECK(ch.controlled);
  CHECK(ch.problem.isEmpty());
  CHECK_EQ(ch.sentCurve.toStdString(), std::string("fan-curve hwmon3 40:20 70:50"));
  CHECK_EQ(f.m.written(), std::string("c"));
  // Its own hottest spot is what it goes by.
  CHECK_NEAR(ch.temp, 55, 0.1);
  // The card has it: nothing more to say, and it may be left alone to sleep.
  f.m.root.put(f.m.curve, "as it was left");
  f.run(20);
  CHECK_EQ(f.m.written(), std::string("as it was left"));
  CHECK(!f.fans.followsGraphicsCard());
  // Changed, or possibly lost in a sleep: handed over again.
  c.mode = Mode::Fixed;
  c.fixedDuty = 45;
  f.fans.setConfig(gpu, c);
  f.run(1);
  CHECK_EQ(ch.sentCurve.toStdString(), std::string("fan-curve hwmon3 0:45 90:45"));
  CHECK_EQ(f.m.written(), std::string("c"));
  f.m.root.put(f.m.curve, "asleep");
  f.fans.onSnapshot(f.m.snapshot(60));
  CHECK_EQ(f.m.written(), std::string("c"));
  // There is no speed to try one by one.
  f.fans.startCalibration(gpu);
  CHECK_EQ(f.fans.calibratingChannel(), -1);
  // Back to the firmware.
  c.mode = Mode::Firmware;
  f.fans.setConfig(gpu, c);
  f.run(1);
  CHECK(!ch.controlled);
  CHECK_EQ(f.m.written(), std::string("r"));
  // And when lhwmon goes.
  f.m.untouched();
  c.mode = Mode::Fixed;
  f.fans.setConfig(gpu, c);
  f.run(1);
  CHECK_EQ(f.m.written(), std::string("c"));
  f.privileges.lock();
  CHECK_EQ(f.m.written(), std::string("r"));
}

TEST(fans_card_without_overdrive) {
  if (root()) return;
  FansOn<PlainRadeon> f;
  const int gpu = f.gpuChannel();
  const FanChannel& ch = f.fans.channels()[gpu];
  CHECK(ch.drive == FanChannel::Drive::Nothing);
  CHECK(!FanManager::whyNot(ch).isEmpty());
  f.unlock();
  ChannelConfig c = ch.config;
  c.mode = Mode::Fixed;
  f.fans.setConfig(gpu, c);
  f.run(3);
  CHECK(!ch.controlled);
  CHECK(ch.problem.contains(QStringLiteral("Diagnostics")));
  CHECK_EQ(f.m.file(std::string(Radeon::kFan) + "pwm1"), int64_t(0));
}

TEST(fans_card_that_refuses_a_duty_has_its_curve) {
  if (root()) return;
  FansOn<StubbornRadeon> f;
  const int gpu = f.gpuChannel();
  const FanChannel& ch = f.fans.channels()[gpu];
  CHECK(ch.drive == FanChannel::Drive::Duty);
  f.unlock();
  ChannelConfig c = ch.config;
  c.mode = Mode::Fixed;
  c.fixedDuty = 30;
  f.fans.setConfig(gpu, c);
  f.run(1);
  CHECK(ch.drive == FanChannel::Drive::CardCurve);
  CHECK(ch.controlled);
  CHECK(ch.problem.isEmpty());
  CHECK_EQ(f.m.written(), std::string("c"));
  CHECK_NEAR(ch.temp, 45, 10.1);
  c.mode = Mode::Firmware;
  f.fans.setConfig(gpu, c);
  f.run(1);
  CHECK_EQ(f.m.written(), std::string("r"));
}

TEST(fans_page_offers_what_the_fan_takes) {
  const auto visible = [](const FansPage& page, const QString& text) {
    for (const QLabel* l : page.findChildren<QLabel*>())
      if (l->text() == text) return l->isVisible();
    throw test::Failure{"no " + text.toStdString()};
  };
  FansOn<Radeon> f;
  FansPage page(&f.fans, &f.privileges);
  page.setExpert(true);
  CHECK(page.showTab(QStringLiteral("tuning")));
  page.resize(900, 900);
  page.show();
  auto* channel = page.findChildren<QComboBox*>().front();
  channel->setCurrentIndex(f.channel("/pwm1"));
  CHECK(visible(page, QStringLiteral("Calibration")));
  ChannelConfig c = f.fans.channels()[f.gpuChannel()].config;
  c.mode = Mode::Curve;
  f.fans.setConfig(f.gpuChannel(), c);
  channel->setCurrentIndex(f.gpuChannel());
  CHECK(!visible(page, QStringLiteral("Calibration")));
  CHECK(!visible(page, QStringLiteral("Behaviour")));
  CHECK(!visible(page, QStringLiteral("Follows")));
  CHECK(!page.grab().isNull());
}
