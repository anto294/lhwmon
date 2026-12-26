#include "DevicesPage.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMap>
#include <QTextDocument>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>

#include "Format.h"
#include "Icons.h"
#include "Sampler.h"
#include "Theme.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }
QString hex4(uint16_t v) { return QStringLiteral("%1").arg(v, 4, 16, QLatin1Char('0')); }

QLabel* label(const QString& text, const QColor& color, bool wrap = true) {
  auto* l = new QLabel(text);
  l->setTextFormat(Qt::PlainText);
  l->setWordWrap(wrap);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(color.name()));
  return l;
}

QString warnSpan(const QString& text) {
  return QStringLiteral("<span style=\"color: %1;\">%2</span>").arg(theme::colors().warn.name(), text.toHtmlEscaped());
}

QWidget* tabPage(QVBoxLayout** layout) {
  auto* page = new QWidget;
  auto* v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);
  *layout = v;
  return page;
}

QString groupIcon(DevicesPage::Group g) {
  switch (g) {
    case DevicesPage::Group::Graphics:
      return QStringLiteral("gpu");
    case DevicesPage::Group::Storage:
      return QStringLiteral("disk");
    case DevicesPage::Group::Network:
      return QStringLiteral("network");
    case DevicesPage::Group::Audio:
      return QStringLiteral("audio");
    case DevicesPage::Group::Usb:
      return QStringLiteral("usb");
    case DevicesPage::Group::Other:
    case DevicesPage::Group::System:
      break;
  }
  return QStringLiteral("chip");
}

// The tree views scroll by themselves, next to a details panel.
// The names are what matters in it: in a narrow window the kind and the last
// column go, which the details next to it tell as well.
class DeviceList : public QTreeWidget {
 protected:
  void resizeEvent(QResizeEvent* e) override {
    QTreeWidget::resizeEvent(e);
    const bool narrow = viewport()->width() < 520;
    for (const int column : {1, 3})
      if (isColumnHidden(column) != narrow) setColumnHidden(column, narrow);
  }
};

QTreeWidget* makeTree(const QStringList& headers) {
  auto* t = new DeviceList;
  t->setColumnCount(static_cast<int>(headers.size()));
  t->setHeaderLabels(headers);
  t->setUniformRowHeights(true);
  t->setIndentation(18);
  t->setAnimated(true);
  t->setMinimumHeight(360);
  t->setSelectionMode(QAbstractItemView::SingleSelection);
  auto* h = t->header();
  h->setStretchLastSection(false);
  h->setSectionResizeMode(0, QHeaderView::Stretch);
  for (int i = 1; i < headers.size(); i++) h->setSectionResizeMode(i, QHeaderView::ResizeToContents);
  return t;
}

void clearLayout(QLayout* l) {
  while (QLayoutItem* it = l->takeAt(0)) {
    if (QWidget* w = it->widget()) w->deleteLater();
    if (QLayout* child = it->layout()) clearLayout(child);
    delete it;
  }
}

constexpr int kKeyRole = Qt::UserRole;

// Another device in the same port keeps the id but gets a new address.
std::string usbKey(const lhw::UsbDevice& d) { return d.id + '#' + std::to_string(d.address); }

}  // namespace

DevicesPage::DevicesPage(const SystemProfile& profile, QWidget* parent) : TabbedPage(parent), profile_(profile) {
  for (const auto& d : profile_.pciDevices) pciLive_.push_back({d.powerState, d.linkNow});
  usb_ = profile_.usbDevices;
  for (const auto& d : usb_) usbIds_.push_back(usbKey(d));
  overviewTab_ = addTab(QStringLiteral("overview"), tr("Overview"), buildOverview());
  pciTab_ = addTab(QStringLiteral("pci"), tr("PCI"), buildPci(), true);
  usbTab_ = addTab(QStringLiteral("usb"), tr("USB"), buildUsb(), true);
  rebuildUsb();
  updateOverview();
  setExpert(false);
}

void DevicesPage::pciChanged() {
  const std::string selected = pciSlot_;
  pciLive_.clear();
  for (const auto& d : profile_.pciDevices) pciLive_.push_back({d.powerState, d.linkNow});
  // They point into the pages that are about to go.
  pciRows_.clear();
  pciItems_.clear();
  pciCard_ = nullptr;
  pciSelected_ = -1;
  replaceTab(overviewTab_, buildOverview());
  replaceTab(pciTab_, buildPci());
  if (const int again = pciIndex(selected); again >= 0) pciTree_->setCurrentItem(pciItems_[again]);
  rebuildUsb();  // under the names of their controllers
  updateOverview();
}

void DevicesPage::setExpert(bool expert) {
  setTabVisible(pciTab_, expert);
  setTabVisible(usbTab_, expert);
}

// --- Names -----------------------------------------------------------------

DevicesPage::Group DevicesPage::pciGroup(const lhw::PciDevice& d) {
  const uint8_t sub = d.subClass();
  switch (d.baseClass()) {
    case 0x01:
      return Group::Storage;
    case 0x02:
    case 0x0d:
      return Group::Network;
    case 0x03:
      return Group::Graphics;
    case 0x04:
      return Group::Audio;
    case 0x08:
      return sub == 0x05 ? Group::Storage : Group::System;  // SD card reader
    case 0x0c:
      if (sub == 0x03) return Group::Usb;
      return sub == 0x05 ? Group::System : Group::Other;
    case 0x05:
    case 0x06:
    case 0x10:
    case 0x11:
    case 0x13:
      return Group::System;
    default:
      return Group::Other;
  }
}

QString DevicesPage::pciClassName(uint32_t classCode) {
  const auto base = static_cast<uint8_t>(classCode >> 16U);
  const auto sub = static_cast<uint8_t>(classCode >> 8U);
  const auto progIf = static_cast<uint8_t>(classCode);
  switch (base) {
    case 0x00:
      return tr("Unclassified device");
    case 0x01:
      switch (sub) {
        case 0x00:
          return tr("SCSI controller");
        case 0x01:
          return tr("IDE controller");
        case 0x04:
          return tr("RAID controller");
        case 0x06:
          return tr("SATA controller");
        case 0x07:
          return tr("SAS controller");
        case 0x08:
          return progIf == 0x02 ? tr("NVMe controller") : tr("Memory card controller");
        default:
          return tr("Storage controller");
      }
    case 0x02:
      return sub == 0x00 ? tr("Ethernet controller") : tr("Network controller");
    case 0x03:
      if (sub == 0x00) return tr("Graphics controller");
      return sub == 0x02 ? tr("3D controller") : tr("Display controller");
    case 0x04:
      if (sub == 0x00) return tr("Video device");
      return sub == 0x01 || sub == 0x03 ? tr("Audio device") : tr("Multimedia controller");
    case 0x05:
      return tr("Memory controller");
    case 0x06:
      switch (sub) {
        case 0x00:
          return tr("Host bridge");
        case 0x01:
          return tr("ISA bridge");
        case 0x04:
          return tr("PCI bridge");
        default:
          return tr("Bridge");
      }
    case 0x07:
      return tr("Communication controller");
    case 0x08:
      if (sub == 0x05) return tr("SD card reader");
      return sub == 0x06 ? tr("IOMMU") : tr("System peripheral");
    case 0x09:
      return tr("Input controller");
    case 0x0c:
      switch (sub) {
        case 0x00:
          return tr("FireWire controller");
        case 0x03:
          if (progIf == 0x30) return tr("USB 3 controller");
          if (progIf == 0x40) return tr("USB4 controller");
          if (progIf == 0x20) return tr("USB 2 controller");
          return tr("USB controller");
        case 0x05:
          return tr("SMBus controller");
        default:
          return tr("Serial bus controller");
      }
    case 0x0d:
      return tr("Wireless controller");
    case 0x10:
      return tr("Encryption controller");
    case 0x11:
      return tr("Signal processing controller");
    case 0x12:
      return tr("Processing accelerator");
    case 0x13:
      return tr("Instrumentation function");
    default:
      return tr("Other device");
  }
}

QString DevicesPage::pciTitle(const lhw::PciDevice& d) {
  std::string vendor = lhw::shortVendor(d.addr.vendor);
  if (vendor.empty()) vendor = lhw::vendorShortName(d.vendorName);
  QString name = q(d.baseClass() == 0x03 ? lhw::marketingName(d.deviceName) : d.deviceName);
  if (name.isEmpty())
    name = QStringLiteral("%1 (%2:%3)").arg(pciClassName(d.classCode), hex4(d.addr.vendor), hex4(d.addr.device));
  const QString v = q(vendor);
  if (v.isEmpty() || name.startsWith(v, Qt::CaseInsensitive)) return name;
  return v + QLatin1Char(' ') + name;
}

QString DevicesPage::usbFunction(const lhw::UsbInterface& i) {
  if (!i.netInterface.empty()) return (i.wireless ? tr("Wi-Fi (%1)") : tr("Network (%1)")).arg(q(i.netInterface));
  switch (i.cls) {
    case 0x01:
      return tr("Audio");
    case 0x02:
      return tr("Communications");
    case 0x03:
      if (i.subClass == 1 && i.protocol == 1) return tr("Keyboard");
      if (i.subClass == 1 && i.protocol == 2) return tr("Mouse");
      return tr("Input");
    case 0x05:
      return tr("Force feedback");
    case 0x06:
      return tr("Camera or scanner");
    case 0x07:
      return tr("Printer");
    case 0x08:
      return tr("Storage");
    case 0x09:
      return tr("Hub");
    case 0x0a:
      return tr("Data");
    case 0x0b:
      return tr("Smart card reader");
    case 0x0d:
      return tr("Content protection");
    case 0x0e:
      return tr("Video");
    case 0x0f:
      return tr("Health device");
    case 0x10:
      return tr("Audio and video");
    case 0x11:
      return tr("USB-C information");
    case 0x12:
      return tr("USB-C bridge");
    case 0xdc:
      return tr("Diagnostics");
    case 0xe0:
      return i.subClass == 1 && i.protocol == 1 ? tr("Bluetooth") : tr("Wireless");
    case 0xef:
      return tr("Miscellaneous");
    case 0xfe:
      return i.subClass == 1 ? tr("Firmware update") : tr("Application-specific");
    default:
      return tr("Vendor-specific");
  }
}

QString DevicesPage::usbKind(const lhw::UsbDevice& d) {
  if (d.rootHub) return tr("Root hub");
  if (d.isHub()) return tr("Hub");
  bool keyboard = false, mouse = false, bluetooth = false, wifi = false, net = false;
  for (const auto& i : d.interfaces) {
    if (!i.netInterface.empty()) (i.wireless ? wifi : net) = true;
    if (i.cls == 0x03 && i.subClass == 1) {
      keyboard = keyboard || i.protocol == 1;
      mouse = mouse || i.protocol == 2;
    }
    if (i.cls == 0xe0 && i.subClass == 1 && i.protocol == 1) bluetooth = true;
  }
  if (wifi) return bluetooth ? tr("Wi-Fi and Bluetooth") : tr("Wi-Fi adapter");
  if (net) return tr("Network adapter");
  if (keyboard && mouse) return tr("Keyboard and mouse");
  if (keyboard) return tr("Keyboard");
  if (mouse) return tr("Mouse");
  if (bluetooth) return tr("Bluetooth adapter");
  switch (d.mainClass()) {
    case 0x00:
    case 0xff:
      return tr("Vendor-specific device");
    case 0x01:
      return tr("Audio device");
    case 0x03:
      return tr("Input device");
    case 0x08:
      return tr("Storage");
    case 0x0e:
      return tr("Camera");
    default:
      break;
  }
  for (const auto& i : d.interfaces) {
    if (i.cls == d.mainClass()) return usbFunction(i);
  }
  lhw::UsbInterface self;
  self.cls = d.cls;
  self.subClass = d.subClass;
  self.protocol = d.protocol;
  return usbFunction(self);
}

QString DevicesPage::usbVersion(const std::string& version) {
  bool ok = false;
  const double v = q(version).trimmed().toDouble(&ok);
  return ok && v > 0 ? QString::number(v, 'f', 1) : q(version);
}

QString DevicesPage::usbTitle(const lhw::UsbDevice& d) {
  if (d.rootHub) return tr("USB %1 root hub").arg(usbVersion(d.version));
  const QString p = q(d.productName.empty() ? d.productDb : d.productName).simplified();
  return p.isEmpty() ? usbKind(d) : p;
}

QString DevicesPage::usbMaker(const lhw::UsbDevice& d) {
  const std::string& m = d.manufacturer;
  if (!m.empty() && !lhw::startsWith(m, "Linux ") && m != "Generic") return q(lhw::vendorShortName(m));
  return q(lhw::vendorShortName(d.vendorDb));
}

QString DevicesPage::powerStateText(const std::string& state) {
  if (state == "D0") return tr("On");
  if (state == "D1" || state == "D2") return tr("Light sleep");
  if (state == "D3hot") return tr("Asleep (power saving)");
  if (state == "D3cold") return tr("Off (no power)");
  if (state.empty() || state == "unknown") return {};
  return q(state);
}

// --- Helpers -----------------------------------------------------------------

int DevicesPage::pciIndex(const std::string& slot) const {
  for (size_t i = 0; i < profile_.pciDevices.size(); i++) {
    if (profile_.pciDevices[i].addr.slot == slot) return static_cast<int>(i);
  }
  return -1;
}

const lhw::PciLiveState* DevicesPage::live(int index) const {
  return index >= 0 && static_cast<size_t>(index) < pciLive_.size() ? &pciLive_[index] : nullptr;
}

QString DevicesPage::pciSummary(int index) const {
  const lhw::PciDevice& d = profile_.pciDevices[index];
  const lhw::PciLiveState* l = live(index);
  QStringList parts;
  parts << pciClassName(d.classCode).toHtmlEscaped();
  if (d.addr.driver.empty())
    parts << warnSpan(tr("no driver"));
  else
    parts << tr("driver %1").arg(q(d.addr.driver)).toHtmlEscaped();
  const lhw::PcieLink now = l ? l->linkNow : d.linkNow;
  if (now.known()) {
    QString link = fmt::pcieLink(now);
    if (d.linkMax.known() && (now.gts < d.linkMax.gts - 0.01 || now.width < d.linkMax.width))
      link += QLatin1Char(' ') + tr("(can do %1)").arg(fmt::pcieLink(d.linkMax));
    parts << link.toHtmlEscaped();
  }
  if (lhw::startsWith(l ? l->powerState : d.powerState, "D3")) parts << tr("asleep").toHtmlEscaped();
  return parts.join(QStringLiteral(" · "));
}

// --- Overview ----------------------------------------------------------------

QWidget* DevicesPage::buildOverview() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);

  static const Group kOrder[] = {Group::Graphics, Group::Storage, Group::Network,
                                 Group::Audio,    Group::Usb,     Group::Other};
  QMap<int, std::vector<int>> byGroup;
  int system = 0;
  for (size_t i = 0; i < profile_.pciDevices.size(); i++) {
    const Group g = pciGroup(profile_.pciDevices[i]);
    if (g == Group::System)
      system++;
    else
      byGroup[static_cast<int>(g)].push_back(static_cast<int>(i));
  }

  auto* grid = new ResponsiveGrid(440, 2);
  for (Group g : kOrder) {
    const auto it = byGroup.constFind(static_cast<int>(g));
    if (it == byGroup.constEnd()) continue;
    QString title;
    switch (g) {
      case Group::Graphics:
        title = tr("Graphics");
        break;
      case Group::Storage:
        title = tr("Storage controllers");
        break;
      case Group::Network:
        title = tr("Network");
        break;
      case Group::Audio:
        title = tr("Audio and video");
        break;
      case Group::Usb:
        title = tr("USB controllers");
        break;
      default:
        title = tr("Other devices");
        break;
    }
    auto* card = new SectionCard(groupIcon(g), title);
    card->body()->setSpacing(12);
    for (int index : *it) {
      auto* row = new QWidget;
      auto* rl = new QVBoxLayout(row);
      rl->setContentsMargins(0, 0, 0, 0);
      rl->setSpacing(2);
      auto* name = label(pciTitle(profile_.pciDevices[index]), c.text);
      name->setTextInteractionFlags(Qt::TextSelectableByMouse);
      auto* detail = label({}, c.muted);
      detail->setTextFormat(Qt::RichText);
      rl->addWidget(name);
      rl->addWidget(detail);
      card->body()->addWidget(row);
      pciRows_.push_back({index, detail});
    }
    card->body()->addStretch(1);  // rows stay at the top when the neighbour card is taller
    grid->addWidget(card);
  }
  v->addWidget(grid);

  usbCard_ = new SectionCard(QStringLiteral("usb"), tr("Plugged into the USB ports"));
  usbList_ = new QVBoxLayout;
  usbList_->setSpacing(12);
  usbCard_->body()->addLayout(usbList_);
  v->addWidget(usbCard_);

  if (profile_.pciDevices.empty()) {
    v->insertWidget(
        0, label(tr("No PCI devices found: this computer has no PCI bus, or /sys/bus/pci cannot be read."), c.muted));
  } else if (system > 0) {
    v->addWidget(label(
        tr("Bridges and built-in system functions (%1) are listed only in the PCI tab, in Expert mode.").arg(system),
        c.faint));
  }
  return page;
}

void DevicesPage::updateOverview() {
  for (const OverviewRow& r : pciRows_) {
    const QString text = pciSummary(r.index);
    if (r.detail->text() != text) r.detail->setText(text);
  }
}

// --- PCI tab -----------------------------------------------------------------

QWidget* DevicesPage::buildPci() {
  const auto& c = theme::colors();
  auto* page = new QWidget;
  auto* h = new QHBoxLayout(page);
  h->setContentsMargins(0, 0, 0, 0);
  h->setSpacing(16);

  pciTree_ = makeTree({tr("Device"), tr("Type"), tr("Driver"), tr("Link")});
  QTreeWidgetItem* first = nullptr;  // selected at start: the boot graphics card, or the first real device
  QTreeWidgetItem* boot = nullptr;
  for (size_t i = 0; i < profile_.pciDevices.size(); i++) {
    const lhw::PciDevice& d = profile_.pciDevices[i];
    const int parent = d.parent.empty() ? -1 : pciIndex(d.parent);
    auto* item = parent >= 0 && static_cast<size_t>(parent) < pciItems_.size() ? new QTreeWidgetItem(pciItems_[parent])
                                                                               : new QTreeWidgetItem(pciTree_);
    const Group g = pciGroup(d);
    item->setText(0, pciTitle(d));
    item->setToolTip(0, QStringLiteral("%1\n%2").arg(pciTitle(d), q(d.addr.slot)));
    item->setIcon(0, icons::icon(groupIcon(g), g == Group::System ? c.faint : c.muted, c.accent));
    item->setText(1, pciClassName(d.classCode));
    item->setText(2, d.addr.driver.empty() ? tr("none") : q(d.addr.driver));
    if (d.addr.driver.empty()) item->setForeground(2, g == Group::System ? c.faint : c.warn);
    item->setText(3, fmt::pcieLink(d.linkNow));
    item->setData(0, kKeyRole, static_cast<int>(i));
    pciItems_.push_back(item);
    if (d.bootVga) boot = item;
    if (!first && g != Group::System && g != Group::Usb) first = item;
  }
  pciTree_->expandAll();
  connect(pciTree_, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* item) {
    if (item) showPciDetails(item->data(0, kKeyRole).toInt(), true);
  });
  h->addWidget(pciTree_, 1);

  auto* side = new QWidget;
  side->setMinimumWidth(280);
  side->setMaximumWidth(480);
  pciSide_ = new QVBoxLayout(side);
  pciSide_->setContentsMargins(0, 0, 0, 0);
  pciSide_->addStretch(1);
  prefersWidth(pciSide_, 360);
  h->addWidget(side, 0);

  if (boot) first = boot;
  if (!first && !pciItems_.empty()) first = pciItems_.front();
  if (first) pciTree_->setCurrentItem(first);
  return page;
}

void DevicesPage::showPciDetails(int index, bool fresh) {
  if (index < 0 || static_cast<size_t>(index) >= profile_.pciDevices.size()) return;
  // A new card per selection keeps the rows in their natural order.
  if (fresh || !pciCard_) {
    if (pciCard_) {
      pciCard_->hide();
      pciCard_->deleteLater();
    }
    pciCard_ = new LiveInfoCard(groupIcon(pciGroup(profile_.pciDevices[index])), tr("Details"));
    pciSide_->insertWidget(0, pciCard_);
  }
  pciSelected_ = index;
  pciSlot_ = profile_.pciDevices[index].addr.slot;
  fillPci(pciCard_, index);
}

void DevicesPage::fillPci(LiveInfoCard* card, int index) {
  const lhw::PciDevice& d = profile_.pciDevices[index];
  const lhw::PciLiveState* l = live(index);
  card->clearMarks();
  auto row = [card](const char* key, const QString& field, const QString& value, const QString& tip = {}) {
    if (!value.isEmpty()) card->setRow(QLatin1String(key), field, value, tip);
  };
  row("name", tr("Device"), d.deviceName.empty() ? pciTitle(d) : q(d.deviceName));
  row("vendor", tr("Maker"), q(d.vendorName.empty() ? lhw::shortVendor(d.addr.vendor) : d.vendorName));
  row("board", tr("Model"), q(d.subsystemName));
  row("type", tr("Type"), pciClassName(d.classCode));
  QString ids = QStringLiteral("%1:%2").arg(hex4(d.addr.vendor), hex4(d.addr.device));
  if (d.addr.subVendor != 0)
    ids += QStringLiteral(" · ") + tr("subsystem %1:%2").arg(hex4(d.addr.subVendor), hex4(d.addr.subDevice));
  if (d.revision >= 0) ids += QStringLiteral(" · ") + tr("revision %1").arg(d.revision, 2, 16, QLatin1Char('0'));
  row("ids", tr("IDs"), ids);
  row("slot", tr("Address"), q(d.addr.slot));
  if (!d.parent.empty()) {
    const int p = pciIndex(d.parent);
    row("parent", tr("Connected to"),
        p >= 0 ? QStringLiteral("%1 (%2)").arg(pciTitle(profile_.pciDevices[p]), q(d.parent)) : q(d.parent));
  }
  row("driver", tr("Driver"), d.addr.driver.empty() ? tr("None: no driver is using this device") : q(d.addr.driver));

  const lhw::PcieLink now = l ? l->linkNow : d.linkNow;
  if (now.known()) {
    QString link = fmt::pcieLink(now);
    if (d.linkMax.known() && (now.gts < d.linkMax.gts - 0.01 || now.width < d.linkMax.width))
      link = tr("%1, can do %2").arg(link, fmt::pcieLink(d.linkMax));
    row("link", tr("Link"), link,
        tr("Many devices slow their link down while idle to save power, and speed it up again when busy."));
  } else if (d.linkMax.known()) {
    row("link", tr("Link"), tr("Not connected (can do %1)").arg(fmt::pcieLink(d.linkMax)));
  }
  if (d.linkMax.known() || now.known()) {
    QStringList aspm;
    for (const auto& a : d.aspm) aspm << q(a);
    row("aspm", tr("Link power saving"), aspm.isEmpty() ? tr("Off") : aspm.join(QStringLiteral(", ")),
        tr("Active State Power Management: low-power link states the device may enter when idle."));
  }
  row("power", tr("Power state"), powerStateText(l ? l->powerState : d.powerState));

  // Resizable BAR: of the windows that can be resized, the one that can
  // grow the most is the one onto the card's memory (the others are small
  // register windows).
  QStringList windows;
  const lhw::PciBar* aperture = nullptr;
  for (const lhw::PciBar& b : d.bars) {
    if (b.io) continue;
    if (b.maxResizable > 0 && (!aperture || b.maxResizable > aperture->maxResizable)) aperture = &b;
    windows << fmt::bytes(b.size, 0);
  }
  if (aperture) {
    // 256 MiB is what every card has without it; some cannot do more.
    const bool on = aperture->size > (uint64_t{256} << 20U) || aperture->size >= aperture->maxResizable;
    row("rebar", tr("Resizable BAR"),
        on ? tr("On, %1 window").arg(fmt::bytes(aperture->size, 0))
           : tr("Off, %1 window (can be %2)").arg(fmt::bytes(aperture->size, 0), fmt::bytes(aperture->maxResizable, 0)),
        tr("Lets the processor reach all of the card's memory at once instead of through a small window. "
           "It is turned on in the firmware settings."));
  }
  row("bars", tr("Memory windows"), windows.join(QStringLiteral(", ")));
  if (d.iommuGroup >= 0) row("iommu", tr("IOMMU group"), QString::number(d.iommuGroup));
  if (d.numaNode >= 0) row("numa", tr("NUMA node"), QString::number(d.numaNode));
  if (d.irq > 0) row("irq", tr("Interrupt"), QString::number(d.irq));
  if (d.bootVga) row("bootvga", tr("Startup screen"), tr("Shown on this card while the computer starts"));
  card->hideUnmarked();
}

// --- USB tab -----------------------------------------------------------------

QWidget* DevicesPage::buildUsb() {
  auto* page = new QWidget;
  auto* h = new QHBoxLayout(page);
  h->setContentsMargins(0, 0, 0, 0);
  h->setSpacing(16);
  usbTree_ = makeTree({tr("Device"), tr("Type"), tr("Speed"), tr("Power")});
  connect(usbTree_, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem* item) {
    if (item) showUsbDetails(item, true);
  });
  h->addWidget(usbTree_, 1);
  auto* side = new QWidget;
  side->setMinimumWidth(280);
  side->setMaximumWidth(480);
  usbSide_ = new QVBoxLayout(side);
  usbSide_->setContentsMargins(0, 0, 0, 0);
  usbSide_->addStretch(1);
  prefersWidth(usbSide_, 360);
  h->addWidget(side, 0);
  return page;
}

void DevicesPage::rebuildUsb() {
  const auto& c = theme::colors();

  // Overview: what is plugged in (hubs are plumbing, not devices).
  clearLayout(usbList_);
  int shown = 0;
  for (const lhw::UsbDevice& d : usb_) {
    if (d.rootHub || d.isHub()) continue;
    shown++;
    auto* row = new QWidget;
    auto* rl = new QVBoxLayout(row);
    rl->setContentsMargins(0, 0, 0, 0);
    rl->setSpacing(2);
    auto* name = label(usbTitle(d), c.text);
    name->setTextInteractionFlags(Qt::TextSelectableByMouse);
    rl->addWidget(name);
    QStringList parts;
    const QString maker = usbMaker(d);
    if (!maker.isEmpty() && !usbTitle(d).startsWith(maker, Qt::CaseInsensitive)) parts << maker;
    parts << usbKind(d) << fmt::usbSpeed(d.speedMbps);
    if (d.selfPowered)
      parts << tr("own power supply");
    else if (d.maxPowerMa > 0)
      parts << tr("up to %1 mA").arg(d.maxPowerMa);
    parts.removeAll(QString());
    rl->addWidget(label(parts.join(QStringLiteral(" · ")), c.muted));
    if (d.slowerThanCapable()) {
      rl->addWidget(label(tr("A USB %1 device working at USB 2 speed: a faster port, cable or hub would make it "
                             "quicker.")
                              .arg(usbVersion(d.version)),
                          c.warn));
    }
    usbList_->addWidget(row);
  }
  if (shown == 0) usbList_->addWidget(label(tr("Nothing is plugged in."), c.muted));
  usbCard_->setNote(tr("%n device(s)", "", shown));

  // Tree: controller > root hub > hubs and devices, by port.
  const QString keep = usbSelected_;
  usbTree_->blockSignals(true);
  usbTree_->clear();
  QMap<QString, QTreeWidgetItem*> items;
  QTreeWidgetItem* select = nullptr;
  QTreeWidgetItem* firstDevice = nullptr;
  for (const lhw::UsbDevice& d : usb_) {
    QTreeWidgetItem* parent = nullptr;
    if (d.rootHub) {
      const QString key = QStringLiteral("pci:") + q(d.controller);
      parent = items.value(key);
      if (!parent) {
        const int p = pciIndex(d.controller);
        parent = new QTreeWidgetItem(usbTree_);
        parent->setText(0, p >= 0 ? pciTitle(profile_.pciDevices[p]) : q(d.controller));
        parent->setText(1, p >= 0 ? pciClassName(profile_.pciDevices[p].classCode) : tr("USB controller"));
        parent->setIcon(0, icons::icon(QStringLiteral("chip"), c.muted, c.accent));
        parent->setToolTip(0, QStringLiteral("%1\n%2").arg(parent->text(0), q(d.controller)));
        parent->setData(0, kKeyRole, key);
        items.insert(key, parent);
        if (key == keep) select = parent;
      }
    } else {
      parent = items.value(QStringLiteral("usb:") + q(d.parent));
    }
    auto* item = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(usbTree_);
    const QString key = QStringLiteral("usb:") + q(d.id);
    item->setText(0, usbTitle(d));
    item->setToolTip(0, Qt::convertFromPlainText(QStringLiteral("%1\n%2").arg(item->text(0), q(d.id))));
    const bool hub = d.rootHub || d.isHub();
    item->setIcon(0, icons::icon(QStringLiteral("usb"), hub ? c.faint : c.muted, c.accent));
    item->setText(1, usbKind(d));
    item->setText(2, fmt::usbSpeed(d.speedMbps));
    if (!d.rootHub)
      item->setText(3, d.selfPowered      ? tr("Own supply")
                       : d.maxPowerMa > 0 ? QStringLiteral("%1 mA").arg(d.maxPowerMa)
                                          : QString());
    if (d.slowerThanCapable()) item->setForeground(2, c.warn);
    item->setData(0, kKeyRole, key);
    items.insert(key, item);
    if (key == keep) select = item;
    if (!firstDevice && !hub) firstDevice = item;
  }
  usbTree_->expandAll();
  usbTree_->blockSignals(false);
  if (!select) select = firstDevice ? firstDevice : usbTree_->topLevelItem(0);
  if (select) {
    usbTree_->blockSignals(true);
    usbTree_->setCurrentItem(select);
    usbTree_->blockSignals(false);
    showUsbDetails(select, true);
  } else if (usbDetails_) {
    usbDetails_->hide();
    usbDetails_->deleteLater();
    usbDetails_ = nullptr;
    usbSelected_.clear();
  }
}

void DevicesPage::showUsbDetails(QTreeWidgetItem* item, bool fresh) {
  const QString key = item->data(0, kKeyRole).toString();
  if (fresh || !usbDetails_) {
    if (usbDetails_) {
      usbDetails_->hide();
      usbDetails_->deleteLater();
    }
    usbDetails_ = new LiveInfoCard(
        key.startsWith(QLatin1String("pci:")) ? QStringLiteral("chip") : QStringLiteral("usb"), tr("Details"));
    usbSide_->insertWidget(0, usbDetails_);
  }
  usbSelected_ = key;
  if (key.startsWith(QLatin1String("pci:"))) {
    const int p = pciIndex(key.mid(4).toStdString());
    if (p >= 0) fillPci(usbDetails_, p);
    return;
  }
  const std::string id = key.mid(4).toStdString();
  for (const lhw::UsbDevice& d : usb_) {
    if (d.id == id) {
      fillUsb(usbDetails_, d);
      return;
    }
  }
}

void DevicesPage::fillUsb(LiveInfoCard* card, const lhw::UsbDevice& d) {
  card->clearMarks();
  auto row = [card](const char* key, const QString& field, const QString& value, const QString& tip = {}) {
    if (!value.isEmpty()) card->setRow(QLatin1String(key), field, value, tip);
  };
  row("name", tr("Device"), usbTitle(d));
  if (!d.rootHub) row("maker", tr("Maker"), usbMaker(d));
  row("type", tr("Type"), usbKind(d));
  if (d.rootHub) {
    const int p = pciIndex(d.controller);
    row("controller", tr("Controller"), p >= 0 ? pciTitle(profile_.pciDevices[p]) : q(d.controller));
  }
  QString ids = QStringLiteral("%1:%2").arg(hex4(d.vendor), hex4(d.product));
  if (!d.deviceVersion.empty() && !d.rootHub) ids += QStringLiteral(" · ") + tr("version %1").arg(q(d.deviceVersion));
  row("ids", tr("IDs"), ids);
  QString speed = fmt::usbSpeed(d.speedMbps);
  if (d.lanes > 1 && !speed.isEmpty()) speed += QStringLiteral(" · ") + tr("%1 lanes").arg(d.lanes);
  row("speed", tr("Speed"), speed);
  if (!d.version.empty()) row("version", tr("Made for"), QStringLiteral("USB %1").arg(usbVersion(d.version)));
  if (d.slowerThanCapable())
    row("slow", tr("Note"),
        tr("This USB %1 device works at USB 2 speed: it is on a USB 2 port, or a USB 2 cable or hub is in between.")
            .arg(usbVersion(d.version)));
  if (!d.rootHub) {
    QString parent;
    for (const lhw::UsbDevice& p : usb_) {
      if (p.id == d.parent) parent = usbTitle(p);
    }
    row("port", tr("Plugged into"),
        parent.isEmpty() ? tr("Port %1").arg(d.port) : tr("Port %1 of %2").arg(d.port).arg(parent));
  }
  row("address", tr("Bus and address"), tr("Bus %1, device %2").arg(d.bus).arg(d.address));
  if (!d.rootHub)
    row("power", tr("Power"),
        d.selfPowered      ? tr("Own power supply")
        : d.maxPowerMa > 0 ? tr("From the port, up to %1 mA").arg(d.maxPowerMa)
                           : QString());
  QString state;
  if (d.runtimeStatus == "active")
    state = tr("Active");
  else if (d.runtimeStatus == "suspended")
    state = tr("Asleep (power saving)");
  if (!state.isEmpty() && !d.rootHub)
    state += QStringLiteral(" · ") + (d.autosuspend ? tr("may sleep when idle") : tr("always on"));
  row("state", tr("State"), state);
  if (d.remoteWakeup && !d.rootHub && !d.isHub()) row("wake", tr("Can wake the computer"), tr("Yes"));
  if (d.removable == "removable")
    row("removable", tr("Connection"), tr("External port"));
  else if (d.removable == "fixed")
    row("removable", tr("Connection"), tr("Built in"));
  if (d.isHub() || d.rootHub) row("ports", tr("Ports"), QString::number(d.ports));
  if (!d.rootHub) row("serial", tr("Serial number"), q(d.serial));
  QStringList functions;
  for (const auto& i : d.interfaces) {
    QString f = usbFunction(i);
    if (!i.driver.empty()) f += QStringLiteral(" (%1)").arg(q(i.driver));
    functions << f;
  }
  if (!d.rootHub && !d.isHub()) row("functions", tr("Functions and drivers"), functions.join(QStringLiteral("\n")));
  card->hideUnmarked();
}

// --- Live --------------------------------------------------------------------

void DevicesPage::onSnapshot(const Snapshot& s) {
  if (s.pci.size() == profile_.pciDevices.size()) {
    pciLive_ = s.pci;
    for (size_t i = 0; i < pciItems_.size(); i++) {
      const QString link = fmt::pcieLink(pciLive_[i].linkNow);
      if (pciItems_[i]->text(3) != link) pciItems_[i]->setText(3, link);
    }
    updateOverview();
    if (pciCard_ && pciSelected_ >= 0) fillPci(pciCard_, pciSelected_);
  }

  std::vector<std::string> ids;
  ids.reserve(s.usb.size());
  for (const auto& d : s.usb) ids.push_back(usbKey(d));
  usb_ = s.usb;
  if (ids != usbIds_) {
    usbIds_ = std::move(ids);
    rebuildUsb();
  } else if (QTreeWidgetItem* item = usbTree_->currentItem()) {
    showUsbDetails(item, false);
  }
}
