#pragma once

#include <QElapsedTimer>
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
class QTimer;

// One PWM output (fan header) and everything the UI shows about it.
struct FanChannel {
  // How its driver lets it be set.
  enum class Drive {
    Duty,       // to a duty, as often as it takes: lhwmon follows the temperature
    CardCurve,  // a graphics card that follows a curve by itself, once it has it
    Nothing,    // it only shows the fan
  };
  QString id;      // pwm sensor id, stable across reboots
  QString name;    // "Fan control 2"
  QString chip;    // "Nuvoton NCT6798"
  QString chipId;  // hwmon chip id, for the user's chip name
  int chipIndex = -1;
  QString hwmon;   // "hwmon8": the helper's name for the chip, now; "" when it is gone
  int number = 0;  // N in pwmN
  bool motherboard = false;
  bool sharedSwitch = false;  // the chip takes all its fans back from the firmware, or none
  Drive drive = Drive::Duty;
  bool amdgpu = false;          // a Radeon: Nothing until its driver's overdrive is on
  bool hasCardCurve = false;    // the card takes a curve, should it refuse a duty
  int ownTempIndex = -1;        // the temperature that curve goes by: the card's hottest spot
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
  bool retake = false;      // the firmware may have it again (a sleep): set manual mode once more
  double holdOff = 0;       // seconds the firmware keeps it after a refused request
  QString sentCurve;        // CardCurve: what the card has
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
//
// When the snapshots stop coming (a sensor or a drive that hangs whoever
// reads it) the curves are blind: the fans go back to the firmware until
// the readings are back.
class FanManager : public QObject {
  Q_OBJECT
 public:
  enum class Profile { Firmware, Silent, Balanced, Performance, FullSpeed, Custom };

  FanManager(const std::vector<lhw::Chip>& chips, Privileges* privileges, QString machineKey,
             QObject* parent = nullptr);
  ~FanManager() override;

  // Chips that came after the start: their fans go after the others, set as
  // they were the last time.
  void addChips(const std::vector<lhw::Chip>& chips);

  const QVector<FanChannel>& channels() const { return channels_; }
  const QVector<TemperatureSource>& temperatureSources() const { return sources_; }
  Profile profile() const { return profile_; }
  // Why a fan with Drive::Nothing cannot be set; "" for the others.
  static QString whyNot(const FanChannel& ch);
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
  // How long without a snapshot is too long (the tests are in a hurry).
  void setSilenceLimit(int ms);

 signals:
  void namesChanged();
  void changed();
  void grew();  // more fans or temperatures than before
  void calibrationFinished(int channel, bool ok, const QString& message);

 private:
  void control(FanChannel& ch, double dt, const Snapshot& s);
  void controlCard(FanChannel& ch);
  void runCalibration(FanChannel& ch, double dt, const Snapshot& s);
  void endCalibration(bool ok, const QString& message);
  bool send(FanChannel& ch, const QString& request);
  // Sets manual mode, where it is not already. False if refused; a card that
  // has a curve of its own is driven along that from then on.
  bool take(FanChannel& ch);
  // Back to the firmware. False if the helper could not: the channel is
  // still controlled, and must be released again.
  bool release(FanChannel& ch);
  // The settings that drive `ch` now: its own, unless it is left to the
  // firmware on a chip (sharedSwitch) where another fan is not.
  const lhw::fan::ChannelConfig& effective(const FanChannel& ch) const;
  void checkSilence();
  int sourceIndexFor(const FanChannel& ch) const;
  // Fans and temperatures of the chips from the `from`th on.
  void findChannels(size_t from);
  void load(qsizetype from);
  void save() const;

  Privileges* privileges_;
  QString machineKey_;
  QVector<FanChannel> channels_;
  QVector<TemperatureSource> sources_;
  std::vector<lhw::Chip> chips_;  // for the detected names
  int cpuTempIndex_ = -1;
  Profile profile_ = Profile::Firmware;
  qint64 lastSample_ = 0;
  QElapsedTimer sinceSample_;  // does not count sleep, unlike the samples' clock
  QTimer* silence_;
  int silenceLimitMs_ = 0;
  lhw::fan::ChannelConfig stopgap_;  // see effective()
  int calibrating_ = -1;
  std::unique_ptr<lhw::fan::Calibrator> calibrator_;
};
