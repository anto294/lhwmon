#pragma once

#include <QString>
#include <functional>
#include <optional>
#include <vector>

#include "Motion.h"
#include "ProcStats.h"
#include "ScoreRunner.h"
#include "ScoreStore.h"
#include "SysFs.h"
#include "SystemProfile.h"
#include "Widgets.h"

class QComboBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QTimer;
class QTreeWidget;
class QTreeWidgetItem;
class ScoreChart;

// Tools → Score: one number for this computer, to compare it with others and
// with itself after a change, with what is behind it (docs/SCORE.md). Nothing
// is sent anywhere: a score can be saved as a file, and those of others added.
//
// Tabs: "Score" (taking it, and the report of one), "Compare" (all those kept,
// and any two side by side) and, for experts, "Measures".
class ScorePage : public TabbedPage {
  Q_OBJECT
 public:
  // `busy`: what else is going on in lhwmon that would disturb it, for people
  // to read; empty: nothing.
  ScorePage(const SystemProfile& profile, lhw::SysFs fs, std::function<QString()> busy, QWidget* parent = nullptr);
  ~ScorePage() override;
  void setExpert(bool expert);
  bool running() const { return running_; }
  // Takes a score (the button, and --score).
  void measure();
  void stop();
  // The score on show, as plain text, and as its file.
  QString resultsText() const;
  QByteArray file() const { return shown_ ? shown_->text : QByteArray(); }
  // Why there is none, or what is wrong with it; empty: nothing.
  QString problem() const;

  // For the tests: a run that lasts a moment, also on a made-up computer.
  void setConfig(const lhw::ScoreConfig& config) { config_ = config; }

  // Names, translated.
  static QString partName(lhw::ScorePart part);
  static QString jobName(lhw::ScoreJob job);
  static QString jobText(lhw::ScoreJob job);  // what it does
  static QString measureName(const QString& id);
  // "3,408 MB/s", "84.7 ns".
  static QString valueText(const lhw::ScoreMeasure& measure, double value);
  static QString flawText(lhw::ScoreFlaw flaw, const lhw::ScoreConditions& conditions);
  static QString sealText(const lhw::ScoreReading& reading);
  // Why a score is worth what it is worth, a line each.
  static QStringList reasonsOf(const lhw::ScoreReading& reading);
  // What the file says of a computer: nothing that tells whose it is.
  static lhw::ScoreRun describe(const SystemProfile& profile, const lhw::SysFs& fs);

 signals:
  // A run ended: 0 with a score, 1 a wrong answer, 2 it could not run or was
  // stopped.
  void finished(int result);

 private:
  QWidget* buildReport();
  QWidget* buildCompare();
  QWidget* buildMeasures();
  void tick();
  void finish();
  void end(int result, const QString& text, bool good);
  // Points and figures of a run still going on, or of the one on show.
  void showPoints(const lhw::ScorePoints* points, const lhw::ScoreRounds& rounds);
  void showScore();     // the report of shown_
  void showMeasures();  // its tab
  void showComparison();
  void fillLists();
  void updateControls();
  const KeptScore* other() const;  // the one chosen to compare with
  std::optional<size_t> selected() const;
  QString title(const KeptScore& score) const;
  void addFile();
  void saveFile(const KeptScore& score);
  void renameSelected();
  void deleteSelected();

  const SystemProfile& profile_;
  lhw::SysFs fs_;
  std::function<QString()> busy_;
  bool expert_ = false;

  lhw::ScoreRunner runner_;
  std::optional<lhw::ScoreConfig> config_;
  bool running_ = false;
  std::optional<motion::Hold> still_;
  int roundShown_ = 0;
  std::optional<lhw::ProcStat> before_;
  bool batteryBefore_ = false;
  QString problem_;

  ScoreStore store_;
  std::optional<KeptScore> shown_;

  QTimer* timer_;
  QPushButton* startStop_;
  QComboBox* compareBox_;
  QProgressBar* progress_;
  QLabel* status_;
  Card* resultCard_;
  QLabel* total_;
  QLabel* totalUnit_;
  QLabel* computer_;
  QLabel* taken_;
  QLabel* verdictIcon_;
  QLabel* verdict_;
  QLabel* reasons_;
  QPushButton* save_;
  ResponsiveGrid* tiles_;
  StatCard* one_;
  StatCard* all_;
  StatCard* memory_;
  SectionCard* chartCard_;
  ScoreChart* chart_;

  QTreeWidget* list_;
  QPushButton* open_;
  QPushButton* rename_;
  QPushButton* remove_;
  QPushButton* saveListed_;
  QComboBox* leftBox_;
  QComboBox* rightBox_;
  QTreeWidget* comparison_;

  QTreeWidget* measures_;
  LiveInfoCard* conditions_;
};
