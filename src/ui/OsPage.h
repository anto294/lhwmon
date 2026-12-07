#pragma once

#include <QString>
#include <string>
#include <vector>

#include "OsInfo.h"
#include "SystemProfile.h"
#include "Widgets.h"

struct Snapshot;
class QLabel;
class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;

// Operating system page, in tabs: Overview (distribution, kernel, desktop
// and session, uptime), and in Expert mode Kernel (command line, build,
// security and taint), Modules (every loaded module, filterable) and Boots
// (when the computer started and stopped, and how).
class OsPage : public TabbedPage {
  Q_OBJECT
 public:
  explicit OsPage(const SystemProfile& profile, QWidget* parent = nullptr);
  void onSnapshot(const Snapshot& s);
  void setExpert(bool expert);

  // What a taint flag means: "A proprietary module is loaded".
  static QString taintText(int bit);
  // What a well-known boot parameter does; "" when not known.
  static QString parameterText(const std::string& name);
  // "Full, chosen at boot", "Real-time", ...
  static QString preemptionText(const std::string& model);
  // "KDE Plasma", "GNOME", ... from XDG_CURRENT_DESKTOP.
  static QString desktopName(const QString& xdgDesktop);
  // "Wayland", "X11", "Console".
  static QString sessionName(const QString& type);
  static QString packageManagerName(const std::string& manager);

 private:
  QWidget* buildOverview();
  QWidget* buildKernel();
  QWidget* buildModules();
  QWidget* buildBoots();
  void fillModules(const std::vector<lhw::KernelModule>& modules);
  void applyFilter();
  void fillSecurity();
  QString taintSummary(uint64_t taint, const std::vector<lhw::KernelModule>& modules) const;

  const SystemProfile& profile_;
  LiveInfoCard* kernelCard_ = nullptr;
  LiveInfoCard* desktopCard_ = nullptr;
  LiveInfoCard* runningCard_ = nullptr;
  LiveInfoCard* securityCard_ = nullptr;
  QLineEdit* filter_ = nullptr;
  QTreeWidget* modules_ = nullptr;
  QLabel* moduleCount_ = nullptr;
  QTreeWidgetItem* runningBoot_ = nullptr;  // the boot in progress, its duration kept current
  std::vector<std::string> moduleNames_;    // what the tree shows, to notice changes
  uint64_t taint_ = ~uint64_t(0);           // last shown, to rebuild the taint rows only on change

  int kernelTab_ = -1, modulesTab_ = -1, bootsTab_ = -1;
};
