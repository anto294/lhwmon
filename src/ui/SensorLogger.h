#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <memory>

#include "SensorLog.h"

class ChannelCatalog;

// What to record and where, saved per machine.
struct LogSettings {
  QStringList channels;  // channel ids, in catalog order
  bool usual = false;    // nobody chose them: ChannelCatalog::defaultChannels()
  int interval = 5;      // seconds between rows
  lhw::LogFormat format = lhw::LogFormat::Csv;
  QString directory;
  int maxMegabytes = 0;  // a new file past this size (0: no limit)
  bool daily = true;     // a new file every day
  int keepFiles = 0;     // keep at most this many files (0: all)
  bool autoStart = false;

  QByteArray toJson() const;
  static LogSettings fromJson(const QByteArray& json);
};

// Records the chosen channels of the catalog to files in the background,
// whatever page is open, until stopped or the app quits.
class SensorLogger : public QObject {
  Q_OBJECT
 public:
  SensorLogger(ChannelCatalog* catalog, QString machineKey, QObject* parent = nullptr);
  ~SensorLogger() override;

  const LogSettings& settings() const { return settings_; }
  void setSettings(const LogSettings& settings);
  static QString defaultDirectory();

  bool start();
  void stop();
  void addMarker(const QString& text);
  bool running() const { return log_ && log_->running(); }
  QString error() const { return error_; }
  QString path() const;
  quint64 samples() const;
  quint64 fileBytes() const;
  int filesOpened() const;
  qint64 startedMsecs() const { return started_; }

  // Called after the catalog has read a snapshot.
  void onSnapshot();

 signals:
  void stateChanged();  // started, stopped or failed
  void progressed();    // a row written
  void settingsChanged();

 private:
  void followUsual();
  void fail();

  ChannelCatalog* catalog_;
  QString machineKey_;
  LogSettings settings_;
  std::unique_ptr<lhw::SensorLog> log_;
  std::vector<int> columns_;  // catalog index per column
  double next_ = 0;
  qint64 started_ = 0;
  QString error_;
  bool pendingAutoStart_ = false;
};
