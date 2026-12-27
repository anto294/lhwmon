#include "SettingsCopy.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>

#include "AlertManager.h"
#include "AppControl.h"

namespace {

constexpr int kFormat = 1;
constexpr QLatin1String kMark("lhwmon settings");
constexpr QLatin1String kAlerts("alerts/");

// The last answer about updates is of one installation, and says where to
// download from: neither saved nor taken from a file.
bool ofThisInstallation(const QString& key) {
  return key == QLatin1String("updates/latest") || key == QLatin1String("updates/lastCheck") ||
         key == QLatin1String("updates/skipped");
}

// The computer a setting is kept for, empty when it is the same on all of
// them. Those of one computer are JSON, under its name: "fans/<machine>". The
// others are plain values.
QString machineOf(const QString& key, const QVariant& value) {
  return value.typeId() == QMetaType::QByteArray ? key.section(QLatin1Char('/'), 1) : QString();
}

// As the settings file has them: a text (numbers and yes or no too), a list of
// texts or bytes, which lhwmon uses for JSON.
QJsonValue toJson(const QVariant& value) {
  if (value.typeId() == QMetaType::QStringList || !value.isValid())  // an empty list is read back as nothing
    return QJsonArray::fromStringList(value.toStringList());
  if (value.typeId() != QMetaType::QByteArray) return value.toString();
  const QByteArray bytes = value.toByteArray();
  const QJsonDocument doc = QJsonDocument::fromJson(bytes);
  if (doc.isNull()) return QJsonObject{{QStringLiteral("base64"), QString::fromLatin1(bytes.toBase64())}};
  return QJsonObject{{QStringLiteral("json"), doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object())}};
}

QVariant fromJson(const QJsonValue& value) {
  if (value.isString() || value.isBool() || value.isDouble()) return value.toVariant().toString();
  if (value.isArray()) {
    QStringList list;
    for (const auto& item : value.toArray()) list << item.toString();
    return list;
  }
  const QJsonObject o = value.toObject();
  const QJsonValue json = o.value(QStringLiteral("json"));
  if (json.isArray()) return QJsonDocument(json.toArray()).toJson(QJsonDocument::Compact);
  if (json.isObject()) return QJsonDocument(json.toObject()).toJson(QJsonDocument::Compact);
  const QJsonValue bytes = o.value(QStringLiteral("base64"));
  return bytes.isString() ? QVariant(QByteArray::fromBase64(bytes.toString().toLatin1())) : QVariant();
}

std::optional<bool> choice(const QJsonObject& root, const QString& name) {
  const QJsonValue v = root.value(name);
  return v.isBool() ? std::optional(v.toBool()) : std::nullopt;
}

}  // namespace

SettingsCopy SettingsCopy::now(const QString& machine) {
  SettingsCopy copy;
  copy.version = QStringLiteral(LHWMON_VERSION);
  copy.saved = QDateTime::currentDateTimeUtc();
  copy.machine = machine;
  if (app::autostartAvailable()) copy.atLogin = app::autostartEnabled();
  if (app::menuEntryAvailable()) copy.inMenu = app::menuEntryEnabled();
  QSettings settings;
  settings.setFallbacksEnabled(false);  // the user's own, not the system's
  for (const QString& key : settings.allKeys()) {
    if (!ofThisInstallation(key)) copy.values.insert(key, settings.value(key));
  }
  return copy;
}

QByteArray SettingsCopy::toFile() const {
  QJsonObject all;
  for (auto it = values.begin(); it != values.end(); ++it) all.insert(it.key(), toJson(it.value()));
  QJsonObject root{{kMark, kFormat},
                   {QStringLiteral("version"), version},
                   {QStringLiteral("saved"), saved.toUTC().toString(Qt::ISODate)},
                   {QStringLiteral("computer"), machine},
                   {QStringLiteral("settings"), all}};
  if (atLogin) root.insert(QStringLiteral("startAtLogin"), *atLogin);
  if (inMenu) root.insert(QStringLiteral("inMenu"), *inMenu);
  return QJsonDocument(root).toJson(QJsonDocument::Indented);
}

std::optional<SettingsCopy> SettingsCopy::fromFile(const QByteArray& file, QString* error) {
  const QJsonObject root = QJsonDocument::fromJson(file).object();
  const int format = root.value(kMark).toInt();
  SettingsCopy copy;
  copy.version = root.value(QStringLiteral("version")).toString();
  if (format > kFormat) {
    *error = QCoreApplication::translate("SettingsCopy",
                                         "This copy was saved by a newer lhwmon, %1: update this one, then restore it.")
                 .arg(copy.version);
    return {};
  }
  if (format < 1 || !root.value(QStringLiteral("settings")).isObject()) {
    *error = QCoreApplication::translate("SettingsCopy", "This file is not a copy of lhwmon's settings.");
    return {};
  }
  copy.saved = QDateTime::fromString(root.value(QStringLiteral("saved")).toString(), Qt::ISODate);
  copy.machine = root.value(QStringLiteral("computer")).toString();
  copy.atLogin = choice(root, QStringLiteral("startAtLogin"));
  copy.inMenu = choice(root, QStringLiteral("inMenu"));
  // The names as QSettings has them: it reads "//alerts/x" as "alerts/x".
  static const QRegularExpression name(QStringLiteral("\\A[^/]+(/[^/]+)*\\z"));
  const QJsonObject all = root.value(QStringLiteral("settings")).toObject();
  for (auto it = all.begin(); it != all.end(); ++it) {
    if (!name.match(it.key()).hasMatch() || ofThisInstallation(it.key())) continue;
    QVariant value = fromJson(it.value());
    if (!value.isValid()) continue;
    // Whatever form they come in, what is asked about is what will run.
    if (it.key().startsWith(kAlerts)) value = AlertManager::toJson(AlertManager::fromJson(value.toByteArray()));
    copy.values.insert(it.key(), value);
  }
  return copy;
}

bool SettingsCopy::knows(const QString& computer) const {
  if (computer == machine) return true;
  for (auto it = values.begin(); it != values.end(); ++it) {
    if (machineOf(it.key(), it.value()) == computer) return true;
  }
  return false;
}

QStringList SettingsCopy::commands() const {
  QStringList out;
  for (auto it = values.begin(); it != values.end(); ++it) {
    if (!it.key().startsWith(kAlerts)) continue;
    for (const Alert& alert : AlertManager::fromJson(it.value().toByteArray())) {
      const QString command = alert.command.trimmed();
      if (!command.isEmpty() && !out.contains(command)) out << command;
    }
  }
  return out;
}

void SettingsCopy::dropCommands() {
  for (auto it = values.begin(); it != values.end(); ++it) {
    if (!it.key().startsWith(kAlerts)) continue;
    QList<Alert> alerts = AlertManager::fromJson(it.value().toByteArray());
    for (Alert& alert : alerts) alert.command.clear();
    it.value() = AlertManager::toJson(alerts);
  }
}

bool SettingsCopy::restore() const {
  QSettings settings;
  settings.setFallbacksEnabled(false);
  for (const QString& key : settings.allKeys()) {
    if (values.contains(key) || ofThisInstallation(key)) continue;
    const QString computer = machineOf(key, settings.value(key));
    if (computer.isEmpty() || knows(computer)) settings.remove(key);
  }
  for (auto it = values.begin(); it != values.end(); ++it) settings.setValue(it.key(), it.value());
  settings.sync();
  if (atLogin && app::autostartAvailable() && *atLogin != app::autostartEnabled()) app::setAutostart(*atLogin, nullptr);
  if (inMenu && app::menuEntryAvailable() && *inMenu != app::menuEntryEnabled()) app::setMenuEntry(*inMenu, nullptr);
  return settings.status() == QSettings::NoError;
}
