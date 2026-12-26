#include "Alerts.h"

#include <algorithm>
#include <cmath>

namespace lhw {

namespace {
// Readings further apart than this, some of the slowest beat: nobody knows
// what was in between.
constexpr double kGapSeconds = 15;
}  // namespace

bool AlertRule::exceeded(double value) const {
  return condition == AlertCondition::Above ? value > threshold : value < threshold;
}

bool AlertRule::cleared(double value) const {
  const double h = std::max(0.0, hysteresis);
  return condition == AlertCondition::Above ? value < threshold - h : value > threshold + h;
}

void AlertTracker::reset() {
  phase_ = Phase::Normal;
  quiet_ = false;
  lastActed_ = -1e300;
}

AlertEvent AlertTracker::update(const AlertRule& rule, double time, double value) {
  if (!rule.enabled) {
    const bool wasRaised = phase_ == Phase::Raised;
    phase_ = Phase::Normal;
    return wasRaised ? AlertEvent::Cleared : AlertEvent::None;
  }
  if (!std::isfinite(value)) return AlertEvent::None;
  const bool gap = time - last_ > kGapSeconds;
  last_ = time;
  const auto worse = [&](double a, double b) {
    return rule.condition == AlertCondition::Above ? std::max(a, b) : std::min(a, b);
  };
  switch (phase_) {
    case Phase::Normal:
      if (!rule.exceeded(value)) return AlertEvent::None;
      phase_ = Phase::Pending;
      since_ = time;
      peak_ = value;
      [[fallthrough]];
    case Phase::Pending:
      if (!rule.exceeded(value)) {
        // Back under before the duration ran out: a spike, not an alert.
        phase_ = Phase::Normal;
        return AlertEvent::None;
      }
      peak_ = worse(peak_, value);
      if (gap) since_ = time;
      if (time - since_ < rule.duration) return AlertEvent::None;
      phase_ = Phase::Raised;
      quiet_ = time - lastActed_ < rule.cooldown;
      if (!quiet_) lastActed_ = time;
      return AlertEvent::Raised;
    case Phase::Raised:
      if (rule.cleared(value)) {
        phase_ = Phase::Normal;
        return AlertEvent::Cleared;
      }
      peak_ = worse(peak_, value);
      if (quiet_ && time - lastActed_ >= rule.cooldown) {
        quiet_ = false;
        lastActed_ = time;
        return AlertEvent::Raised;
      }
      return AlertEvent::None;
  }
  return AlertEvent::None;
}

}  // namespace lhw
