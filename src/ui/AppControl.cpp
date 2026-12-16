#include "AppControl.h"

#include <fcntl.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <cstdio>
#include <optional>

#include "RemoteService.h"

namespace app {

namespace {

constexpr const char* kAppId = "io.github.anto294.lhwmon";

struct Pending {
  bool restart = false;
  std::optional<ResetOptions> reset;
};
Pending& pending() {
  static Pending p;
  return p;
}

lhw::UiLanguage& started() {
  static lhw::UiLanguage l = lhw::UiLanguage::System;
  return l;
}

// Files this copy holds open stay its own. An AppImage's runtime keeps its
// mount for as long as anyone has a certain pipe open: the new copy would
// hold on to the old one's, and to the old file after an update.
void keepFilesFromChildren() {
  const QStringList open = QDir(QStringLiteral("/proc/self/fd")).entryList(QDir::AllEntries | QDir::System);
  for (const QString& name : open) {
    bool ok = false;
    const int fd = name.toInt(&ok);
    if (ok && fd > 2) ::fcntl(fd, F_SETFD, FD_CLOEXEC);
  }
}

std::string env(const char* name) {
  const QByteArray v = qgetenv(name);
  return v.toStdString();
}

}  // namespace

lhw::LaunchContext launchContext() {
  return {env("APPIMAGE"), env("FLATPAK_ID"), QCoreApplication::applicationFilePath().toStdString()};
}

QString instanceDir() {
  const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
  const QString flatpak = qEnvironmentVariable("FLATPAK_ID");
  if (!flatpak.isEmpty() && !runtime.isEmpty()) return runtime + QStringLiteral("/app/") + flatpak;
  return QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
}

lhw::UiLanguage language() {
  return lhw::parseUiLanguage(QSettings().value(QStringLiteral("ui/language")).toString().toStdString())
      .value_or(lhw::UiLanguage::System);
}

void setLanguage(lhw::UiLanguage language) {
  QSettings().setValue(QStringLiteral("ui/language"), QString::fromLatin1(lhw::uiLanguageId(language)));
}

lhw::UiLanguage startedLanguage() { return started(); }
void setStartedLanguage(lhw::UiLanguage language) { started() = language; }

int refreshInterval() {
  return lhw::nearestRefreshInterval(QSettings().value(QStringLiteral("ui/interval"), lhw::kDefaultRefreshMs).toInt());
}

void setRefreshInterval(int ms) {
  QSettings().setValue(QStringLiteral("ui/interval"), lhw::nearestRefreshInterval(ms));
}

QString autostartFile() {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
      .filePath(QStringLiteral("autostart/%1.desktop").arg(QLatin1String(kAppId)));
}

bool autostartAvailable() { return !lhw::autostartCommand(launchContext()).empty(); }

bool autostartEnabled() { return autostartAvailable() && QFileInfo::exists(autostartFile()); }

bool setAutostart(bool enabled, QString* error) {
  const QString file = autostartFile();
  if (!enabled) {
    if (QFileInfo::exists(file) && !QFile::remove(file)) {
      if (error) *error = QCoreApplication::translate("AppControl", "Cannot remove %1.").arg(file);
      return false;
    }
    return true;
  }
  const auto command = lhw::autostartCommand(launchContext());
  if (command.empty()) {
    if (error) *error = QCoreApplication::translate("AppControl", "Not available in this installation.");
    return false;
  }
  const std::string entry = lhw::autostartEntry(
      command, "lhwmon", QCoreApplication::translate("AppControl", "Linux hardware monitor").toStdString(), kAppId);
  QDir().mkpath(QFileInfo(file).absolutePath());
  QSaveFile out(file);
  if (!out.open(QIODevice::WriteOnly) ||
      out.write(entry.data(), static_cast<qint64>(entry.size())) != static_cast<qint64>(entry.size()) ||
      !out.commit()) {
    if (error) *error = QStringLiteral("%1: %2").arg(file, out.errorString());
    return false;
  }
  return true;
}

QString settingsFile() { return QSettings().fileName(); }

QString resultsFolder() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation); }

QString cacheFolder() { return QStandardPaths::writableLocation(QStandardPaths::CacheLocation); }

QStringList resetPaths(const ResetOptions& options) {
  QStringList paths{settingsFile(), cacheFolder()};
  if (QFileInfo::exists(autostartFile())) paths << autostartFile();
  if (options.results) paths << resultsFolder();
  if (options.token) paths << RemoteService::tokenFile();
  return paths;
}

void requestRestart() { pending().restart = true; }

void requestReset(const ResetOptions& options) {
  pending().reset = options;
  pending().restart = true;
}

bool restartRequested() { return pending().restart; }

bool finish() {
  Pending& p = pending();
  if (p.reset) {
    // Through QSettings first: it also drops what it still holds in memory.
    QSettings settings;
    settings.clear();
    settings.sync();
    std::vector<std::filesystem::path> paths;
    for (const QString& path : resetPaths(*p.reset)) paths.emplace_back(path.toStdString());
    const lhw::RemoveOutcome out = lhw::removePaths(paths);
    for (const auto& failure : out.failed) std::fprintf(stderr, "lhwmon: reset: %s\n", failure.c_str());
    p.reset.reset();
  }
  if (!p.restart) return true;
  p.restart = false;
  const auto command = lhw::relaunchCommand(launchContext());
  if (command.empty()) return false;
  QStringList args;
  for (size_t i = 1; i < command.size(); i++) args << QString::fromStdString(command[i]);
  const QString program = QString::fromStdString(command[0]);
  if (!qEnvironmentVariableIsEmpty("FLATPAK_ID")) {
    // flatpak-spawn asks the portal for a new sandbox, then waits on it;
    // it ends with this sandbox, the new copy does not. Give it the time
    // to make the request.
    QProcess spawn;
    spawn.start(program, args);
    if (!spawn.waitForStarted(3000)) return false;
    spawn.waitForFinished(2000);
    return true;
  }
  keepFilesFromChildren();
  return QProcess::startDetached(program, args);
}

}  // namespace app
