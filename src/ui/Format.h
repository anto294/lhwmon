#pragma once

#include <QString>

#include "Devices.h"
#include "Hwmon.h"
#include "SensorSettings.h"

// Locale-aware number formatting for the UI (decimal comma in Italian).
namespace fmt {

QString number(double v, int decimals);
// A sensor value with the usual precision for its kind ("42.4", "1,032",
// "530"), or with `decimals` when not negative. Temperatures are given in
// °C and shown in the chosen unit.
QString sensorValue(lhw::SensorKind kind, double v, int decimals = -1);
int sensorDecimals(lhw::SensorKind kind);
QString unit(lhw::SensorKind kind);

// The unit every temperature is shown in (SensorPrefs keeps it).
void setTemperatureUnit(lhw::TemperatureUnit unit);
lhw::TemperatureUnit temperatureUnit();
QString temperatureSymbol();  // "°C" / "°F"
// A temperature given in °C, in the chosen unit: the number alone, or with
// its symbol ("42.4 °C", "108.3 °F"); "—" when unknown.
double temperatureValue(double celsius);
QString temperatureNumber(double celsius, int decimals = 1);
QString temperature(double celsius, int decimals = 1);
QString bytes(quint64 b, int decimals = 1);
QString bytesDecimal(quint64 b, int decimals = 1);
QString mhz(double mhz);  // "4.65 GHz" / "800 MHz"
QString duration(double seconds);
// "8 cores, 16 threads".
QString coresAndThreads(int cores, int threads);
// "PCIe 4.0 ×16" ("PCIe 2.5 GT/s ×1" for a rate without a generation); "" unknown.
QString pcieLink(const lhw::PcieLink& link);
// A negotiated USB speed: "USB 2.0 (480 Mbit/s)", "USB 3.2 Gen 1 (5 Gbit/s)".
QString usbSpeed(double mbps);

}  // namespace fmt
