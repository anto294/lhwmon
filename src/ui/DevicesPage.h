#pragma once

#include <QString>
#include <vector>

#include "DeviceTree.h"
#include "SystemProfile.h"
#include "Widgets.h"

struct Snapshot;
class QLabel;
class QTreeWidget;
class QTreeWidgetItem;
class QVBoxLayout;

// Devices page, in tabs: Overview (the PCI devices that matter, by kind,
// and what is plugged into the USB ports), and in Expert mode PCI and USB
// (the full trees, with every detail of the selected device next to them).
class DevicesPage : public TabbedPage {
  Q_OBJECT
 public:
  explicit DevicesPage(const SystemProfile& profile, QWidget* parent = nullptr);
  void onSnapshot(const Snapshot& s);
  void setExpert(bool expert);
  // The profile has other PCI devices than before (the USB ones come with
  // each snapshot).
  void pciChanged();

  // The overview card a PCI function goes to; System ones (bridges, host
  // and platform functions) are only in the PCI tab.
  enum class Group { Graphics, Storage, Network, Audio, Usb, Other, System };
  static Group pciGroup(const lhw::PciDevice& d);
  // "NVMe controller", "PCI bridge", "USB 3 controller", ... in the UI language.
  static QString pciClassName(uint32_t classCode);
  // "NVIDIA GeForce RTX 4080", "Intel Ethernet Controller I225-V".
  static QString pciTitle(const lhw::PciDevice& d);
  // "Keyboard", "Wi-Fi and Bluetooth", "Storage", ... for a whole device.
  static QString usbKind(const lhw::UsbDevice& d);
  // "Bluetooth", "Mouse", "Wi-Fi (wlan0)", ... for one of its functions.
  static QString usbFunction(const lhw::UsbInterface& i);
  // The product name, or what it is when it has none.
  static QString usbTitle(const lhw::UsbDevice& d);
  static QString usbMaker(const lhw::UsbDevice& d);
  // "2.00" -> "2.0", "3.20" -> "3.2".
  static QString usbVersion(const std::string& version);
  // "On", "Asleep (power saving)", "Off (no power)".
  static QString powerStateText(const std::string& state);

 private:
  QWidget* buildOverview();
  QWidget* buildPci();
  QWidget* buildUsb();
  void rebuildUsb();
  void updateOverview();
  void showPciDetails(int index, bool fresh);
  void showUsbDetails(QTreeWidgetItem* item, bool fresh);
  void fillPci(LiveInfoCard* card, int index);
  void fillUsb(LiveInfoCard* card, const lhw::UsbDevice& d);
  int pciIndex(const std::string& slot) const;
  const lhw::PciLiveState* live(int index) const;
  QString pciSummary(int index) const;

  const SystemProfile& profile_;
  std::vector<lhw::PciLiveState> pciLive_;  // latest, per profile_.pciDevices
  std::vector<lhw::UsbDevice> usb_;         // what is plugged in right now
  std::vector<std::string> usbIds_;         // usb_'s ids, to notice changes

  struct OverviewRow {
    int index;
    QLabel* detail;
  };
  std::vector<OverviewRow> pciRows_;
  SectionCard* usbCard_ = nullptr;
  QVBoxLayout* usbList_ = nullptr;

  QTreeWidget* pciTree_ = nullptr;
  std::vector<QTreeWidgetItem*> pciItems_;  // per profile_.pciDevices
  QVBoxLayout* pciSide_ = nullptr;
  LiveInfoCard* pciCard_ = nullptr;
  int pciSelected_ = -1;
  std::string pciSlot_;  // the selected one's

  QTreeWidget* usbTree_ = nullptr;
  QVBoxLayout* usbSide_ = nullptr;
  LiveInfoCard* usbDetails_ = nullptr;
  QString usbSelected_;  // "pci:<slot>" or "usb:<id>"

  int overviewTab_ = -1, pciTab_ = -1, usbTab_ = -1;
};
