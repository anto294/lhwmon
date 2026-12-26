#pragma once

#include <string>

namespace lhw {

// One alert: a channel crossing a threshold for long enough. Values are in
// the channel's own unit (°C for temperatures).
enum class AlertCondition { Above, Below };

struct AlertRule {
  std::string channel;  // channel id
  AlertCondition condition = AlertCondition::Above;
  double threshold = 0;
  // Once raised, the alert clears only this far back past the threshold,
  // so a reading hovering around it does not raise it again and again.
  double hysteresis = 0;
  double duration = 0;  // seconds past the threshold before raising
  double cooldown = 0;  // seconds between two raises with actions
  bool enabled = true;

  // Past the threshold (raising side) / back past threshold and hysteresis.
  bool exceeded(double value) const;
  bool cleared(double value) const;
};

enum class AlertEvent { None, Raised, Cleared };

// Follows one rule over time. Feed every reading; NaN (no reading) changes
// nothing. Time without readings (a computer asleep) does not count towards
// the duration.
class AlertTracker {
 public:
  enum class Phase { Normal, Pending, Raised };

  AlertEvent update(const AlertRule& rule, double time, double value);
  void reset();

  Phase phase() const { return phase_; }
  // A raise that came within the cooldown of the previous one: the alert
  // is on, but its actions are not run again. Should it still be on once the
  // cooldown is over, it is raised again, and no longer quiet.
  bool quiet() const { return quiet_; }
  // When the reading first went past the threshold (Pending and Raised).
  double since() const { return since_; }
  // Worst reading while pending or raised.
  double peak() const { return peak_; }

 private:
  Phase phase_ = Phase::Normal;
  double since_ = 0, peak_ = 0;
  double lastActed_ = -1e300;
  double last_ = 0;  // the reading before
  bool quiet_ = false;
};

}  // namespace lhw
