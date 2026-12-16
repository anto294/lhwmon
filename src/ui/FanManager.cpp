#include "FanManager.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <algorithm>
#include <cmath>

#include "Format.h"
#include "Privileged.h"
#include "Privileges.h"
#include "Sampler.h"

using lhw::fan::ChannelConfig;
using lhw::fan::Mode;

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }

const char* profileKey(FanManager::Profile p) {
  switch (p) {
    case FanManager::Profile::Firmware:
      return "firmware";
    case FanManager::Profile::Silent:
      return "silent";
    case FanManager::Profile::Balanced:
      return "balanced";
    case FanManager::Profile::Performance:
      return "performance";
    case FanManager::Profile::FullSpeed:
      return "full";
    case FanManager::Profile::Custom:
      return "custom";
  }
  return "firmware";
}

QJsonObject toJson(const ChannelConfig& c) {
  QJsonArray pts;
  for (const auto& p : c.points) pts.append(QJsonArray{p.temp, p.duty});
  return {{QStringLiteral("mode"), static_cast<int>(c.mode)}, {QStringLiteral("fixed"), c.fixedDuty},
          {QStringLiteral("source"), q(c.sourceId)},          {QStringLiteral("points"), pts},
          {QStringLiteral("hysteresis"), c.hysteresis},       {QStringLiteral("minDuty"), c.minDuty},
          {QStringLiteral("allowStop"), c.allowStop},         {QStringLiteral("spinUpDuty"), c.spinUpDuty},
          {QStringLiteral("spinUpSeconds"), c.spinUpSeconds}, {QStringLiteral("stepUp"), c.maxStepUp},
          {QStringLiteral("stepDown"), c.maxStepDown}};
}

ChannelConfig fromJson(const QJsonObject& o) {
  ChannelConfig c;
  c.mode = static_cast<Mode>(qBound(0, o.value(QStringLiteral("mode")).toInt(), 2));
  c.fixedDuty = qBound(0.0, o.value(QStringLiteral("fixed")).toDouble(50), 100.0);
  c.sourceId = o.value(QStringLiteral("source")).toString().toStdString();
  for (const auto& v : o.value(QStringLiteral("points")).toArray()) {
    const QJsonArray p = v.toArray();
    if (p.size() == 2) c.points.push_back({p[0].toDouble(), qBound(0.0, p[1].toDouble(), 100.0)});
  }
  c.hysteresis = qBound(0.0, o.value(QStringLiteral("hysteresis")).toDouble(3), 20.0);
  c.minDuty = qBound(0.0, o.value(QStringLiteral("minDuty")).toDouble(20), 100.0);
  c.allowStop = o.value(QStringLiteral("allowStop")).toBool(false);
  c.spinUpDuty = qBound(0.0, o.value(QStringLiteral("spinUpDuty")).toDouble(60), 100.0);
  c.spinUpSeconds = qBound(0.0, o.value(QStringLiteral("spinUpSeconds")).toDouble(2), 10.0);
  c.maxStepUp = qBound(0.0, o.value(QStringLiteral("stepUp")).toDouble(20), 100.0);
  c.maxStepDown = qBound(0.0, o.value(QStringLiteral("stepDown")).toDouble(5), 100.0);
  if (c.mode == Mode::Curve && c.points.size() < 2) c.points = lhw::fan::presetCurve(lhw::fan::Preset::Balanced);
  return c;
}

}  // namespace

FanManager::FanManager(const std::vector<lhw::Chip>& chips, Privileges* privileges, QString machineKey, QObject* parent)
    : QObject(parent), privileges_(privileges), machineKey_(std::move(machineKey)), chips_(chips) {
  cpuTempIndex_ = cpuTemperatureIndex(chips).value_or(-1);
  int flat = 0;
  for (const auto& chip : chips) {
    const int chipStart = flat;
    QVector<int> fans;
    QStringList fanIds;
    int firstTemp = -1;
    for (size_t i = 0; i < chip.sensors.size(); i++) {
      const auto& s = chip.sensors[i];
      const int idx = chipStart + static_cast<int>(i);
      if (s.kind == lhw::SensorKind::Fan) {
        fans.push_back(idx);
        fanIds.push_back(q(s.id));
      }
      if (s.kind == lhw::SensorKind::Temperature) {
        if (firstTemp < 0) firstTemp = idx;
        sources_.push_back({q(s.id), QStringLiteral("%1 · %2").arg(q(chip.displayName), q(s.label)), idx, q(chip.id)});
      }
    }
    const QString hwmon = q(chip.hwmonPath.substr(chip.hwmonPath.rfind('/') + 1));
    for (size_t i = 0; i < chip.sensors.size(); i++) {
      const auto& s = chip.sensors[i];
      if (s.kind != lhw::SensorKind::Pwm) continue;
      FanChannel ch;
      ch.id = q(s.id);
      ch.name = q(s.label);
      ch.chip = q(chip.displayName);
      ch.chipId = q(chip.id);
      ch.hwmon = hwmon;
      ch.number = QString::fromStdString(s.attr).mid(3).toInt();
      ch.motherboard = chip.chipClass == lhw::ChipClass::Motherboard;
      ch.pwmIndex = chipStart + static_cast<int>(i);
      ch.candidateFans = fans;
      ch.candidateFanIds = fanIds;
      // Usual wiring: pwmN drives the fan read on fanN.
      for (size_t j = 0; j < chip.sensors.size(); j++) {
        if (chip.sensors[j].attr == "fan" + std::to_string(ch.number)) ch.fanIndex = chipStart + static_cast<int>(j);
      }
      // A GPU or other device fan follows its own chip; motherboard fans the CPU.
      if (!ch.motherboard && firstTemp >= 0)
        ch.config.sourceId = chip.sensors[static_cast<size_t>(firstTemp - chipStart)].id;
      channels_.push_back(ch);
    }
    flat += static_cast<int>(chip.sensors.size());
  }
  load();
  for (auto& ch : channels_) ch.sourceIndex = sourceIndexFor(ch);

  // Losing the helper means the helper already put the fans back.
  connect(privileges_, &Privileges::stateChanged, this, [this] {
    for (auto& ch : channels_) {
      ch.controlled = false;
      ch.state = {};
    }
    // Nor is there anyone left to run a calibration to its end.
    const int interrupted = canControl() ? -1 : calibrating_;
    if (interrupted >= 0) {
      calibrating_ = -1;
      calibrator_.reset();
    }
    emit changed();
    if (interrupted >= 0) emit calibrationFinished(interrupted, false, tr("Cancelled"));
  });
}

FanManager::~FanManager() = default;

bool FanManager::canControl() const { return privileges_->state() == Privileges::State::Elevated; }

bool FanManager::followsGraphicsCard() const {
  const auto onGpu = [this](int flat) {
    for (const auto& chip : chips_) {
      const int count = static_cast<int>(chip.sensors.size());
      if (flat < count) return flat >= 0 && chip.chipClass == lhw::ChipClass::Gpu;
      flat -= count;
    }
    return false;
  };
  return std::any_of(channels_.begin(), channels_.end(), [&onGpu](const FanChannel& ch) {
    return ch.controlled && (onGpu(ch.pwmIndex) || (ch.config.mode == Mode::Curve && onGpu(ch.sourceIndex)));
  });
}

int FanManager::sourceIndexFor(const FanChannel& ch) const {
  if (ch.config.sourceId.empty()) return cpuTempIndex_;
  for (const auto& s : sources_)
    if (s.id == q(ch.config.sourceId)) return s.index;
  return cpuTempIndex_;
}

void FanManager::applyProfile(Profile profile) {
  profile_ = profile;
  if (profile != Profile::Custom) {
    lhw::fan::Preset preset = lhw::fan::Preset::Firmware;
    switch (profile) {
      case Profile::Silent:
        preset = lhw::fan::Preset::Silent;
        break;
      case Profile::Balanced:
        preset = lhw::fan::Preset::Balanced;
        break;
      case Profile::Performance:
        preset = lhw::fan::Preset::Performance;
        break;
      case Profile::FullSpeed:
        preset = lhw::fan::Preset::FullSpeed;
        break;
      default:
        break;
    }
    for (auto& ch : channels_) {
      // Profiles drive the case and CPU fans; device fans (GPU, ...) keep
      // whatever their own firmware does unless tuned by hand.
      if (!ch.motherboard) continue;
      const std::string source = ch.config.sourceId;
      ch.config = lhw::fan::presetConfig(preset, ch.calibration && ch.calibration->ok ? ch.calibration->stopDuty : 0);
      ch.config.sourceId = source;
      if (ch.calibration && ch.calibration->ok && ch.calibration->startDuty > 0)
        ch.config.spinUpDuty = std::max(ch.config.spinUpDuty, ch.calibration->startDuty + 10);
      ch.state = {};
    }
  }
  save();
  emit changed();
}

void FanManager::setConfig(int channel, const ChannelConfig& config) {
  if (channel < 0 || channel >= channels_.size()) return;
  FanChannel& ch = channels_[channel];
  const bool sourceChanged = ch.config.sourceId != config.sourceId;
  ch.config = config;
  if (sourceChanged) ch.state = {};
  ch.sourceIndex = sourceIndexFor(ch);
  profile_ = Profile::Custom;
  save();
  emit changed();
}

bool FanManager::send(FanChannel& ch, const QString& request) {
  std::string error;
  if (privileges_->client()->request(request.toStdString(), 2000, &error)) return true;
  ch.problem = tr("The helper refused: %1").arg(q(error));
  return false;
}

void FanManager::release(FanChannel& ch) {
  if (ch.controlled) send(ch, QStringLiteral("restore %1 %2").arg(ch.hwmon).arg(ch.number));
  ch.controlled = false;
  ch.state = {};
}

void FanManager::onSnapshot(const Snapshot& s) {
  const double dt = lastSample_ > 0 ? qBound(0.05, (s.monotonicMs - lastSample_) / 1000.0, 10.0) : 1.0;
  lastSample_ = s.monotonicMs;
  const auto at = [&s](int i) { return i >= 0 && i < s.rawSensors.size() ? s.rawSensors[i] : qQNaN(); };
  for (int i = 0; i < channels_.size(); i++) {
    FanChannel& ch = channels_[i];
    ch.duty = at(ch.pwmIndex);
    ch.rpm = at(ch.fanIndex);
    ch.temp = at(ch.sourceIndex);
    if (!canControl()) continue;
    if (i == calibrating_)
      runCalibration(ch, dt, s);
    else
      control(ch, dt, s);
  }
  emit changed();
}

void FanManager::control(FanChannel& ch, double dt, const Snapshot& s) {
  if (ch.config.mode == Mode::Firmware) {
    if (ch.controlled) release(ch);
    ch.problem.clear();
    return;
  }
  // The processor is watched too: past the emergency limit every
  // controlled fan runs flat out, whatever its own source reads.
  const double cpuTemp =
      cpuTempIndex_ >= 0 && cpuTempIndex_ < s.rawSensors.size() ? s.rawSensors[cpuTempIndex_] : qQNaN();
  const std::optional<double> duty = lhw::fan::step(ch.config, ch.state, ch.temp, dt, cpuTemp);
  if (!duty) {
    // Temperature lost: fail safe, back to the firmware until it returns.
    if (ch.controlled) release(ch);
    ch.problem = tr("Temperature unavailable: the firmware controls this fan");
    return;
  }
  if (!ch.controlled) {
    if (!send(ch, QStringLiteral("pwm-mode %1 %2 1").arg(ch.hwmon).arg(ch.number))) return;
    ch.controlled = true;
  }
  const int raw = lhw::fan::toRaw(*duty);
  // Re-send every time: some firmware takes a manual channel back, and a
  // repeated write keeps the helper's watchdog fed.
  if (send(ch, QStringLiteral("pwm %1 %2 %3").arg(ch.hwmon).arg(ch.number).arg(raw))) ch.problem.clear();
}

void FanManager::startCalibration(int channel) {
  if (channel < 0 || channel >= channels_.size() || calibrating_ >= 0 || !canControl()) return;
  calibrating_ = channel;
  calibrator_ = std::make_unique<lhw::fan::Calibrator>(static_cast<int>(channels_[channel].candidateFans.size()));
  channels_[channel].problem.clear();
  emit changed();
}

void FanManager::cancelCalibration() {
  if (calibrator_) calibrator_->cancel();
}

double FanManager::calibrationProgress() const { return calibrator_ ? calibrator_->progress() : 0; }

void FanManager::runCalibration(FanChannel& ch, double dt, const Snapshot& s) {
  std::vector<double> rpms;
  for (int idx : ch.candidateFans) rpms.push_back(idx >= 0 && idx < s.rawSensors.size() ? s.rawSensors[idx] : qQNaN());
  const double cpuTemp =
      cpuTempIndex_ >= 0 && cpuTempIndex_ < s.rawSensors.size() ? s.rawSensors[cpuTempIndex_] : qQNaN();
  const auto stepResult = calibrator_->tick(rpms, cpuTemp, dt);
  if (!stepResult.done) {
    if (!ch.controlled) {
      if (!send(ch, QStringLiteral("pwm-mode %1 %2 1").arg(ch.hwmon).arg(ch.number))) {
        calibrator_->cancel();
        return;
      }
      ch.controlled = true;
    }
    send(ch, QStringLiteral("pwm %1 %2 %3").arg(ch.hwmon).arg(ch.number).arg(lhw::fan::toRaw(stepResult.duty)));
    return;
  }

  const auto result = calibrator_->result();
  const int index = calibrating_;
  calibrating_ = -1;
  calibrator_.reset();
  // Hand the channel back to its configuration (or the firmware).
  release(ch);
  QString message;
  if (result.ok) {
    ch.calibration = result;
    ch.fanIndex = ch.candidateFans.value(result.pairedFan, ch.fanIndex);
    save();
    message = tr("Calibrated");
  } else if (result.error == "too hot") {
    message = tr("Stopped: the CPU reached %1").arg(fmt::temperature(lhw::fan::kCalibrationAbortTemp, 0));
  } else if (result.error == "no fan responded") {
    message = tr("No fan speed changed: nothing seems connected to this output, or it controls a pump");
  } else {
    message = tr("Cancelled");
  }
  emit calibrationFinished(index, result.ok, message);
}

void FanManager::setNames(const lhw::SensorSettings& settings) {
  auto find = [this](const QString& chipId,
                     const QString& sensorId) -> std::pair<const lhw::Chip*, const lhw::Sensor*> {
    for (const auto& c : chips_) {
      if (q(c.id) != chipId) continue;
      for (const auto& s : c.sensors) {
        if (q(s.id) == sensorId) return {&c, &s};
      }
    }
    return {nullptr, nullptr};
  };
  for (auto& ch : channels_) {
    const auto [chip, sensor] = find(ch.chipId, ch.id);
    if (!chip) continue;
    ch.name = q(settings.sensorName(*sensor));
    ch.chip = q(settings.chipName(*chip));
  }
  for (auto& src : sources_) {
    const auto [chip, sensor] = find(src.chipId, src.id);
    if (chip) src.label = QStringLiteral("%1 · %2").arg(q(settings.chipName(*chip)), q(settings.sensorName(*sensor)));
  }
  emit namesChanged();
  emit changed();
}

void FanManager::load() {
  const QJsonObject root =
      QJsonDocument::fromJson(QSettings().value(QStringLiteral("fans/") + machineKey_).toByteArray()).object();
  const QString p = root.value(QStringLiteral("profile")).toString();
  for (auto candidate : {Profile::Firmware, Profile::Silent, Profile::Balanced, Profile::Performance,
                         Profile::FullSpeed, Profile::Custom}) {
    if (p == QLatin1String(profileKey(candidate))) profile_ = candidate;
  }
  const QJsonObject chans = root.value(QStringLiteral("channels")).toObject();
  for (auto& ch : channels_) {
    const QJsonObject o = chans.value(ch.id).toObject();
    if (o.isEmpty()) continue;
    ch.config = fromJson(o.value(QStringLiteral("config")).toObject());
    const QJsonObject cal = o.value(QStringLiteral("calibration")).toObject();
    if (!cal.isEmpty()) {
      lhw::fan::CalibrationResult r;
      r.ok = true;
      r.stopDuty = cal.value(QStringLiteral("stopDuty")).toDouble();
      r.startDuty = cal.value(QStringLiteral("startDuty")).toDouble();
      r.maxRpm = cal.value(QStringLiteral("maxRpm")).toDouble();
      for (const auto& v : cal.value(QStringLiteral("table")).toArray()) {
        const QJsonArray p = v.toArray();
        if (p.size() == 2) r.table.emplace_back(p[0].toDouble(), p[1].toDouble());
      }
      ch.calibration = r;
    }
    if (const int pair = ch.candidateFanIds.indexOf(o.value(QStringLiteral("fan")).toString()); pair >= 0)
      ch.fanIndex = ch.candidateFans[pair];
  }
}

void FanManager::save() const {
  QJsonObject chans;
  for (const auto& ch : channels_) {
    QJsonObject o{{QStringLiteral("config"), toJson(ch.config)}};
    if (const int pair = ch.candidateFans.indexOf(ch.fanIndex); pair >= 0)
      o.insert(QStringLiteral("fan"), ch.candidateFanIds[pair]);
    if (ch.calibration && ch.calibration->ok) {
      QJsonArray table;
      for (const auto& [duty, rpm] : ch.calibration->table) table.append(QJsonArray{duty, rpm});
      o.insert(QStringLiteral("calibration"), QJsonObject{{QStringLiteral("stopDuty"), ch.calibration->stopDuty},
                                                          {QStringLiteral("startDuty"), ch.calibration->startDuty},
                                                          {QStringLiteral("maxRpm"), ch.calibration->maxRpm},
                                                          {QStringLiteral("table"), table}});
    }
    chans.insert(ch.id, o);
  }
  const QJsonObject root{{QStringLiteral("profile"), QLatin1String(profileKey(profile_))},
                         {QStringLiteral("channels"), chans}};
  QSettings().setValue(QStringLiteral("fans/") + machineKey_, QJsonDocument(root).toJson(QJsonDocument::Compact));
}
