// The root helper's request lines, as a compromised app could send them.
// The executor runs against a synthetic tree in a temp dir (one hwmon fan
// channel, one RAPL zone), so nothing on the machine is touched; every line
// must come back as exactly one answer line starting with "ok" or "err".
#include <sys/stat.h>
#include <unistd.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <string>

#include "Privileged.h"

namespace {

std::string g_root;

void put(const std::string& path, const std::string& text) {
  for (size_t i = 1; i < path.size(); ++i)
    if (path[i] == '/') ::mkdir((g_root + path.substr(0, i)).c_str(), 0700);
  std::ofstream(g_root + path) << text;
}

}  // namespace

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  char tmpl[] = "/tmp/lhwmon-fuzz-helper-XXXXXX";
  if (!::mkdtemp(tmpl)) std::abort();
  g_root = tmpl;
  put("/sys/class/hwmon/hwmon0/name", "nct6775\n");
  put("/sys/class/hwmon/hwmon0/pwm1", "128\n");
  put("/sys/class/hwmon/hwmon0/pwm1_enable", "5\n");
  put("/sys/class/powercap/intel-rapl:0/energy_uj", "123456\n");
  return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  lhw::priv::Executor executor{lhw::SysFs(g_root)};
  std::string text(reinterpret_cast<const char*>(data), size);
  size_t start = 0;
  while (start <= text.size()) {
    size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();
    const std::string answer = executor.handle(text.substr(start, end - start));
    if (answer.find('\n') != std::string::npos) std::abort();
    if (answer.rfind("ok", 0) != 0 && answer.rfind("err", 0) != 0) std::abort();
    if (executor.quitRequested()) break;
    start = end + 1;
  }
  executor.restoreAll();
  if (executor.controlling()) std::abort();
  return 0;
}
