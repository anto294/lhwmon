#pragma once

#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// Fan control logic, free of I/O: what duty a fan should get for a given
// temperature (curves, hysteresis, spin-up, rate limits), the built-in
// profiles, and the calibration sweep that measures a fan and finds which
// tachometer belongs to a PWM output. The UI feeds it readings and sends
// the resulting duties through lhwmon-helper.
//
// Duties are percentages (0..100) everywhere; toRaw() converts for pwmN.
namespace lhw::fan {

struct CurvePoint {
  double temp = 0;  // °C
  double duty = 0;  // %
};

// Linear between points, flat beyond the ends. Points need not be sorted.
// An empty curve means full speed.
double evaluateCurve(std::vector<CurvePoint> points, double temp);

enum class Mode { Firmware, Fixed, Curve };

struct ChannelConfig {
  Mode mode = Mode::Firmware;
  double fixedDuty = 50;
  std::string sourceId;  // temperature sensor id ("" = CPU package)
  std::vector<CurvePoint> points;
  double hysteresis = 3;   // °C the temperature must fall before the duty does
  double minDuty = 20;     // floor while the fan runs
  bool allowStop = false;  // curve values below minDuty stop the fan instead
  double spinUpDuty = 60;  // kick for a stopped fan, so it actually starts
  double spinUpSeconds = 2;
  double maxStepUp = 20;   // %/s, 0 = unlimited
  double maxStepDown = 5;  // %/s, 0 = unlimited
};

// Above this, every controlled fan runs flat out whatever its curve or
// fixed duty says, until the temperature is kEmergencyRelease below it.
constexpr double kEmergencyTemp = 90;
constexpr double kEmergencyRelease = 5;
// Temperature at which calibration gives up (°C), and for how long it goes
// on without one.
constexpr double kCalibrationAbortTemp = 85;
constexpr double kCalibrationBlindSeconds = 10;

struct ChannelState {
  double applied = -1;  // duty last returned, -1 = not controlling yet
  double decisionTemp = 0;
  bool haveDecision = false;
  double spinUpLeft = 0;
  bool emergency = false;  // full speed for the heat, until it has passed
};

// One control step after `dt` seconds. `temp` is the channel's source,
// `guardTemp` another the emergency also watches (the CPU package; NaN if
// none): either one at kEmergencyTemp sends the fan to full speed, in
// fixed mode as well. nullopt: a curve's temperature is lost (NaN), so the
// fan must go back to firmware control.
std::optional<double> step(const ChannelConfig& config, ChannelState& state, double temp, double dt,
                           double guardTemp = std::numeric_limits<double>::quiet_NaN());

int toRaw(double percent);

enum class Preset { Firmware, Silent, Balanced, Performance, FullSpeed };
std::vector<CurvePoint> presetCurve(Preset preset);
// A ready configuration for `preset`; `stopDuty` (calibrated lowest running
// duty, 0 if unknown) raises the floor so the fan does not stall.
ChannelConfig presetConfig(Preset preset, double stopDuty = 0);

// The fan curve of a graphics card that drives its fan by itself: Radeon RX
// 7000 and 9000, the latter with no other way to set the fan. A few points,
// of the temperature of the chip's hottest spot; all of them zero while nobody
// has set any.
struct CardCurve {
  std::vector<CurvePoint> points;
  double tempMin = 0, tempMax = 0, dutyMin = 0, dutyMax = 0;  // what a point may be
  bool set() const;
};
// Its file, from the card's hwmon folder.
constexpr const char* kCardCurveFile = "/device/gpu_od/fan_ctrl/fan_curve";
std::optional<CardCurve> parseCardCurve(const std::string& text);
// `wanted` with as many points as the card has, within what it takes: never
// falling as it gets hotter, and at the top at full speed whatever was asked.
// Empty: the card's ranges have no room for that.
std::vector<CurvePoint> fitCardCurve(const CardCurve& card, std::vector<CurvePoint> wanted);
// What to write to the file, one line at a time; without points, to have the
// card's own curve back.
std::vector<std::string> cardCurveLines(const std::vector<CurvePoint>& points);
// The points that `config` asks for: a fixed duty is one up to kEmergencyTemp.
std::vector<CurvePoint> cardPoints(const ChannelConfig& config);

// What a calibration found.
struct CalibrationResult {
  bool ok = false;
  std::string error;     // why not ok: "no fan responded", "too hot", "no temperature", "cancelled"
  int pairedFan = -1;    // index into the fan list given to the Calibrator
  double maxRpm = 0;     // at 100 %
  double stopDuty = 0;   // lowest duty at which the fan still turns (0: never stops)
  double startDuty = 0;  // duty needed to start it from standstill (0 if it never stops)
  std::vector<std::pair<double, double>> table;  // (duty %, RPM) from the sweep
};

// Sweeps one PWM output from 100 % down to 0 %, holding each step until the
// fans settle, then (if the fan stopped) ramps up to find its start duty.
// Drive it with tick() once per sample: it returns the duty to apply next.
class Calibrator {
 public:
  // `fanCount`: tachometer inputs that may belong to this output.
  explicit Calibrator(int fanCount, double holdSeconds = 4, double abortTemp = kCalibrationAbortTemp);

  struct Step {
    double duty = 100;
    bool done = false;
  };
  // `rpms`: current reading of each candidate fan (NaN if unreadable);
  // `temp`: the hottest thing the fan may be cooling (NaN if unreadable).
  Step tick(const std::vector<double>& rpms, double temp, double dt);
  void cancel();
  double progress() const;  // 0..1
  const CalibrationResult& result() const { return result_; }

 private:
  enum class Phase { Sweep, Start, Done };
  void finishSweep();
  void finish(bool ok, const std::string& error);

  int fanCount_;
  double hold_, abortTemp_;
  Phase phase_ = Phase::Sweep;
  size_t stepIndex_ = 0;
  double elapsed_ = 0;
  double blind_ = 0;                        // seconds in a row without a temperature
  std::vector<std::vector<double>> sweep_;  // per step, per fan
  double startProbe_ = 0;
  CalibrationResult result_;
};

// Duties visited by the sweep, high to low.
const std::vector<double>& calibrationSteps();

}  // namespace lhw::fan
