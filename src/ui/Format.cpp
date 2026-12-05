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

QString sensorValue(lhw::SensorKind kind, double v) { return number(v, sensorDecimals(kind)); }

QString unit(lhw::SensorKind kind) { return QString::fromUtf8(lhw::unitOf(kind)); }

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

}  // namespace fmt
