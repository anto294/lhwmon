#include "SensorSettings.h"

#include <algorithm>
#include <cmath>

namespace lhw {

SensorCustom SensorSettings::sensor(const std::string& id) const {
  const auto it = sensors.find(id);
  return it == sensors.end() ? SensorCustom{} : it->second;
}

ChipCustom SensorSettings::chip(const std::string& id) const {
  const auto it = chips.find(id);
  return it == chips.end() ? ChipCustom{} : it->second;
}

void SensorSettings::setSensor(const std::string& id, const SensorCustom& custom) {
  if (custom.isDefault())
    sensors.erase(id);
  else
    sensors[id] = custom;
}

void SensorSettings::setChip(const std::string& id, const ChipCustom& custom) {
  if (custom.isDefault())
    chips.erase(id);
  else
    chips[id] = custom;
}

double SensorSettings::apply(const std::string& sensorId, double value) const {
  const auto it = sensors.find(sensorId);
  if (it == sensors.end() || !std::isfinite(value)) return value;
  return value * it->second.scale + it->second.offset;
}

std::string SensorSettings::sensorName(const Sensor& s) const {
  const auto it = sensors.find(s.id);
  return it != sensors.end() && !it->second.name.empty() ? it->second.name : s.label;
}

std::string SensorSettings::chipName(const Chip& c) const {
  const auto it = chips.find(c.id);
  return it != chips.end() && !it->second.name.empty() ? it->second.name : c.displayName;
}

std::vector<size_t> orderBy(const std::vector<std::string>& ids, const std::vector<std::string>& order) {
  std::vector<size_t> out;
  out.reserve(ids.size());
  std::vector<bool> used(ids.size(), false);
  for (const auto& want : order) {
    for (size_t i = 0; i < ids.size(); i++) {
      if (!used[i] && ids[i] == want) {
        used[i] = true;
        out.push_back(i);
        break;
      }
    }
  }
  for (size_t i = 0; i < ids.size(); i++) {
    if (!used[i]) out.push_back(i);
  }
  return out;
}

namespace {

std::vector<std::string> chipIds(const std::vector<Chip>& chips) {
  std::vector<std::string> ids;
  for (const auto& c : chips) ids.push_back(c.id);
  return ids;
}

std::vector<std::string> sensorIds(const Chip& chip) {
  std::vector<std::string> ids;
  for (const auto& s : chip.sensors) ids.push_back(s.id);
  return ids;
}

// Swaps `id` with its neighbour in the arranged order and returns that
// whole order (as ids), or nothing when it cannot move.
std::optional<std::vector<std::string>> moved(const std::vector<std::string>& ids,
                                              const std::vector<std::string>& order, const std::string& id, int step) {
  std::vector<std::string> arranged;
  for (size_t i : orderBy(ids, order)) arranged.push_back(ids[i]);
  const auto it = std::find(arranged.begin(), arranged.end(), id);
  if (it == arranged.end() || step == 0) return std::nullopt;
  const auto pos = static_cast<long>(it - arranged.begin());
  const long to = pos + (step < 0 ? -1 : 1);
  if (to < 0 || to >= static_cast<long>(arranged.size())) return std::nullopt;
  std::swap(arranged[static_cast<size_t>(pos)], arranged[static_cast<size_t>(to)]);
  // What is not plugged in now keeps its place among the others.
  std::vector<std::string> all;
  size_t next = 0;
  for (const auto& known : order) {
    if (std::find(ids.begin(), ids.end(), known) == ids.end())
      all.push_back(known);
    else if (next < arranged.size())
      all.push_back(arranged[next++]);
  }
  all.insert(all.end(), arranged.begin() + static_cast<long>(next), arranged.end());
  return all;
}

}  // namespace

std::vector<size_t> SensorSettings::chipIndexes(const std::vector<Chip>& list) const {
  return orderBy(chipIds(list), chipOrder);
}

std::vector<size_t> SensorSettings::sensorIndexes(const Chip& c) const {
  const auto it = sensorOrder.find(c.id);
  return orderBy(sensorIds(c), it == sensorOrder.end() ? std::vector<std::string>{} : it->second);
}

bool SensorSettings::moveChip(const std::vector<Chip>& list, const std::string& id, int step) {
  auto order = moved(chipIds(list), chipOrder, id, step);
  if (!order) return false;
  chipOrder = std::move(*order);
  return true;
}

bool SensorSettings::moveSensor(const Chip& c, const std::string& id, int step) {
  const auto it = sensorOrder.find(c.id);
  auto order = moved(sensorIds(c), it == sensorOrder.end() ? std::vector<std::string>{} : it->second, id, step);
  if (!order) return false;
  sensorOrder[c.id] = std::move(*order);
  return true;
}

size_t SensorSettings::hiddenCount() const {
  size_t n = 0;
  for (const auto& [id, s] : sensors) n += s.hidden ? 1 : 0;
  for (const auto& [id, c] : chips) n += c.hidden ? 1 : 0;
  return n;
}

double toFahrenheit(double celsius) { return celsius * 9.0 / 5.0 + 32.0; }

double fromCelsius(double celsius, TemperatureUnit unit) {
  return unit == TemperatureUnit::Fahrenheit ? toFahrenheit(celsius) : celsius;
}

double deltaFromCelsius(double delta, TemperatureUnit unit) {
  return unit == TemperatureUnit::Fahrenheit ? delta * 9.0 / 5.0 : delta;
}

double deltaToCelsius(double delta, TemperatureUnit unit) {
  return unit == TemperatureUnit::Fahrenheit ? delta * 5.0 / 9.0 : delta;
}

}  // namespace lhw
