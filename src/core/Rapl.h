#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "SysFs.h"

// CPU energy counters from the powercap framework (Intel RAPL, and AMD
// since Linux 5.11 under the same "intel-rapl" name). Since 2020 the
// counters (energy_uj) are root-only on most distributions: the zone list
// and names are public, the values then come through lhwmon-helper.
namespace lhw {

struct RaplZone {
  std::string id;                    // "intel-rapl:0", "intel-rapl:0:0"
  std::string name;                  // "package-0", "core", "dram", "psys"
  uint64_t maxRangeUj = 0;           // counter wraps after this
  std::optional<uint64_t> energyUj;  // empty when not readable as this user
  bool isPackage() const { return name.rfind("package-", 0) == 0; }
};
std::vector<RaplZone> readRaplZones(const SysFs& fs);

// Turns successive counter readings into watts, handling wrap-around.
class RaplMeter {
 public:
  // `energy` = zone id -> microjoules at time `seconds`. Returns the summed
  // power of the package zones, once two readings are available.
  std::optional<double> packageWatts(const std::vector<RaplZone>& zones, const std::map<std::string, uint64_t>& energy,
                                     double seconds);

 private:
  std::map<std::string, uint64_t> prev_;
  double prevSeconds_ = -1;
};

}  // namespace lhw
