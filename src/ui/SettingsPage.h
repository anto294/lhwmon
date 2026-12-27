#pragma once

#include <QWidget>

class HistoryKeeper;
class SensorLogger;
class SensorPrefs;
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class UpdateChecker;

// The app's own settings in one place: theme, contrast, mode, language and units;
// how often readings refresh and whether the graphs keep them; starting at
// login, being in the menu; checking for updates; where lhwmon keeps its data;
// a copy of the settings in a file, and restoring it; and resetting lhwmon to
// how it was on its first start.
class SettingsPage : public QWidget {
  Q_OBJECT
 public:
  SettingsPage(SensorPrefs* prefs, SensorLogger* logger, HistoryKeeper* history, UpdateChecker* updates,
               QString machineKey, QWidget* parent = nullptr);
  void setExpert(bool expert);

  // The settings in `file`, to be restored later. Say so when it cannot be done.
  void saveCopy(const QString& file);
  // Those of `file` in place of the present ones, once the user has agreed.
  void restoreCopy(const QString& file);

 signals:
  void expertRequested(bool expert);
  void intervalChanged(int ms);
  // Close and start again (a new language; after a reset or with a copy).
  void restartRequested();

 protected:
  void showEvent(QShowEvent* e) override;

 private:
  void updateLanguageNote();
  void updateData();
  void keepHistory(bool on);
  void confirmReset();

  SensorPrefs* prefs_;
  SensorLogger* logger_;
  HistoryKeeper* history_;
  QString machineKey_;
  bool expert_ = false;

  QComboBox* theme_;
  QComboBox* contrast_;
  QComboBox* motion_;
  QComboBox* mode_;
  QComboBox* language_;
  QWidget* languageNote_;
  QPushButton* restart_;
  QComboBox* unit_;
  QComboBox* interval_;
  QCheckBox* keep_;
  QCheckBox* autostart_;
  QCheckBox* inMenu_;
  QLabel* autostartNote_;
  QWidget* dataCard_;
  QLabel* settingsPath_;
  QLabel* resultsPath_;
  QLabel* logsPath_;
  QLabel* historyPath_;
  QLabel* copyNote_;
  QCheckBox* resetResults_;
  QCheckBox* resetToken_;
};
