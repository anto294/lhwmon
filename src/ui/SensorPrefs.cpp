#include "SensorPrefs.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

#include "Format.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }

QJsonArray ids(const std::vector<std::string>& list) {
  QJsonArray a;
  for (const auto& id : list) a.append(q(id));
  return a;
}

std::vector<std::string> ids(const QJsonArray& a) {
  std::vector<std::string> out;
  for (const auto& v : a) {
    if (v.isString()) out.push_back(v.toString().toStdString());
  }
  return out;
}

}  // namespace

SensorPrefs::SensorPrefs(QString machineKey, QObject* parent) : QObject(parent), machineKey_(std::move(machineKey)) {
  QSettings settings;
  settings_ = fromJson(settings.value(key()).toByteArray());
  unit_ = settings.value(QStringLiteral("ui/temperatureUnit")).toString() == QLatin1String("F")
              ? lhw::TemperatureUnit::Fahrenheit
              : lhw::TemperatureUnit::Celsius;
  fmt::setTemperatureUnit(unit_);
}

QString SensorPrefs::key() const { return QStringLiteral("sensors/") + machineKey_; }

void SensorPrefs::update(const lhw::SensorSettings& settings) {
  settings_ = settings;
  save();
  emit changed();
}

void SensorPrefs::resetAll() { update({}); }

void SensorPrefs::setTemperatureUnit(lhw::TemperatureUnit unit) {
  if (unit == unit_) return;
  unit_ = unit;
  fmt::setTemperatureUnit(unit);
  QSettings().setValue(QStringLiteral("ui/temperatureUnit"),
                       unit == lhw::TemperatureUnit::Fahrenheit ? QStringLiteral("F") : QStringLiteral("C"));
  emit temperatureUnitChanged();
}

void SensorPrefs::save() const {
  QSettings settings;
  if (settings_.empty())
    settings.remove(key());
  else
    settings.setValue(key(), toJson(settings_));
}

QByteArray SensorPrefs::toJson(const lhw::SensorSettings& s) {
  QJsonObject sensors;
  for (const auto& [id, c] : s.sensors) {
    QJsonObject o;
    if (!c.name.empty()) o.insert(QStringLiteral("name"), q(c.name));
    if (c.hidden) o.insert(QStringLiteral("hidden"), true);
    if (c.scale != 1.0) o.insert(QStringLiteral("scale"), c.scale);
    if (c.offset != 0.0) o.insert(QStringLiteral("offset"), c.offset);
    if (c.decimals) o.insert(QStringLiteral("decimals"), *c.decimals);
    sensors.insert(q(id), o);
  }
  QJsonObject chips;
  for (const auto& [id, c] : s.chips) {
    QJsonObject o;
    if (!c.name.empty()) o.insert(QStringLiteral("name"), q(c.name));
    if (c.hidden) o.insert(QStringLiteral("hidden"), true);
    chips.insert(q(id), o);
  }
  QJsonObject sensorOrder;
  for (const auto& [chip, list] : s.sensorOrder) sensorOrder.insert(q(chip), ids(list));
  const QJsonObject root{{QStringLiteral("sensors"), sensors},
                         {QStringLiteral("chips"), chips},
                         {QStringLiteral("chipOrder"), ids(s.chipOrder)},
                         {QStringLiteral("sensorOrder"), sensorOrder}};
  return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

lhw::SensorSettings SensorPrefs::fromJson(const QByteArray& json) {
  lhw::SensorSettings s;
  const QJsonObject root = QJsonDocument::fromJson(json).object();
  const QJsonObject sensors = root.value(QStringLiteral("sensors")).toObject();
  for (auto it = sensors.begin(); it != sensors.end(); ++it) {
    const QJsonObject o = it.value().toObject();
    lhw::SensorCustom c;
    c.name = o.value(QStringLiteral("name")).toString().toStdString();
    c.hidden = o.value(QStringLiteral("hidden")).toBool();
    c.scale = o.value(QStringLiteral("scale")).toDouble(1.0);
    if (c.scale == 0.0) c.scale = 1.0;  // would flatten every reading to the offset
    c.offset = o.value(QStringLiteral("offset")).toDouble(0.0);
    if (o.contains(QStringLiteral("decimals"))) c.decimals = qBound(0, o.value(QStringLiteral("decimals")).toInt(), 3);
    s.setSensor(it.key().toStdString(), c);
  }
  const QJsonObject chips = root.value(QStringLiteral("chips")).toObject();
  for (auto it = chips.begin(); it != chips.end(); ++it) {
    const QJsonObject o = it.value().toObject();
    s.setChip(it.key().toStdString(),
              {o.value(QStringLiteral("name")).toString().toStdString(), o.value(QStringLiteral("hidden")).toBool()});
  }
  s.chipOrder = ids(root.value(QStringLiteral("chipOrder")).toArray());
  const QJsonObject sensorOrder = root.value(QStringLiteral("sensorOrder")).toObject();
  for (auto it = sensorOrder.begin(); it != sensorOrder.end(); ++it)
    s.sensorOrder[it.key().toStdString()] = ids(it.value().toArray());
  return s;
}
