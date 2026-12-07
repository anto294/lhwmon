#pragma once

#include <QObject>
#include <QString>

#include "SensorSettings.h"

// The user's sensor customisations (names, hidden channels, order,
// corrections, decimals) for this machine, and the temperature unit for
// every page. Saved in QSettings: "sensors/<machine>" (JSON) and
// "ui/temperatureUnit".
class SensorPrefs : public QObject {
  Q_OBJECT
 public:
  SensorPrefs(QString machineKey, QObject* parent = nullptr);

  const lhw::SensorSettings& settings() const { return settings_; }
  // Replaces the customisations, saves them and emits changed().
  void update(const lhw::SensorSettings& settings);
  void resetAll();

  lhw::TemperatureUnit temperatureUnit() const { return unit_; }
  void setTemperatureUnit(lhw::TemperatureUnit unit);

  // JSON form, for the settings file (public for round-trip tests in the UI).
  static QByteArray toJson(const lhw::SensorSettings& s);
  static lhw::SensorSettings fromJson(const QByteArray& json);

 signals:
  void changed();
  void temperatureUnitChanged();

 private:
  void save() const;
  QString key() const;

  QString machineKey_;
  lhw::SensorSettings settings_;
  lhw::TemperatureUnit unit_ = lhw::TemperatureUnit::Celsius;
};
