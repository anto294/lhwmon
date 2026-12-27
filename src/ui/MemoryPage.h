#pragma once

#include <QList>
#include <QStringList>
#include <QWidget>
#include <optional>
#include <vector>

#include "Hwmon.h"
#include "Memory.h"
#include "Series.h"
#include "SystemProfile.h"
#include "Widgets.h"

struct Snapshot;
class QGridLayout;
class QLabel;

// Memory page, in tabs: Overview (usage, what fills the RAM, history and
// the installed modules with their temperature), and in Expert mode
// Modules (everything the SPD says) and Details (the /proc/meminfo
// breakdown, swap devices, zram and zswap).
class MemoryPage : public TabbedPage {
  Q_OBJECT
 public:
  MemoryPage(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, QWidget* parent = nullptr);
  // There are more chips than before: the modules' sensors may be among them.
  void chipsAdded(const std::vector<lhw::Chip>& chips);
  void onSnapshot(const Snapshot& s);
  void setExpert(bool expert);

  // "DIMM 1", from the module's SPD address.
  static QString moduleName(const lhw::MemoryModule& m);
  // Static SPD facts of one module, for the Modules tab and the report.
  static InfoSection moduleSection(const lhw::MemoryModule& m);

 private:
  QWidget* buildOverview();
  QWidget* buildModules();
  QWidget* buildDetails();
  void findSensors(const std::vector<lhw::Chip>& chips);
  void updateDetails(const Snapshot& s);
  void updateSwapDevices(const Snapshot& s);

  const SystemProfile& profile_;
  int modulesTab_ = -1, detailsTab_ = -1;

  // Temperature sensor (flat index into Snapshot::sensors) of each module,
  // -1 if none; plus every memory temperature, for the tile.
  std::vector<int> moduleSensor_;
  std::vector<int> memorySensors_;

  lhw::Series used_{300}, swap_{300}, hottest_{90};
  ResponsiveGrid* tiles_;
  StatCard* usedCard_;
  Meter* usedMeter_;
  StatCard* availCard_;
  StatCard* swapCard_;
  Meter* swapMeter_;
  StatCard* tempCard_;
  LiveChart* usedChart_;
  LiveChart* tempChart_;
  LiveChart* history_;
  SegmentBar* composition_;
  class ProgramsCard* programs_;
  QList<QLabel*> moduleTemps_;

  // Details.
  ResponsiveGrid* breakdownGrid_ = nullptr;
  QList<LiveInfoCard*> breakdown_;
  QWidget* swapList_ = nullptr;
  QGridLayout* swapGrid_ = nullptr;
  std::optional<QStringList> swapPaths_;  // unset: nothing is shown yet
  QList<QPair<QLabel*, Meter*>> swapRows_;
  LiveInfoCard* compression_;
};
