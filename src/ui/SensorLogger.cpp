#include "SensorLogger.h"

#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QStandardPaths>
#include <algorithm>

#include "Channels.h"
#include "Format.h"

QByteArray LogSettings::toJson() const {
  const QJsonObject o{
      {QStringLiteral("channels"), QJsonArray::fromStringList(channels)},
      {QStringLiteral("usual"), usual},
      {QStringLiteral("interval"), interval},
      {QStringLiteral("format"), format == lhw::LogFormat::Csv ? QStringLiteral("csv") : QStringLiteral("jsonl")},
      {QStringLiteral("directory"), directory},
      {QStringLiteral("maxMegabytes"), maxMegabytes},
      {QStringLiteral("daily"), daily},
      {QStringLiteral("keepFiles"), keepFiles},
      {QStringLiteral("autoStart"), autoStart},
  };
  return QJsonDocument(o).toJson(QJsonDocument::Compact);
}

LogSettings LogSettings::fromJson(const QByteArray& json) {
  LogSettings s;
  const QJsonObject o = QJsonDocument::fromJson(json).object();
  for (const auto& v : o.value(QStringLiteral("channels")).toArray()) s.channels << v.toString();
  s.usual = o.value(QStringLiteral("usual")).toBool(false);
  s.interval = std::clamp(o.value(QStringLiteral("interval")).toInt(s.interval), 1, 3600);
  s.format = o.value(QStringLiteral("format")).toString() == QLatin1String("jsonl") ? lhw::LogFormat::JsonLines
                                                                                    : lhw::LogFormat::Csv;
  s.directory = o.value(QStringLiteral("directory")).toString();
  s.maxMegabytes = std::clamp(o.value(QStringLiteral("maxMegabytes")).toInt(0), 0, 100000);
  s.daily = o.value(QStringLiteral("daily")).toBool(s.daily);
  s.keepFiles = std::clamp(o.value(QStringLiteral("keepFiles")).toInt(0), 0, 10000);
  s.autoStart = o.value(QStringLiteral("autoStart")).toBool(false);
  return s;
}

SensorLogger::SensorLogger(ChannelCatalog* catalog, QString machineKey, QObject* parent)
    : QObject(parent), catalog_(catalog), machineKey_(std::move(machineKey)) {
  const QByteArray json = QSettings().value(QStringLiteral("logging/") + machineKey_).toByteArray();
  if (json.isEmpty())
    settings_.usual = true;
  else
    settings_ = LogSettings::fromJson(json);
  if (settings_.usual) settings_.channels = catalog_->defaultChannels();
  if (settings_.directory.isEmpty()) settings_.directory = defaultDirectory();
  pendingAutoStart_ = settings_.autoStart;
  connect(catalog_, &ChannelCatalog::appeared, this, &SensorLogger::followUsual);
}

SensorLogger::~SensorLogger() { stop(); }

QString SensorLogger::defaultDirectory() {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation))
      .filePath(QStringLiteral("lhwmon logs"));
}

void SensorLogger::setSettings(const LogSettings& settings) {
  settings_ = settings;
  if (settings_.directory.isEmpty()) settings_.directory = defaultDirectory();
  QSettings().setValue(QStringLiteral("logging/") + machineKey_, settings_.toJson());
  emit settingsChanged();
}

void SensorLogger::followUsual() {
  // A recording under way keeps its columns.
  if (!settings_.usual || running()) return;
  const QStringList ids = catalog_->defaultChannels();
  if (ids == settings_.channels) return;
  settings_.channels = ids;
  emit settingsChanged();
}

bool SensorLogger::start() {
  stop();
  followUsual();
  error_.clear();
  const auto& all = catalog_->channels();
  const bool fahrenheit = fmt::temperatureUnit() == lhw::TemperatureUnit::Fahrenheit;
  std::vector<lhw::LogColumn> columns;
  columns_.clear();
  for (const QString& id : settings_.channels) {
    const int i = catalog_->indexOf(id);
    if (i < 0) continue;  // gone with the hardware
    const Channel& ch = all[static_cast<size_t>(i)];
    lhw::LogColumn c;
    c.id = ch.id.toStdString();
    c.name = QStringLiteral("%1 · %2").arg(ch.group, ch.name).toStdString();
    c.unit = channelUnitText(ch).toStdString();
    c.header = QStringLiteral("%1 · %2 [%3]").arg(ch.group, ch.name, channelUnitText(ch)).toStdString();
    if (ch.unit == QLatin1String("temp") && fahrenheit) {
      c.scale = 1.8;
      c.offset = 32;
    }
    c.decimals = ch.decimals;
    columns.push_back(std::move(c));
    columns_.push_back(i);
  }
  if (columns.empty()) {
    error_ = tr("Choose at least one sensor to record.");
    emit stateChanged();
    return false;
  }
  lhw::LogOptions o;
  o.directory = QDir::cleanPath(settings_.directory).toStdString();
  o.format = settings_.format;
  o.maxBytes = static_cast<uint64_t>(settings_.maxMegabytes) * 1024 * 1024;
  o.daily = settings_.daily;
  o.keepFiles = settings_.keepFiles;
  log_ = std::make_unique<lhw::SensorLog>(o, std::move(columns));
  const qint64 now = QDateTime::currentMSecsSinceEpoch();
  if (!log_->start(static_cast<double>(now) / 1000.0)) {
    fail();
    return false;
  }
  started_ = now;
  next_ = 0;
  emit stateChanged();
  return true;
}

void SensorLogger::stop() {
  if (!running()) return;
  log_->stop(static_cast<double>(QDateTime::currentMSecsSinceEpoch()) / 1000.0);
  emit stateChanged();
}

void SensorLogger::addMarker(const QString& text) {
  if (!running()) return;
  if (!log_->marker(static_cast<double>(QDateTime::currentMSecsSinceEpoch()) / 1000.0, text.toStdString())) fail();
}

void SensorLogger::fail() {
  const QString detail = QString::fromStdString(log_->error());
  error_ = detail.startsWith(QLatin1String("cannot create the folder"))
               ? tr("Cannot create the folder %1.").arg(settings_.directory)
           : detail.startsWith(QLatin1String("cannot create"))
               ? tr("Cannot create a file in %1.").arg(settings_.directory)
               : tr("Cannot write to %1: recording stopped (is the disk full?).").arg(path());
  emit stateChanged();
}

QString SensorLogger::path() const { return log_ ? QString::fromStdString(log_->path()) : QString(); }
quint64 SensorLogger::samples() const { return log_ ? log_->samples() : 0; }
quint64 SensorLogger::fileBytes() const { return log_ ? log_->fileBytes() : 0; }
int SensorLogger::filesOpened() const { return log_ ? log_->filesOpened() : 0; }

void SensorLogger::onSnapshot() {
  if (pendingAutoStart_) {
    pendingAutoStart_ = false;
    start();
  }
  if (!running()) return;
  const double t = catalog_->time();
  // A snapshot taken before the start (it was on its way) would come
  // before the start event.
  if (t * 1000 < static_cast<double>(started_)) return;
  // A row every `interval` seconds, on a fixed beat; the sampler's own
  // jitter (a few ms) must not push a row to the next tick.
  if (next_ > 0 && t < next_ - 0.3) return;
  next_ = (next_ > 0 && t < next_ + settings_.interval) ? next_ + settings_.interval : t + settings_.interval;
  std::vector<double> row;
  row.reserve(columns_.size());
  const auto& values = catalog_->values();
  for (int i : columns_) row.push_back(values[static_cast<size_t>(i)]);
  if (!log_->sample(t, row)) {
    fail();
    return;
  }
  emit progressed();
}
