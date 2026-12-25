#pragma once

#include <QCoreApplication>
#include <QObject>
#include <QString>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "Hwmon.h"
#include "Remote.h"
#include "SystemProfile.h"

struct Snapshot;
class Sampler;
class SensorPrefs;
class ChannelCatalog;

// Remote monitoring: serves the latest readings over HTTP to anyone who
// has the token, as Prometheus text (/metrics) and JSON (/api/v1/...).
// Each round of readings is turned into text on the UI thread; the
// server's thread only hands out the latest copy.
class RemoteService : public QObject {
  Q_OBJECT
 public:
  RemoteService(SystemProfile profile, Sampler* sampler, SensorPrefs* prefs, QObject* parent = nullptr);
  ~RemoteService() override;

  bool start(const lhw::ListenAddress& address, const std::string& token, QString* error);
  void stop();
  const lhw::HttpServer& server() const { return server_; }

  // Every reading as metrics, named the Prometheus way (lhwmon_..., base
  // units, counters ending in _total). `connected` remembers from one call
  // to the next the inputs with something wired to them: a fan that stops
  // reads 0, as an empty header does, and must not vanish for it.
  static lhw::MetricSet metrics(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, const Snapshot& s,
                                std::vector<bool>* connected = nullptr);

  // Where the token is kept: ~/.config/lhwmon/remote-token.
  static QString tokenFile();
  // LHWMON_TOKEN when set, else the token file, created with a new token
  // (readable by the owner only) when missing or `renew`. "" with `error`
  // set when neither works.
  static std::string loadToken(bool renew, QString* source, QString* error);

 private:
  void update(const Snapshot& s);
  lhw::HttpResponse handle(const lhw::HttpRequest& request);

  // Kept up to date with the devices that come and go.
  SystemProfile profile_;
  std::vector<lhw::Chip> chips_;
  std::unique_ptr<ChannelCatalog> catalog_;
  lhw::HttpServer server_;
  std::string token_;
  std::vector<bool> connected_;                                 // see metrics()
  qint64 lastReport_ = std::numeric_limits<qint64>::min() / 2;  // boot clock

  std::mutex mutex_;  // guards what follows: written on the UI thread, read on the server's
  bool ready_ = false;
  std::string prometheus_, metricsJson_, sensorsJson_, reportJson_;
};

// lhwmon --serve: no window, only the server, until stopped.
int runRemoteServer(const SystemProfile& profile, std::unique_ptr<Sampler> sampler, int intervalMs,
                    const QString& listen, bool renewToken);
