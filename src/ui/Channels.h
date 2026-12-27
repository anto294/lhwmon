#pragma once

#include <QColor>
#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>
#include <vector>

#include "Hwmon.h"
#include "SystemProfile.h"

struct Snapshot;
class SensorPrefs;

// Anything the app can plot or log: every hwmon channel plus the figures
// that do not come from hwmon (CPU load and power, memory, GPUs through
// NVML or sysfs, network traffic).
struct Channel {
  QString id;     // stable: the hwmon sensor id, or "cpu:load", "gpu:<slot>:temp", ...
  QString name;   // "Tctl"
  QString group;  // "AMD CPU"
  QString icon;
  // "temp" (stored in °C), "%", "RPM", "V", "A", "W", "MHz", "B/s", ... or
  // "health", a lhw::DriveHealth::Level.
  QString unit;
  int decimals = 1;
  bool zeroBased = false;  // the scale starts at 0 (speeds, power, traffic)
  std::function<double(const Snapshot&)> read;
  std::function<bool(const Snapshot&)> there = {};  // whether its device is plugged in; none: it always is
  bool seen = false;                                // has had a valid value since start
  bool hidden = false;                              // hidden on the Sensors page
  bool gone = false;                                // its device was unplugged
  // How something stands rather than how much of it there is: nothing to draw
  // or to record, but to be warned of.
  bool state = false;
  // Belongs in a list to choose from; of alerts, or of anything else.
  bool offered(bool forAlerts = false) const { return seen && !hidden && !gone && (forAlerts || !state); }
};

// A value with its unit, for display ("45.2 °C", "1.2 MB/s").
QString channelValueText(const Channel& ch, double v);
// The unit as people read it: "°C" or "°F" for temperatures.
QString channelUnitText(const Channel& ch);
// The colour its quantity has everywhere in the app.
QColor channelColor(const Channel& ch);

// Every channel of this machine, named and ordered like the Sensors page,
// with the values of the latest snapshot. Those of a device plugged in later
// go after the others and none is ever taken out: indexes stay valid.
class ChannelCatalog : public QObject {
  Q_OBJECT
 public:
  // `profile` and `chips` are looked at as long as this is there.
  ChannelCatalog(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, SensorPrefs* prefs,
                 QObject* parent = nullptr);
  // Those of a recording: they stay as they are.
  explicit ChannelCatalog(std::vector<Channel> channels, QObject* parent = nullptr);

  const std::vector<Channel>& channels() const { return channels_; }
  int indexOf(const QString& id) const;
  // The processor temperature the Summary page shows, or -1.
  int cpuTemperature() const;
  // Its place in Snapshot::rawSensors: what the chip says, before the
  // user's corrections. -1: none.
  int cpuSensor() const;
  // A first choice for lists of sensors: the temperature and the load of the
  // processor, and of the graphics cards that have told them. Until something
  // else is chosen, to be asked again when more have appeared().
  QStringList defaultChannels() const;
  // Reads every channel; emits appeared() when some had their first value, or
  // came or went with their device.
  void update(const Snapshot& s);
  // New chips, network interfaces, drives or file systems are there: gives
  // them their channels.
  void devicesAdded(const SystemProfile& profile);
  const std::vector<double>& values() const { return values_; }
  double time() const { return time_; }  // seconds since the epoch

 signals:
  void appeared();
  void grew();          // more channels than before
  void namesChanged();  // names, groups, decimals or hidden flags

 private:
  void build(const SystemProfile& profile);
  void addNetworks(const SystemProfile& profile);
  void addDrives(const SystemProfile& profile);
  void addChips();
  void refreshNames();

  const std::vector<lhw::Chip>& chips_;
  size_t chipsDone_ = 0;  // the ones that have their channels
  SensorPrefs* prefs_ = nullptr;
  std::vector<Channel> channels_;
  std::vector<double> values_;
  double time_ = 0;
};
