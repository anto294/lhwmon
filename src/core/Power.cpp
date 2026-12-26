#include "Power.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <sstream>

namespace lhw {

namespace {

const char* const kSupplies = "/sys/class/power_supply/";

std::string text(const SysFs& fs, const std::string& path) { return trim(fs.readText(path).value_or("")); }

// A value in millionths (µWh, µAh, µV, µW, µA) as a plain unit; NaN when missing.
double micro(const SysFs& fs, const std::string& path) {
  auto v = fs.readInt(path);
  return v ? static_cast<double>(*v) / 1e6 : kNaN;
}

int integer(const SysFs& fs, const std::string& path, int fallback = -1) {
  auto v = fs.readInt(path);
  return v ? static_cast<int>(*v) : fallback;
}

std::vector<std::string> words(const std::string& s) {
  std::vector<std::string> out;
  std::istringstream in(s);
  for (std::string w; in >> w;) out.push_back(w);
  return out;
}

int order(const PowerSupply& p) {
  if (p.isPeripheral()) return 4;
  if (p.isBattery()) return 0;
  if (p.isUps()) return 1;
  if (p.isAdapter()) return 2;
  return 3;
}

}  // namespace

bool PowerSupply::offersChargeType(const std::string& type) const {
  return std::find(chargeTypes.options.begin(), chargeTypes.options.end(), type) != chargeTypes.options.end();
}

bool PowerSupply::chargeLimited() const {
  return chargeEnd > 0 && chargeEnd < 100 && (!offersChargeType("Custom") || chargeTypes.selected == "Custom");
}

bool PowerSupply::chargeSettable() const {
  return isBattery() && !isPeripheral() && (chargeEnd >= 0 || chargeTypes.options.size() > 1);
}

double PowerSupply::wearPercent() const {
  if (!std::isfinite(energyFull) || !std::isfinite(energyDesign) || energyDesign <= 0) return kNaN;
  return std::max(0.0, 100.0 * (1.0 - energyFull / energyDesign));
}

double PowerSupply::remainingSeconds() const {
  if (discharging()) {
    if (std::isfinite(timeToEmpty)) return timeToEmpty;
    if (std::isfinite(energyNow) && std::isfinite(powerW) && powerW > 0.05) return energyNow / powerW * 3600;
  } else if (charging()) {
    if (std::isfinite(timeToFull)) return timeToFull;
    if (std::isfinite(energyNow) && std::isfinite(energyFull) && std::isfinite(powerW) && powerW > 0.05)
      return std::max(0.0, energyFull - energyNow) / powerW * 3600;
  }
  return kNaN;
}

std::optional<PowerSupply> computerBattery(const std::vector<PowerSupply>& supplies) {
  std::vector<const PowerSupply*> own;
  for (const PowerSupply& p : supplies)
    if (p.isBattery() && !p.isPeripheral()) own.push_back(&p);
  if (own.empty()) return std::nullopt;
  PowerSupply all = *own.front();
  if (own.size() == 1) return all;

  const auto any = [&own](const char* status) {
    return std::any_of(own.begin(), own.end(), [status](const PowerSupply* p) { return p->status == status; });
  };
  // One that rests while the other works says "Not charging" or "Unknown";
  // "Full" only when all of them are.
  if (std::any_of(own.begin(), own.end(), [](const PowerSupply* p) { return p->status != "Full"; })) {
    all.status = "Unknown";
    for (const char* status : {"Discharging", "Charging", "Not charging"}) {
      if (!any(status)) continue;
      all.status = status;
      break;
    }
  }
  // NaN as soon as one does not tell: half a sum would be wrong.
  const auto sum = [&own](double PowerSupply::* field) {
    double total = 0;
    for (const PowerSupply* p : own) total += p->*field;
    return total;
  };
  all.energyNow = sum(&PowerSupply::energyNow);
  all.energyFull = sum(&PowerSupply::energyFull);
  all.energyDesign = sum(&PowerSupply::energyDesign);
  all.powerW = kNaN;
  for (const PowerSupply* p : own) {
    if (p->status != all.status || !std::isfinite(p->powerW)) continue;
    all.powerW = std::isfinite(all.powerW) ? all.powerW + p->powerW : p->powerW;
  }
  all.capacity = all.energyFull > 0 ? std::min(100.0, 100 * all.energyNow / all.energyFull)
                                    : sum(&PowerSupply::capacity) / static_cast<double>(own.size());
  all.timeToEmpty = all.timeToFull = kNaN;  // each battery's own: worked out from the sums instead
  all.voltage = all.voltageDesign = all.temperature = kNaN;
  all.cycles = -1;
  return all;
}

Choices parseChoices(const std::string& s) {
  Choices c;
  for (std::string w : words(s)) {
    if (w.size() > 2 && w.front() == '[' && w.back() == ']') {
      w = w.substr(1, w.size() - 2);
      c.selected = w;
    }
    c.options.push_back(w);
  }
  return c;
}

std::string formatChargePlan(const ChargePlan& plan) {
  const auto limit = [](int percent) { return percent < 0 ? std::string("-") : std::to_string(percent); };
  return (plan.type.empty() ? "-" : plan.type) + " " + limit(plan.start) + " " + limit(plan.end);
}

std::optional<ChargePlan> parseChargePlan(const std::string& s) {
  const auto w = words(s);
  if (w.size() != 3) return std::nullopt;
  ChargePlan plan;
  if (w[0] != "-") {
    if (w[0].size() > 20 ||
        !std::all_of(w[0].begin(), w[0].end(), [](unsigned char c) { return std::isalnum(c) || c == '_'; }))
      return std::nullopt;
    plan.type = w[0];
  }
  const auto limit = [](const std::string& word, int* out) {
    if (word == "-") return true;
    if (word.empty() || word.size() > 3 ||
        !std::all_of(word.begin(), word.end(), [](char c) { return c >= '0' && c <= '9'; }))
      return false;
    *out = std::stoi(word);
    return *out <= 100;
  };
  if (!limit(w[1], &plan.start) || !limit(w[2], &plan.end)) return std::nullopt;
  if (plan.end == 0 || (plan.start >= 0 && plan.end >= 0 && plan.start >= plan.end)) return std::nullopt;
  return plan;
}

bool validSupplyName(const std::string& name) {
  if (name.empty() || name.size() > 64 || !std::isalnum(static_cast<unsigned char>(name[0]))) return false;
  return std::all_of(name.begin(), name.end(),
                     [](unsigned char c) { return std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == ':'; });
}

bool setChargeLimits(const ChargeLimitFiles& files, int start, int end, std::string* error) {
  const int oldStart = files.read(false), oldEnd = files.read(true);
  // Twice: what the first round could not, the second does, now that the
  // other limit is out of the way. The end goes last, and so is the one that
  // counts where the two depend on each other.
  const auto put = [&files](int from, int to, std::string* e) {
    bool ok = false;
    for (int round = 0; round < 2; round++) {
      ok = from < 0 || files.write(false, from, e);
      ok = (to < 0 || files.write(true, to, e)) && ok;
      if (ok && (from < 0 || files.read(false) == from) && (to < 0 || files.read(true) == to)) break;
    }
    return ok;
  };
  if (put(start, end, error)) return true;
  put(start < 0 ? -1 : oldStart, end < 0 ? -1 : oldEnd, nullptr);
  return false;
}

PowerSupply readPowerSupply(const SysFs& fs, const std::string& name) {
  const std::string dir = kSupplies + name + "/";
  PowerSupply p;
  p.name = name;
  p.type = text(fs, dir + "type");
  p.scope = text(fs, dir + "scope");
  p.manufacturer = text(fs, dir + "manufacturer");
  p.model = text(fs, dir + "model_name");
  p.serial = text(fs, dir + "serial_number");
  p.technology = text(fs, dir + "technology");
  p.present = integer(fs, dir + "present", 1) != 0;
  // 2 is plugged in as well: a USB-C supply whose voltage is being adjusted.
  p.online = std::min(integer(fs, dir + "online"), 1);
  p.status = text(fs, dir + "status");
  p.capacityLevel = text(fs, dir + "capacity_level");
  if (auto v = fs.readInt(dir + "capacity")) p.capacity = static_cast<double>(*v);
  p.voltage = micro(fs, dir + "voltage_now");
  p.voltageDesign = micro(fs, dir + "voltage_min_design");

  p.energyNow = micro(fs, dir + "energy_now");
  p.energyFull = micro(fs, dir + "energy_full");
  p.energyDesign = micro(fs, dir + "energy_full_design");
  // Charge-based batteries (Ah): convert with the design voltage, which is
  // what the rated Wh figure uses; the present voltage moves with charge.
  // Some firmware gives 0 for it.
  const double volts = p.voltageDesign > 0 ? p.voltageDesign : p.voltage;
  if (std::isfinite(volts)) {
    if (!std::isfinite(p.energyNow)) p.energyNow = micro(fs, dir + "charge_now") * volts;
    if (!std::isfinite(p.energyFull)) p.energyFull = micro(fs, dir + "charge_full") * volts;
    if (!std::isfinite(p.energyDesign)) p.energyDesign = micro(fs, dir + "charge_full_design") * volts;
  }
  if (!std::isfinite(p.capacity) && std::isfinite(p.energyNow) && std::isfinite(p.energyFull) && p.energyFull > 0)
    p.capacity = std::min(100.0, 100.0 * p.energyNow / p.energyFull);

  // Some firmware reports the rate as negative while discharging.
  p.powerW = std::fabs(micro(fs, dir + "power_now"));
  if (!std::isfinite(p.powerW)) {
    const double amps = std::fabs(micro(fs, dir + "current_now"));
    if (std::isfinite(amps) && std::isfinite(p.voltage)) p.powerW = amps * p.voltage;
  }
  // Only a battery that is moving charge has a meaningful rate.
  if (p.isBattery() && !p.charging() && !p.discharging() && std::isfinite(p.powerW) && p.powerW < 0.05) p.powerW = kNaN;

  p.cycles = integer(fs, dir + "cycle_count");
  if (p.cycles == 0) p.cycles = -1;  // how the kernel says "not counted"
  if (auto v = fs.readInt(dir + "time_to_empty_now")) p.timeToEmpty = static_cast<double>(*v);
  if (auto v = fs.readInt(dir + "time_to_full_now")) p.timeToFull = static_cast<double>(*v);
  p.chargeStart = integer(fs, dir + "charge_control_start_threshold");
  if (p.chargeStart < 0) p.chargeStart = integer(fs, dir + "charge_start_threshold");
  p.chargeEnd = integer(fs, dir + "charge_control_end_threshold");
  if (p.chargeEnd < 0) p.chargeEnd = integer(fs, dir + "charge_stop_threshold");
  p.chargeTypes = parseChoices(text(fs, dir + "charge_types"));
  p.chargeBehaviour = parseChoices(text(fs, dir + "charge_behaviour")).selected;
  p.health = text(fs, dir + "health");
  if (auto v = fs.readInt(dir + "temp")) p.temperature = static_cast<double>(*v) / 10.0;
  p.usbType = parseChoices(text(fs, dir + "usb_type")).selected;
  const double vmax = micro(fs, dir + "voltage_max");
  const double imax = micro(fs, dir + "current_max");
  if (p.isAdapter() && std::isfinite(vmax) && std::isfinite(imax) && vmax > 0 && imax > 0) p.maxPowerW = vmax * imax;
  return p;
}

std::vector<PowerSupply> readPowerSupplies(const SysFs& fs) {
  std::vector<PowerSupply> out;
  for (const std::string& name : fs.list(kSupplies)) {
    PowerSupply p = readPowerSupply(fs, name);
    if (p.type.empty()) continue;
    if (p.isBattery() && !p.present) continue;
    out.push_back(std::move(p));
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const PowerSupply& a, const PowerSupply& b) { return order(a) < order(b); });
  return out;
}

PowerSettings readPowerSettings(const SysFs& fs) {
  PowerSettings s;
  s.platformProfile = parseChoices(text(fs, "/sys/firmware/acpi/platform_profile_choices"));
  s.platformProfile.selected = text(fs, "/sys/firmware/acpi/platform_profile");

  s.cpu = readCpuPower(fs);

  s.sleepMode = parseChoices(text(fs, "/sys/power/mem_sleep"));
  s.sleepStates = words(text(fs, "/sys/power/state"));
  s.hibernateMode = parseChoices(text(fs, "/sys/power/disk"));
  const std::string resume = text(fs, "/sys/power/resume");
  s.hibernateResume = !resume.empty() && resume != "0:0";
  s.aspmPolicy = parseChoices(text(fs, "/sys/module/pcie_aspm/parameters/policy"));
  if (auto v = fs.readInt("/sys/module/usbcore/parameters/autosuspend")) s.usbAutosuspend = static_cast<int>(*v);
  if (auto v = fs.readInt("/sys/module/snd_hda_intel/parameters/power_save")) s.audioPowerSave = static_cast<int>(*v);
  return s;
}

}  // namespace lhw
