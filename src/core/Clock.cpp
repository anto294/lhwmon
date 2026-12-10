#include "Clock.h"

#include <algorithm>
#include <ctime>

namespace lhw {

int64_t bootClockMs() {
  timespec ts{};
  if (clock_gettime(CLOCK_BOOTTIME, &ts) != 0) clock_gettime(CLOCK_MONOTONIC, &ts);
  return static_cast<int64_t>(ts.tv_sec) * 1000 + ts.tv_nsec / 1000000;
}

int64_t SteadyWallClock::map(int64_t wallMs, int64_t bootMs) {
  if (!anchored_ || wallMs - (wall_ + (bootMs - boot_)) > kToleranceMs) {
    anchored_ = true;
    wall_ = wallMs;
    boot_ = bootMs;
  }
  // max(): the boot clock does not go back either, this only guards
  // against a caller passing one that did.
  last_ = std::max(last_, wall_ + (bootMs - boot_));
  return last_;
}

}  // namespace lhw
