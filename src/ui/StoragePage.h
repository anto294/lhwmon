#pragma once

#include <QString>
#include <memory>
#include <vector>

#include "Smart.h"
#include "Storage.h"
#include "SystemProfile.h"
#include "Widgets.h"

struct Snapshot;
struct DriveHealthReading;
class Privileges;
class QLabel;

// Storage page, in tabs: Overview (per drive: read / write speed, busy
// time, temperature, a health verdict with wear and hours, the space left
// on its file systems), and in Expert mode Health (everything the drive's
// SMART / NVMe health log says) and Drives (identification, connection,
// layout, activity since boot, partitions and what sits on them).
class StoragePage : public TabbedPage {
  Q_OBJECT
 public:
  StoragePage(const SystemProfile& profile, Privileges* privileges, QWidget* parent = nullptr);
  ~StoragePage() override;
  void onSnapshot(const Snapshot& s);
  void setExpert(bool expert);
  // The profile has other drives or file systems than before.
  void drivesChanged();

  // "Crucial CT500P2SSD8" (vendor when the model does not carry it).
  static QString driveTitle(const lhw::Drive& drive);
  // "NVMe", "SATA", "USB", "SD / eMMC", ... in the UI language.
  static QString transportName(const std::string& transport);
  // "EFI system", "Linux swap", ... from a GPT type GUID or an MBR type; "" if unknown.
  static QString partitionTypeName(const std::string& type);
  // "512 kB/s", "1.2 GB/s".
  static QString rate(double bytesPerSecond);
  static QString healthLevelText(lhw::DriveHealth::Level level);
  static QString healthReason(const std::string& key);

 private:
  struct DriveView;
  // One for each drive of the profile; the drives that were there keep their charts.
  std::vector<std::unique_ptr<DriveView>> makeViews() const;
  QWidget* buildOverview();
  QWidget* buildHealth();
  QWidget* buildDrives();
  void updateHealth(DriveView& v, const DriveHealthReading& r, bool needsAccess);

  const SystemProfile& profile_;
  Privileges* privileges_;
  std::vector<std::unique_ptr<DriveView>> views_;
  std::vector<std::pair<class Meter*, QLabel*>> fsRows_;  // per SystemProfile::filesystems
  QWidget* lockBanner_ = nullptr;
  int overviewTab_ = -1, healthTab_ = -1, drivesTab_ = -1;
};
