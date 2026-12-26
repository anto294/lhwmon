#pragma once

#include <QDir>
#include <QSettings>
#include <QString>
#include <QVector>
#include <functional>
#include <vector>

#include "AppControl.h"
#include "Hwmon.h"
#include "Sampler.h"
#include "SysFs.h"
#include "TestSupport.h"

namespace test {

// Runs the event loop until `done` is true; false after `timeoutMs`.
bool waitFor(const std::function<bool()>& done, int timeoutMs = 5000);

// The tests have a session bus of their own, where dbus-daemon is installed
// (not in every package builder): false without one.
bool haveSessionBus();

// Every test starts without any saved setting, nor readings of another.
inline void clearSettings() {
  QSettings().clear();
  QDir(app::historyFolder()).removeRecursively();
}

// A desktop computer: processor temperature, a Super I/O chip with two fan
// outputs (pwm1 automatic, pwm2 manual) and a second graphics card.
class Machine {
 public:
  Machine();

  // What the sampler would hand over now, `seconds` after the last one.
  Snapshot snapshot(double seconds = 1);
  int64_t file(const std::string& path) const { return fs.readInt(path).value_or(-1); }
  void cpuTemp(double celsius) const;
  void removeCpuTemp() const;

  FakeRoot root;
  lhw::SysFs fs{root.root()};
  std::vector<lhw::Chip> chips;

  static constexpr const char* kCpu = "/sys/class/hwmon/hwmon1/";
  static constexpr const char* kBoard = "/sys/class/hwmon/hwmon2/";
  static constexpr const char* kGpu = "/sys/devices/pci0000:00/0000:00:01.0/0000:01:00.0";

 private:
  qint64 now_ = 1000000;
};

}  // namespace test
