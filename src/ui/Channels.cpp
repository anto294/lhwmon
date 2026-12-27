#include "Channels.h"

#include <algorithm>
#include <cmath>

#include "Format.h"
#include "Sampler.h"
#include "SensorPrefs.h"
#include "Theme.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }

QString sensorIcon(lhw::SensorKind k) {
  switch (k) {
    case lhw::SensorKind::Temperature:
      return QStringLiteral("thermometer");
    case lhw::SensorKind::Fan:
    case lhw::SensorKind::Pwm:
      return QStringLiteral("fan");
    case lhw::SensorKind::Voltage:
    case lhw::SensorKind::Current:
      return QStringLiteral("bolt");
    case lhw::SensorKind::Power:
    case lhw::SensorKind::Energy:
      return QStringLiteral("power");
    case lhw::SensorKind::Frequency:
      return QStringLiteral("clock");
    case lhw::SensorKind::Humidity:
      return QStringLiteral("gauge");
  }
  return QStringLiteral("gauge");
}

QString unitKey(lhw::SensorKind k) {
  return k == lhw::SensorKind::Temperature ? QStringLiteral("temp") : QString::fromUtf8(lhw::unitOf(k));
}

// A value with its unit, as the legend and the hover box show it.
}  // namespace

QString channelValueText(const Channel& ch, double v) {
  if (!std::isfinite(v)) return QStringLiteral("—");
  if (ch.unit == QLatin1String("temp")) return fmt::temperature(v, ch.decimals);
  if (ch.unit == QLatin1String("B/s")) return fmt::bytes(static_cast<quint64>(std::max(0.0, v))) + QStringLiteral("/s");
  return QStringLiteral("%1 %2").arg(fmt::number(v, ch.decimals), ch.unit);
}

QString channelUnitText(const Channel& ch) {
  return ch.unit == QLatin1String("temp") ? fmt::temperatureSymbol() : ch.unit;
}

QColor channelColor(const Channel& ch) {
  const auto& c = theme::colors();
  if (ch.unit == QLatin1String("temp")) return c.heat;
  if (ch.unit == QLatin1String("W")) return c.pink;
  if (ch.unit == QLatin1String("RPM") || ch.id.endsWith(QLatin1String(":fanpct"))) return c.sky;
  if (ch.unit == QLatin1String("MHz")) return c.blue;
  if (ch.unit == QLatin1String("V") || ch.unit == QLatin1String("A") || ch.id == QLatin1String("mem:used"))
    return c.violet;
  return c.accent;
}

ChannelCatalog::ChannelCatalog(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, SensorPrefs* prefs,
                               QObject* parent)
    : QObject(parent), chips_(chips), prefs_(prefs) {
  build(profile);
  values_.assign(channels_.size(), qQNaN());
  connect(prefs_, &SensorPrefs::changed, this, &ChannelCatalog::refreshNames);
}

namespace {
const std::vector<lhw::Chip> kNoChips;
}

ChannelCatalog::ChannelCatalog(std::vector<Channel> channels, QObject* parent)
    : QObject(parent), chips_(kNoChips), channels_(std::move(channels)) {
  values_.assign(channels_.size(), qQNaN());
}

int ChannelCatalog::indexOf(const QString& id) const {
  for (size_t i = 0; i < channels_.size(); i++) {
    if (channels_[i].id == id) return static_cast<int>(i);
  }
  return -1;
}

QStringList ChannelCatalog::defaultChannels() const {
  QStringList ids;
  for (const auto& ch : channels_) {
    if (ch.id == QLatin1String("cpu:load") ||
        (ch.id.startsWith(QLatin1String("gpu:")) &&
         (ch.id.endsWith(QLatin1String(":temp")) || ch.id.endsWith(QLatin1String(":load")))))
      ids << ch.id;
  }
  if (const int cpu = cpuTemperature(); cpu >= 0) ids.prepend(channels_[static_cast<size_t>(cpu)].id);
  return ids;
}

int ChannelCatalog::cpuSensor() const { return cpuTemperatureIndex(chips_).value_or(-1); }

int ChannelCatalog::cpuTemperature() const {
  const auto cpu = cpuTemperatureIndex(chips_);
  if (!cpu) return -1;
  int flat = 0;
  for (const auto& chip : chips_) {
    for (const auto& s : chip.sensors) {
      if (flat++ == *cpu) return indexOf(q(s.id));
    }
  }
  return -1;
}

void ChannelCatalog::update(const Snapshot& s) {
  bool appeared = false;
  for (size_t i = 0; i < channels_.size(); i++) {
    auto& ch = channels_[i];
    const double v = ch.read(s);
    values_[i] = v;
    if (!ch.seen && std::isfinite(v)) {
      ch.seen = true;
      appeared = true;
    }
    if (const bool gone = ch.there && !ch.there(s); gone != ch.gone) {
      ch.gone = gone;
      appeared = appeared || ch.seen;
    }
  }
  time_ = static_cast<double>(s.msecsSinceEpoch) / 1000.0;
  if (appeared) emit this->appeared();
}

void ChannelCatalog::refreshNames() {
  const auto& settings = prefs_->settings();
  for (auto& ch : channels_) {
    for (const auto& chip : chips_) {
      for (const auto& s : chip.sensors) {
        if (q(s.id) != ch.id) continue;
        ch.name = q(settings.sensorName(s));
        ch.group = q(settings.chipName(chip));
        ch.decimals = settings.sensor(s.id).decimals.value_or(fmt::sensorDecimals(s.kind));
        ch.hidden = settings.sensor(s.id).hidden || settings.chip(chip.id).hidden;
      }
    }
  }
  emit namesChanged();
}

void ChannelCatalog::build(const SystemProfile& profile) {
  // Not from hwmon: the processor, memory, graphics cards and network.
  const QString cpu = tr("Processor");
  channels_.push_back({QStringLiteral("cpu:load"), tr("Load"), cpu, QStringLiteral("cpu"), QStringLiteral("%"), 1, true,
                       [](const Snapshot& s) { return s.cpuTotal; }});
  channels_.push_back({QStringLiteral("cpu:clock"), tr("Fastest core clock"), cpu, QStringLiteral("cpu"),
                       QStringLiteral("MHz"), 0, false, [](const Snapshot& s) {
                         double best = qQNaN();
                         for (double m : s.cpuMhz) {
                           if (std::isfinite(m) && !(m <= best)) best = m;
                         }
                         return best;
                       }});
  if (profile.cpuEnergyMeter)
    channels_.push_back({QStringLiteral("cpu:power"), tr("Package power"), cpu, QStringLiteral("cpu"),
                         QStringLiteral("W"), 1, true, [](const Snapshot& s) { return s.cpuPowerW; }});
  channels_.push_back({QStringLiteral("mem:used"), tr("Memory in use"), tr("Memory"), QStringLiteral("memory"),
                       QStringLiteral("%"), 1, true, [](const Snapshot& s) {
                         if (!s.mem || s.mem->total == 0) return qQNaN();
                         return 100.0 * static_cast<double>(s.mem->used()) / static_cast<double>(s.mem->total);
                       }});
  for (size_t i = 0; i < profile.gpus.size(); i++) {
    const auto& g = profile.gpus[i];
    const QString group = q(g.name.empty() ? g.card : g.name);
    const QString base = QStringLiteral("gpu:%1:").arg(q(g.pci.slot));
    auto gpu = [i](double lhw::GpuSample::* field) {
      return [i, field](const Snapshot& s) { return i < s.gpus.size() ? s.gpus[i].*field : qQNaN(); };
    };
    const QString icon = QStringLiteral("gpu");
    channels_.push_back(
        {base + "temp", tr("Temperature"), group, icon, QStringLiteral("temp"), 1, false, gpu(&lhw::GpuSample::temp)});
    channels_.push_back({base + "hotspot", tr("Hotspot"), group, icon, QStringLiteral("temp"), 1, false,
                         gpu(&lhw::GpuSample::hotspot)});
    channels_.push_back({base + "memtemp", tr("Memory temperature"), group, icon, QStringLiteral("temp"), 1, false,
                         gpu(&lhw::GpuSample::memTemp)});
    channels_.push_back(
        {base + "load", tr("Load"), group, icon, QStringLiteral("%"), 0, true, gpu(&lhw::GpuSample::load)});
    channels_.push_back({base + "memload", tr("Memory controller load"), group, icon, QStringLiteral("%"), 0, true,
                         gpu(&lhw::GpuSample::memLoad)});
    channels_.push_back(
        {base + "power", tr("Power"), group, icon, QStringLiteral("W"), 1, true, gpu(&lhw::GpuSample::power)});
    channels_.push_back({base + "clock", tr("Core clock"), group, icon, QStringLiteral("MHz"), 0, false,
                         gpu(&lhw::GpuSample::coreMhz)});
    channels_.push_back({base + "memclock", tr("Memory clock"), group, icon, QStringLiteral("MHz"), 0, false,
                         gpu(&lhw::GpuSample::memMhz)});
    channels_.push_back(
        {base + "fan", tr("Fan"), group, icon, QStringLiteral("RPM"), 0, true, gpu(&lhw::GpuSample::fanRpm)});
    channels_.push_back(
        {base + "fanpct", tr("Fan duty"), group, icon, QStringLiteral("%"), 0, true, gpu(&lhw::GpuSample::fanPercent)});
  }
  addNetworks(profile);
  addChips();
}

void ChannelCatalog::devicesAdded(const SystemProfile& profile) {
  const size_t before = channels_.size();
  addNetworks(profile);
  addChips();
  values_.resize(channels_.size(), qQNaN());
  if (channels_.size() > before) emit grew();
}

void ChannelCatalog::addNetworks(const SystemProfile& profile) {
  for (const auto& n : profile.networks) {
    if (!n.physical) continue;
    const QString group = q(n.name);
    const QString id = QStringLiteral("net:%1:").arg(group);
    if (indexOf(id + QStringLiteral("rx")) >= 0) continue;
    // By name: the interfaces before it may come and go.
    const auto sample = [name = n.name](const Snapshot& s) {
      const auto it =
          std::find_if(s.nets.begin(), s.nets.end(), [&name](const NetSample& x) { return x.name == name; });
      return it == s.nets.end() ? nullptr : &*it;
    };
    const auto rate = [sample](double lhw::NetRates::* field) {
      return [sample, field](const Snapshot& s) {
        const NetSample* x = sample(s);
        return x ? x->rate.*field : qQNaN();
      };
    };
    const QString icon = n.wireless ? QStringLiteral("wifi") : QStringLiteral("network");
    for (Channel ch : {Channel{id + QStringLiteral("rx"), tr("Download"), group, icon, QStringLiteral("B/s"), 0, true,
                               rate(&lhw::NetRates::rxBps)},
                       Channel{id + QStringLiteral("tx"), tr("Upload"), group, icon, QStringLiteral("B/s"), 0, true,
                               rate(&lhw::NetRates::txBps)}}) {
      ch.there = [sample](const Snapshot& s) { return sample(s) != nullptr; };
      channels_.push_back(std::move(ch));
    }
  }
}

// Every hwmon channel, named and ordered like the Sensors page.
void ChannelCatalog::addChips() {
  const auto& settings = prefs_->settings();
  std::vector<int> start;
  int flat = 0;
  for (const auto& chip : chips_) {
    start.push_back(flat);
    flat += static_cast<int>(chip.sensors.size());
  }
  for (size_t ci : settings.chipIndexes(chips_)) {
    if (ci < chipsDone_) continue;
    const auto& chip = chips_[ci];
    for (size_t si : settings.sensorIndexes(chip)) {
      const auto& s = chip.sensors[si];
      const int index = start[ci] + static_cast<int>(si);
      Channel ch{q(s.id),
                 q(settings.sensorName(s)),
                 q(settings.chipName(chip)),
                 sensorIcon(s.kind),
                 unitKey(s.kind),
                 settings.sensor(s.id).decimals.value_or(fmt::sensorDecimals(s.kind)),
                 s.kind == lhw::SensorKind::Fan || s.kind == lhw::SensorKind::Power || s.kind == lhw::SensorKind::Pwm,
                 [index](const Snapshot& snap) { return index < snap.sensors.size() ? snap.sensors[index] : qQNaN(); }};
      ch.there = [ci](const Snapshot& snap) { return ci >= snap.hwmon.size() || !snap.hwmon[ci].empty(); };
      ch.hidden = settings.sensor(s.id).hidden || settings.chip(chip.id).hidden;
      channels_.push_back(std::move(ch));
    }
  }
  chipsDone_ = chips_.size();
}
