#include "BoardPage.h"

#include <QCoreApplication>
#include <QDate>
#include <QGridLayout>
#include <QHash>
#include <QLabel>
#include <QLocale>
#include <QVBoxLayout>
#include <algorithm>
#include <iterator>
#include <optional>

#include "Format.h"
#include "Icons.h"
#include "Theme.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }

// The value, or "" when the vendor left a placeholder in it.
QString real(const std::string& s) { return lhw::isPlaceholder(s) ? QString() : q(s).simplified(); }

void addRow(InfoSection& s, const QString& field, const QString& value) {
  if (!value.trimmed().isEmpty()) s.rows.push_back({field, value});
}

QLabel* noteLabel(const QString& text, const QColor& color) {
  auto* l = new QLabel(text);
  l->setWordWrap(true);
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

QString seconds(double s) { return QStringLiteral("%1 s").arg(fmt::number(s, s < 10 ? 2 : 1)); }

std::optional<QDate> biosDate(const std::string& text) {
  auto d = lhw::parseBiosDate(text);
  if (!d) return std::nullopt;
  QDate date(d->year, d->month, d->day);
  if (!date.isValid()) return std::nullopt;
  return date;
}

QString longDate(const QDate& d) { return QLocale().toString(d, QStringLiteral("d MMMM yyyy")); }

// "3 months ago": how old the firmware build is.
QString age(const QDate& d) {
  const qint64 days = d.daysTo(QDate::currentDate());
  if (days < 0) return {};
  if (days == 0) return BoardPage::tr("today");
  if (days == 1) return BoardPage::tr("yesterday");
  if (days < 61) return BoardPage::tr("%1 days ago").arg(days);
  const qint64 months = (days * 12 + 182) / 365;
  if (months < 24) return BoardPage::tr("%1 months ago").arg(months);
  return BoardPage::tr("%1 years ago").arg(days / 365);
}

// Board-level monitors that are not a Super I/O chip.
QString boardMonitorName(const lhw::Chip& chip) {
  static const QHash<QString, const char*> names = {
      {QStringLiteral("asus"), QT_TRANSLATE_NOOP("BoardPage", "ASUS WMI (fans, CPU)")},
      {QStringLiteral("asus_wmi_sensors"), QT_TRANSLATE_NOOP("BoardPage", "ASUS WMI sensors")},
      {QStringLiteral("asusec"), QT_TRANSLATE_NOOP("BoardPage", "ASUS embedded controller")},
      {QStringLiteral("gigabyte_wmi"), QT_TRANSLATE_NOOP("BoardPage", "Gigabyte WMI temperatures")},
      {QStringLiteral("acpitz"), QT_TRANSLATE_NOOP("BoardPage", "ACPI thermal zone")},
  };
  auto it = names.find(q(chip.name));
  if (it != names.end()) return BoardPage::tr(it.value());
  return q(chip.displayName);
}

// What each ACPI table is for (signature without the instance number).
const char* acpiTableDescription(const QString& signature) {
  static const QHash<QString, const char*> d = {
      {QStringLiteral("APIC"), QT_TRANSLATE_NOOP("BoardPage", "Interrupt controllers and CPUs (MADT)")},
      {QStringLiteral("BERT"), QT_TRANSLATE_NOOP("BoardPage", "Errors from the previous boot")},
      {QStringLiteral("BGRT"), QT_TRANSLATE_NOOP("BoardPage", "Boot logo")},
      {QStringLiteral("CDIT"), QT_TRANSLATE_NOOP("BoardPage", "Distances between components")},
      {QStringLiteral("CRAT"), QT_TRANSLATE_NOOP("BoardPage", "AMD component resources")},
      {QStringLiteral("DBG2"), QT_TRANSLATE_NOOP("BoardPage", "Debug ports")},
      {QStringLiteral("DBGP"), QT_TRANSLATE_NOOP("BoardPage", "Debug port")},
      {QStringLiteral("DMAR"), QT_TRANSLATE_NOOP("BoardPage", "Intel IOMMU (VT-d)")},
      {QStringLiteral("DSDT"), QT_TRANSLATE_NOOP("BoardPage", "Main device definitions")},
      {QStringLiteral("ECDT"), QT_TRANSLATE_NOOP("BoardPage", "Embedded controller")},
      {QStringLiteral("EINJ"), QT_TRANSLATE_NOOP("BoardPage", "Error injection")},
      {QStringLiteral("ERST"), QT_TRANSLATE_NOOP("BoardPage", "Error record storage")},
      {QStringLiteral("FACP"), QT_TRANSLATE_NOOP("BoardPage", "Fixed hardware and power profile (FADT)")},
      {QStringLiteral("FACS"), QT_TRANSLATE_NOOP("BoardPage", "Firmware control (sleep and wake)")},
      {QStringLiteral("FIDT"), QT_TRANSLATE_NOOP("BoardPage", "Firmware identification")},
      {QStringLiteral("FPDT"), QT_TRANSLATE_NOOP("BoardPage", "Firmware boot performance")},
      {QStringLiteral("HEST"), QT_TRANSLATE_NOOP("BoardPage", "Hardware error sources")},
      {QStringLiteral("HPET"), QT_TRANSLATE_NOOP("BoardPage", "High precision event timer")},
      {QStringLiteral("IVRS"), QT_TRANSLATE_NOOP("BoardPage", "AMD IOMMU (AMD-Vi)")},
      {QStringLiteral("LPIT"), QT_TRANSLATE_NOOP("BoardPage", "Low power idle states")},
      {QStringLiteral("MCFG"), QT_TRANSLATE_NOOP("BoardPage", "PCI Express configuration space")},
      {QStringLiteral("MSDM"), QT_TRANSLATE_NOOP("BoardPage", "Preinstalled software licence")},
      {QStringLiteral("NHLT"), QT_TRANSLATE_NOOP("BoardPage", "Audio endpoints")},
      {QStringLiteral("PCCT"), QT_TRANSLATE_NOOP("BoardPage", "Platform communication channels")},
      {QStringLiteral("PHAT"), QT_TRANSLATE_NOOP("BoardPage", "Platform health")},
      {QStringLiteral("PPTT"), QT_TRANSLATE_NOOP("BoardPage", "Processor topology")},
      {QStringLiteral("SLIC"), QT_TRANSLATE_NOOP("BoardPage", "Preinstalled software licence")},
      {QStringLiteral("SLIT"), QT_TRANSLATE_NOOP("BoardPage", "NUMA distances")},
      {QStringLiteral("SPCR"), QT_TRANSLATE_NOOP("BoardPage", "Serial console")},
      {QStringLiteral("SRAT"), QT_TRANSLATE_NOOP("BoardPage", "Memory and CPU affinity (NUMA)")},
      {QStringLiteral("SSDT"), QT_TRANSLATE_NOOP("BoardPage", "Additional device definitions")},
      {QStringLiteral("TCPA"), QT_TRANSLATE_NOOP("BoardPage", "TPM 1.2 event log")},
      {QStringLiteral("TPM2"), QT_TRANSLATE_NOOP("BoardPage", "TPM 2.0")},
      {QStringLiteral("UEFI"), QT_TRANSLATE_NOOP("BoardPage", "UEFI data")},
      {QStringLiteral("VFCT"), QT_TRANSLATE_NOOP("BoardPage", "AMD video BIOS")},
      {QStringLiteral("WDAT"), QT_TRANSLATE_NOOP("BoardPage", "Watchdog actions")},
      {QStringLiteral("WDRT"), QT_TRANSLATE_NOOP("BoardPage", "Watchdog resources")},
      {QStringLiteral("WSMT"), QT_TRANSLATE_NOOP("BoardPage", "Firmware security mitigations")},
  };
  QString sig = signature;
  while (!sig.isEmpty() && sig.back().isDigit()) sig.chop(1);
  return d.value(sig, nullptr);
}

const char* const kPmProfiles[] = {
    QT_TRANSLATE_NOOP("BoardPage", "Unspecified"),
    QT_TRANSLATE_NOOP("BoardPage", "Desktop"),
    QT_TRANSLATE_NOOP("BoardPage", "Mobile"),
    QT_TRANSLATE_NOOP("BoardPage", "Workstation"),
    QT_TRANSLATE_NOOP("BoardPage", "Enterprise server"),
    QT_TRANSLATE_NOOP("BoardPage", "Small office server"),
    QT_TRANSLATE_NOOP("BoardPage", "Appliance PC"),
    QT_TRANSLATE_NOOP("BoardPage", "Performance server"),
    QT_TRANSLATE_NOOP("BoardPage", "Tablet"),
};

// lupdate picks the chassis names up from here; lhw::chassisTypeName gives the English key.
[[maybe_unused]] const char* const kChassis[] = {
    QT_TRANSLATE_NOOP("Chassis", "Other"),
    QT_TRANSLATE_NOOP("Chassis", "Desktop"),
    QT_TRANSLATE_NOOP("Chassis", "Low Profile Desktop"),
    QT_TRANSLATE_NOOP("Chassis", "Pizza Box"),
    QT_TRANSLATE_NOOP("Chassis", "Mini Tower"),
    QT_TRANSLATE_NOOP("Chassis", "Tower"),
    QT_TRANSLATE_NOOP("Chassis", "Portable"),
    QT_TRANSLATE_NOOP("Chassis", "Laptop"),
    QT_TRANSLATE_NOOP("Chassis", "Notebook"),
    QT_TRANSLATE_NOOP("Chassis", "Hand Held"),
    QT_TRANSLATE_NOOP("Chassis", "Docking Station"),
    QT_TRANSLATE_NOOP("Chassis", "All in One"),
    QT_TRANSLATE_NOOP("Chassis", "Sub Notebook"),
    QT_TRANSLATE_NOOP("Chassis", "Space-saving"),
    QT_TRANSLATE_NOOP("Chassis", "Lunch Box"),
    QT_TRANSLATE_NOOP("Chassis", "Main Server Chassis"),
    QT_TRANSLATE_NOOP("Chassis", "Rack Mount Chassis"),
    QT_TRANSLATE_NOOP("Chassis", "Sealed-case PC"),
    QT_TRANSLATE_NOOP("Chassis", "Tablet"),
    QT_TRANSLATE_NOOP("Chassis", "Convertible"),
    QT_TRANSLATE_NOOP("Chassis", "Detachable"),
    QT_TRANSLATE_NOOP("Chassis", "IoT Gateway"),
    QT_TRANSLATE_NOOP("Chassis", "Embedded PC"),
    QT_TRANSLATE_NOOP("Chassis", "Mini PC"),
    QT_TRANSLATE_NOOP("Chassis", "Stick PC"),
};

// SMBIOS field names, as /sys/class/dmi/id calls them.
const char* dmiFieldLabel(const std::string& key) {
  static const QHash<QString, const char*> l = {
      {QStringLiteral("bios_date"), QT_TRANSLATE_NOOP("BoardPage", "Firmware date")},
      {QStringLiteral("bios_release"), QT_TRANSLATE_NOOP("BoardPage", "Firmware release")},
      {QStringLiteral("bios_vendor"), QT_TRANSLATE_NOOP("BoardPage", "Firmware vendor")},
      {QStringLiteral("bios_version"), QT_TRANSLATE_NOOP("BoardPage", "Firmware version")},
      {QStringLiteral("board_asset_tag"), QT_TRANSLATE_NOOP("BoardPage", "Board asset tag")},
      {QStringLiteral("board_name"), QT_TRANSLATE_NOOP("BoardPage", "Board model")},
      {QStringLiteral("board_vendor"), QT_TRANSLATE_NOOP("BoardPage", "Board manufacturer")},
      {QStringLiteral("board_version"), QT_TRANSLATE_NOOP("BoardPage", "Board revision")},
      {QStringLiteral("chassis_asset_tag"), QT_TRANSLATE_NOOP("BoardPage", "Chassis asset tag")},
      {QStringLiteral("chassis_type"), QT_TRANSLATE_NOOP("BoardPage", "Chassis type")},
      {QStringLiteral("chassis_vendor"), QT_TRANSLATE_NOOP("BoardPage", "Chassis manufacturer")},
      {QStringLiteral("chassis_version"), QT_TRANSLATE_NOOP("BoardPage", "Chassis version")},
      {QStringLiteral("ec_firmware_release"), QT_TRANSLATE_NOOP("BoardPage", "Embedded controller release")},
      {QStringLiteral("product_family"), QT_TRANSLATE_NOOP("BoardPage", "Product family")},
      {QStringLiteral("product_name"), QT_TRANSLATE_NOOP("BoardPage", "Product")},
      {QStringLiteral("product_sku"), QT_TRANSLATE_NOOP("BoardPage", "Product SKU")},
      {QStringLiteral("product_version"), QT_TRANSLATE_NOOP("BoardPage", "Product version")},
      {QStringLiteral("sys_vendor"), QT_TRANSLATE_NOOP("BoardPage", "System manufacturer")},
  };
  return l.value(q(key), nullptr);
}

}  // namespace

BoardPage::BoardPage(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, QWidget* parent)
    : TabbedPage(parent), profile_(profile) {
  addTab(QStringLiteral("overview"), tr("Overview"), buildOverview());
  bootTab_ = addTab(QStringLiteral("boot"), tr("Boot"), buildBoot());
  platformTab_ = addTab(QStringLiteral("platform"), tr("Platform"), buildPlatform(chips));
  setExpert(false);
}

void BoardPage::chipsAdded(const std::vector<lhw::Chip>& chips) { replaceTab(platformTab_, buildPlatform(chips)); }

void BoardPage::setExpert(bool expert) {
  setTabVisible(bootTab_, expert);
  setTabVisible(platformTab_, expert);
}

QString BoardPage::chassisName(int type) {
  const char* name = lhw::chassisTypeName(type);
  return name && *name ? QCoreApplication::translate("Chassis", name) : QString();
}

QString BoardPage::firmwareDate(const std::string& smbios) {
  const auto date = biosDate(smbios);
  return date ? longDate(*date) : q(smbios);
}

QWidget* BoardPage::buildOverview() {
  const auto& c = theme::colors();
  const auto& d = profile_.dmi;
  const auto& fw = profile_.firmware;
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);

  // Banner: the board's name, large.
  auto* banner = new Card;
  banner->setHue(c.accent);
  auto* bh = new QHBoxLayout(banner);
  bh->setContentsMargins(20, 16, 20, 16);
  bh->setSpacing(16);
  bh->addWidget(iconBadge(QStringLiteral("board"), c.accent, 48), 0, Qt::AlignVCenter);
  auto* names = new QVBoxLayout;
  names->setSpacing(2);
  QString model = real(d.boardName);
  QString maker = real(d.boardVendor);
  if (model.isEmpty()) {  // no board fields (some laptops, ARM boards)
    model = real(d.productName);
    maker = real(d.sysVendor);
  }
  if (model.isEmpty()) model = q(profile_.cpu.machine);
  if (model.isEmpty()) model = tr("Unknown motherboard");
  auto* title = new QLabel(model);
  title->setStyleSheet(QStringLiteral("color: %1; font-weight: 700; font-size: 16pt;").arg(c.text.name()));
  title->setTextInteractionFlags(Qt::TextSelectableByMouse);
  title->setWordWrap(true);
  names->addWidget(title);
  QStringList sub;
  if (!maker.isEmpty()) sub << maker;
  if (QString rev = real(d.boardVersion); !rev.isEmpty()) sub << tr("revision %1").arg(rev);
  if (QString ch = chassisName(d.chassisType); !ch.isEmpty()) sub << ch;
  auto* subtitle = new QLabel(sub.join(QStringLiteral("  ·  ")));
  subtitle->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  names->addWidget(subtitle);
  bh->addLayout(names, 1);
  v->addWidget(banner);

  // Tiles.
  auto* tiles = new ResponsiveGrid(190, 4);
  const auto date = biosDate(d.biosDate);

  auto* fwCard = new StatCard(QStringLiteral("chip"), c.violet, tr("Firmware"));
  fwCard->setValue(d.biosVersion.empty() ? QStringLiteral("—") : q(d.biosVersion));
  if (date) {
    const QString a = age(*date);
    fwCard->setDetail(a.isEmpty() ? longDate(*date) : tr("%1, %2").arg(longDate(*date), a));
  }
  tiles->addWidget(fwCard);

  auto* sbCard = new StatCard(QStringLiteral("shield"), c.accent, tr("Secure Boot"));
  if (!fw.uefi) {
    sbCard->setValue(QStringLiteral("—"));
    sbCard->setValueColor(c.faint);
    sbCard->setDetail(tr("Legacy BIOS boot: Secure Boot needs UEFI."));
  } else if (!fw.secureBoot) {
    sbCard->setValue(QStringLiteral("—"));
    sbCard->setValueColor(c.faint);
    sbCard->setDetail(tr("The firmware does not report it."));
  } else if (*fw.secureBoot) {
    sbCard->setValue(tr("On"));
    sbCard->setValueColor(c.ok);
    sbCard->setDetail(tr("Only signed boot loaders and kernels start."));
  } else {
    sbCard->setValue(tr("Off"));
    sbCard->setValueColor(c.warn);
    sbCard->setDetail(fw.setupMode ? tr("Setup mode: no keys enrolled yet.") : tr("Any boot loader can start."));
  }
  tiles->addWidget(sbCard);

  auto* tpmCard = new StatCard(QStringLiteral("lock"), c.blue, tr("Security chip"));
  if (profile_.tpm) {
    const auto& t = *profile_.tpm;
    tpmCard->setValue(t.version == 2   ? QStringLiteral("TPM 2.0")
                      : t.version == 1 ? QStringLiteral("TPM 1.2")
                                       : QStringLiteral("TPM"));
    tpmCard->setDetail(t.interface == "CRB" ? tr("Usually built into the processor's firmware (CRB interface).")
                                            : tr("Stores disk encryption and boot measurement keys."));
  } else {
    tpmCard->setValue(tr("None"));
    tpmCard->setValueColor(c.faint);
    tpmCard->setDetail(tr("No TPM found, or it is disabled in the firmware setup."));
  }
  tiles->addWidget(tpmCard);

  if (fw.firmwareTime > 0) {
    auto* boot = new StatCard(QStringLiteral("clock"), c.sky, tr("Firmware startup"));
    boot->setValue(fmt::number(fw.firmwareTime, 1), QStringLiteral("s"));
    QString detail = tr("From power-on to the boot loader.");
    if (fw.loaderTime > 0) detail += QLatin1Char(' ') + tr("Then %1 in the boot loader.").arg(seconds(fw.loaderTime));
    boot->setDetail(detail);
    tiles->addWidget(boot);
  }
  v->addWidget(tiles);

  // Identity cards.
  auto* grid = new ResponsiveGrid(320, 3);
  InfoSection board{tr("Motherboard"), QStringLiteral("board"), {}};
  addRow(board, tr("Manufacturer"), real(d.boardVendor));
  addRow(board, tr("Model"), real(d.boardName));
  addRow(board, tr("Revision"), real(d.boardVersion));
  QStringList sio;
  for (const auto& s : profile_.superIo) sio << q(s.model);
  addRow(board, tr("Sensor chip"), sio.join(QStringLiteral(", ")));
  if (!board.rows.isEmpty()) grid->addWidget(new InfoCard(board));

  InfoSection firmware{tr("Firmware"), QStringLiteral("chip"), {}};
  addRow(firmware, tr("Vendor"), real(d.biosVendor));
  addRow(firmware, tr("Version"), q(d.biosVersion));
  addRow(firmware, tr("Date"), firmwareDate(d.biosDate));
  addRow(firmware, tr("Release"), real(d.biosRelease));
  QString type = tr("Legacy BIOS");
  if (fw.uefi) {
    type = fw.uefiVersion.empty() ? QStringLiteral("UEFI") : q(fw.uefiVersion);
    if (fw.uefiBits > 0) type += QStringLiteral(" · ") + tr("%1-bit").arg(fw.uefiBits);
  }
  addRow(firmware, tr("Type"), type);
  if (fw.secureBoot) addRow(firmware, tr("Secure Boot"), *fw.secureBoot ? tr("On") : tr("Off"));
  grid->addWidget(new InfoCard(firmware));

  InfoSection system{tr("System"), QStringLiteral("summary"), {}};
  addRow(system, tr("Manufacturer"), real(d.sysVendor));
  addRow(system, tr("Product"), real(d.productName));
  addRow(system, tr("Version"), real(d.productVersion));
  addRow(system, tr("Family"), real(d.productFamily));
  addRow(system, tr("SKU"), real(d.productSku));
  addRow(system, tr("Chassis"), chassisName(d.chassisType));
  addRow(system, tr("Chassis manufacturer"), real(d.chassisVendor));
  addRow(system, tr("Chassis version"), real(d.chassisVersion));
  if (system.rows.isEmpty())
    addRow(system, tr("Note"), tr("The firmware does not describe the system."));
  else if (system.rows.size() <= 2)
    addRow(system, tr("Note"), tr("The manufacturer left the other fields empty, as on most self-built PCs."));
  grid->addWidget(new InfoCard(system));
  v->addWidget(grid);
  v->addStretch(1);
  return page;
}

QWidget* BoardPage::buildBoot() {
  const auto& c = theme::colors();
  const auto& fw = profile_.firmware;
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);

  if (!fw.uefi) {
    auto* card = new SectionCard(QStringLiteral("power"), tr("Boot"));
    card->body()->addWidget(
        noteLabel(tr("This system started in legacy BIOS mode (or UEFI with the compatibility module). Boot entries, "
                     "Secure Boot and the firmware boot times are UEFI features."),
                  c.muted));
    v->addWidget(card);
    v->addStretch(1);
    return page;
  }

  auto* entries = new SectionCard(QStringLiteral("layers"), tr("Boot entries"));
  if (fw.bootEntries.empty()) {
    entries->body()->addWidget(noteLabel(tr("The firmware lists no boot entries."), c.muted));
  } else {
    entries->setNote(tr("%n entry(ies)", nullptr, static_cast<int>(fw.bootEntries.size())));
    auto* g = new QGridLayout;
    g->setHorizontalSpacing(16);
    g->setVerticalSpacing(10);
    g->setColumnStretch(1, 1);
    int row = 0;
    for (const auto& e : fw.bootEntries) {
      auto* pos = new QLabel(e.order >= 0 ? QString::number(e.order + 1) : QStringLiteral("—"));
      pos->setStyleSheet(QStringLiteral("color: %1; font-weight: 700;").arg((e.current ? c.accent : c.faint).name()));
      pos->setAlignment(Qt::AlignRight | Qt::AlignTop);
      pos->setToolTip(e.order >= 0 ? tr("Position in the boot order") : tr("Not in the boot order"));

      auto* text = new QWidget;
      auto* tv = new QVBoxLayout(text);
      tv->setContentsMargins(0, 0, 0, 0);
      tv->setSpacing(1);
      auto* name = new QLabel(e.description.empty() ? tr("(no name)") : q(e.description));
      name->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg((e.active ? c.text : c.muted).name()));
      name->setTextInteractionFlags(Qt::TextSelectableByMouse);
      name->setToolTip(QStringLiteral("Boot%1").arg(QString::number(e.number, 16).toUpper().rightJustified(4, '0')));
      tv->addWidget(name);
      QString where;
      if (e.firmwareApp) {
        where = tr("Built into the firmware");
      } else if (e.network) {
        where = tr("Network boot");
      } else {
        QStringList parts;
        if (!e.partition.empty())
          parts << q(e.partition);
        else if (e.partitionNumber > 0)
          parts << tr("partition %1 of a disk not connected now").arg(e.partitionNumber);
        if (!e.filePath.empty()) parts << q(e.filePath);
        where = parts.join(QStringLiteral("  ·  "));
      }
      if (!where.isEmpty()) {
        auto* loc = new QLabel(where);
        loc->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
        loc->setTextInteractionFlags(Qt::TextSelectableByMouse);
        loc->setWordWrap(true);
        if (!e.partitionGuid.empty()) loc->setToolTip(tr("Partition %1").arg(q(e.partitionGuid)));
        tv->addWidget(loc);
      }

      QStringList tags;
      QColor tagColor = c.faint;
      if (e.current) {
        tags << tr("Started this boot");
        tagColor = c.accent;
      }
      if (!e.active) tags << tr("Disabled");
      if (e.hidden) tags << tr("Hidden");
      auto* tag = new QLabel(tags.join(QStringLiteral(" · ")));
      tag->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(tagColor.name()));
      tag->setAlignment(Qt::AlignRight | Qt::AlignTop);

      g->addWidget(pos, row, 0, Qt::AlignTop);
      g->addWidget(text, row, 1);
      g->addWidget(tag, row, 2, Qt::AlignTop);
      row++;
    }
    entries->body()->addLayout(g);
    entries->body()->addWidget(
        noteLabel(tr("The firmware tries the numbered entries in order. The others are kept but only start when "
                     "chosen from the boot menu."),
                  c.faint));
  }
  v->addWidget(entries);

  auto* grid = new ResponsiveGrid(380, 2);
  InfoSection start{tr("Startup"), QStringLiteral("clock"), {}};
  if (fw.firmwareTime > 0) addRow(start, tr("Firmware"), seconds(fw.firmwareTime));
  if (fw.loaderTime > 0) addRow(start, tr("Boot loader"), seconds(fw.loaderTime));
  addRow(start, tr("Boot loader in use"), q(fw.loader));
  addRow(start, tr("Entry started"), q(fw.loaderEntry));
  // FFFFh is not a time.
  if (fw.menuTimeout >= 0)
    addRow(start, tr("Firmware boot menu"),
           fw.menuTimeout == 0xffff ? tr("waits for a choice") : tr("waits %1 s").arg(fw.menuTimeout));
  if (fw.resumeCount > 0 && fw.resumeTime > 0)
    addRow(start, tr("Resume from sleep"),
           fw.resumeCount == 1
               ? tr("%1 in the firmware").arg(seconds(fw.resumeTime))
               : tr("%1 in the firmware (average of %2)").arg(seconds(fw.resumeTime)).arg(fw.resumeCount));
  addRow(start, tr("Restart into setup"), fw.setupRebootSupported ? tr("Supported") : tr("Not supported"));
  grid->addWidget(new InfoCard(start));

  InfoSection sb{tr("Secure Boot"), QStringLiteral("shield"), {}};
  if (!fw.secureBoot) {
    addRow(sb, tr("State"), tr("Not reported by the firmware"));
  } else {
    addRow(sb, tr("State"), *fw.secureBoot ? tr("On") : tr("Off"));
    QString mode = tr("User mode: keys enrolled");
    if (fw.setupMode) mode = tr("Setup mode: no platform key, anyone can enrol keys");
    if (fw.auditMode) mode = tr("Audit mode: signatures checked and logged, not enforced");
    if (fw.deployedMode) mode = tr("Deployed mode: keys locked");
    addRow(sb, tr("Mode"), mode);
  }
  grid->addWidget(new InfoCard(sb));
  v->addWidget(grid);
  v->addStretch(1);
  return page;
}

QWidget* BoardPage::buildPlatform(const std::vector<lhw::Chip>& chips) {
  const auto& c = theme::colors();
  const auto& p = profile_.platform;
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);

  auto* grid = new ResponsiveGrid(320, 3);
  InfoSection sensors{tr("Sensor chips"), QStringLiteral("sensors"), {}};
  for (const auto& s : profile_.superIo) {
    QString value = q(s.model);
    QStringList extra;
    if (s.ioBase > 0) extra << tr("port 0x%1").arg(s.ioBase, 0, 16);
    if (!s.driver.empty()) extra << tr("driver %1").arg(q(s.driver));
    if (!extra.isEmpty()) value += QStringLiteral(" (") + extra.join(QStringLiteral(", ")) + QLatin1Char(')');
    addRow(sensors, tr("Super I/O"), value);
  }
  for (const auto& chip : chips) {
    if (!chip.profile.empty())
      addRow(sensors, tr("Channel names"), tr("%1 from the lm-sensors profile %2").arg(q(chip.name), q(chip.profile)));
  }
  if (profile_.superIo.empty())
    addRow(sensors, tr("Super I/O"),
           tr("No driver loaded. Board fans and voltages usually need nct6775 or it87; laptops report them through "
              "the embedded controller instead."));
  for (const auto& chip : chips) {
    if (chip.chipClass != lhw::ChipClass::Motherboard || !lhw::superIoModel(chip.name).empty()) continue;
    addRow(sensors, tr("Also"), boardMonitorName(chip));
  }
  grid->addWidget(new InfoCard(sensors));

  InfoSection tpm{tr("Security chip"), QStringLiteral("lock"), {}};
  if (profile_.tpm) {
    const auto& t = *profile_.tpm;
    addRow(tpm, tr("Type"),
           t.version == 2   ? QStringLiteral("TPM 2.0")
           : t.version == 1 ? QStringLiteral("TPM 1.2")
                            : QStringLiteral("TPM"));
    addRow(tpm, tr("Interface"), q(t.interface));
    addRow(tpm, tr("Driver"), q(t.driver));
    QStringList banks;
    for (const auto& b : t.banks) banks << q(b);
    addRow(tpm, tr("Hash banks"), banks.join(QStringLiteral(", ")));
  } else {
    addRow(tpm, tr("Type"), tr("None found"));
  }
  grid->addWidget(new InfoCard(tpm));

  InfoSection plat{tr("Platform"), QStringLiteral("power"), {}};
  if (p.acpiPmProfile >= 0 && p.acpiPmProfile < static_cast<int>(std::size(kPmProfiles)))
    addRow(plat, tr("ACPI power profile"), tr(kPmProfiles[p.acpiPmProfile]));
  addRow(plat, tr("Real-time clock"), q(p.rtc));
  addRow(plat, tr("Hardware watchdog"), q(p.watchdog));
  if (plat.rows.isEmpty()) addRow(plat, tr("Details"), tr("None reported"));
  grid->addWidget(new InfoCard(plat));
  v->addWidget(grid);

  if (!p.acpiTables.empty()) {
    auto* acpi = new SectionCard(QStringLiteral("layers"), tr("ACPI tables"));
    acpi->setNote(tr("%1 tables").arg(p.acpiTables.size()));
    QList<BadgeFlow::Badge> badges;
    for (const auto& t : p.acpiTables) {
      const QString sig = q(t);
      const char* what = acpiTableDescription(sig);
      badges.push_back({sig, true, what ? tr(what) : QString()});
    }
    auto* flow = new BadgeFlow;
    flow->setBadges(badges);
    acpi->body()->addWidget(flow);
    acpi->body()->addWidget(noteLabel(
        tr("Tables the firmware hands to the kernel to describe the hardware. Hover one for what it is."), c.faint));
    v->addWidget(acpi);
  }

  if (!profile_.dmiFields.empty()) {
    InfoSection dmi{tr("SMBIOS fields"), QStringLiteral("summary"), {}};
    for (const auto& [key, value] : profile_.dmiFields) {
      const char* label = dmiFieldLabel(key);
      const QString field = label ? tr(label) : q(key);
      QString shown = value.empty() ? tr("(empty)") : q(value);
      if (key == "chassis_type") {
        const int type = QString::fromStdString(value).toInt();
        if (QString name = chassisName(type); !name.isEmpty()) shown = QStringLiteral("%1 (%2)").arg(name, shown);
      } else if (!value.empty() && lhw::isPlaceholder(value)) {
        shown += QStringLiteral("  ") + tr("(placeholder)");
      }
      dmi.rows.push_back({field, shown});
    }
    auto* card = new InfoCard(dmi);
    v->addWidget(card);
    const bool identified = std::any_of(profile_.dmiFields.begin(), profile_.dmiFields.end(), [](const auto& field) {
      return field.first.find("serial") != std::string::npos || field.first == "product_uuid";
    });
    v->addWidget(noteLabel(identified
                               ? tr("Serial numbers and the system UUID are here because lhwmon runs as root.")
                               : tr("Serial numbers and the system UUID are readable only by root and are not shown."),
                           c.faint));
  }
  v->addStretch(1);
  return page;
}
