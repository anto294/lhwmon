#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Hwmon.h"

namespace lhw {

// How the user wants a sensor shown. Everything is keyed by the stable ids
// from discoverHwmon() ("nct6798@platform/temp1"), which survive reboots,
// so one machine's settings keep matching the same channels.
struct SensorCustom {
  std::string name;  // "" = the driver's label
  bool hidden = false;
  // Correction applied to every reading: value * scale + offset, in the
  // channel's own unit (°C for temperatures, whatever the display unit).
  double scale = 1.0;
  double offset = 0.0;
  std::optional<int> decimals;  // nullopt = the usual precision for the kind
  bool corrects() const { return scale != 1.0 || offset != 0.0; }
  bool isDefault() const { return name.empty() && !hidden && !corrects() && !decimals; }
};

struct ChipCustom {
  std::string name;  // "" = the detected name
  bool hidden = false;
  bool isDefault() const { return name.empty() && !hidden; }
};

struct SensorSettings {
  std::map<std::string, SensorCustom> sensors;
  std::map<std::string, ChipCustom> chips;
  // Chip ids in the order the user arranged them; and, per chip id, its
  // sensor ids. Ids not listed keep their detected order, after these.
  std::vector<std::string> chipOrder;
  std::map<std::string, std::vector<std::string>> sensorOrder;

  // The entry for an id, or the defaults.
  SensorCustom sensor(const std::string& id) const;
  ChipCustom chip(const std::string& id) const;
  // Stores an entry, dropping it when it is back to the defaults.
  void setSensor(const std::string& id, const SensorCustom& custom);
  void setChip(const std::string& id, const ChipCustom& custom);

  // The corrected reading of a channel (NaN stays NaN).
  double apply(const std::string& sensorId, double value) const;
  std::string sensorName(const Sensor& sensor) const;
  std::string chipName(const Chip& chip) const;

  // Indexes into `chips` (and into one chip's sensors) in display order.
  std::vector<size_t> chipIndexes(const std::vector<Chip>& chips) const;
  std::vector<size_t> sensorIndexes(const Chip& chip) const;

  // Moves an item one place up (-1) or down (+1) among the given items,
  // writing the whole resulting order. False at either end.
  bool moveChip(const std::vector<Chip>& chips, const std::string& id, int step);
  bool moveSensor(const Chip& chip, const std::string& id, int step);

  size_t hiddenCount() const;
  bool empty() const { return sensors.empty() && chips.empty() && chipOrder.empty() && sensorOrder.empty(); }
};

// Positions of `ids` following `order`: listed ids first, in that order,
// then the rest as they come.
std::vector<size_t> orderBy(const std::vector<std::string>& ids, const std::vector<std::string>& order);

enum class TemperatureUnit { Celsius, Fahrenheit };
double toFahrenheit(double celsius);
// A temperature or a temperature difference in the given unit.
double fromCelsius(double celsius, TemperatureUnit unit);
double deltaFromCelsius(double delta, TemperatureUnit unit);
double deltaToCelsius(double delta, TemperatureUnit unit);

}  // namespace lhw
