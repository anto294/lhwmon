#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <vector>

#include "Alerts.h"

class ChannelCatalog;
class SensorLogger;
struct Channel;

// A rule and what to do when it fires.
struct Alert {
  lhw::AlertRule rule;
  bool notify = true;        // desktop notification
  bool sound = true;         // the desktop's warning sound
  bool whenCleared = false;  // also notify / run the command when it clears
  QString command;           // run through /bin/sh, empty for none
};

// A line of the alert history.
struct AlertRecord {
  qint64 msecs = 0;
  QString text;   // "Tctl above 85 °C"
  QString value;  // "87.5 °C"
  bool raised = true;
  bool quiet = false;  // within the cooldown: no actions
};

// Watches the catalog's values against the alerts, saved per machine, and
// runs their actions: notification (org.freedesktop.Notifications), sound,
// command. Everything runs as the user, while lhwmon is open. Alerts are
// written as markers into a running log too.
class AlertManager : public QObject {
  Q_OBJECT
 public:
  AlertManager(ChannelCatalog* catalog, SensorLogger* logger, QString machineKey, QObject* parent = nullptr);

  const QList<Alert>& alerts() const { return alerts_; }
  const lhw::AlertTracker& tracker(int i) const { return trackers_[static_cast<size_t>(i)]; }
  void add(const Alert& alert);
  void replace(int i, const Alert& alert);
  void remove(int i);
  void setEnabled(int i, bool enabled);

  const QList<AlertRecord>& history() const { return history_; }
  void clearHistory();

  // "Tctl above 85 °C for 10 s"; `withDuration` false leaves out the time.
  QString describe(const Alert& alert, bool withDuration = true) const;
  const Channel* channel(const Alert& alert) const;
  double value(const Alert& alert) const;  // latest reading, NaN if none
  // The alerts that watch the drives and are not there yet: a file system that
  // is almost full, a drive that wears out or whose health gets worse.
  QList<Alert> missingForDrives() const;
  // Runs the actions of `alert` now, as if it had been raised.
  void test(const Alert& alert);

  void onSnapshot();
  // Ids of the channels with an alert raised right now.
  QStringList raisedChannels() const;

  static QByteArray toJson(const QList<Alert>& alerts);
  static QList<Alert> fromJson(const QByteArray& json);

 signals:
  void alertsChanged();
  void stateChanged();  // phases or history

 private:
  void save() const;
  void act(int index, bool raised, double value, bool quiet);
  // `index` -1: a test, not recorded.
  void act(const Alert& alert, int index, bool raised, double value, bool quiet);
  void notify(const Alert& alert, int index, bool raised, const QString& body);
  void playSound();
  void runCommand(const Alert& alert, bool raised, double value);

  ChannelCatalog* catalog_;
  SensorLogger* logger_;
  QString machineKey_;
  QList<Alert> alerts_;
  std::vector<lhw::AlertTracker> trackers_;
  std::vector<uint> notificationIds_;
  std::vector<quint64> keys_;  // one for each alert, never used twice: their places in the list change
  quint64 nextKey_ = 1;
  QList<AlertRecord> history_;
};
