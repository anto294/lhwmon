#pragma once

#include <QObject>
#include <QString>
#include <QVector>
#include <memory>
#include <optional>
#include <vector>

#include "FanControl.h"
#include "Hwmon.h"
#include "SensorSettings.h"

struct Snapshot;
class Privileges;

// One PWM output (fan header) and everything the UI shows about it.
struct FanChannel {
  QString id;      // pwm sensor id, stable across reboots
  QString name;    // "Fan control 2"
  QString chip;    // "Nuvoton NCT6798"
  QString chipId;  // hwmon chip id, for the user's chip name
  QString hwmon;   // "hwmon8": the helper's name for the chip, this boot
  int number = 0;  // N in pwmN
  bool motherboard = false;
  int pwmIndex = -1;            // flat Snapshot::sensors index of pwmN
  int fanIndex = -1;            // paired tachometer (fanN, or what calibration found)
  QVector<int> candidateFans;   // tachometers on the same chip
  QStringList candidateFanIds;  // their sensor ids, for the saved pairing
  int sourceIndex = -1;         // temperature driving the curve
  lhw::fan::ChannelConfig config;
  lhw::fan::ChannelState state;
  std::optional<lhw::fan::CalibrationResult> calibration;

  // Live.
  double duty = qQNaN();  // % as read back from pwmN
  double rpm = qQNaN();
  double temp = qQNaN();
  bool controlled = false;  // lhwmon drives it right now
  QString problem;          // last error, shown on the card
};

// A temperature a curve can follow.
struct TemperatureSource {
  QString id, label;
  int index = -1;
  QString chipId;
};

// Runs fan control on the UI thread, once per snapshot: computes each
// controlled channel's duty and sends it through lhwmon-helper. Settings
// are kept per machine. Without administrator access it only reports.
class FanManager : public QObject {
  Q_OBJECT
 public:
  enum class Profile { Firmware, Silent, Balanced, Performance, FullSpeed, Custom };

  FanManager(const std::vector<lhw::Chip>& chips, Privileges* privileges, QString machineKey,
             QObject* parent = nullptr);
  ~FanManager() override;

  const QVector<FanChannel>& channels() const { return channels_; }
  const QVector<TemperatureSource>& temperatureSources() const { return sources_; }
  Profile profile() const { return profile_; }
  bool canControl() const;
  // A fan is being driven by a graphics card's temperature, or is one of
  // its own: the card must then be read every time.
  bool followsGraphicsCard() const;

  void applyProfile(Profile profile);
  // A hand edit of one channel: the profile becomes Custom.
  void setConfig(int channel, const lhw::fan::ChannelConfig& config);

  void startCalibration(int channel);
  void cancelCalibration();
  int calibratingChannel() const { return calibrating_; }
  double calibrationProgress() const;

  void onSnapshot(const Snapshot& s);
  // Channel and source names as the user renamed them on the Sensors page.
  void setNames(const lhw::SensorSettings& settings);

 signals:
  void namesChanged();
  void changed();
  void calibrationFinished(int channel, bool ok, const QString& message);

 private:
  void control(FanChannel& ch, double dt, const Snapshot& s);
  void runCalibration(FanChannel& ch, double dt, const Snapshot& s);
  bool send(FanChannel& ch, const QString& request);
  void release(FanChannel& ch);
  int sourceIndexFor(const FanChannel& ch) const;
  void load();
  void save() const;

  Privileges* privileges_;
  QString machineKey_;
  QVector<FanChannel> channels_;
  QVector<TemperatureSource> sources_;
  std::vector<lhw::Chip> chips_;  // for the detected names
  int cpuTempIndex_ = -1;
  Profile profile_ = Profile::Firmware;
  qint64 lastSample_ = 0;
  int calibrating_ = -1;
  std::unique_ptr<lhw::fan::Calibrator> calibrator_;
};
