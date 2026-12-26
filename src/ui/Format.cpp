#include "Format.h"

#include <QCoreApplication>
#include <QLocale>
#include <cmath>

namespace fmt {

QString number(double v, int decimals) {
  if (!std::isfinite(v)) return QStringLiteral("—");
  return QLocale().toString(v, 'f', decimals);
}

int sensorDecimals(lhw::SensorKind kind) {
  switch (kind) {
    case lhw::SensorKind::Temperature:
      return 1;
    case lhw::SensorKind::Voltage:
      return 3;
    case lhw::SensorKind::Current:
      return 2;
    case lhw::SensorKind::Power:
    case lhw::SensorKind::Energy:
    case lhw::SensorKind::Humidity:
      return 1;
    case lhw::SensorKind::Fan:
    case lhw::SensorKind::Pwm:
    case lhw::SensorKind::Frequency:
      return 0;
  }
  return 1;
}

namespace {
lhw::TemperatureUnit gUnit = lhw::TemperatureUnit::Celsius;
}

void setTemperatureUnit(lhw::TemperatureUnit unit) { gUnit = unit; }
lhw::TemperatureUnit temperatureUnit() { return gUnit; }

QString temperatureSymbol() {
  return gUnit == lhw::TemperatureUnit::Fahrenheit ? QStringLiteral("°F") : QStringLiteral("°C");
}

double temperatureValue(double celsius) { return lhw::fromCelsius(celsius, gUnit); }

QString temperatureNumber(double celsius, int decimals) { return number(temperatureValue(celsius), decimals); }

QString temperature(double celsius, int decimals) {
  if (!std::isfinite(celsius)) return QStringLiteral("—");
  // No-break space: the number and its unit stay on one line.
  return QStringLiteral("%1\u00a0%2").arg(temperatureNumber(celsius, decimals), temperatureSymbol());
}

QString sensorValue(lhw::SensorKind kind, double v, int decimals) {
  if (decimals < 0) decimals = sensorDecimals(kind);
  return kind == lhw::SensorKind::Temperature ? temperatureNumber(v, decimals) : number(v, decimals);
}

QString unit(lhw::SensorKind kind) {
  return kind == lhw::SensorKind::Temperature ? temperatureSymbol() : QString::fromUtf8(lhw::unitOf(kind));
}

namespace {
QString scaled(quint64 b, double base, const char* const* units, int decimals) {
  double v = static_cast<double>(b);
  int u = 0;
  while (v >= base && u < 5) {
    v /= base;
    u++;
  }
  if (u == 0) return QStringLiteral("%1 %2").arg(b).arg(QLatin1String(units[0]));
  return QStringLiteral("%1 %2").arg(number(v, decimals), QLatin1String(units[u]));
}
}  // namespace

QString bytes(quint64 b, int decimals) {
  static const char* const kUnits[] = {"B", "KiB", "MiB", "GiB", "TiB", "PiB"};
  return scaled(b, 1024.0, kUnits, decimals);
}

QString bytesDecimal(quint64 b, int decimals) {
  static const char* const kUnits[] = {"B", "kB", "MB", "GB", "TB", "PB"};
  return scaled(b, 1000.0, kUnits, decimals);
}

QString mhz(double v) {
  if (!std::isfinite(v) || v <= 0) return QStringLiteral("—");
  if (v >= 1000) return QStringLiteral("%1 GHz").arg(number(v / 1000.0, 2));
  return QStringLiteral("%1 MHz").arg(number(v, 0));
}

QString duration(double seconds) {
  if (!std::isfinite(seconds) || seconds < 0) return QStringLiteral("—");
  const auto total = static_cast<qint64>(seconds);
  const qint64 d = total / 86400, h = total / 3600 % 24, m = total / 60 % 60, s = total % 60;
  if (d > 0) return QCoreApplication::translate("fmt", "%1d %2h %3m").arg(d).arg(h).arg(m, 2, 10, QLatin1Char('0'));
  if (h > 0) return QCoreApplication::translate("fmt", "%1h %2m").arg(h).arg(m, 2, 10, QLatin1Char('0'));
  return QCoreApplication::translate("fmt", "%1m %2s").arg(m).arg(s, 2, 10, QLatin1Char('0'));
}

QString coresAndThreads(int cores, int threads) {
  return QStringLiteral("%1, %2").arg(QCoreApplication::translate("fmt", "%n core(s)", nullptr, cores),
                                      QCoreApplication::translate("fmt", "%n thread(s)", nullptr, threads));
}

QString pcieLink(const lhw::PcieLink& link) {
  static const char* const kVersions[] = {"", "1.0", "2.0", "3.0", "4.0", "5.0", "6.0", "7.0"};
  if (!link.known()) return {};
  const int gen = lhw::pcieGeneration(link.gts);
  const QString v =
      gen > 0 && gen < 8 ? QString::fromLatin1(kVersions[gen]) : number(link.gts, 1) + QStringLiteral(" GT/s");
  return QStringLiteral("PCIe %1 ×%2").arg(v).arg(link.width);
}

QString usbSpeed(double mbps) {
  if (!(mbps > 0)) return {};
  if (mbps < 2) return QStringLiteral("USB 1.1 (1.5 Mbit/s)");
  if (mbps <= 12) return QStringLiteral("USB 1.1 (12 Mbit/s)");
  if (mbps <= 480) return QStringLiteral("USB 2.0 (480 Mbit/s)");
  if (mbps <= 5000) return QStringLiteral("USB 3.2 Gen 1 (5 Gbit/s)");
  if (mbps <= 10000) return QStringLiteral("USB 3.2 Gen 2 (10 Gbit/s)");
  if (mbps <= 20000) return QStringLiteral("USB 3.2 Gen 2×2 (20 Gbit/s)");
  if (mbps <= 40000) return QStringLiteral("USB4 (40 Gbit/s)");
  return QStringLiteral("USB4 (%1 Gbit/s)").arg(number(mbps / 1000, 0));
}

}  // namespace fmt
