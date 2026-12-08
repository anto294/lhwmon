#include <cmath>

#include "Alerts.h"
#include "TestSupport.h"

using lhw::AlertCondition;
using lhw::AlertEvent;
using lhw::AlertRule;
using lhw::AlertTracker;
using Phase = lhw::AlertTracker::Phase;

TEST(alerts_duration_and_hysteresis) {
  AlertRule r;
  r.threshold = 80;
  r.hysteresis = 5;
  r.duration = 3;
  AlertTracker a;
  CHECK(a.update(r, 0, 70) == AlertEvent::None);
  CHECK(a.update(r, 1, 85) == AlertEvent::None);  // pending from t=1
  CHECK(a.phase() == Phase::Pending);
  CHECK(a.update(r, 2, 79) == AlertEvent::None);  // a spike: back to normal
  CHECK(a.phase() == Phase::Normal);
  CHECK(a.update(r, 3, 81) == AlertEvent::None);
  CHECK(a.update(r, 4, 90) == AlertEvent::None);
  CHECK(a.update(r, 5, std::nan("")) == AlertEvent::None);  // no reading: unchanged
  CHECK(a.phase() == Phase::Pending);
  CHECK(a.update(r, 6, 86) == AlertEvent::Raised);  // 3 s past 80
  CHECK(!a.quiet());
  CHECK_NEAR(a.since(), 3.0, 0);
  CHECK_NEAR(a.peak(), 90.0, 0);
  CHECK(a.update(r, 7, 78) == AlertEvent::None);  // within the hysteresis
  CHECK(a.phase() == Phase::Raised);
  CHECK(a.update(r, 8, 74.9) == AlertEvent::Cleared);
  CHECK(a.phase() == Phase::Normal);
}

TEST(alerts_below_and_immediate) {
  AlertRule r;
  r.condition = AlertCondition::Below;
  r.threshold = 300;  // fan RPM
  r.hysteresis = 100;
  AlertTracker a;
  CHECK(a.update(r, 0, 300) == AlertEvent::None);  // not strictly below
  CHECK(a.update(r, 1, 0) == AlertEvent::Raised);  // duration 0: at once
  CHECK(a.update(r, 2, 350) == AlertEvent::None);
  CHECK(a.update(r, 3, 401) == AlertEvent::Cleared);
}

TEST(alerts_cooldown_and_disable) {
  AlertRule r;
  r.threshold = 10;
  r.cooldown = 60;
  AlertTracker a;
  CHECK(a.update(r, 0, 11) == AlertEvent::Raised);
  CHECK(!a.quiet());
  CHECK(a.update(r, 1, 9) == AlertEvent::Cleared);
  CHECK(a.update(r, 30, 12) == AlertEvent::Raised);  // raised again, but quiet
  CHECK(a.quiet());
  CHECK(a.update(r, 31, 5) == AlertEvent::Cleared);
  CHECK(a.update(r, 61, 12) == AlertEvent::Raised);  // 61 s after the last actions
  CHECK(!a.quiet());
  r.enabled = false;
  CHECK(a.update(r, 62, 50) == AlertEvent::Cleared);  // switched off while raised
  CHECK(a.update(r, 63, 50) == AlertEvent::None);
  CHECK(a.phase() == Phase::Normal);
}
