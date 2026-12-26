#pragma once

#include <QWidget>

class ChannelCatalog;
class ChannelPicker;
class SensorLogger;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

// Recording sensors to files: what to record (any channels), how often, in which format and
// where, with rotation; plus start/stop, markers and the session status.
class LoggingPage : public QWidget {
  Q_OBJECT
 public:
  LoggingPage(ChannelCatalog* catalog, SensorLogger* logger, QWidget* parent = nullptr);
  void setExpert(bool expert);

 signals:
  // The last recording, in the graphs.
  void showRequested(const QString& file);

 private:
  void loadSettings();
  void saveSettings();
  void updateState();
  void updateProgress();
  void updateCount();
  void addMarker();

  ChannelCatalog* catalog_;
  SensorLogger* logger_;
  bool filling_ = false;

  QLabel* dot_;
  QLabel* state_;
  QLabel* detail_;
  QLabel* error_;
  QPushButton* startStop_;
  QPushButton* marker_;
  QPushButton* show_;
  QPushButton* openFolder_;

  ChannelPicker* picker_;
  QWidget* settingsBox_;
  QLabel* lockedNote_;
  QSpinBox* interval_;
  QComboBox* format_;
  QLineEdit* folder_;
  QComboBox* split_;
  QSpinBox* maxSize_;
  QSpinBox* keep_;
  QCheckBox* autoStart_;
  QList<QWidget*> expertRows_;
};
