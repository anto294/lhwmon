#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <QApplication>
#include <QEventLoop>
#include <QFile>
#include <QTemporaryDir>
#include <QTimer>
#include <cmath>
#include <exception>
#include <iostream>

#include "UiTestSupport.h"

extern char** environ;

namespace {

// Never the desktop's: the tests put services of their own on it.
class SessionBus {
 public:
  explicit SessionBus(const QString& folder) {
    const std::string path = (folder + QStringLiteral("/bus")).toStdString();
    const std::string address = "unix:path=" + path;
    qputenv("DBUS_SESSION_BUS_ADDRESS", QByteArray::fromStdString(address));
    std::string program = "dbus-daemon", kind = "--session", stay = "--nofork", quiet = "--nopidfile",
                where = "--address=" + address;
    char* argv[] = {program.data(), kind.data(), stay.data(), quiet.data(), where.data(), nullptr};
    if (::posix_spawnp(&pid_, program.c_str(), nullptr, nullptr, argv, environ) != 0) {
      pid_ = -1;
      return;
    }
    for (int i = 0; i < 300 && !running; i++) {
      ::usleep(10 * 1000);
      running = ::access(path.c_str(), F_OK) == 0;
    }
  }
  ~SessionBus() {
    if (pid_ <= 0) return;
    ::kill(pid_, SIGTERM);
    ::waitpid(pid_, nullptr, 0);
  }
  SessionBus(const SessionBus&) = delete;
  SessionBus& operator=(const SessionBus&) = delete;

  static bool running;

 private:
  pid_t pid_ = -1;
};
bool SessionBus::running = false;

}  // namespace

namespace test {

bool haveSessionBus() { return SessionBus::running; }

bool waitFor(const std::function<bool()>& done, int timeoutMs) {
  const qint64 end = lhw::bootClockMs() + timeoutMs;
  while (!done()) {
    if (lhw::bootClockMs() > end) return false;
    QEventLoop loop;
    QTimer::singleShot(10, &loop, &QEventLoop::quit);
    loop.exec();
  }
  return true;
}

Machine::Machine() {
  const std::string cpu = kCpu, board = kBoard, gpu = kGpu;
  root.put(cpu + "name", "k10temp");
  root.put(cpu + "temp1_label", "Tctl");
  root.put(cpu + "temp1_input", "40000");
  root.put(board + "name", "nct6798");
  root.put(board + "fan1_input", "900");
  root.put(board + "fan2_input", "700");
  root.put(board + "pwm1", "77");
  root.put(board + "pwm1_enable", "5");
  root.put(board + "pwm2", "120");
  root.put(board + "pwm2_enable", "1");

  root.put(gpu + "/vendor", "0x1002");
  root.put(gpu + "/device", "0x73df");
  root.put(gpu + "/class", "0x030000");
  root.put(gpu + "/boot_vga", "0");
  root.put(gpu + "/gpu_busy_percent", "0");
  root.put(gpu + "/power_state", "D0");
  root.put(gpu + "/current_link_speed", "16.0 GT/s PCIe");
  root.put(gpu + "/current_link_width", "8");
  root.put(gpu + "/power/control", "auto");
  root.put(gpu + "/power/runtime_status", "active");
  root.put(gpu + "/power/autosuspend_delay_ms", "5000");
  root.put(gpu + "/hwmon/hwmon3/name", "amdgpu");
  root.put(gpu + "/hwmon/hwmon3/temp1_label", "edge");
  root.put(gpu + "/hwmon/hwmon3/temp1_input", "45000");
  root.put(gpu + "/hwmon/hwmon3/fan1_input", "0");
  root.put(gpu + "/hwmon/hwmon3/pwm1", "0");
  root.put(gpu + "/hwmon/hwmon3/pwm1_enable", "2");
  root.link(gpu + "/hwmon/hwmon3/device", gpu);
  root.link("/sys/class/hwmon/hwmon3", gpu + "/hwmon/hwmon3");
  root.link("/sys/bus/pci/devices/0000:01:00.0", gpu);
  root.link("/sys/class/drm/card1", gpu + "/drm/card1");
  root.mkdir(gpu + "/drm/card1");
  root.link(gpu + "/drm/card1/device", gpu);
  chips = lhw::discoverHwmon(fs);
}

void Machine::cpuTemp(double celsius) const {
  root.put(std::string(kCpu) + "temp1_input", std::to_string(std::lround(celsius * 1000)));
}

void Machine::removeCpuTemp() const { std::filesystem::remove(root.root() + kCpu + "temp1_input"); }

Snapshot Machine::snapshot(double seconds) {
  now_ += std::llround(seconds * 1000);
  Snapshot s;
  s.monotonicMs = now_;
  s.msecsSinceEpoch = 1700000000000 + now_;
  for (const auto& chip : chips) {
    for (const auto& sensor : chip.sensors) s.rawSensors.push_back(lhw::readSensor(fs, sensor).value_or(qQNaN()));
  }
  s.sensors = s.rawSensors;
  return s;
}

}  // namespace test

int main(int argc, char** argv) {
  // Before anything asks Qt where the settings are.
  QTemporaryDir home;
  if (!home.isValid()) return 1;
  for (const char* var : {"XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME", "XDG_STATE_HOME"})
    qputenv(var, home.path().toLocal8Bit());
  qputenv("QT_QPA_PLATFORM", "offscreen");
  // Nothing of the desktop they may be started from, its graphics card included.
  for (const char* var : {"DISPLAY", "WAYLAND_DISPLAY"}) qunsetenv(var);
  const SessionBus bus(home.path());
  QApplication app(argc, argv);
  QCoreApplication::setApplicationName(QStringLiteral("lhwmon-tests"));
  QCoreApplication::setOrganizationName(QStringLiteral("lhwmon-tests"));
  QApplication::setDesktopFileName(QStringLiteral("io.github.anto294.lhwmon"));  // as main() does

  int failed = 0;
  const auto cases = test::chosen(argc, argv);
  for (const test::Case& c : cases) {
    test::clearSettings();
    try {
      c.fn();
      std::cout << "PASS " << c.name << std::endl;
    } catch (const test::Failure& f) {
      failed++;
      std::cout << "FAIL " << c.name << "\n  " << f.message << std::endl;
    } catch (const std::exception& e) {
      failed++;
      std::cout << "FAIL " << c.name << "\n  unexpected exception: " << e.what() << std::endl;
    }
  }
  std::cout << (cases.size() - static_cast<size_t>(failed)) << "/" << cases.size() << " passed\n";
  return failed == 0 ? 0 : 1;
}
