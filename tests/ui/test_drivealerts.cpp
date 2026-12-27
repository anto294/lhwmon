// Alerts on the drives: how full a file system is, how a drive is.

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QTreeWidget>
#include <algorithm>

#include "AlertManager.h"
#include "AlertsPage.h"
#include "Channels.h"
#include "ReportBuilder.h"
#include "SensorLogger.h"
#include "SensorPrefs.h"
#include "SystemProfile.h"
#include "UiTestSupport.h"

namespace {

constexpr const char* kSerial = "S3CRET-SERIAL-0042";

struct Storage {
  test::Machine m;
  SystemProfile profile;
  SensorPrefs prefs{QStringLiteral("test")};
  std::unique_ptr<ChannelCatalog> catalog;
  std::unique_ptr<SensorLogger> logger;
  std::unique_ptr<AlertManager> alerts;
  std::vector<double> used;  // of each file system, 0..1; negative: not mounted
  std::vector<lhw::NvmeHealth> health;
  bool elevated = false;

  Storage() {
    test::clearSettings();
    addDrive("nvme0n1", "CT500P2SSD8", kSerial, "/", "ext4", "1111-2222", 0.5);
    addDrive("sda", "WDC WD40EFRX", "WD-0001", "/mnt/Data", "btrfs", "3333-4444", 0.7);
    addDrive("sr0", "DVD", "", "/run/media/disc", "iso9660", "2024-01-01", 1);
    catalog = std::make_unique<ChannelCatalog>(profile, m.chips, &prefs);
    logger = std::make_unique<SensorLogger>(catalog.get(), QStringLiteral("test"));
    alerts = std::make_unique<AlertManager>(catalog.get(), logger.get(), QStringLiteral("test"));
  }
  void addDrive(const char* name, const char* model, const char* serial, const char* mount, const char* type,
                const char* uuid, double full) {
    lhw::Drive d;
    d.name = name;
    d.model = model;
    d.serial = serial;
    lhw::Volume v;
    v.name = std::string(name) + "p1";
    v.fsType = type;
    v.fsUuid = uuid;
    d.volumes.push_back(v);
    lhw::MountedFs f;
    f.drive = profile.drives.size();
    f.volume = v.name;
    f.fsType = type;
    f.mountpoints = {mount};
    profile.drives.push_back(d);
    profile.filesystems.push_back(f);
    used.push_back(full);
    lhw::NvmeHealth h;
    h.availableSpare = 100;
    h.percentUsed = 3;
    health.push_back(h);
  }
  Snapshot snapshot() {
    Snapshot s = m.snapshot();
    for (const double u : used) {
      lhw::FsUsage usage;
      usage.total = 1000;
      usage.free = usage.available = static_cast<uint64_t>(1000 * (1 - u));
      s.filesystems.push_back(u < 0 ? std::nullopt : std::optional(usage));
    }
    for (const auto& h : health) {
      DriveHealthReading r;
      r.supported = true;
      if (elevated) r.nvme = h;
      s.health.push_back(r);
    }
    return s;
  }
  void run(int seconds = 1) {
    for (int i = 0; i < seconds; i++) {
      catalog->update(snapshot());
      alerts->onSnapshot();
    }
  }
  // What has gone off, the newest first.
  QStringList raised() const {
    QStringList out;
    for (const AlertRecord& r : alerts->history())
      if (r.raised) out << r.text;
    return out;
  }
  int alertOn(const QString& what) const {
    for (int i = 0; i < alerts->alerts().size(); i++)
      if (alerts->describe(alerts->alerts()[i], false).startsWith(what)) return i;
    return -1;
  }
};

QPushButton* watchButton(const AlertsPage& page) {
  for (auto* b : page.findChildren<QPushButton*>())
    if (b->text() == QStringLiteral("Watch the drives")) return b;
  throw test::Failure{"no button to watch the drives"};
}

}  // namespace

TEST(drive_alerts_at_a_click) {
  Storage s;
  s.run();
  AlertsPage page(s.alerts.get(), s.catalog.get());
  CHECK(!watchButton(page)->isHidden());
  watchButton(page)->click();
  // Two file systems and three drives; a disc is always full.
  CHECK_EQ(s.alerts->alerts().size(), qsizetype{5});
  CHECK(s.alertOn(QStringLiteral("/ · Space in use above 90")) >= 0);
  CHECK(s.alertOn(QStringLiteral("/mnt/Data · Space in use above 90")) >= 0);
  CHECK(s.alertOn(QStringLiteral("CT500P2SSD8: health no longer good")) >= 0);
  CHECK(s.alertOn(QStringLiteral("/run/media/disc")) < 0);
  CHECK(watchButton(page)->isHidden());  // nothing is left to add
  // One taken away can be had again; one changed by the user is not doubled.
  s.alerts->remove(s.alertOn(QStringLiteral("/mnt/Data")));
  CHECK(!watchButton(page)->isHidden());
  watchButton(page)->click();
  CHECK_EQ(s.alerts->alerts().size(), qsizetype{5});
  // The drives tell how worn they are once they can be asked.
  s.elevated = true;
  s.run();
  CHECK(!watchButton(page)->isHidden());
  watchButton(page)->click();
  CHECK(s.alertOn(QStringLiteral("CT500P2SSD8 · Rated endurance used above 90")) >= 0);
}

TEST(drive_alert_of_a_full_file_system) {
  Storage s;
  s.run();
  for (const Alert& a : s.alerts->missingForDrives()) {
    Alert quiet = a;
    quiet.notify = false;
    s.alerts->add(quiet);
  }
  s.run(100);
  CHECK(s.raised().isEmpty());
  s.used[1] = 0.95;
  s.run(30);
  CHECK(s.raised().isEmpty());  // a large file on its way through
  s.run(40);
  CHECK(s.raised() == QStringList{QStringLiteral("/mnt/Data · Space in use above 90.0 %")});
  // Taken out, and back under another name: still the same, once.
  s.used[1] = -1;
  s.run(5);
  std::swap(s.profile.filesystems[0], s.profile.filesystems[1]);
  std::swap(s.used[0], s.used[1]);
  s.used[0] = 0.95;
  s.catalog->devicesAdded(s.profile);
  s.run(100);
  CHECK_EQ(s.raised().size(), qsizetype{1});
}

TEST(drive_alert_of_a_health_that_gets_worse) {
  Storage s;
  s.run();
  for (Alert a : s.alerts->missingForDrives()) {
    a.notify = false;
    s.alerts->add(a);
  }
  s.run(5);  // without administrator access nobody knows
  CHECK(s.raised().isEmpty());
  s.elevated = true;
  s.run(5);
  CHECK(s.raised().isEmpty());
  s.health[0].mediaErrors = 3;
  s.run(2);
  CHECK(s.raised() == QStringList{QStringLiteral("CT500P2SSD8: health no longer good")});
  CHECK(!s.alerts->history().front().value.isEmpty());
  CHECK(!s.alerts->history().front().value.contains(QLatin1Char('2')));  // a word, not a number
}

TEST(drive_health_in_the_alert_dialog) {
  Storage s;
  s.elevated = true;
  s.run();
  Alert a;
  const auto missing = s.alerts->missingForDrives();
  for (const Alert& m : missing)
    if (s.alerts->describe(m).startsWith(QStringLiteral("CT500P2SSD8: health"))) a = m;
  a.rule.threshold = 2.5;
  AlertDialog dialog(s.alerts.get(), s.catalog.get(), a, true);
  const auto boxes = dialog.findChildren<QComboBox*>();
  auto* sensor = boxes[0];
  auto* when = boxes[1];
  auto* threshold = dialog.findChildren<QDoubleSpinBox*>()[0];
  CHECK_EQ(when->currentText().toStdString(), std::string("is failing"));
  CHECK(threshold->isHidden());
  CHECK_NEAR(dialog.alert().rule.threshold, 2.5, 0);
  when->setCurrentIndex(0);
  CHECK_NEAR(dialog.alert().rule.threshold, 1.5, 0);

  // From there to a number and back.
  for (int i = 0; i < sensor->count(); i++)
    if (sensor->itemText(i).startsWith(QStringLiteral("/mnt/Data"))) sensor->setCurrentIndex(i);
  CHECK(!threshold->isHidden());
  CHECK_EQ(when->currentText().toStdString(), std::string("goes above"));
  threshold->setValue(80);
  when->setCurrentIndex(1);
  CHECK_NEAR(dialog.alert().rule.threshold, 80, 0);
  CHECK(dialog.alert().rule.condition == lhw::AlertCondition::Below);
  for (int i = 0; i < sensor->count(); i++)
    if (sensor->itemText(i) == QStringLiteral("WDC WD40EFRX · Health")) sensor->setCurrentIndex(i);
  CHECK_EQ(when->currentText().toStdString(), std::string("is no longer good"));
  CHECK(dialog.alert().rule.condition == lhw::AlertCondition::Above);
}

TEST(drives_are_no_part_of_the_list_of_sensors_in_a_report) {
  Storage s;
  s.elevated = true;
  const Snapshot snapshot = s.snapshot();
  s.catalog->update(snapshot);
  bool space = false;
  for (const Channel& ch : s.catalog->channels()) {
    // Nor does an id say whose it is, to who reads the remote service.
    CHECK(!ch.id.contains(QString::fromLatin1(kSerial)));
    CHECK(!ch.id.contains(QStringLiteral("1111-2222")));
    space = space || ch.id.startsWith(QStringLiteral("fs:"));
    CHECK(!ch.state || (!ch.offered() && ch.offered(true)));  // for alerts, not for graphs
  }
  CHECK(space);
  const lhw::Report report = ReportBuilder(s.profile, &snapshot, s.catalog.get()).build();
  const std::string text = lhw::renderReport(report, lhw::ReportFormat::Json, ReportBuilder::options(true));
  CHECK(text.find("fs:") == std::string::npos);
  CHECK(text.find("drive:") == std::string::npos);
  CHECK(text.find(kSerial) == std::string::npos);
}
