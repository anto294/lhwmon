#include "AlertManager.h"

#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

#include "Channels.h"
#include "Format.h"
#include "SensorLogger.h"
#include "Smart.h"

namespace {

constexpr int kHistory = 200;

// Numbers for scripts: always a dot, whatever the locale.
QString plainNumber(double v) { return QString::number(v, 'f', 2); }

}  // namespace

AlertManager::AlertManager(ChannelCatalog* catalog, SensorLogger* logger, QString machineKey, QObject* parent)
    : QObject(parent), catalog_(catalog), logger_(logger), machineKey_(std::move(machineKey)) {
  alerts_ = fromJson(QSettings().value(QStringLiteral("alerts/") + machineKey_).toByteArray());
  trackers_.resize(static_cast<size_t>(alerts_.size()));
  notificationIds_.resize(static_cast<size_t>(alerts_.size()), 0);
  for (int i = 0; i < alerts_.size(); i++) keys_.push_back(nextKey_++);
}

QByteArray AlertManager::toJson(const QList<Alert>& alerts) {
  QJsonArray list;
  for (const Alert& a : alerts) {
    list.append(QJsonObject{
        {QStringLiteral("channel"), QString::fromStdString(a.rule.channel)},
        {QStringLiteral("condition"),
         a.rule.condition == lhw::AlertCondition::Above ? QStringLiteral("above") : QStringLiteral("below")},
        {QStringLiteral("threshold"), a.rule.threshold},
        {QStringLiteral("hysteresis"), a.rule.hysteresis},
        {QStringLiteral("duration"), a.rule.duration},
        {QStringLiteral("cooldown"), a.rule.cooldown},
        {QStringLiteral("enabled"), a.rule.enabled},
        {QStringLiteral("notify"), a.notify},
        {QStringLiteral("sound"), a.sound},
        {QStringLiteral("whenCleared"), a.whenCleared},
        {QStringLiteral("command"), a.command},
    });
  }
  return QJsonDocument(list).toJson(QJsonDocument::Compact);
}

QList<Alert> AlertManager::fromJson(const QByteArray& json) {
  QList<Alert> out;
  for (const auto& v : QJsonDocument::fromJson(json).array()) {
    const QJsonObject o = v.toObject();
    Alert a;
    a.rule.channel = o.value(QStringLiteral("channel")).toString().toStdString();
    if (a.rule.channel.empty()) continue;
    a.rule.condition = o.value(QStringLiteral("condition")).toString() == QLatin1String("below")
                           ? lhw::AlertCondition::Below
                           : lhw::AlertCondition::Above;
    a.rule.threshold = o.value(QStringLiteral("threshold")).toDouble();
    a.rule.hysteresis = std::max(0.0, o.value(QStringLiteral("hysteresis")).toDouble());
    a.rule.duration = std::max(0.0, o.value(QStringLiteral("duration")).toDouble());
    a.rule.cooldown = std::max(0.0, o.value(QStringLiteral("cooldown")).toDouble());
    a.rule.enabled = o.value(QStringLiteral("enabled")).toBool(true);
    a.notify = o.value(QStringLiteral("notify")).toBool(true);
    a.sound = o.value(QStringLiteral("sound")).toBool(true);
    a.whenCleared = o.value(QStringLiteral("whenCleared")).toBool(false);
    a.command = o.value(QStringLiteral("command")).toString();
    out << a;
  }
  return out;
}

QStringList AlertManager::raisedChannels() const {
  QStringList ids;
  for (int i = 0; i < alerts_.size(); i++) {
    if (alerts_[i].rule.enabled && trackers_[static_cast<size_t>(i)].phase() == lhw::AlertTracker::Phase::Raised)
      ids << QString::fromStdString(alerts_[i].rule.channel);
  }
  return ids;
}

void AlertManager::save() const { QSettings().setValue(QStringLiteral("alerts/") + machineKey_, toJson(alerts_)); }

void AlertManager::add(const Alert& alert) {
  alerts_ << alert;
  trackers_.emplace_back();
  notificationIds_.push_back(0);
  keys_.push_back(nextKey_++);
  save();
  emit alertsChanged();
}

void AlertManager::replace(int i, const Alert& alert) {
  if (i < 0 || i >= alerts_.size()) return;
  alerts_[i] = alert;
  trackers_[static_cast<size_t>(i)].reset();
  save();
  emit alertsChanged();
}

void AlertManager::remove(int i) {
  if (i < 0 || i >= alerts_.size()) return;
  alerts_.removeAt(i);
  trackers_.erase(trackers_.begin() + i);
  notificationIds_.erase(notificationIds_.begin() + i);
  keys_.erase(keys_.begin() + i);
  save();
  emit alertsChanged();
}

void AlertManager::setEnabled(int i, bool enabled) {
  if (i < 0 || i >= alerts_.size() || alerts_[i].rule.enabled == enabled) return;
  alerts_[i].rule.enabled = enabled;
  if (!enabled) trackers_[static_cast<size_t>(i)].reset();
  save();
  emit alertsChanged();
}

void AlertManager::clearHistory() {
  history_.clear();
  emit stateChanged();
}

const Channel* AlertManager::channel(const Alert& alert) const {
  const int i = catalog_->indexOf(QString::fromStdString(alert.rule.channel));
  return i < 0 ? nullptr : &catalog_->channels()[static_cast<size_t>(i)];
}

double AlertManager::value(const Alert& alert) const {
  const int i = catalog_->indexOf(QString::fromStdString(alert.rule.channel));
  return i < 0 ? qQNaN() : catalog_->values()[static_cast<size_t>(i)];
}

QList<Alert> AlertManager::missingForDrives() const {
  QList<Alert> out;
  for (const Channel& ch : catalog_->channels()) {
    const bool space = ch.id.startsWith(QLatin1String("fs:")) && ch.id.endsWith(QLatin1String(":used"));
    const bool wear = ch.id.startsWith(QLatin1String("drive:")) && ch.id.endsWith(QLatin1String(":wear"));
    const bool health = ch.state && ch.id.startsWith(QLatin1String("drive:"));
    // How worn a drive is, is told by some alone: only those that do. All have
    // a health, told once there is administrator access.
    if (ch.gone || ch.hidden || !(space || health || (wear && ch.seen))) continue;
    const std::string id = ch.id.toStdString();
    if (std::any_of(alerts_.begin(), alerts_.end(), [&id](const Alert& a) { return a.rule.channel == id; })) continue;
    Alert a;
    a.rule.channel = id;
    a.rule.threshold = health ? static_cast<double>(lhw::DriveHealth::Level::Good) + 0.5 : 90;
    a.rule.hysteresis = space ? 2 : 0;
    a.rule.duration = space ? 60 : 0;
    a.rule.cooldown = 24 * 3600;  // nothing that changes from one hour to the next
    a.sound = false;
    out << a;
  }
  return out;
}

QString AlertManager::describe(const Alert& alert, bool withDuration) const {
  const Channel* ch = channel(alert);
  const QString name = ch ? ch->group + QStringLiteral(" · ") + ch->name : QString::fromStdString(alert.rule.channel);
  if (ch && ch->state) {
    const bool anything = alert.rule.threshold < static_cast<double>(lhw::DriveHealth::Level::Warning);
    return (anything ? tr("%1: health no longer good") : tr("%1: failing")).arg(ch->group);
  }
  const QString threshold = ch ? channelValueText(*ch, alert.rule.threshold) : fmt::number(alert.rule.threshold, 1);
  QString text = alert.rule.condition == lhw::AlertCondition::Above ? tr("%1 above %2").arg(name, threshold)
                                                                    : tr("%1 below %2").arg(name, threshold);
  if (withDuration && alert.rule.duration > 0) text = tr("%1 for %2 s").arg(text).arg(alert.rule.duration, 0, 'f', 0);
  return text;
}

void AlertManager::onSnapshot() {
  const double t = catalog_->time();
  bool changed = false;
  for (int i = 0; i < alerts_.size(); i++) {
    const Alert& a = alerts_[i];
    auto& tracker = trackers_[static_cast<size_t>(i)];
    const auto before = tracker.phase();
    const double v = value(a);
    const auto event = tracker.update(a.rule, t, v);
    if (tracker.phase() != before || event != lhw::AlertEvent::None) changed = true;
    if (event == lhw::AlertEvent::Raised) act(i, true, v, tracker.quiet());
    if (event == lhw::AlertEvent::Cleared) act(i, false, v, tracker.quiet());
  }
  if (changed) emit stateChanged();
}

void AlertManager::test(const Alert& alert) { act(alert, -1, true, value(alert), false); }

void AlertManager::act(int index, bool raised, double v, bool quiet) { act(alerts_[index], index, raised, v, quiet); }

void AlertManager::act(const Alert& alert, int index, bool raised, double v, bool quiet) {
  const bool record = index >= 0;
  const Channel* ch = channel(alert);
  const QString valueText = ch ? channelValueText(*ch, v) : QStringLiteral("—");
  const QString text = describe(alert, false);
  if (record) {
    history_.prepend({QDateTime::currentMSecsSinceEpoch(), text, valueText, raised, quiet});
    while (history_.size() > kHistory) history_.removeLast();
    if (logger_->running()) {
      logger_->addMarker(raised ? tr("alert: %1 (%2)").arg(text, valueText)
                                : tr("alert cleared: %1 (%2)").arg(text, valueText));
    }
  }
  if (quiet || (!raised && !alert.whenCleared)) return;
  if (alert.notify) {
    const QString body = raised ? tr("Reading: %1.").arg(valueText) : tr("Back to normal: %1.").arg(valueText);
    notify(alert, index, raised, body);
  }
  if (alert.sound && raised) playSound();
  if (!alert.command.trimmed().isEmpty()) runCommand(alert, raised, v);
}

void AlertManager::notify(const Alert& alert, int index, bool raised, const QString& body) {
  // One notification per alert, replaced when it fires again.
  const uint replaces = index >= 0 ? notificationIds_[static_cast<size_t>(index)] : 0;
  const QString summary =
      raised ? tr("Alert: %1").arg(describe(alert, false)) : tr("Cleared: %1").arg(describe(alert, false));
  const QVariantMap hints{{QStringLiteral("urgency"), QVariant::fromValue(uchar(raised ? 2 : 1))},
                          {QStringLiteral("desktop-entry"), QStringLiteral("io.github.anto294.lhwmon")}};
  QDBusMessage call = QDBusMessage::createMethodCall(
      QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("/org/freedesktop/Notifications"),
      QStringLiteral("org.freedesktop.Notifications"), QStringLiteral("Notify"));
  call << QStringLiteral("lhwmon") << replaces << QStringLiteral("io.github.anto294.lhwmon") << summary << body
       << QStringList() << hints << (raised ? 0 : 8000);
  // Never waited for: this runs on the thread that drives the fans, and a
  // desktop that hangs just when something overheats must not stop them.
  auto* answer = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(call), this);
  const quint64 key = index >= 0 ? keys_[static_cast<size_t>(index)] : 0;
  connect(answer, &QDBusPendingCallWatcher::finished, this, [this, key](QDBusPendingCallWatcher* w) {
    w->deleteLater();
    const QDBusPendingReply<uint> reply = *w;
    if (reply.isError()) return;
    // The list may have changed meanwhile.
    const auto it = std::find(keys_.begin(), keys_.end(), key);
    if (key != 0 && it != keys_.end()) notificationIds_[static_cast<size_t>(it - keys_.begin())] = reply.value();
  });
}

void AlertManager::playSound() {
  // The desktop's own warning sound when a player is around, else a beep.
  if (const QString canberra = QStandardPaths::findExecutable(QStringLiteral("canberra-gtk-play"));
      !canberra.isEmpty()) {
    QProcess::startDetached(canberra, {QStringLiteral("-i"), QStringLiteral("dialog-warning")});
    return;
  }
  // In a Flatpak the sound theme is the host's, under /run/host.
  QString file = QStringLiteral("/usr/share/sounds/freedesktop/stereo/dialog-warning.oga");
  if (!QFile::exists(file)) file.prepend(QStringLiteral("/run/host"));
  if (QFile::exists(file)) {
    for (const char* player : {"pw-play", "paplay"}) {
      const QString exe = QStandardPaths::findExecutable(QString::fromLatin1(player));
      if (!exe.isEmpty()) {
        QProcess::startDetached(exe, {file});
        return;
      }
    }
  }
  QApplication::beep();
}

void AlertManager::runCommand(const Alert& alert, bool raised, double v) {
  const Channel* ch = channel(alert);
  QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
  env.insert(QStringLiteral("LHWMON_EVENT"), raised ? QStringLiteral("raised") : QStringLiteral("cleared"));
  env.insert(QStringLiteral("LHWMON_ALERT"), describe(alert));
  env.insert(QStringLiteral("LHWMON_SENSOR"), ch ? ch->group + " · " + ch->name : QString());
  env.insert(QStringLiteral("LHWMON_SENSOR_ID"), QString::fromStdString(alert.rule.channel));
  const bool temp = ch && ch->unit == QLatin1String("temp");
  const auto shown = [&](double x) { return temp ? fmt::temperatureValue(x) : x; };
  env.insert(QStringLiteral("LHWMON_VALUE"), std::isfinite(v) ? plainNumber(shown(v)) : QString());
  env.insert(QStringLiteral("LHWMON_THRESHOLD"), plainNumber(shown(alert.rule.threshold)));
  env.insert(QStringLiteral("LHWMON_UNIT"), ch ? channelUnitText(*ch) : QString());
  QProcess p;
  p.setProgram(QStringLiteral("/bin/sh"));
  p.setArguments({QStringLiteral("-c"), alert.command});
  p.setProcessEnvironment(env);
  p.setStandardInputFile(QProcess::nullDevice());
  p.startDetached();
}
