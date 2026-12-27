#include <QApplication>
#include <QComboBox>
#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDir>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFile>
#include <QScrollBar>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QThread>
#include <QTreeWidget>
#include <atomic>

#include "AlertManager.h"
#include "AlertsPage.h"
#include "Channels.h"
#include "Desktop.h"
#include "DesktopPage.h"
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

// The desktop's notification service, played by the tests: it can be as slow
// as one that hangs. On a thread and a connection of its own, as the real one.
class Notifications : public QObject, protected QDBusContext {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Notifications")
 public:
  std::atomic<int> calls{0};
  std::atomic<uint> lastReplaces{0};
  std::atomic<int> delayMs{0};
  QString icon;
  QVariantMap hints;

 public slots:
  // NOLINTNEXTLINE(readability-identifier-naming): the name on the bus
  uint Notify(const QString&, uint replaces, const QString& appIcon, const QString&, const QString&, const QStringList&,
              const QVariantMap& moreHints, int) {
    QThread::msleep(static_cast<unsigned long>(delayMs.load()));
    icon = appIcon;
    hints = moreHints;
    lastReplaces = replaces;
    return 100 + static_cast<uint>(++calls);
  }
};

TEST(alerts_do_not_wait_for_the_desktop) {
  if (!test::haveSessionBus()) return;
  QThread thread;
  auto* service = new Notifications;
  service->moveToThread(&thread);
  thread.start();
  bool ready = false;
  QMetaObject::invokeMethod(
      service,
      [service] {
        QDBusConnection bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, QStringLiteral("service"));
        return bus.registerObject(QStringLiteral("/org/freedesktop/Notifications"), service,
                                  QDBusConnection::ExportAllSlots) &&
               bus.registerService(QStringLiteral("org.freedesktop.Notifications"));
      },
      Qt::BlockingQueuedConnection, &ready);
  CHECK(ready);

  Alerts a;
  Alert rule = loadAlert();
  rule.notify = true;
  a.alerts.add(rule);
  service->delayMs = 1500;
  a.load = 97;
  QElapsedTimer clock;
  clock.start();
  a.run(3);
  CHECK(clock.elapsed() < 1000);
  CHECK_EQ(a.alerts.history().size(), 1);
  CHECK(test::waitFor([&] { return service->calls == 1; }));
  CHECK_EQ(service->lastReplaces.load(), 0U);
  // The app's own icon and entry, or the desktop shows neither.
  CHECK_EQ(service->icon.toStdString(), std::string("io.github.anto294.lhwmon"));
  CHECK_EQ(service->hints.value(QStringLiteral("desktop-entry")).toString().toStdString(),
           std::string("io.github.anto294.lhwmon"));

  // Raised again: the same notification, not a second one, even though the
  // alert has moved in the list meanwhile.
  service->delayMs = 0;
  test::waitFor([] { return false; }, 200);  // the answer comes in
  Alert other = loadAlert();
  other.rule.threshold = 200;
  a.alerts.add(other);
  a.load = 10;
  a.run(1);
  a.load = 97;
  a.run(1);
  CHECK(test::waitFor([&] { return service->calls == 2; }));
  CHECK_EQ(service->lastReplaces.load(), 101U);

  QDBusConnection::disconnectFromBus(QStringLiteral("service"));
  service->deleteLater();
  thread.quit();
  thread.wait();
}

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

// Ticking an alert fills the list again: people stay where they were in it.
TEST(alerts_ticked_in_a_long_list) {
  Alerts a;
  a.run(1);
  for (int i = 0; i < 40; i++) a.alerts.add(loadAlert());
  AlertsPage page(&a.alerts, &a.catalog);
  page.resize(700, 420);
  page.show();
  auto* list = page.findChild<QTreeWidget*>();
  CHECK_EQ(list->topLevelItemCount(), 40);
  QApplication::processEvents();
  list->setCurrentItem(list->topLevelItem(30));
  const int at = list->verticalScrollBar()->value();
  CHECK(at > 0);
  list->topLevelItem(30)->setCheckState(0, Qt::Unchecked);
  CHECK(test::waitFor([&] { return !a.alerts.alerts()[30].rule.enabled; }, 1000));
  QApplication::processEvents();
  CHECK(list->topLevelItem(30)->checkState(0) == Qt::Unchecked);
  CHECK(list->currentItem() == list->topLevelItem(30));
  CHECK_EQ(list->verticalScrollBar()->value(), at);
}

// Editing the alert of a device that is not plugged in: it stays that
// device's, unless another sensor is chosen.
TEST(alerts_of_a_missing_sensor_can_be_edited) {
  Alerts a;
  a.run(1);
  Alert gone = loadAlert();
  gone.rule.channel = "some-chip/temp9";
  gone.rule.threshold = 71.234;
  gone.rule.hysteresis = 4.5;
  AlertDialog dialog(&a.alerts, &a.catalog, gone, true);
  auto* sensors = dialog.findChild<QComboBox*>();
  const auto numbers = dialog.findChildren<QDoubleSpinBox*>();
  CHECK_EQ(numbers.size(), 2);
  const Alert same = dialog.alert();
  CHECK_EQ(same.rule.channel, gone.rule.channel);
  CHECK_NEAR(same.rule.threshold, 71.234, 1e-9);
  CHECK_NEAR(same.rule.hysteresis, 4.5, 1e-9);
  for (const auto* n : numbers) CHECK(!n->isEnabled());

  sensors->setCurrentIndex(sensors->findText(QStringLiteral("Processor · Load")));
  for (const auto* n : numbers) CHECK(n->isEnabled());
  const Alert moved = dialog.alert();
  CHECK_EQ(moved.rule.channel, std::string("cpu:load"));
  CHECK_EQ(moved.rule.threshold, 90.0);  // the usual one of a percentage
  CHECK_NEAR(moved.rule.hysteresis, 0, 1e-9);

  sensors->setCurrentIndex(0);
  CHECK_EQ(dialog.alert().rule.channel, gone.rule.channel);
  CHECK_NEAR(dialog.alert().rule.threshold, 71.234, 1e-9);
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

#include "test_alertmanager.moc"

// The tray shows a sensor of a device that is not plugged in: another choice
// on that page does not lose it.
TEST(tray_keeps_a_sensor_that_is_not_there) {
  Alerts a;
  a.run(1);
  QWidget window;
  DesktopManager desktop(&a.catalog, &a.alerts, &a.logger, QStringLiteral("test"), &window);
  DesktopSettings s = desktop.settings();
  s.trayChannel = QStringLiteral("some-chip/temp9");
  desktop.setSettings(s);
  DesktopPage page(&a.catalog, &desktop);
  page.findChild<QSpinBox*>()->setValue(50);
  CHECK_EQ(desktop.settings().panelOpacity, 50);
  CHECK(desktop.settings().trayChannel == QStringLiteral("some-chip/temp9"));
  for (auto* box : page.findChildren<QComboBox*>())
    if (const int i = box->findData(QStringLiteral("cpu:load")); i > 0) box->setCurrentIndex(i);
  CHECK(desktop.settings().trayChannel == QStringLiteral("cpu:load"));
}
