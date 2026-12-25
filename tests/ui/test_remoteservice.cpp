#include "Remote.h"
#include "RemoteService.h"
#include "SystemProfile.h"
#include "UiTestSupport.h"

using test::Machine;

// A fan that stops reads 0, as an empty header does: once seen turning it
// must go on being told, or a graph shows a hole just when it matters.
TEST(remote_metrics_keep_a_fan_that_stops) {
  Machine m;
  const SystemProfile profile;
  m.root.put(std::string(Machine::kBoard) + "fan2_input", "0");  // nothing on it
  std::vector<bool> connected(m.snapshot().sensors.size(), false);
  const auto text = [&] {
    return lhw::renderPrometheus(RemoteService::metrics(profile, m.chips, m.snapshot(), &connected).families());
  };
  const auto has = [](const std::string& t, const std::string& part) { return t.find(part) != std::string::npos; };
  std::string t = text();
  CHECK(has(t, "sensor=\"fan1\""));
  CHECK(!has(t, "sensor=\"fan2\""));
  m.root.put(std::string(Machine::kBoard) + "fan1_input", "0");
  t = text();
  CHECK(has(t, "sensor=\"fan1\""));
  CHECK(!has(t, "sensor=\"fan2\""));
}
