#pragma once

#include <cstdint>

namespace lhw {

// Milliseconds since boot, suspend included (CLOCK_BOOTTIME): never steps,
// so it is the one to measure intervals and rates with.
int64_t bootClockMs();

// Wall-clock time that never goes backwards: anchored to the system clock
// once, then advanced by the boot clock. When the system clock is set
// ahead (a first time sync, say) it follows at once; when it is set back,
// the times stand still relative to it rather than jumping back, so
// histories stay in order. The interval between two samples is always
// the boot clock's.
class SteadyWallClock {
 public:
  // Both in milliseconds; the result in the wall clock's.
  int64_t map(int64_t wallMs, int64_t bootMs);

  static constexpr int64_t kToleranceMs = 2000;

 private:
  bool anchored_ = false;
  int64_t wall_ = 0;
  int64_t boot_ = 0;
  int64_t last_ = 0;
};

}  // namespace lhw
