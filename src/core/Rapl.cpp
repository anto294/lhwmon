#include "Rapl.h"

namespace lhw {

std::vector<RaplZone> readRaplZones(const SysFs& fs) {
  std::vector<RaplZone> out;
  const std::string base = "/sys/class/powercap/";
  for (const auto& id : fs.list(base)) {
    if (id.rfind("intel-rapl:", 0) != 0) continue;  // skips the bare control type
    RaplZone z;
    z.id = id;
    z.name = fs.readText(base + id + "/name").value_or("");
    if (auto r = fs.readInt(base + id + "/max_energy_range_uj"); r && *r > 0) z.maxRangeUj = static_cast<uint64_t>(*r);
    if (auto e = fs.readInt(base + id + "/energy_uj"); e && *e >= 0) z.energyUj = static_cast<uint64_t>(*e);
    out.push_back(std::move(z));
  }
  return out;
}

namespace {
constexpr double kMaxWrapSeconds = 65;
constexpr double kMaxWrapWatts = 1000;
}  // namespace

std::optional<double> RaplMeter::packageWatts(const std::vector<RaplZone>& zones,
                                              const std::map<std::string, uint64_t>& energy, double seconds) {
  std::optional<double> watts;
  const double dt = seconds - prevSeconds_;
  if (prevSeconds_ >= 0 && dt > 0.05) {
    for (const auto& z : zones) {
      if (!z.isPackage()) continue;
      auto now = energy.find(z.id);
      auto before = prev_.find(z.id);
      if (now == energy.end() || before == prev_.end()) continue;
      uint64_t delta;
      const bool back = now->second < before->second;
      if (!back)
        delta = now->second - before->second;
      else if (z.maxRangeUj > before->second)
        delta = z.maxRangeUj - before->second + now->second;  // wrapped
      else
        continue;
      const double w = static_cast<double>(delta) / 1e6 / dt;
      // A sleep starts the counter from zero: that is not a wrap, and taken
      // for one it would show a power no processor draws.
      if (back && (dt > kMaxWrapSeconds || w > kMaxWrapWatts)) continue;
      watts = watts.value_or(0) + w;
    }
  }
  prev_ = energy;
  prevSeconds_ = seconds;
  return watts;
}

}  // namespace lhw
