#pragma once

#include <QList>
#include <optional>
#include <vector>

#include "Bench.h"
#include "DiskBench.h"
#include "Motion.h"
#include "SystemProfile.h"
#include "Widgets.h"

class Privileges;
class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QTimer;
class QTreeWidget;

// Tools → Disk benchmark: how fast a drive reads and writes, sequentially
// and at random, and how long it takes to reach any spot on it.
//
// Reading never changes the drive; it goes through the helper when the
// drive cannot be read directly. Writing is off until asked for twice
// (the box, then the confirmation at start) and goes only to a temporary
// file, created already deleted, checked byte for byte at the end.
// Every finished run is saved and compared with the drive's earlier ones.
class DiskBenchmarkPage : public TabbedPage {
  Q_OBJECT
 public:
  DiskBenchmarkPage(const SystemProfile& profile, Privileges* privileges, QWidget* parent = nullptr);
  ~DiskBenchmarkPage() override;
  void setExpert(bool expert);
  bool running() const { return running_; }
  // The profile has other drives or file systems than before.
  void drivesChanged();

  static QString testName(const QString& id);
  // "3,412 MB/s", "0.08 ms".
  static QString valueText(const QString& id, double value);
  // The value runs are saved and compared by: MB/s, or ms for access time.
  static double valueOf(const lhw::DiskTestSpec& spec, const lhw::DiskSample& s);

 private:
  QWidget* buildRun();
  void fillDrives();
  void driveChanged();
  void updateAccess();
  void updateWriteFolder();
  void chooseFolder();
  bool confirmWriting(bool atStart);
  void start();
  void stop();
  void tick();
  void finish();
  void showResults();
  void fillCompareBox();
  void updateControls();
  void loadRuns();
  bool saveRuns(QString* error = nullptr) const;
  // The chosen drive, null when it is no longer there. Not to be kept while a
  // dialog is open: the list may change meanwhile.
  const lhw::Drive* drive() const;
  QString chosenDrive() const;  // its lhw::driveIdentity()
  // Whether that drive is still chosen and there, and `folder` on it.
  bool stillOnDrive(const QString& folder, const QString& identity);
  bool onDrive(const QString& folder, const lhw::Drive& d) const;
  QString driveKey(const lhw::Drive& d) const;  // model and serial: the same drive under another name
  QString writeFolderFor(const lhw::Drive& d) const;
  uint64_t writeBytes() const;
  QStringList chosenTests() const;
  double secondsPerTest() const;

  const SystemProfile& profile_;
  Privileges* privileges_;
  bool expert_ = false;
  lhw::DiskBenchRunner runner_;
  bool running_ = false;
  std::optional<motion::Hold> still_;     // while running: nothing moves for its looks
  bool drivesDue_ = false;                // they changed during a run
  std::vector<lhw::DiskResult> results_;  // the last run, or the drive's newest saved one
  bool resultsSaved_ = false;             // results_ came from a saved run
  std::vector<lhw::BenchRun> runs_;       // saved, oldest first; cpu holds driveKey()
  int current_ = -1;
  QString folder_;  // the write tests' folder; empty: none on this drive

  QComboBox* driveBox_;
  QWidget* accessBanner_;
  QLabel* accessText_;
  QPushButton* unlock_;
  QWidget* settings_;
  QList<QCheckBox*> kinds_;  // sequential, random, access time
  QDoubleSpinBox* seconds_;
  QComboBox* fileSize_;
  QCheckBox* writes_;
  QLabel* folderLabel_;
  QPushButton* chooseFolder_;
  QComboBox* compareBox_;
  QPushButton* startStop_;
  QProgressBar* progress_;
  QLabel* status_;
  QTreeWidget* resultsTree_;
  QTimer* timer_;
};
