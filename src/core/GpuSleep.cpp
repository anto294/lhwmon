#include "GpuSleep.h"

#include <algorithm>
#include <cmath>

namespace lhw {

GpuSleep::Read GpuSleep::next(const SysFs& fs, const GpuDetails& gpu, double now, bool mayPause) {
  // Reading these files never wakes the device.
  const std::string power = gpu.devicePath + "/power/";
  const std::string status = trim(fs.readText(power + "runtime_status").value_or(""));
  if (status == "suspended" || status == "suspending") {
    // It can sleep, then: from now on give it the chance at once.
    idleSince_ = pauseUntil_ = -1;
    notBefore_ = 0;
    retry_ = kFirstRetry;
    return Read::Asleep;
  }
  // The card showing the desktop never sleeps while it is in use, and
  // "on" means the kernel is told not to let this one.
  if (!mayPause || gpu.bootVga || status != "active" || trim(fs.readText(power + "control").value_or("")) != "auto") {
    idleSince_ = pauseUntil_ = -1;
    return Read::Now;
  }
  if (pauseUntil_ >= 0) {
    if (now < pauseUntil_) return Read::Hold;
    // Still on: something else uses it (a monitor on its output, a
    // program). Try again later, less and less often.
    pauseUntil_ = idleSince_ = -1;
    notBefore_ = now + retry_;
    retry_ = std::min(retry_ * 2, kLongestRetry);
    return Read::Now;
  }
  if (idleSince_ >= 0 && now - idleSince_ >= kIdleSeconds && now >= notBefore_) {
    // The kernel's own wait starts again at each reading: outlast it. The
    // NVIDIA driver keeps its own and does not say how long.
    const double delay = static_cast<double>(fs.readInt(power + "autosuspend_delay_ms").value_or(5000)) / 1000.0;
    pauseUntil_ = now + std::clamp(delay, gpu.driver == "nvidia" ? 10.0 : 1.0, 30.0) + 3;
    return Read::Hold;
  }
  return Read::Now;
}

void GpuSleep::seen(const GpuSample& sample, double now) {
  // A driver that does not report the load: assume idle, a pause costs little.
  const bool idle = std::isnan(sample.load) || sample.load <= kIdleLoad;
  if (!idle)
    idleSince_ = -1;
  else if (idleSince_ < 0)
    idleSince_ = now;
}

}  // namespace lhw
