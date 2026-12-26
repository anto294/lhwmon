#include "RemoteService.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "Channels.h"
#include "ReportBuilder.h"
#include "Sampler.h"
#include "SensorPrefs.h"
#include "SysFs.h"

using lhw::MetricSet;

namespace {

using Labels = std::vector<std::pair<std::string, std::string>>;

std::string s8(const QString& s) { return s.toStdString(); }

double num(uint64_t v) { return static_cast<double>(v); }

const char* sensorMetric(lhw::SensorKind kind, const char** help, double* scale, bool* counter) {
  *scale = 1;
  *counter = false;
  switch (kind) {
    case lhw::SensorKind::Temperature:
      *help = "Temperature from a hardware monitoring chip, degrees Celsius.";
      return "lhwmon_sensor_temperature_celsius";
    case lhw::SensorKind::Fan:
      *help = "Fan speed from a hardware monitoring chip, revolutions per minute.";
      return "lhwmon_sensor_fan_rpm";
    case lhw::SensorKind::Voltage:
      *help = "Voltage from a hardware monitoring chip, volts.";
      return "lhwmon_sensor_voltage_volts";
    case lhw::SensorKind::Current:
      *help = "Current from a hardware monitoring chip, amperes.";
      return "lhwmon_sensor_current_amperes";
    case lhw::SensorKind::Power:
      *help = "Power from a hardware monitoring chip, watts.";
      return "lhwmon_sensor_power_watts";
    case lhw::SensorKind::Energy:
      *help = "Energy counter from a hardware monitoring chip, joules.";
      *counter = true;
      return "lhwmon_sensor_energy_joules_total";
    case lhw::SensorKind::Humidity:
      *help = "Relative humidity from a hardware monitoring chip, percent.";
      return "lhwmon_sensor_humidity_percent";
    case lhw::SensorKind::Pwm:
      *help = "Fan duty cycle from a hardware monitoring chip, percent.";
      return "lhwmon_sensor_pwm_percent";
    case lhw::SensorKind::Frequency:
      *help = "Frequency from a hardware monitoring chip, hertz.";
      *scale = 1e6;
      return "lhwmon_sensor_frequency_hertz";
  }
  *help = "";
  return "lhwmon_sensor_value";
}

lhw::HttpResponse text(int status, const std::string& body) { return {status, "text/plain; charset=utf-8", body, {}}; }

}  // namespace

RemoteService::RemoteService(SystemProfile profile, Sampler* sampler, SensorPrefs* prefs, QObject* parent)
    : QObject(parent),
      profile_(std::move(profile)),
      chips_(sampler->chips()),
      catalog_(std::make_unique<ChannelCatalog>(profile_, chips_, prefs)) {
  connect(sampler, &Sampler::sampled, this, &RemoteService::update);
}

RemoteService::~RemoteService() { stop(); }

bool RemoteService::start(const lhw::ListenAddress& address, const std::string& token, QString* error) {
  token_ = token;
  std::string why;
  if (!server_.start(address, [this](const lhw::HttpRequest& r) { return handle(r); }, &why)) {
    if (error) *error = QString::fromStdString(why);
    return false;
  }
  return true;
}

void RemoteService::stop() { server_.stop(); }

MetricSet RemoteService::metrics(const SystemProfile& p, const std::vector<lhw::Chip>& chips, const Snapshot& s,
                                 std::vector<bool>* connected) {
  MetricSet m;
  m.add("lhwmon_info", "The machine and the lhwmon version serving it; always 1.", 1,
        {{"version", LHWMON_VERSION},
         {"hostname", p.kernel.hostname},
         {"kernel", p.kernel.release},
         {"os", p.os.prettyName},
         {"cpu", p.cpu.model}});
  m.add("lhwmon_sample_timestamp_seconds", "When these readings were taken, Unix time.",
        static_cast<double>(s.msecsSinceEpoch) / 1000.0);
  m.add("lhwmon_uptime_seconds", "Time since the machine started.", s.uptime);
  if (s.load) {
    m.add("lhwmon_load_average", "Run queue length averaged over 1, 5 and 15 minutes.", s.load->one,
          {{"minutes", "1"}});
    m.add("lhwmon_load_average", "", s.load->five, {{"minutes", "5"}});
    m.add("lhwmon_load_average", "", s.load->fifteen, {{"minutes", "15"}});
  }

  // Processor.
  m.add("lhwmon_cpu_usage_percent", "Processor busy time, all logical processors, percent.", s.cpuTotal);
  for (int i = 0; i < s.cpuCores.size(); i++) {
    const int id = static_cast<size_t>(i) < p.cpus.size() ? p.cpus[static_cast<size_t>(i)].index : i;
    m.add("lhwmon_cpu_core_usage_percent", "Busy time of one logical processor, percent.", s.cpuCores[i],
          {{"cpu", std::to_string(id)}});
  }
  for (int i = 0; i < s.cpuMhz.size(); i++) {
    const int id = static_cast<size_t>(i) < p.cpus.size() ? p.cpus[static_cast<size_t>(i)].index : i;
    m.add("lhwmon_cpu_core_frequency_hertz", "Current clock of one logical processor, hertz.", s.cpuMhz[i] * 1e6,
          {{"cpu", std::to_string(id)}});
  }
  if (const auto t = cpuTemperatureIndex(chips); t && *t < s.sensors.size())
    m.add("lhwmon_cpu_temperature_celsius", "Processor package temperature, degrees Celsius.", s.sensors[*t]);
  m.add("lhwmon_cpu_package_power_watts", "Processor package power from its energy counters, watts.", s.cpuPowerW);

  // Memory.
  if (s.mem) {
    const char* h = "Memory, bytes: total, available to programs, free, buffers and cache.";
    m.add("lhwmon_memory_bytes", h, num(s.mem->total), {{"kind", "total"}});
    m.add("lhwmon_memory_bytes", h, num(s.mem->available), {{"kind", "available"}});
    m.add("lhwmon_memory_bytes", h, num(s.mem->free), {{"kind", "free"}});
    m.add("lhwmon_memory_bytes", h, num(s.mem->buffers), {{"kind", "buffers"}});
    m.add("lhwmon_memory_bytes", h, num(s.mem->cached), {{"kind", "cached"}});
    m.add("lhwmon_memory_used_bytes", "Memory in use by programs (total less available), bytes.", num(s.mem->used()));
    m.add("lhwmon_swap_total_bytes", "Swap space, bytes.", num(s.mem->swapTotal));
    m.add("lhwmon_swap_used_bytes", "Swap space in use, bytes.", num(s.mem->swapUsed()));
  }

  // Hardware monitoring chips.
  int flat = 0;
  for (const auto& chip : chips) {
    for (const auto& sensor : chip.sensors) {
      const int i = flat++;
      if (sensor.ignoredByProfile || i >= s.sensors.size()) continue;
      // Inputs with nothing wired to them, as the Sensors page leaves out.
      if (i < s.rawSensors.size() && !lhw::looksConnected(sensor.kind, s.rawSensors[i])) {
        if (!connected || !(*connected)[static_cast<size_t>(i)]) continue;
      } else if (connected) {
        (*connected)[static_cast<size_t>(i)] = true;
      }
      const char* help = nullptr;
      double scale = 1;
      bool counter = false;
      const char* name = sensorMetric(sensor.kind, &help, &scale, &counter);
      m.add(name, help, s.sensors[i] * scale,
            {{"chip", chip.id}, {"chip_name", chip.displayName}, {"sensor", sensor.attr}, {"label", sensor.label}},
            counter ? "counter" : "gauge");
    }
  }

  // Graphics cards.
  for (size_t i = 0; i < s.gpus.size() && i < p.gpus.size(); i++) {
    const auto& g = s.gpus[i];
    const Labels l{{"gpu", p.gpus[i].pci.slot}, {"name", p.gpus[i].name}};
    auto with = [&l](const char* k, const char* v) {
      Labels x = l;
      x.emplace_back(k, v);
      return x;
    };
    m.add("lhwmon_gpu_usage_percent", "Graphics engine busy time, percent.", g.load, l);
    m.add("lhwmon_gpu_memory_controller_usage_percent", "Graphics memory controller busy time, percent.", g.memLoad, l);
    m.add("lhwmon_gpu_clock_hertz", "Graphics card clocks, hertz.", g.coreMhz * 1e6, with("clock", "core"));
    m.add("lhwmon_gpu_clock_hertz", "", g.memMhz * 1e6, with("clock", "memory"));
    m.add("lhwmon_gpu_temperature_celsius", "Graphics card temperatures, degrees Celsius.", g.temp,
          with("sensor", "edge"));
    m.add("lhwmon_gpu_temperature_celsius", "", g.hotspot, with("sensor", "hotspot"));
    m.add("lhwmon_gpu_temperature_celsius", "", g.memTemp, with("sensor", "memory"));
    m.add("lhwmon_gpu_power_watts",
          "Graphics card power, watts (graphics built into an AMD processor: the whole chip's).", g.power, l);
    m.add("lhwmon_gpu_power_limit_watts", "Graphics card power limit, watts.", g.powerLimit, l);
    m.add("lhwmon_gpu_fan_rpm", "Graphics card fan speed, revolutions per minute.", g.fanRpm, l);
    m.add("lhwmon_gpu_fan_percent", "Graphics card fan duty cycle, percent.", g.fanPercent, l);
    if (g.vramTotal > 0) {
      m.add("lhwmon_gpu_memory_total_bytes", "Graphics memory, bytes.", num(g.vramTotal), l);
      m.add("lhwmon_gpu_memory_used_bytes", "Graphics memory in use, bytes.", num(g.vramUsed), l);
    }
  }

  // Drives and file systems.
  for (size_t i = 0; i < s.drives.size() && i < p.drives.size(); i++) {
    const auto& d = s.drives[i];
    const Labels l{{"drive", p.drives[i].name}, {"model", p.drives[i].model}};
    m.add("lhwmon_drive_read_bytes_total", "Bytes read from the drive since boot.", num(d.readBytes), l, "counter");
    m.add("lhwmon_drive_written_bytes_total", "Bytes written to the drive since boot.", num(d.writeBytes), l,
          "counter");
    m.add("lhwmon_drive_discarded_bytes_total", "Bytes discarded (trimmed) on the drive since boot.",
          num(d.discardBytes), l, "counter");
    m.add("lhwmon_drive_io_time_seconds_total", "Time the drive had requests in progress since boot.",
          num(d.ioTicksMs) / 1000.0, l, "counter");
    m.add("lhwmon_drive_read_bytes_per_second", "Reading speed over the last interval, bytes per second.", d.io.readBps,
          l);
    m.add("lhwmon_drive_write_bytes_per_second", "Writing speed over the last interval, bytes per second.",
          d.io.writeBps, l);
    m.add("lhwmon_drive_busy_percent", "Share of the last interval with requests in progress, percent.", d.io.busy, l);
    m.add("lhwmon_drive_temperature_celsius", "Drive temperature, degrees Celsius.", d.temp, l);
  }
  for (size_t i = 0; i < s.filesystems.size() && i < p.filesystems.size(); i++) {
    const std::optional<lhw::FsUsage>& usage = s.filesystems[i];
    if (!usage.has_value()) continue;
    const lhw::FsUsage& u = usage.value();
    const auto& f = p.filesystems[i];
    if (f.repeated) continue;  // a RAID or LVM volume, already listed with its first drive
    const Labels l{{"mountpoint", f.mountpoints.empty() ? std::string() : f.mountpoints.front()},
                   {"device", f.volume},
                   {"fstype", f.fsType}};
    m.add("lhwmon_filesystem_size_bytes", "File system size, bytes.", num(u.total), l);
    m.add("lhwmon_filesystem_free_bytes", "Free space, bytes.", num(u.free), l);
    m.add("lhwmon_filesystem_avail_bytes", "Free space an ordinary user may still write, bytes.", num(u.available), l);
  }

  // Network.
  for (size_t i = 0; i < s.nets.size() && i < p.networks.size(); i++) {
    const auto& n = s.nets[i];
    const Labels l{{"interface", p.networks[i].name}, {"kind", p.networks[i].kind}};
    m.add("lhwmon_network_up", "1 when the interface is up and connected.", n.link.up() ? 1 : 0, l);
    if (n.link.speedMbps > 0)
      m.add("lhwmon_network_speed_bits_per_second", "Link speed, bits per second.", n.link.speedMbps * 1e6, l);
    if (n.total) {
      m.add("lhwmon_network_receive_bytes_total", "Bytes received since the interface came up.", num(n.total->rxBytes),
            l, "counter");
      m.add("lhwmon_network_transmit_bytes_total", "Bytes sent since the interface came up.", num(n.total->txBytes), l,
            "counter");
      m.add("lhwmon_network_receive_errors_total", "Receive errors since the interface came up.",
            num(n.total->rxErrors), l, "counter");
      m.add("lhwmon_network_transmit_errors_total", "Send errors since the interface came up.", num(n.total->txErrors),
            l, "counter");
    }
    m.add("lhwmon_network_receive_bytes_per_second", "Download speed over the last interval, bytes per second.",
          n.rate.rxBps, l);
    m.add("lhwmon_network_transmit_bytes_per_second", "Upload speed over the last interval, bytes per second.",
          n.rate.txBps, l);
  }

  // Batteries and adapters.
  for (const auto& ps : s.supplies) {
    const Labels l{{"supply", ps.name}, {"type", ps.type}};
    if (ps.online >= 0) m.add("lhwmon_power_supply_online", "1 when the adapter is plugged in.", ps.online, l);
    m.add("lhwmon_battery_capacity_percent", "Battery charge, percent.", ps.capacity, l);
    m.add("lhwmon_battery_power_watts", "Battery charge or discharge rate, watts.", ps.powerW, l);
    m.add("lhwmon_battery_energy_joules", "Energy in the battery now, joules.", ps.energyNow * 3600, l);
    m.add("lhwmon_battery_energy_full_joules", "Energy the battery holds when full, joules.", ps.energyFull * 3600, l);
    m.add("lhwmon_battery_energy_design_joules", "Energy the battery held when new, joules.", ps.energyDesign * 3600,
          l);
    if (ps.cycles >= 0) m.add("lhwmon_battery_cycles", "Charge cycles counted by the battery.", ps.cycles, l);
  }
  return m;
}

void RemoteService::update(const Snapshot& s) {
  if (s.changes) {
    profile_.apply(*s.changes);
    chips_.insert(chips_.end(), s.changes->newChips.begin(), s.changes->newChips.end());
    catalog_->devicesAdded(profile_);
  }
  catalog_->update(s);
  connected_.resize(static_cast<size_t>(s.sensors.size()), false);
  const MetricSet m = metrics(profile_, chips_, s, &connected_);
  std::string prometheus = lhw::renderPrometheus(m.families());
  std::string json = lhw::renderMetricsJson(m.families(), s.msecsSinceEpoch);

  // Every channel as the Sensors page names it; temperatures in °C.
  std::string sensors = "{\"time\":" + std::to_string(s.msecsSinceEpoch) + ",\"sensors\":[";
  const auto& channels = catalog_->channels();
  const auto& values = catalog_->values();
  bool first = true;
  for (size_t i = 0; i < channels.size(); i++) {
    const Channel& ch = channels[i];
    if (ch.gone) continue;
    if (!first) sensors += ',';
    first = false;
    const std::string unit = ch.unit == QLatin1String("temp") ? "°C" : s8(ch.unit);
    sensors += "{\"id\":\"" + lhw::escapeJson(s8(ch.id)) + "\",\"name\":\"" + lhw::escapeJson(s8(ch.name)) +
               "\",\"group\":\"" + lhw::escapeJson(s8(ch.group)) + "\",\"unit\":\"" + lhw::escapeJson(unit) +
               "\",\"hidden\":" + (ch.hidden ? "true" : "false") + ",\"value\":" + lhw::jsonNumber(values[i]) + "}";
  }
  sensors += "]}\n";

  // The whole report changes little: build it again every 15 seconds.
  std::string report;
  const bool reportDue = s.monotonicMs - lastReport_ >= 15000;
  if (reportDue) {
    lastReport_ = s.monotonicMs;
    report = lhw::renderReport(ReportBuilder(profile_, &s, catalog_.get()).build(), lhw::ReportFormat::Json,
                               ReportBuilder::options(true));
  }

  const std::lock_guard<std::mutex> lock(mutex_);
  prometheus_ = std::move(prometheus);
  metricsJson_ = std::move(json);
  sensorsJson_ = std::move(sensors);
  if (reportDue) reportJson_ = std::move(report);
  ready_ = true;
}

lhw::HttpResponse RemoteService::handle(const lhw::HttpRequest& r) {
  if (r.method != "GET" && r.method != "HEAD") {
    lhw::HttpResponse out = text(405, "Only GET and HEAD\n");
    out.headers.emplace_back("Allow", "GET, HEAD");
    return out;
  }
  // For health checks: says only that the server is up.
  if (r.path == "/health") return text(200, "ok\n");
  if (!lhw::requestAuthorized(r, token_)) {
    lhw::HttpResponse out = text(401, "A token is needed: \"Authorization: Bearer <token>\"\n");
    out.headers.emplace_back("WWW-Authenticate", "Basic realm=\"lhwmon\", charset=\"UTF-8\"");
    out.headers.emplace_back("WWW-Authenticate", "Bearer realm=\"lhwmon\"");
    return out;
  }
  if (r.path == "/")
    return text(200, "lhwmon " LHWMON_VERSION
                     "\n\n"
                     "/metrics          every reading, Prometheus text format\n"
                     "/api/v1/metrics   the same, as JSON\n"
                     "/api/v1/sensors   every sensor as the app names it, as JSON\n"
                     "/api/v1/report    the whole machine with the latest readings, identifiers left out, as JSON\n"
                     "/health           \"ok\" (no token needed)\n");
  const bool metricsPath = r.path == "/metrics";
  const bool jsonPath = r.path == "/api/v1/metrics";
  const bool sensorsPath = r.path == "/api/v1/sensors";
  const bool reportPath = r.path == "/api/v1/report";
  if (!metricsPath && !jsonPath && !sensorsPath && !reportPath) return text(404, "Not found\n");

  const std::lock_guard<std::mutex> lock(mutex_);
  if (!ready_ || (reportPath && reportJson_.empty())) {
    lhw::HttpResponse out = text(503, "No readings yet\n");
    out.headers.emplace_back("Retry-After", "2");
    return out;
  }
  if (metricsPath) return {200, "text/plain; version=0.0.4; charset=utf-8", prometheus_, {}};
  const std::string& body = jsonPath ? metricsJson_ : sensorsPath ? sensorsJson_ : reportJson_;
  return {200, "application/json", body, {}};
}

QString RemoteService::tokenFile() {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
      .filePath(QStringLiteral("lhwmon/remote-token"));
}

std::string RemoteService::loadToken(bool renew, QString* source, QString* error) {
  if (const QByteArray env = qgetenv("LHWMON_TOKEN"); !env.isEmpty()) {
    std::string t = env.trimmed().toStdString();
    if (!lhw::validToken(t)) {
      if (error)
        *error =
            QCoreApplication::translate("RemoteService", "LHWMON_TOKEN must be 16 to 256 characters with no spaces");
      return {};
    }
    if (source) *source = QStringLiteral("LHWMON_TOKEN");
    return t;
  }
  const QString file = tokenFile();
  if (source) *source = file;
  if (!renew) {
    QFile in(file);
    if (in.open(QIODevice::ReadOnly)) {
      std::string t = in.readAll().trimmed().toStdString();
      if (lhw::validToken(t)) {
        // Copied back from a backup, say, with looser permissions: the
        // token is a password, for the owner's eyes only.
        struct stat st{};
        if (::fstat(in.handle(), &st) == 0 && (st.st_mode & 077U) != 0) ::fchmod(in.handle(), 0600);
        return t;
      }
    }
  }
  std::string t = lhw::generateToken();
  if (t.empty()) {
    if (error) *error = QCoreApplication::translate("RemoteService", "No random numbers for a new token");
    return {};
  }
  QDir().mkpath(QFileInfo(file).absolutePath());
  // Written readable by the owner only from the start, then moved in place.
  const QByteArray tmp = QFile::encodeName(file + QStringLiteral(".new"));
  ::unlink(tmp.constData());
  const int fd = ::open(tmp.constData(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
  const std::string line = t + "\n";
  const bool ok =
      fd >= 0 && ::write(fd, line.data(), line.size()) == static_cast<ssize_t>(line.size()) && ::fsync(fd) == 0;
  const int saved = errno;
  if (fd >= 0) ::close(fd);
  if (!ok || ::rename(tmp.constData(), QFile::encodeName(file).constData()) != 0) {
    if (error) *error = file + QStringLiteral(": ") + QString::fromStdString(lhw::errnoText(ok ? errno : saved));
    ::unlink(tmp.constData());
    return {};
  }
  return t;
}

int runRemoteServer(const SystemProfile& profile, std::unique_ptr<Sampler> sampler, int intervalMs,
                    const QString& listen, bool renewToken) {
  lhw::ListenAddress address;
  if (!lhw::parseListenAddress(listen.toStdString(), address)) {
    std::fprintf(
        stderr, "%s: %s\n",
        qPrintable(QCoreApplication::translate("RemoteService", "Invalid --serve address, expected PORT or HOST:PORT")),
        qPrintable(listen));
    return 2;
  }
  QString source, error;
  const std::string token = RemoteService::loadToken(renewToken, &source, &error);
  if (token.empty()) {
    std::fprintf(stderr, "%s\n", qPrintable(error));
    return 2;
  }
  SensorPrefs prefs(profile.machineKey());
  sampler->setCorrections(prefs.settings());
  sampler->onlyWholeLoads();
  RemoteService service(profile, sampler.get(), &prefs);
  if (!service.start(address, token, &error)) {
    std::fprintf(stderr, "%s %s: %s\n", qPrintable(QCoreApplication::translate("RemoteService", "Cannot listen on")),
                 qPrintable(listen), qPrintable(error));
    return 2;
  }
  const std::string& host = service.server().boundHost();
  const std::string shown = host.find(':') != std::string::npos ? "[" + host + "]" : host;
  std::fprintf(stderr, "%s\n",
               qPrintable(QCoreApplication::translate(
                              "RemoteService", "Serving on http://%1:%2/ (Prometheus: /metrics, JSON: /api/v1/metrics)")
                              .arg(QString::fromStdString(shown))
                              .arg(service.server().port())));
  std::fprintf(stderr, "%s\n",
               qPrintable(QCoreApplication::translate(
                              "RemoteService",
                              "Token: %1. Send it as \"Authorization: Bearer <token>\", or as the password in a "
                              "browser.")
                              .arg(source)));
  std::fprintf(stderr, "%s\n",
               qPrintable(QCoreApplication::translate(
                   "RemoteService",
                   "Plain HTTP: on a network you do not trust, listen on 127.0.0.1 and reach it through "
                   "an SSH tunnel or a reverse proxy with HTTPS.")));
  std::fflush(stderr);
  sampler->start(intervalMs);
  const int rc = QCoreApplication::exec();
  service.stop();
  leaveSampler(std::move(sampler));
  return rc;
}
