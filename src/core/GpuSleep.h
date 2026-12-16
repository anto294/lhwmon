#pragma once

#include "Gpu.h"
#include "SysFs.h"

// Letting a second graphics card sleep. On a laptop with two, the kernel
// cuts power to the one not in use after a few seconds without activity;
// asking the driver for a temperature counts as activity, and wakes the card
// if it was off. Reading it every second would keep it on, and the battery
// draining, for as long as lhwmon runs.
namespace lhw {

// One per card. Before each round of readings, next() says what to do.
class GpuSleep {
 public:
  enum class Read {
    Now,     // read the card
    Hold,    // leave it alone for a moment so it can fall asleep: show the last values
    Asleep,  // the card is off: nothing to read, and asking would wake it
  };
  // `mayPause` false: never Hold (a stability test or a fan curve needs
  // every reading). A sleeping card is left asleep all the same.
  Read next(const SysFs& fs, const GpuDetails& gpu, double nowSeconds, bool mayPause = true);
  // The sample taken after Read::Now.
  void seen(const GpuSample& sample, double nowSeconds);

  static constexpr double kIdleSeconds = 5;  // without load before a pause
  static constexpr double kIdleLoad = 2;     // %, below this the card is idle
  static constexpr double kFirstRetry = 60;  // after a pause that did not put it to sleep
  static constexpr double kLongestRetry = 15 * 60.0;

 private:
  double idleSince_ = -1;   // < 0: busy, or not read yet
  double pauseUntil_ = -1;  // < 0: not pausing
  double notBefore_ = 0;    // no new pause before this time
  double retry_ = kFirstRetry;
};

}  // namespace lhw
