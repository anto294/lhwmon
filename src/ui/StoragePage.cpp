#include "StoragePage.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QTextDocument>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <functional>
#include <utility>

#include "Format.h"
#include "Icons.h"
#include "Privileges.h"
#include "Sampler.h"
#include "SysFs.h"
#include "Theme.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }
bool has(double v) { return std::isfinite(v); }

void addRow(InfoSection& s, const QString& field, const QString& value) {
  if (!value.trimmed().isEmpty()) s.rows.push_back({field, value});
}

QLabel* label(const QString& text, const QColor& color, bool wrap = true) {
  auto* l = new QLabel(text);
  l->setTextFormat(Qt::PlainText);
  l->setWordWrap(wrap);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(color.name()));
  return l;
}

QWidget* tabPage(QVBoxLayout** layout) {
  auto* page = new QWidget;
  auto* v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);
  *layout = v;
  return page;
}

QString celsius(double c) { return fmt::temperature(c, 0); }

QString count(double v) { return fmt::number(v, 0); }

QString hours(double h) {
  if (!has(h)) return {};
  const QString years =
      h >= 24 * 365 ? QStringLiteral(" (%1)").arg(StoragePage::tr("%1 years").arg(fmt::number(h / (24 * 365), 1)))
                    : QString();
  return StoragePage::tr("%Ln hour(s)", nullptr, static_cast<int>(std::min(h, 1e9))) + years;
}

QColor levelColor(lhw::DriveHealth::Level level) {
  const auto& c = theme::colors();
  switch (level) {
    case lhw::DriveHealth::Level::Good:
      return c.ok;
    case lhw::DriveHealth::Level::Warning:
      return c.warn;
    case lhw::DriveHealth::Level::Bad:
      return c.danger;
    case lhw::DriveHealth::Level::Unknown:
      break;
  }
  return c.muted;
}

// File system type as people know it.
QString fsName(const std::string& type) {
  static const QHash<QString, QString> names = {
      {QStringLiteral("vfat"), QStringLiteral("FAT")},
      {QStringLiteral("exfat"), QStringLiteral("exFAT")},
      {QStringLiteral("ntfs"), QStringLiteral("NTFS")},
      {QStringLiteral("ntfs3"), QStringLiteral("NTFS")},
      {QStringLiteral("crypto_LUKS"), QStringLiteral("LUKS")},
      {QStringLiteral("LVM2_member"), QStringLiteral("LVM")},
      {QStringLiteral("linux_raid_member"), QStringLiteral("RAID")},
      {QStringLiteral("iso9660"), QStringLiteral("ISO 9660")},
  };
  const QString t = q(type);
  return names.value(t, t);
}

const char* const kGptTypes[][2] = {
    {"c12a7328-f81f-11d2-ba4b-00a0c93ec93b", QT_TRANSLATE_NOOP("StoragePage", "EFI system")},
    {"21686148-6449-6e6f-744e-656564454649", QT_TRANSLATE_NOOP("StoragePage", "BIOS boot")},
    {"0fc63daf-8483-4772-8e79-3d69d8477de4", QT_TRANSLATE_NOOP("StoragePage", "Linux data")},
    {"4f68bce3-e8cd-4db1-96e7-fbcaf984b709", QT_TRANSLATE_NOOP("StoragePage", "Linux root")},
    {"44479540-f297-41b2-9af7-d131d5f0458a", QT_TRANSLATE_NOOP("StoragePage", "Linux root")},
    {"b921b045-1df0-41c3-af44-4c6f280d3fae", QT_TRANSLATE_NOOP("StoragePage", "Linux root")},
    {"933ac7e1-2eb4-4f13-b844-0e14e2aef915", QT_TRANSLATE_NOOP("StoragePage", "Linux home")},
    {"0657fd6d-a4ab-43c4-84e5-0933c84b4f4f", QT_TRANSLATE_NOOP("StoragePage", "Linux swap")},
    {"e6d6d379-f507-44c2-a23c-238f2a3df928", QT_TRANSLATE_NOOP("StoragePage", "Linux LVM")},
    {"a19d880f-05fc-4d3b-a006-743f0f84911e", QT_TRANSLATE_NOOP("StoragePage", "Linux RAID")},
    {"ca7d7ccb-63ed-4c53-861c-1742536059cc", QT_TRANSLATE_NOOP("StoragePage", "Linux encrypted")},
    {"bc13c2ff-59e6-4262-a352-b275fd6f7172", QT_TRANSLATE_NOOP("StoragePage", "Linux extended boot")},
    {"3b8f8425-20e0-4f3b-907f-1a25a76f98e8", QT_TRANSLATE_NOOP("StoragePage", "Linux server data")},
    {"4d21b016-b534-45c2-a9fb-5c16e091fd2d", QT_TRANSLATE_NOOP("StoragePage", "Linux variable data")},
    {"8484680c-9521-48c6-9c11-b0720656f69e", QT_TRANSLATE_NOOP("StoragePage", "Linux /usr")},
    {"ebd0a0a2-b9e5-4433-87c0-68b6b72699c7", QT_TRANSLATE_NOOP("StoragePage", "Windows data")},
    {"e3c9e316-0b5c-4db8-817d-f92df00215ae", QT_TRANSLATE_NOOP("StoragePage", "Windows reserved")},
    {"de94bba4-06d1-4d40-a16a-bfd50179d6ac", QT_TRANSLATE_NOOP("StoragePage", "Windows recovery")},
    {"48465300-0000-11aa-aa11-00306543ecac", QT_TRANSLATE_NOOP("StoragePage", "Apple HFS+")},
    {"7c3457ef-0000-11aa-aa11-00306543ecac", QT_TRANSLATE_NOOP("StoragePage", "Apple APFS")},
    {"6a898cc3-1dd2-11b2-99a6-080020736631", QT_TRANSLATE_NOOP("StoragePage", "ZFS")},
    {"0x83", QT_TRANSLATE_NOOP("StoragePage", "Linux data")},
    {"0x82", QT_TRANSLATE_NOOP("StoragePage", "Linux swap")},
    {"0x8e", QT_TRANSLATE_NOOP("StoragePage", "Linux LVM")},
    {"0xfd", QT_TRANSLATE_NOOP("StoragePage", "Linux RAID")},
    {"0x7", QT_TRANSLATE_NOOP("StoragePage", "NTFS or exFAT")},
    {"0xb", QT_TRANSLATE_NOOP("StoragePage", "FAT32")},
    {"0xc", QT_TRANSLATE_NOOP("StoragePage", "FAT32")},
    {"0xe", QT_TRANSLATE_NOOP("StoragePage", "FAT16")},
    {"0xef", QT_TRANSLATE_NOOP("StoragePage", "EFI system")},
    {"0x5", QT_TRANSLATE_NOOP("StoragePage", "Extended")},
    {"0xf", QT_TRANSLATE_NOOP("StoragePage", "Extended")},
    {"0x27", QT_TRANSLATE_NOOP("StoragePage", "Windows recovery")},
};

const char* const kReasons[][2] = {
    {"spare low", QT_TRANSLATE_NOOP("StoragePage", "spare blocks below the safe level")},
    {"temperature", QT_TRANSLATE_NOOP("StoragePage", "temperature out of range")},
    {"reliability", QT_TRANSLATE_NOOP("StoragePage", "reliability degraded by errors")},
    {"read only", QT_TRANSLATE_NOOP("StoragePage", "switched to read-only")},
    {"backup failed", QT_TRANSLATE_NOOP("StoragePage", "power-loss backup failed")},
    {"persistent memory", QT_TRANSLATE_NOOP("StoragePage", "persistent memory no longer reliable")},
    {"media errors", QT_TRANSLATE_NOOP("StoragePage", "data errors on the flash")},
    {"endurance used", QT_TRANSLATE_NOOP("StoragePage", "rated endurance used up")},
    {"failing attribute", QT_TRANSLATE_NOOP("StoragePage", "an attribute is below its limit")},
    {"failed in the past", QT_TRANSLATE_NOOP("StoragePage", "an attribute was below its limit in the past")},
    {"reallocated sectors", QT_TRANSLATE_NOOP("StoragePage", "sectors replaced by spares")},
    {"pending sectors", QT_TRANSLATE_NOOP("StoragePage", "unstable sectors waiting to be replaced")},
    {"uncorrectable sectors", QT_TRANSLATE_NOOP("StoragePage", "sectors that could not be read")},
    {"self-test failed", QT_TRANSLATE_NOOP("StoragePage", "the last self-test failed")},
};

// For lupdate: the names ataAttributeName() returns, translated where shown.
[[maybe_unused]] const char* const kAttributes[] = {
    QT_TRANSLATE_NOOP("StoragePage", "Read error rate"),
    QT_TRANSLATE_NOOP("StoragePage", "Throughput performance"),
    QT_TRANSLATE_NOOP("StoragePage", "Spin-up time"),
    QT_TRANSLATE_NOOP("StoragePage", "Start/stop count"),
    QT_TRANSLATE_NOOP("StoragePage", "Reallocated sectors"),
    QT_TRANSLATE_NOOP("StoragePage", "Seek error rate"),
    QT_TRANSLATE_NOOP("StoragePage", "Seek time performance"),
    QT_TRANSLATE_NOOP("StoragePage", "Power-on hours"),
    QT_TRANSLATE_NOOP("StoragePage", "Spin-up retries"),
    QT_TRANSLATE_NOOP("StoragePage", "Calibration retries"),
    QT_TRANSLATE_NOOP("StoragePage", "Power cycles"),
    QT_TRANSLATE_NOOP("StoragePage", "Soft read error rate"),
    QT_TRANSLATE_NOOP("StoragePage", "Helium level"),
    QT_TRANSLATE_NOOP("StoragePage", "Available reserved space"),
    QT_TRANSLATE_NOOP("StoragePage", "Program fail count"),
    QT_TRANSLATE_NOOP("StoragePage", "Erase fail count"),
    QT_TRANSLATE_NOOP("StoragePage", "Wear levelling count"),
    QT_TRANSLATE_NOOP("StoragePage", "Unexpected power losses"),
    QT_TRANSLATE_NOOP("StoragePage", "Used reserved blocks"),
    QT_TRANSLATE_NOOP("StoragePage", "Unused reserved blocks"),
    QT_TRANSLATE_NOOP("StoragePage", "Runtime bad blocks"),
    QT_TRANSLATE_NOOP("StoragePage", "End-to-end errors"),
    QT_TRANSLATE_NOOP("StoragePage", "Reported uncorrectable errors"),
    QT_TRANSLATE_NOOP("StoragePage", "Command timeouts"),
    QT_TRANSLATE_NOOP("StoragePage", "High fly writes"),
    QT_TRANSLATE_NOOP("StoragePage", "Airflow temperature"),
    QT_TRANSLATE_NOOP("StoragePage", "Shock events"),
    QT_TRANSLATE_NOOP("StoragePage", "Power-off retracts"),
    QT_TRANSLATE_NOOP("StoragePage", "Load/unload cycles"),
    QT_TRANSLATE_NOOP("StoragePage", "Temperature"),
    QT_TRANSLATE_NOOP("StoragePage", "Hardware ECC recovered"),
    QT_TRANSLATE_NOOP("StoragePage", "Reallocation events"),
    QT_TRANSLATE_NOOP("StoragePage", "Pending sectors"),
    QT_TRANSLATE_NOOP("StoragePage", "Offline uncorrectable sectors"),
    QT_TRANSLATE_NOOP("StoragePage", "Interface CRC errors"),
    QT_TRANSLATE_NOOP("StoragePage", "Write error rate"),
    QT_TRANSLATE_NOOP("StoragePage", "Lifetime remaining"),
    QT_TRANSLATE_NOOP("StoragePage", "Flying height"),
    QT_TRANSLATE_NOOP("StoragePage", "Disk shift"),
    QT_TRANSLATE_NOOP("StoragePage", "Loaded hours"),
    QT_TRANSLATE_NOOP("StoragePage", "Load retries"),
    QT_TRANSLATE_NOOP("StoragePage", "Load friction"),
    QT_TRANSLATE_NOOP("StoragePage", "Load-in time"),
    QT_TRANSLATE_NOOP("StoragePage", "Life left"),
    QT_TRANSLATE_NOOP("StoragePage", "Endurance remaining"),
    QT_TRANSLATE_NOOP("StoragePage", "Media wearout indicator"),
    QT_TRANSLATE_NOOP("StoragePage", "Erase count"),
    QT_TRANSLATE_NOOP("StoragePage", "Good block count"),
    QT_TRANSLATE_NOOP("StoragePage", "Head flying hours"),
    QT_TRANSLATE_NOOP("StoragePage", "Total LBAs written"),
    QT_TRANSLATE_NOOP("StoragePage", "Total LBAs read"),
    QT_TRANSLATE_NOOP("StoragePage", "Host sectors written"),
    QT_TRANSLATE_NOOP("StoragePage", "Host program pages"),
    QT_TRANSLATE_NOOP("StoragePage", "Background program pages"),
    QT_TRANSLATE_NOOP("StoragePage", "NAND writes"),
    QT_TRANSLATE_NOOP("StoragePage", "Read error retry rate"),
    QT_TRANSLATE_NOOP("StoragePage", "Free fall events"),
};

}  // namespace

// Live widgets of one drive.
struct StoragePage::DriveView {
  size_t index = 0;
  std::string identity;
  lhw::Series read{120}, write{120};
  SectionCard* card = nullptr;
  QLabel* readValue = nullptr;
  QLabel* writeValue = nullptr;
  QLabel* busyValue = nullptr;
  QLabel* tempValue = nullptr;
  QLabel* tempCaption = nullptr;
  QLabel* healthLine = nullptr;
  LiveChart* chart = nullptr;
  LiveInfoCard* health = nullptr;    // Health tab
  LiveInfoCard* activity = nullptr;  // Drives tab
};

StoragePage::StoragePage(const SystemProfile& profile, Privileges* privileges, QWidget* parent)
    : TabbedPage(parent), profile_(profile), privileges_(privileges) {
  views_ = makeViews();
  overviewTab_ = addTab(QStringLiteral("overview"), tr("Overview"), buildOverview());
  healthTab_ = addTab(QStringLiteral("health"), tr("Health"), buildHealth());
  drivesTab_ = addTab(QStringLiteral("drives"), tr("Drives"), buildDrives());
  setExpert(false);
}

StoragePage::~StoragePage() = default;

std::vector<std::unique_ptr<StoragePage::DriveView>> StoragePage::makeViews() const {
  std::vector<std::unique_ptr<DriveView>> views;
  for (size_t i = 0; i < profile_.drives.size(); i++) {
    auto view = std::make_unique<DriveView>();
    view->index = i;
    view->identity = lhw::driveIdentity(profile_.drives[i]);
    for (const auto& before : views_) {
      if (before->identity != view->identity) continue;
      view->read = before->read;
      view->write = before->write;
    }
    views.push_back(std::move(view));
  }
  return views;
}

void StoragePage::drivesChanged() {
  // The charts on the page draw what is in the views: the ones of before must
  // last until the page has new charts.
  const auto before = std::exchange(views_, makeViews());
  replaceTab(overviewTab_, buildOverview());
  replaceTab(healthTab_, buildHealth());
  replaceTab(drivesTab_, buildDrives());
}

void StoragePage::setExpert(bool expert) {
  setTabVisible(healthTab_, expert);
  setTabVisible(drivesTab_, expert);
}

QString StoragePage::driveTitle(const lhw::Drive& d) {
  QString model = q(d.model).simplified();
  const QString vendor = q(d.vendor).simplified();
  if (!vendor.isEmpty() && !model.startsWith(vendor, Qt::CaseInsensitive)) model = vendor + QLatin1Char(' ') + model;
  return model.isEmpty() ? q(d.name) : model;
}

QString StoragePage::transportName(const std::string& t) {
  if (t == "MMC") return tr("SD / eMMC");
  if (t == "Virtual") return tr("Virtual disk");
  if (t == "Optical") return tr("Optical drive");
  if (t.empty()) return tr("SCSI / other");
  return q(t);
}

QString StoragePage::partitionTypeName(const std::string& type) {
  QString t = q(type).toLower();
  if (t.startsWith(QLatin1String("0x"))) t = QStringLiteral("0x") + QString::number(t.mid(2).toInt(nullptr, 16), 16);
  for (const auto& e : kGptTypes) {
    if (t == QLatin1String(e[0])) return QCoreApplication::translate("StoragePage", e[1]);
  }
  return {};
}

QString StoragePage::rate(double bps) {
  if (!has(bps)) return QStringLiteral("—");
  if (bps < 1000) return tr("%1 B/s").arg(fmt::number(bps, 0));
  return fmt::bytesDecimal(static_cast<quint64>(bps), bps < 10e6 ? 1 : 0) + QStringLiteral("/s");
}

QString StoragePage::healthLevelText(lhw::DriveHealth::Level level) {
  switch (level) {
    case lhw::DriveHealth::Level::Good:
      return tr("Good");
    case lhw::DriveHealth::Level::Warning:
      return tr("Needs attention");
    case lhw::DriveHealth::Level::Bad:
      return tr("Failing");
    case lhw::DriveHealth::Level::Unknown:
      break;
  }
  return tr("Unknown");
}

QString StoragePage::healthReason(const std::string& key) {
  for (const auto& e : kReasons) {
    if (key == e[0]) return QCoreApplication::translate("StoragePage", e[1]);
  }
  return q(key);
}

QWidget* StoragePage::buildOverview() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);

  // Health needs the helper: say so, with the button right there.
  auto* banner = new Card;
  auto* bl = new QHBoxLayout(banner);
  bl->setContentsMargins(16, 12, 12, 12);
  auto* lockIcon = new QLabel;
  icons::setLabelIcon(lockIcon, QStringLiteral("lock"), c.warn, 20);
  bl->addWidget(lockIcon);
  bl->addWidget(label(Privileges::available()
                          ? tr("Drive health (wear, hours in use, errors) is read from the drives themselves, "
                               "which needs administrator access.")
                          : tr("Drive health (wear, hours in use, errors) is read from the drives themselves, "
                               "which the Flatpak version cannot do: use the AppImage to see it."),
                      c.muted),
                1);
  if (Privileges::available()) {
    auto* unlock = new QPushButton(tr("Unlock"));
    unlock->setCursor(Qt::PointingHandCursor);
    connect(unlock, &QPushButton::clicked, privileges_, &Privileges::unlock);
    bl->addWidget(unlock);
  }
  banner->hide();
  lockBanner_ = banner;
  v->addWidget(banner);

  if (views_.empty()) {
    auto* card = new SectionCard(QStringLiteral("disk"), tr("Storage"));
    card->body()->addWidget(label(tr("No drives found."), c.muted));
    v->addWidget(card);
  }

  fsRows_.assign(profile_.filesystems.size(), {nullptr, nullptr});
  for (auto& view : views_) {
    DriveView& g = *view;
    const lhw::Drive& d = profile_.drives[g.index];
    g.card = new SectionCard(QStringLiteral("disk"), driveTitle(d));

    QStringList sub;
    if (d.size > 0) sub << fmt::bytesDecimal(d.size, d.size >= 1000000000000ULL ? 2 : 0);
    QString conn = transportName(d.transport);
    if (d.linkNow.known())
      conn += QStringLiteral(" · ") + fmt::pcieLink(d.linkNow);
    else if (!d.sataSpeed.empty())
      conn += QStringLiteral(" · ") + q(d.sataSpeed);
    else if (d.usbSpeedMbps > 0)
      conn += QStringLiteral(" · ") + fmt::usbSpeed(d.usbSpeedMbps);
    sub << conn;
    if (d.rotational)
      sub << (d.rpm > 0 ? tr("spinning disk, %1 rpm").arg(d.rpm) : tr("spinning disk"));
    else if (d.transport != "Optical")
      sub << tr("solid state");
    sub << q(d.name);
    g.card->body()->addWidget(label(sub.join(QStringLiteral("  ·  ")), c.muted));

    // Read / write / busy / temperature.
    auto* stats = new QGridLayout;
    stats->setHorizontalSpacing(24);
    stats->setVerticalSpacing(2);
    const auto stat = [&](int col, const QString& caption, const QColor& color, QLabel** value) {
      auto* cap = label(caption, c.muted, false);
      auto* val = new QLabel(QStringLiteral("—"));
      val->setStyleSheet(QStringLiteral("color: %1; font-weight: 700; font-size: 15pt;").arg(color.name()));
      stats->addWidget(cap, 0, col);
      stats->addWidget(val, 1, col);
      *value = val;
      return cap;
    };
    stat(0, tr("Read"), c.accent, &g.readValue);
    stat(1, tr("Write"), c.pink, &g.writeValue);
    stat(2, tr("Busy"), c.text, &g.busyValue);
    g.tempCaption = stat(3, tr("Temperature"), c.text, &g.tempValue);
    stats->setColumnStretch(4, 1);
    g.card->body()->addLayout(stats);

    g.chart = new LiveChart;
    g.chart->setAutoTop(1);
    g.chart->setUnit(QStringLiteral("MB/s"));
    g.chart->setFixedHeight(90);
    g.chart->addSeries(&g.read, c.accent);
    g.chart->addSeries(&g.write, c.pink);
    g.card->body()->addWidget(g.chart);

    g.healthLine = label({}, c.text);
    g.healthLine->setTextFormat(Qt::RichText);
    g.healthLine->hide();
    g.card->body()->addWidget(g.healthLine);

    // The file systems it holds, with the space left.
    auto* fsGrid = new QGridLayout;
    fsGrid->setHorizontalSpacing(16);
    fsGrid->setVerticalSpacing(8);
    fsGrid->setColumnStretch(1, 1);
    fsGrid->setColumnMinimumWidth(0, 150);
    int row = 0;
    for (size_t i = 0; i < profile_.filesystems.size(); i++) {
      const lhw::MountedFs& f = profile_.filesystems[i];
      if (f.drive != g.index) continue;
      auto* where = new ElidedLabel(q(f.mountpoints.front()), Qt::ElideMiddle);
      where->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(c.text.name()));
      where->setTextInteractionFlags(Qt::TextSelectableByMouse);
      QStringList tip;
      for (size_t m = 1; m < f.mountpoints.size(); m++) tip << q(f.mountpoints[m]);
      if (!tip.isEmpty())
        where->setToolTip(Qt::convertFromPlainText(tr("Also mounted at %1").arg(tip.join(QStringLiteral(", ")))));
      QString kind = fsName(f.fsType);
      if (!f.label.empty()) kind += QStringLiteral(" · ") + q(f.label);
      auto* name = new QVBoxLayout;
      name->setSpacing(0);
      name->addWidget(where);
      auto* what = new ElidedLabel(kind);
      what->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
      name->addWidget(what);
      auto* meter = new Meter;
      meter->setMinimumWidth(160);
      auto* free = label({}, c.muted, false);
      free->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
      free->setMinimumWidth(190);
      fsGrid->addLayout(name, row, 0);
      fsGrid->addWidget(meter, row, 1, Qt::AlignVCenter);
      fsGrid->addWidget(free, row, 2);
      fsRows_[i] = {meter, free};
      row++;
    }
    if (row > 0) {
      auto* sep = new QFrame;
      sep->setFixedHeight(1);
      sep->setStyleSheet(QStringLiteral("background: %1;").arg(c.border.name()));
      g.card->body()->addWidget(sep);
      g.card->body()->addLayout(fsGrid);
    } else {
      delete fsGrid;  // nothing mounted: it has no parent to go with
      if (d.transport != "Optical")
        g.card->body()->addWidget(label(lhw::SysFs::inFlatpak()
                                            ? tr("Mounted file systems and free space are not visible from the "
                                                 "Flatpak sandbox.")
                                            : tr("No file system of this drive is mounted."),
                                        c.faint));
    }
    g.card->setNote(QStringLiteral("<span style='color:%1'>■</span> %2 &nbsp; <span style='color:%3'>■</span> %4")
                        .arg(c.accent.name(), tr("read"), c.pink.name(), tr("write")));
    v->addWidget(g.card);
  }
  v->addStretch(1);
  return page;
}

QWidget* StoragePage::buildHealth() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  auto* grid = new ResponsiveGrid(420, 2);
  for (auto& view : views_) {
    view->health = new LiveInfoCard(QStringLiteral("shield"), driveTitle(profile_.drives[view->index]));
    view->health->setRow(QStringLiteral("state"), tr("Health data"), tr("Waiting for the first reading…"));
    grid->addWidget(view->health);
  }
  v->addWidget(grid);
  if (views_.empty()) v->addWidget(label(tr("No drives found."), c.muted));
  v->addWidget(label(tr("Read from the drive itself (NVMe health log or SATA SMART) once a minute. The verdict "
                        "follows the drive's own limits; a single reallocated sector is worth watching, a "
                        "growing count is a reason to replace the drive."),
                     c.faint));
  v->addStretch(1);
  return page;
}

QWidget* StoragePage::buildDrives() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  for (auto& view : views_) {
    DriveView& g = *view;
    const lhw::Drive& d = profile_.drives[g.index];
    auto* heading = new ElidedLabel(driveTitle(d));
    heading->setStyleSheet(QStringLiteral("color: %1; font-weight: 700; font-size: 13pt;").arg(c.text.name()));
    v->addWidget(heading);
    auto* grid = new ResponsiveGrid(380, 2);

    InfoSection id{tr("Identification"), QStringLiteral("disk"), {}};
    addRow(id, tr("Model"), q(d.model).simplified());
    addRow(id, tr("Manufacturer"), q(d.vendor).simplified());
    addRow(id, tr("Serial number"), q(d.serial));
    addRow(id, tr("Firmware"), q(d.firmware));
    if (d.size > 0)
      addRow(id, tr("Capacity"), QStringLiteral("%1 (%2)").arg(fmt::bytesDecimal(d.size, 2), fmt::bytes(d.size, 2)));
    addRow(id, tr("Identifier"), q(d.wwid));
    addRow(id, tr("Device"), QStringLiteral("/dev/%1").arg(q(d.name)));
    grid->addWidget(new InfoCard(id));

    InfoSection conn{tr("Connection"), QStringLiteral("chip"), {}};
    addRow(conn, tr("Interface"), transportName(d.transport));
    if (d.linkNow.known()) {
      QString link = fmt::pcieLink(d.linkNow);
      if (d.linkMax.known() && (d.linkNow.gts < d.linkMax.gts || d.linkNow.width < d.linkMax.width))
        link += QStringLiteral("  ") + tr("(the drive can do %1: the slot is slower)").arg(fmt::pcieLink(d.linkMax));
      addRow(conn, tr("PCIe link"), link);
    }
    addRow(conn, tr("Controller"),
           d.pci.slot.empty() ? q(d.controller) : QStringLiteral("%1 · PCI %2").arg(q(d.controller), q(d.pci.slot)));
    addRow(conn, tr("Controller chip"), q(d.controllerName));
    addRow(conn, tr("SATA link"), q(d.sataSpeed));
    addRow(conn, tr("USB port"), fmt::usbSpeed(d.usbSpeedMbps));
    addRow(conn, tr("Removable"), d.removable ? tr("Yes") : tr("No"));
    grid->addWidget(new InfoCard(conn));

    InfoSection layout{tr("Layout"), QStringLiteral("layers"), {}};
    if (d.rotational)
      addRow(layout, tr("Type"), d.rpm > 0 ? tr("Spinning disk, %1 rpm").arg(d.rpm) : tr("Spinning disk"));
    else if (d.transport != "Optical")
      addRow(layout, tr("Type"), tr("Solid state"));
    if (d.logicalBlock > 0)
      addRow(layout, tr("Sector size"),
             d.physicalBlock > d.logicalBlock
                 ? tr("%1 bytes (%2 bytes physical)").arg(d.logicalBlock).arg(d.physicalBlock)
                 : tr("%1 bytes").arg(d.logicalBlock));
    if (d.partTable == "gpt")
      addRow(layout, tr("Partition table"), QStringLiteral("GPT"));
    else if (d.partTable == "dos")
      addRow(layout, tr("Partition table"), tr("MBR (legacy)"));
    else if (!d.partTable.empty())
      addRow(layout, tr("Partition table"), q(d.partTable));
    addRow(layout, tr("I/O scheduler"),
           d.scheduler == "none" ? tr("none (the drive orders requests itself)") : q(d.scheduler));
    if (d.readOnly) addRow(layout, tr("Write protection"), tr("Read-only"));
    grid->addWidget(new InfoCard(layout));

    g.activity = new LiveInfoCard(QStringLiteral("pulse"), tr("Since the computer started"));
    grid->addWidget(g.activity);
    v->addWidget(grid);

    // Partitions and what sits on them.
    auto* parts = new SectionCard(QStringLiteral("layers"), tr("Partitions"));
    if (d.volumes.empty()) {
      parts->body()->addWidget(label(tr("No partitions."), c.muted));
    } else {
      auto* pg = new QGridLayout;
      pg->setHorizontalSpacing(18);
      pg->setVerticalSpacing(6);
      int row = 0;
      const QStringList headers = {tr("Partition"),   tr("Size"),  tr("Type"),
                                   tr("File system"), tr("Label"), tr("Mounted at")};
      for (int col = 0; col < headers.size(); col++) {
        auto* h = label(headers[col], c.faint, false);
        pg->addWidget(h, row, col);
      }
      row++;
      std::function<void(const lhw::Volume&, int)> addVolume = [&](const lhw::Volume& vol, int depth) {
        QString name = q(vol.name);
        if (!vol.mapper.empty()) name = q(vol.mapper);
        if (depth > 0) name = QString(qsizetype{2} * depth, QLatin1Char(' ')) + QStringLiteral("↳ ") + name;
        QString type = partitionTypeName(vol.partType);
        if (type.isEmpty() && !vol.partName.empty()) type = q(vol.partName);
        if (vol.layer == "crypt") type = tr("Unlocked encrypted volume");
        if (vol.layer == "lvm") type = tr("LVM logical volume");
        if (vol.layer == "raid") type = tr("RAID array %1").arg(q(vol.mapper));
        QString fsText = fsName(vol.fsType);
        if (!vol.fsVersion.empty() && vol.fsType == "vfat") fsText = q(vol.fsVersion);
        QString mounted = q(vol.mountpoints.empty() ? std::string() : vol.mountpoints.front());
        if (vol.mountpoints.size() > 1) mounted = tr("%1 and %2 more").arg(mounted).arg(vol.mountpoints.size() - 1);
        if (vol.swapActive) mounted = tr("in use as swap");
        if (vol.readOnly && !vol.mountpoints.empty()) mounted += QStringLiteral(" ") + tr("(read-only)");
        const QStringList cells = {name, fmt::bytes(vol.size, 1), type, fsText, q(vol.fsLabel), mounted};
        for (int col = 0; col < cells.size(); col++) {
          // Only the size is always short: names of encrypted volumes, labels
          // and folders can be of any length.
          auto* l = new ElidedLabel(cells[col], col == 0 || col == 5 ? Qt::ElideMiddle : Qt::ElideRight);
          l->setStyleSheet(QStringLiteral("color: %1;").arg((col == 0 ? c.text : c.muted).name()));
          l->setTextInteractionFlags(Qt::TextSelectableByMouse);
          if (col == 5 && vol.mountpoints.size() > 1) {
            QStringList all;
            for (const auto& m : vol.mountpoints) all << q(m);
            l->setToolTip(Qt::convertFromPlainText(all.join(QLatin1Char('\n'))));
          }
          pg->addWidget(l, row, col);
        }
        row++;
        for (const auto& child : vol.children) addVolume(child, depth + 1);
      };
      for (const auto& vol : d.volumes) addVolume(vol, 0);
      pg->setColumnStretch(5, 1);
      parts->body()->addLayout(pg);
    }
    v->addWidget(parts);
  }
  if (views_.empty()) v->addWidget(label(tr("No drives found."), c.muted));
  v->addStretch(1);
  return page;
}

void StoragePage::updateHealth(DriveView& g, const DriveHealthReading& r, bool needsAccess) {
  const auto& c = theme::colors();
  const lhw::Drive& d = profile_.drives[g.index];
  std::optional<lhw::DriveHealth> sum;
  if (r.nvme) sum = lhw::summarize(*r.nvme);
  if (r.ata) sum = lhw::summarize(*r.ata, !d.rotational);

  // Overview: the verdict in the card's header, a line of numbers.
  QString note = QStringLiteral("<span style='color:%1'>■</span> %2 &nbsp; <span style='color:%3'>■</span> %4")
                     .arg(c.accent.name(), tr("read"), c.pink.name(), tr("write"));
  if (sum) {
    note = QStringLiteral("<span style='color:%1; font-weight:600'>● %2</span> &nbsp; %3")
               .arg(levelColor(sum->level).name(), healthLevelText(sum->level), note);
    QStringList bits;
    if (!sum->reasons.empty()) {
      QStringList why;
      for (const auto& k : sum->reasons) why << healthReason(k);
      bits << QStringLiteral("<span style='color:%1'>%2</span>")
                  .arg(levelColor(sum->level).name(), why.join(QStringLiteral(", ")).toHtmlEscaped());
    }
    if (has(sum->wearPercent)) bits << tr("%1 % of rated endurance used").arg(fmt::number(sum->wearPercent, 0));
    if (has(sum->powerOnHours))
      bits << tr("%Ln hour(s) in use", nullptr, static_cast<int>(std::min(sum->powerOnHours, 1e9)));
    if (has(sum->bytesWritten))
      bits << tr("%1 written").arg(fmt::bytesDecimal(static_cast<quint64>(sum->bytesWritten), 1));
    g.healthLine->setText(bits.join(QStringLiteral(" &nbsp;·&nbsp; ")));
    g.healthLine->setVisible(!bits.isEmpty());
  } else {
    g.healthLine->hide();
  }
  g.card->setNote(note);

  // Health tab.
  LiveInfoCard* h = g.health;
  if (!h) return;
  h->clearMarks();
  if (!r.supported) {
    h->setRow(QStringLiteral("state"), tr("Health data"), tr("Not available for this kind of drive."));
  } else if (!sum) {
    QString why;
    if (needsAccess)
      why = tr("Needs administrator access: use the button at the top right.");
    else if (!r.read)
      why = tr("Waiting for the first reading…");
    else if (r.error == "standby")
      why = tr("The disk is asleep: its health is read once it spins up again, not to wake it.");
    else if (r.error == "not a device" || r.error == "no such device")
      why = tr("The drive's device node is missing.");
    else
      why =
          tr("The drive did not answer (%1). Many USB enclosures do not pass health requests through.").arg(q(r.error));
    h->setRow(QStringLiteral("state"), tr("Health data"), why);
  } else {
    QString verdict = healthLevelText(sum->level);
    if (!sum->reasons.empty()) {
      QStringList why;
      for (const auto& k : sum->reasons) why << healthReason(k);
      verdict += QStringLiteral(": ") + why.join(QStringLiteral(", "));
    }
    h->setRow(QStringLiteral("verdict"), tr("Verdict"), verdict);
    if (r.nvme) {
      const lhw::NvmeHealth& n = *r.nvme;
      h->setRow(QStringLiteral("wear"), tr("Endurance used"), tr("%1 % of what the maker rates").arg(n.percentUsed));
      h->setRow(QStringLiteral("spare"), tr("Spare blocks"),
                tr("%1 % left (warning below %2 %)").arg(n.availableSpare).arg(n.spareThreshold));
      h->setRow(QStringLiteral("written"), tr("Data written"),
                fmt::bytesDecimal(static_cast<quint64>(n.bytesWritten()), 2));
      h->setRow(QStringLiteral("readb"), tr("Data read"), fmt::bytesDecimal(static_cast<quint64>(n.bytesRead()), 2));
      h->setRow(QStringLiteral("hours"), tr("Power-on time"), hours(n.powerOnHours));
      h->setRow(QStringLiteral("cycles"), tr("Power cycles"), count(n.powerCycles));
      h->setRow(QStringLiteral("unsafe"), tr("Unsafe shutdowns"), count(n.unsafeShutdowns),
                tr("Power lost without the drive being told first (a crash, a cut, holding the power button)."));
      h->setRow(QStringLiteral("media"), tr("Data errors"), count(n.mediaErrors),
                tr("Errors the drive could not correct. Anything above zero is worth a backup."));
      h->setRow(QStringLiteral("errlog"), tr("Error log entries"), count(n.errorLogEntries),
                tr("Every error the controller logged, mostly harmless commands the drive rejected."));
      if (has(n.temperature)) h->setRow(QStringLiteral("temp"), tr("Temperature"), celsius(n.temperature));
      for (size_t i = 0; i < n.sensors.size(); i++)
        h->setRow(QStringLiteral("sensor%1").arg(i), tr("Sensor %1").arg(i + 1), celsius(n.sensors[i]));
      h->setRow(QStringLiteral("warnt"), tr("Time above warning temperature"),
                n.warningTempMinutes ? fmt::duration(n.warningTempMinutes * 60.0) : tr("never"));
      h->setRow(QStringLiteral("critt"), tr("Time above critical temperature"),
                n.criticalTempMinutes ? fmt::duration(n.criticalTempMinutes * 60.0) : tr("never"));
      h->setRow(QStringLiteral("busy"), tr("Time busy"), fmt::duration(n.busyMinutes * 60.0));
      h->setRow(QStringLiteral("cmds"), tr("Commands"),
                tr("%1 reads · %2 writes").arg(count(n.hostReads), count(n.hostWrites)));
    }
    if (r.ata) {
      const lhw::AtaSmart& a = *r.ata;
      if (has(sum->wearPercent))
        h->setRow(QStringLiteral("wear"), tr("Endurance used"), tr("%1 %").arg(fmt::number(sum->wearPercent, 0)));
      if (has(sum->powerOnHours)) h->setRow(QStringLiteral("hours"), tr("Power-on time"), hours(sum->powerOnHours));
      if (has(sum->temperature)) h->setRow(QStringLiteral("temp"), tr("Temperature"), celsius(sum->temperature));
      QString test;
      switch (a.selfTestStatus) {
        case 0:
          test = tr("Passed, or never run");
          break;
        case 15:
          test = tr("Running, %1 % left").arg(a.selfTestRemaining);
          break;
        case 1:
        case 2:
          test = tr("Interrupted");
          break;
        default:
          test = tr("Failed (code %1)").arg(a.selfTestStatus);
      }
      h->setRow(QStringLiteral("selftest"), tr("Last self-test"), test);
      for (const auto& at : a.attributes) {
        const std::string name = lhw::ataAttributeName(at.id);
        const QString field = QStringLiteral("%1 · %2").arg(at.id).arg(
            name.empty() ? tr("Vendor specific") : QCoreApplication::translate("StoragePage", name.c_str()));
        QString value = tr("%1 (worst %2, limit %3) · raw %4")
                            .arg(at.value)
                            .arg(at.worst)
                            .arg(at.threshold)
                            .arg(QLocale().toString(static_cast<qulonglong>(lhw::ataRawValue(at))));
        if (at.failingNow())
          value += QStringLiteral("  ") + tr("— below the limit");
        else if (at.failedInPast())
          value += QStringLiteral("  ") + tr("— was below the limit");
        h->setRow(QStringLiteral("a%1").arg(at.id), field, value,
                  at.prefail() ? tr("Pre-failure attribute: below its limit, the drive is expected to fail soon.")
                               : tr("Wear and age attribute."));
      }
      if (!a.checksumOk)
        h->setRow(QStringLiteral("checksum"), tr("Note"), tr("The drive's data block has a bad checksum."));
    }
    h->setRow(QStringLiteral("when"), tr("Read at"),
              QDateTime::fromMSecsSinceEpoch(r.msecsSinceEpoch).toString(QStringLiteral("HH:mm:ss")));
  }
  h->hideUnmarked();
}

void StoragePage::onSnapshot(const Snapshot& s) {
  const auto& c = theme::colors();
  lockBanner_->setVisible(s.healthNeedsAccess && std::none_of(s.health.begin(), s.health.end(),
                                                              [](const DriveHealthReading& r) { return r.hasData(); }));
  for (auto& view : views_) {
    DriveView& g = *view;
    if (g.index >= s.drives.size()) continue;
    const DriveSample& x = s.drives[g.index];
    g.read.push(has(x.io.readBps) ? x.io.readBps / 1e6 : qQNaN());
    g.write.push(has(x.io.writeBps) ? x.io.writeBps / 1e6 : qQNaN());
    g.readValue->setText(rate(x.io.readBps));
    g.writeValue->setText(rate(x.io.writeBps));
    g.busyValue->setText(has(x.io.busy) ? QStringLiteral("%1 %").arg(fmt::number(x.io.busy, 0)) : QStringLiteral("—"));
    double temp = x.temp;
    const DriveHealthReading* hr = g.index < s.health.size() ? &s.health[g.index] : nullptr;
    if (!has(temp) && hr && hr->ata) temp = lhw::summarize(*hr->ata, false).temperature;
    g.tempCaption->setVisible(has(temp));
    g.tempValue->setVisible(has(temp));
    if (has(temp)) {
      g.tempValue->setText(celsius(temp));
      g.tempValue->setStyleSheet(QStringLiteral("color: %1; font-weight: 700; font-size: 15pt;")
                                     .arg(theme::temperatureColor(temp, 80).name()));
    }
    g.chart->update();
    if (hr) updateHealth(g, *hr, s.healthNeedsAccess);

    if (g.activity) {
      LiveInfoCard* a = g.activity;
      a->clearMarks();
      a->setRow(QStringLiteral("read"), tr("Read"), fmt::bytesDecimal(x.readBytes, 1));
      a->setRow(QStringLiteral("written"), tr("Written"), fmt::bytesDecimal(x.writeBytes, 1));
      if (x.discardBytes > 0)
        a->setRow(QStringLiteral("trim"), tr("Freed with TRIM"), fmt::bytesDecimal(x.discardBytes, 1),
                  tr("Space the file system told the drive it no longer uses, so the drive can erase it ahead of "
                     "time."));
      a->setRow(QStringLiteral("busy"), tr("Time busy"), fmt::duration(static_cast<double>(x.ioTicksMs) / 1000.0));
      if (has(x.io.readIops))
        a->setRow(QStringLiteral("iops"), tr("Operations now"),
                  tr("%1 reads/s · %2 writes/s").arg(fmt::number(x.io.readIops, 0), fmt::number(x.io.writeIops, 0)));
      a->hideUnmarked();
    }
  }

  for (size_t i = 0; i < fsRows_.size() && i < s.filesystems.size(); i++) {
    auto [meter, text] = fsRows_[i];
    if (!meter) continue;
    const auto& u = s.filesystems[i];
    if (!u) {
      meter->setValue(0, c.muted);
      text->setText(tr("size unknown"));
      continue;
    }
    const double f = u->usedFraction();
    meter->setValue(f, f > 0.95 ? c.danger : f > 0.85 ? c.warn : c.accent);
    text->setText(tr("%1 free of %2").arg(fmt::bytes(u->available, 1), fmt::bytes(u->total, 1)));
  }
}
