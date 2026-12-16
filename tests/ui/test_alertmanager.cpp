#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "AlertManager.h"
#include "Channels.h"
#include "SensorLogger.h"
#include "SensorPrefs.h"
#include "SystemProfile.h"
#include "UiTestSupport.h"

using test::Machine;

namespace {

struct Alerts {
  Machine m;
  SystemProfile profile;
  SensorPrefs prefs{QStringLiteral("test")};
  ChannelCatalog catalog{profile, m.chips, &prefs};
  SensorLogger logger{&catalog, QStringLiteral("test")};
  AlertManager alerts{&catalog, &logger, QStringLiteral("test")};
  double load = 10;

  void run(int seconds) {
    for (int i = 0; i < seconds; i++) {
      Snapshot s = m.snapshot();
      s.cpuTotal = load;
      catalog.update(s);
      logger.onSnapshot();
      alerts.onSnapshot();
    }
  }
};

// Processor load above 90 %, without sounds or notifications.
Alert loadAlert() {
  Alert a;
  a.rule.channel = "cpu:load";
  a.rule.threshold = 90;
  a.notify = a.sound = false;
  return a;
}

QString readFile(const QString& path) {
  QFile f(path);
  return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
}

}  // namespace

TEST(alerts_raise_and_clear) {
  Alerts a;
  Alert rule = loadAlert();
  rule.rule.hysteresis = 5;
  rule.rule.duration = 3;
  a.alerts.add(rule);
  a.run(5);
  CHECK(a.alerts.history().isEmpty());
  a.load = 97;
  a.run(2);
  CHECK(a.alerts.history().isEmpty());  // not long enough yet
  CHECK(a.alerts.tracker(0).phase() == lhw::AlertTracker::Phase::Pending);
  a.run(3);
  CHECK_EQ(a.alerts.history().size(), 1);
  CHECK(a.alerts.history().first().raised);
  CHECK_EQ(a.alerts.raisedChannels().join(QLatin1Char(',')).toStdString(), std::string("cpu:load"));
  a.load = 88;  // within the margin
  a.run(5);
  CHECK_EQ(a.alerts.history().size(), 1);
  a.load = qQNaN();  // no reading changes nothing
  a.run(5);
  CHECK_EQ(a.alerts.history().size(), 1);
  a.load = 50;
  a.run(1);
  CHECK_EQ(a.alerts.history().size(), 2);
  CHECK(!a.alerts.history().first().raised);
  CHECK(a.alerts.raisedChannels().isEmpty());
}

TEST(alerts_turned_off_or_for_a_missing_sensor_stay_quiet) {
  Alerts a;
  a.load = 99;
  a.alerts.add(loadAlert());
  a.alerts.setEnabled(0, false);
  Alert gone = loadAlert();
  gone.rule.channel = "some-chip/temp9";
  a.alerts.add(gone);
  a.run(5);
  CHECK(a.alerts.history().isEmpty());
  CHECK(a.alerts.channel(gone) == nullptr);
  CHECK(!a.alerts.describe(gone).isEmpty());
  a.alerts.setEnabled(0, true);
  a.run(1);
  CHECK_EQ(a.alerts.history().size(), 1);
}

TEST(alerts_are_kept) {
  {
    Alerts a;
    Alert rule = loadAlert();
    rule.rule.condition = lhw::AlertCondition::Below;
    rule.rule.cooldown = 60;
    rule.whenCleared = true;
    rule.command = QStringLiteral("echo \"caffè\" > /dev/null");
    a.alerts.add(rule);
    a.alerts.add(loadAlert());
    a.alerts.add(loadAlert());
    a.alerts.remove(1);
  }
  const Alerts a;
  CHECK_EQ(a.alerts.alerts().size(), 2);
  const Alert& first = a.alerts.alerts()[0];
  CHECK(first.rule.condition == lhw::AlertCondition::Below);
  CHECK_NEAR(first.rule.threshold, 90, 1e-9);
  CHECK_NEAR(first.rule.cooldown, 60, 1e-9);
  CHECK(first.whenCleared && !first.notify && !first.sound);
  CHECK_EQ(first.command.toStdString(), std::string("echo \"caffè\" > /dev/null"));
  // Anything else in its place is read as no alerts.
  for (const char* bad : {"", "{", "{}", "[1,\"a\",{\"threshold\":3}]"}) CHECK(AlertManager::fromJson(bad).isEmpty());
}

TEST(alerts_run_their_command) {
  const QTemporaryDir dir;
  const QString out = dir.filePath(QStringLiteral("out"));
  Alerts a;
  Alert rule = loadAlert();
  rule.whenCleared = true;
  rule.command = QStringLiteral(
                     "echo \"$LHWMON_EVENT $LHWMON_VALUE $LHWMON_THRESHOLD $LHWMON_UNIT "
                     "$LHWMON_SENSOR_ID\" >> '%1'")
                     .arg(out);
  a.alerts.add(rule);
  a.load = 95.5;
  a.run(1);
  CHECK(test::waitFor([&] { return readFile(out).endsWith(QLatin1Char('\n')); }));
  CHECK_EQ(readFile(out).toStdString(), std::string("raised 95.50 90.00 % cpu:load\n"));
  a.load = 20;
  a.run(1);
  CHECK(test::waitFor([&] { return readFile(out).count(QLatin1Char('\n')) == 2; }));
  CHECK(readFile(out).contains(QLatin1String("cleared 20.00")));
}

TEST(alerts_within_the_cooldown_run_nothing) {
  const QTemporaryDir dir;
  const QString out = dir.filePath(QStringLiteral("out"));
  Alerts a;
  Alert rule = loadAlert();
  rule.rule.cooldown = 60;
  rule.command = QStringLiteral("echo x >> '%1'").arg(out);
  a.alerts.add(rule);
  for (int i = 0; i < 3; i++) {
    a.load = 95;
    a.run(2);
    a.load = 20;
    a.run(2);
  }
  CHECK_EQ(a.alerts.history().size(), 6);
  CHECK(a.alerts.history().first().quiet);
  a.run(60);
  a.load = 95;
  a.run(1);
  CHECK(!a.alerts.history().first().quiet);
  CHECK(test::waitFor([&] { return readFile(out).size() >= 4; }));
  CHECK_EQ(readFile(out).toStdString(), std::string("x\nx\n"));
}

TEST(alerts_mark_the_recording) {
  const QTemporaryDir dir;
  Alerts a;
  a.run(1);
  LogSettings log;
  log.channels = QStringList{QStringLiteral("cpu:load")};
  log.interval = 1;
  log.directory = dir.path();
  a.logger.setSettings(log);
  CHECK(a.logger.start());
  a.alerts.add(loadAlert());
  a.load = 96;
  a.run(3);
  const QString path = a.logger.path();
  a.logger.stop();
  CHECK(!a.logger.running());
  const QString text = readFile(path);
  CHECK(text.contains(QLatin1String("96")));
  CHECK(text.contains(a.alerts.history().first().text));
}

// The alert asks for temperatures in °C whatever unit is shown.
TEST(alerts_on_a_temperature_in_fahrenheit) {
  const QTemporaryDir dir;
  const QString out = dir.filePath(QStringLiteral("out"));
  Alerts a;
  a.prefs.setTemperatureUnit(lhw::TemperatureUnit::Fahrenheit);
  a.run(1);
  Alert rule = loadAlert();
  rule.rule.channel = a.catalog.channels()[static_cast<size_t>(a.catalog.cpuTemperature())].id.toStdString();
  rule.rule.threshold = 80;
  rule.command = QStringLiteral("echo \"$LHWMON_VALUE $LHWMON_THRESHOLD\" >> '%1'").arg(out);
  a.alerts.add(rule);
  a.m.cpuTemp(79);
  a.run(1);
  CHECK(a.alerts.history().isEmpty());
  a.m.cpuTemp(85);
  a.run(1);
  a.prefs.setTemperatureUnit(lhw::TemperatureUnit::Celsius);
  CHECK_EQ(a.alerts.history().size(), 1);
  CHECK(test::waitFor([&] { return readFile(out).endsWith(QLatin1Char('\n')); }));
  CHECK_EQ(readFile(out).toStdString(), std::string("185.00 176.00\n"));
}
