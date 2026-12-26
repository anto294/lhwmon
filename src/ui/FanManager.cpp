#include "FanManager.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTimer>
#include <algorithm>
#include <cmath>

#include "Format.h"
#include "Privileged.h"
#include "Privileges.h"
#include "Sampler.h"

using lhw::fan::ChannelConfig;
using lhw::fan::Mode;

namespace {

// Snapshots come at most 5 s apart: after this long something hangs.
constexpr int kSilenceMs = 15000;
// Samples further apart than this: the computer slept in between, or this
// thread was held up for so long that the helper gave the fans back.
constexpr qint64 kGapMs = 9000;
// How long the firmware keeps a fan after a refused request.
constexpr double kHoldOffSeconds = 10;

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
    : QObject(parent),
      privileges_(privileges),
      machineKey_(std::move(machineKey)),
      chips_(chips),
      silence_(new QTimer(this)),
      stopgap_(lhw::fan::presetConfig(lhw::fan::Preset::Balanced)) {
  connect(silence_, &QTimer::timeout, this, &FanManager::checkSilence);
  setSilenceLimit(kSilenceMs);
  findChannels(0);

  // Losing the helper means the helper already put the fans back.
  connect(privileges_, &Privileges::stateChanged, this, [this] {
    for (auto& ch : channels_) {
      ch.controlled = ch.retake = false;
      ch.sentCurve.clear();
      ch.holdOff = 0;
      ch.problem.clear();
      ch.state = {};
    }
    if (canControl())
      silence_->start();
    else
      silence_->stop();
    // Nor is there anyone left to run a calibration to its end.
    if (!canControl() && calibrating_ >= 0) endCalibration(false, tr("Cancelled"));
    emit changed();
  });
  if (canControl()) silence_->start();
}

void FanManager::addChips(const std::vector<lhw::Chip>& chips) {
  const size_t before = chips_.size();
  const qsizetype fans = channels_.size(), sources = sources_.size();
  chips_.insert(chips_.end(), chips.begin(), chips.end());
  findChannels(before);
  if (channels_.size() > fans || sources_.size() > sources) emit grew();
}

void FanManager::findChannels(size_t from) {
  cpuTempIndex_ = cpuTemperatureIndex(chips_).value_or(-1);
  const qsizetype known = channels_.size();
  int flat = 0;
  for (size_t c = 0; c < chips_.size(); c++) {
    const auto& chip = chips_[c];
    const int chipStart = flat;
    flat += static_cast<int>(chip.sensors.size());
    if (c < from) continue;
    QVector<int> fans;
    QStringList fanIds;
    int firstTemp = -1, hottest = -1;
    for (size_t i = 0; i < chip.sensors.size(); i++) {
      const auto& s = chip.sensors[i];
      const int idx = chipStart + static_cast<int>(i);
      if (s.kind == lhw::SensorKind::Fan) {
        fans.push_back(idx);
        fanIds.push_back(q(s.id));
      }
      if (s.kind == lhw::SensorKind::Temperature) {
        if (firstTemp < 0) firstTemp = idx;
        if (s.label == "junction") hottest = idx;
        sources_.push_back({q(s.id), QStringLiteral("%1 · %2").arg(q(chip.displayName), q(s.label)), idx, q(chip.id)});
      }
    }
    const QString hwmon = q(chip.hwmonPath.substr(chip.hwmonPath.rfind('/') + 1));
    // Some Dell laptops: pwm1_enable turns the BIOS's control off for every
    // fan, and the others have no switch of their own.
    const auto lacksSwitch = [](const lhw::Sensor& s) { return s.kind == lhw::SensorKind::Pwm && !s.hasEnable; };
    const auto hasSwitch = [](const lhw::Sensor& s) { return s.kind == lhw::SensorKind::Pwm && s.hasEnable; };
    const bool sharedSwitch = chip.name == "dell_smm" &&
                              std::any_of(chip.sensors.begin(), chip.sensors.end(), lacksSwitch) &&
                              std::any_of(chip.sensors.begin(), chip.sensors.end(), hasSwitch);
    for (size_t i = 0; i < chip.sensors.size(); i++) {
      const auto& s = chip.sensors[i];
      if (s.kind != lhw::SensorKind::Pwm) continue;
      FanChannel ch;
      ch.id = q(s.id);
      ch.name = q(s.label);
      ch.chip = q(chip.displayName);
      ch.chipId = q(chip.id);
      ch.chipIndex = static_cast<int>(c);
      ch.hwmon = hwmon;
      ch.number = QString::fromStdString(s.attr).mid(3).toInt();
      ch.motherboard = chip.chipClass == lhw::ChipClass::Motherboard;
      ch.sharedSwitch = sharedSwitch;
      ch.amdgpu = chip.name == "amdgpu";
      ch.hasCardCurve = s.cardCurve;
      if (s.readOnly) ch.drive = s.cardCurve ? FanChannel::Drive::CardCurve : FanChannel::Drive::Nothing;
      ch.ownTempIndex = hottest >= 0 ? hottest : firstTemp;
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
  }
  load(known);
  // All of them: one may follow a temperature that has just come.
  for (auto& ch : channels_) {
    const int source = sourceIndexFor(ch);
    if (source != ch.sourceIndex) ch.state = {};
    ch.sourceIndex = source;
  }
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
    // One that has its curve does without anyone who reads.
    return ch.controlled && ch.drive == FanChannel::Drive::Duty &&
           (onGpu(ch.pwmIndex) || (ch.config.mode == Mode::Curve && onGpu(ch.sourceIndex)));
  });
}

void FanManager::setSilenceLimit(int ms) {
  silenceLimitMs_ = ms;
  silence_->setInterval(std::clamp(ms / 5, 20, 2000));
}

void FanManager::checkSilence() {
  if (!sinceSample_.isValid() || sinceSample_.elapsed() < silenceLimitMs_) return;
  bool any = false;
  for (auto& ch : channels_) {
    if (!ch.controlled || ch.drive == FanChannel::Drive::CardCurve) continue;
    any = true;
    if (release(ch)) ch.problem = tr("No new readings: the firmware controls this fan until they are back");
  }
  if (calibrating_ >= 0) endCalibration(false, tr("Stopped: no new readings"));
  if (any) emit changed();
}

const ChannelConfig& FanManager::effective(const FanChannel& ch) const {
  if (!ch.sharedSwitch || ch.config.mode != Mode::Firmware) return ch.config;
  for (int i = 0; i < channels_.size(); i++) {
    if (channels_[i].hwmon == ch.hwmon && (channels_[i].config.mode != Mode::Firmware || i == calibrating_))
      return stopgap_;
  }
  return ch.config;
}

int FanManager::sourceIndexFor(const FanChannel& ch) const {
  if (ch.drive == FanChannel::Drive::CardCurve) return ch.ownTempIndex;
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
      ch.holdOff = 0;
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
  ch.holdOff = 0;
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

bool FanManager::take(FanChannel& ch) {
  if (ch.controlled && !ch.retake) return true;
  if (!send(ch, QStringLiteral("pwm-mode %1 %2 1").arg(ch.hwmon).arg(ch.number))) {
    if (ch.hasCardCurve) {
      ch.drive = FanChannel::Drive::CardCurve;
      ch.sourceIndex = sourceIndexFor(ch);
    }
    return false;
  }
  ch.controlled = true;
  ch.retake = false;
  return true;
}

bool FanManager::release(FanChannel& ch) {
  // Without a helper there is nobody to ask, nor a need: it gave the fans
  // back before it went.
  if (ch.controlled && !send(ch, QStringLiteral("restore %1 %2").arg(ch.hwmon).arg(ch.number)) &&
      privileges_->client()->running())
    return false;
  ch.controlled = ch.retake = false;
  ch.sentCurve.clear();
  ch.state = {};
  return true;
}

// The card has its curve until something else is wanted, or it may have lost
// it (a sleep, a helper that gave it back).
void FanManager::controlCard(FanChannel& ch) {
  QString request = QStringLiteral("fan-curve %1").arg(ch.hwmon);
  for (const auto& p : lhw::fan::cardPoints(ch.config))
    request += QStringLiteral(" %1:%2").arg(qBound(0L, std::lround(p.temp), 150L)).arg(std::lround(p.duty));
  if (ch.controlled && !ch.retake && request == ch.sentCurve) return;
  if (send(ch, request)) {
    ch.controlled = true;
    ch.retake = false;
    ch.sentCurve = request;
    ch.problem.clear();
    return;
  }
  const QString reason = ch.problem;
  release(ch);
  ch.problem = reason;
  ch.holdOff = kHoldOffSeconds;
}

void FanManager::onSnapshot(const Snapshot& s) {
  const qint64 gap = lastSample_ > 0 ? s.monotonicMs - lastSample_ : 0;
  const double dt = lastSample_ > 0 ? qBound(0.05, static_cast<double>(gap) / 1000.0, 10.0) : 1.0;
  const bool away = gap > kGapMs || (sinceSample_.isValid() && sinceSample_.elapsed() > kGapMs);
  lastSample_ = s.monotonicMs;
  sinceSample_.start();
  const auto at = [&s](int i) { return i >= 0 && i < s.rawSensors.size() ? s.rawSensors[i] : qQNaN(); };
  for (int i = 0; i < channels_.size(); i++) {
    FanChannel& ch = channels_[i];
    ch.duty = at(ch.pwmIndex);
    ch.rpm = at(ch.fanIndex);
    ch.temp = at(ch.sourceIndex);
    // What a probe reads once it has come loose (0, -62 °C) would keep the
    // fan at its slowest: no temperature at all, then.
    if (ch.temp == 0 || ch.temp <= -40) ch.temp = qQNaN();
    if (static_cast<size_t>(ch.chipIndex) < s.hwmon.size()) {
      const QString now = q(s.hwmon[static_cast<size_t>(ch.chipIndex)]);
      if (now != ch.hwmon) {
        // Gone, or back under another number (a USB controller): a new
        // start for its driver, so nothing of before is left to give back.
        ch.hwmon = now;
        ch.controlled = ch.retake = false;
        ch.sentCurve.clear();
        ch.holdOff = 0;
        ch.state = {};
      }
    }
    if (!canControl()) continue;
    if (ch.hwmon.isEmpty()) {
      if (i == calibrating_) endCalibration(false, tr("Stopped: the device is gone"));
      ch.problem = tr("The device is gone");
      continue;
    }
    if (away) ch.retake = ch.controlled;
    if (i == calibrating_)
      runCalibration(ch, dt, s);
    else
      control(ch, dt, s);
  }
  emit changed();
}

QString FanManager::whyNot(const FanChannel& ch) {
  if (ch.drive != FanChannel::Drive::Nothing) return {};
  return ch.amdgpu
             ? tr("This card takes a fan curve only with an option of its driver switched on: Diagnostics says how.")
             : tr("The driver of this fan only shows it, and cannot set it.");
}

void FanManager::control(FanChannel& ch, double dt, const Snapshot& s) {
  const ChannelConfig& config = effective(ch);
  if (config.mode == Mode::Firmware) {
    if (release(ch)) ch.problem.clear();
    return;
  }
  if (ch.holdOff > 0) {
    // The firmware has it for a while, after a refused request; if it did
    // not take it then, it is offered again. The reason stays on the card.
    const QString reason = ch.problem;
    release(ch);
    ch.problem = reason;
    ch.holdOff -= dt;
    return;
  }
  if (ch.drive == FanChannel::Drive::CardCurve) {
    controlCard(ch);
    return;
  }
  if (ch.drive == FanChannel::Drive::Nothing) {
    ch.problem = whyNot(ch);
    return;
  }
  // The processor is watched too: past the emergency limit every
  // controlled fan runs flat out, whatever its own source reads.
  const double cpuTemp =
      cpuTempIndex_ >= 0 && cpuTempIndex_ < s.rawSensors.size() ? s.rawSensors[cpuTempIndex_] : qQNaN();
  std::optional<double> duty = lhw::fan::step(config, ch.state, ch.temp, dt, cpuTemp);
  QString note;
  if (!duty) {
    // Temperature lost: fail safe, back to the firmware until it returns.
    if (!ch.sharedSwitch) {
      if (release(ch)) ch.problem = tr("Temperature unavailable: the firmware controls this fan");
      return;
    }
    duty = 100;
    note = tr("Temperature unavailable: full speed. The firmware drives every fan of this computer or none.");
  } else if (&config != &ch.config) {
    note =
        tr("The firmware drives every fan of this computer or none: while lhwmon drives another one, this one "
           "follows the Balanced profile.");
  }
  // Sent again every time: some firmware takes a manual channel back, and a
  // repeated write keeps the helper's watchdog fed.
  if (take(ch) && send(ch, QStringLiteral("pwm %1 %2 %3").arg(ch.hwmon).arg(ch.number).arg(lhw::fan::toRaw(*duty)))) {
    ch.problem = note;
    return;
  }
  if (ch.drive == FanChannel::Drive::CardCurve) {  // as it turns out
    controlCard(ch);
    return;
  }
  // Refused: better the firmware's speed than the last one that went through.
  const QString reason = ch.problem;
  release(ch);
  ch.problem = reason;
  ch.holdOff = kHoldOffSeconds;
}

void FanManager::startCalibration(int channel) {
  if (channel < 0 || channel >= channels_.size() || calibrating_ >= 0 || !canControl()) return;
  if (channels_[channel].drive != FanChannel::Drive::Duty) return;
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
  const auto at = [&s](int i) { return i >= 0 && i < s.rawSensors.size() ? s.rawSensors[i] : qQNaN(); };
  std::vector<double> rpms;
  for (int idx : ch.candidateFans) rpms.push_back(at(idx));
  // What this fan cools may not be the processor: a graphics card's fan is
  // stopped here too.
  const double cpuTemp = at(cpuTempIndex_);
  const double hottest = std::isfinite(cpuTemp) && !(ch.temp > cpuTemp) ? cpuTemp : ch.temp;
  const auto step = calibrator_->tick(rpms, hottest, dt);
  if (!step.done) {
    if (!take(ch) ||
        !send(ch, QStringLiteral("pwm %1 %2 %3").arg(ch.hwmon).arg(ch.number).arg(lhw::fan::toRaw(step.duty))))
      endCalibration(false, ch.problem);
    return;
  }

  const auto result = calibrator_->result();
  QString message;
  if (result.ok) {
    ch.calibration = result;
    ch.fanIndex = ch.candidateFans.value(result.pairedFan, ch.fanIndex);
    save();
    message = tr("Calibrated");
  } else if (result.error == "too hot") {
    message = tr("Stopped: a temperature reached %1").arg(fmt::temperature(lhw::fan::kCalibrationAbortTemp, 0));
  } else if (result.error == "no temperature") {
    message = tr("Stopped: no temperature can be read, neither the processor's nor the fan's own");
  } else if (result.error == "no fan responded") {
    message = tr("No fan speed changed: nothing seems connected to this output, or it controls a pump");
  } else {
    message = tr("Cancelled");
  }
  endCalibration(result.ok, message);
}

void FanManager::endCalibration(bool ok, const QString& message) {
  const int index = calibrating_;
  calibrating_ = -1;
  calibrator_.reset();
  // Hand the channel back to its configuration (or the firmware).
  release(channels_[index]);
  emit calibrationFinished(index, ok, message);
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

void FanManager::load(qsizetype from) {
  const QJsonObject root =
      QJsonDocument::fromJson(QSettings().value(QStringLiteral("fans/") + machineKey_).toByteArray()).object();
  const QString p = root.value(QStringLiteral("profile")).toString();
  for (auto candidate : {Profile::Firmware, Profile::Silent, Profile::Balanced, Profile::Performance,
                         Profile::FullSpeed, Profile::Custom}) {
    if (from == 0 && p == QLatin1String(profileKey(candidate))) profile_ = candidate;
  }
  const QJsonObject chans = root.value(QStringLiteral("channels")).toObject();
  for (qsizetype i = from; i < channels_.size(); i++) {
    FanChannel& ch = channels_[i];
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
  // The settings of a controller that is not plugged in now stay as they are.
  QJsonObject chans = QJsonDocument::fromJson(QSettings().value(QStringLiteral("fans/") + machineKey_).toByteArray())
                          .object()
                          .value(QStringLiteral("channels"))
                          .toObject();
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
