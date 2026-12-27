#pragma once

#include <QList>
#include <optional>
#include <vector>

#include "Bench.h"
#include "Motion.h"
#include "ProcStats.h"
#include "SysFs.h"
#include "SystemProfile.h"
#include "Widgets.h"

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTimer;
class QTreeWidget;

// Tools → Benchmarks: memory and cache bandwidth and latency, integer and
// floating-point speed, AES and SHA-3, compression. Every finished run is
// saved, to compare with an earlier one (after a change of settings,
// memory timings, cooling) or with another machine's.
//
// Tabs: "Run" (start, progress, results against a saved run) and "Saved"
// (the runs kept, any two side by side).
class BenchmarkPage : public TabbedPage {
  Q_OBJECT
 public:
  BenchmarkPage(const SystemProfile& profile, lhw::SysFs fs, QWidget* parent = nullptr);
  ~BenchmarkPage() override;
  void setExpert(bool expert);
  bool running() const { return running_; }
  // Runs every test (the command line's --benchmark).
  void runAll();
  // The last run's results as plain text, one test per line.
  QString resultsText() const;

  // Why the last run's results may be lower than they should; empty: nothing
  // got in the way.
  QString warning() const { return warning_; }

  // Display names, translated.
  static QString testName(const QString& id);
  static QString groupName(lhw::BenchGroup group);
  // "38.2 GB/s", "0.85 ns", "16,851 MB/s".
  static QString valueText(const lhw::BenchSpec& spec, double value);
  // "16 KiB per thread · 12 threads", "AES-NI", "ratio 1.8 : 1".
  static QString detailText(const lhw::BenchSpec& spec, const lhw::BenchResult& r, int threads);

 signals:
  // A run ended: 0 every test gave a result, 1 a test computed wrong,
  // 2 it could not run or was stopped.
  void finished(int result);

 private:
  QWidget* buildRun();
  QWidget* buildSaved();
  void start(bool all);
  void stop();
  void tick();
  void finish();
  void showResults();
  void refreshSaved();
  void showComparison();
  void updateControls();
  void loadRuns();
  bool saveRuns(QString* error) const;
  // After a change made by hand: says when it could not be saved.
  void keepRuns();
  QString runsFile() const;
  QString runTitle(const lhw::BenchRun& run) const;
  void fillCompareBoxes();
  const lhw::BenchRun* compareRun() const;
  void renameSelected();
  void deleteSelected();
  void importRuns();
  void exportRuns();

  const SystemProfile& profile_;
  lhw::SysFs fs_;
  bool expert_ = false;
  lhw::BenchRunner runner_;
  bool running_ = false;
  std::optional<motion::Hold> still_;      // while running: nothing moves for its looks
  std::vector<lhw::BenchResult> results_;  // the last run
  int resultThreads_ = 0;
  std::optional<lhw::CpuTimes> cpuBefore_;  // when the run started
  double ownBefore_ = 0;                    // processor time of this program, s
  QString warning_;
  std::vector<lhw::BenchRun> runs_;  // saved, oldest first
  int current_ = -1;                 // the saved run on show, if it is one

  // Run tab.
  QList<QCheckBox*> groups_;
  QWidget* settings_;
  QSpinBox* threads_;
  QDoubleSpinBox* seconds_;
  QPushButton* startStop_;
  QProgressBar* progress_;
  QLabel* status_;
  QComboBox* compareBox_;
  QTreeWidget* resultsTree_;
  QTimer* timer_;

  // Saved tab.
  QTreeWidget* runsTree_;
  QWidget* runButtons_;
  QComboBox* leftBox_;
  QComboBox* rightBox_;
  QTreeWidget* comparison_;
};
