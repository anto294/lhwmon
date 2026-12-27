#include "AppControl.h"

#include <fcntl.h>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QPixmap>
#include <QProcess>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <cstdio>
#include <optional>

#include "DesktopEntry.h"
#include "RemoteService.h"
#include "SettingsCopy.h"

namespace app {

namespace {

constexpr const char* kAppId = "io.github.anto294.lhwmon";

struct Pending {
  bool restart = false;
  std::optional<ResetOptions> reset;
  std::optional<SettingsCopy> copy;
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

bool write(const QString& file, const std::string& text, QString* error) {
  QDir().mkpath(QFileInfo(file).absolutePath());
  QSaveFile out(file);
  const auto size = static_cast<qint64>(text.size());
  if (out.open(QIODevice::WriteOnly) && out.write(text.data(), size) == size && out.commit()) return true;
  if (error) *error = QStringLiteral("%1: %2").arg(file, out.errorString());
  return false;
}

std::string read(const QString& file) {
  QFile in(file);
  return in.open(QIODevice::ReadOnly) ? in.read(qint64{64} * 1024).toStdString() : std::string();
}

// Whether `entry`, of ours, starts an AppImage that is no longer there.
bool leftBehind(const std::string& entry) {
  const QString program = QString::fromStdString(lhw::entryProgram(entry));
  return QDir::isAbsolutePath(program) && !QFileInfo::exists(program);
}

QString menuIconFile() {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
      .filePath(QStringLiteral("icons/hicolor/256x256/apps/%1.png").arg(QLatin1String(kAppId)));
}

std::string env(const char* name) {
  const QByteArray v = qgetenv(name);
  return v.toStdString();
}

}  // namespace

lhw::LaunchContext launchContext() {
  return {env("APPIMAGE"), env("FLATPAK_ID"), QCoreApplication::applicationFilePath().toStdString()};
}

QString desktopFileName() {
  QString own = QLatin1String(kAppId);
  const QString entry = own + QStringLiteral(".desktop");
  const QString running = QFileInfo(QString::fromStdString(launchContext().appImage)).canonicalFilePath();
  if (running.isEmpty()) return own;
  // The AppImage has one inside, which nobody sees.
  const QString inside = qEnvironmentVariable("APPDIR");
  for (const QString& menu : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
    if (!inside.isEmpty() && menu.startsWith(inside)) continue;
    if (QFileInfo::exists(QDir(menu).filePath(entry))) return own;
  }
  const QDir menu(QStandardPaths::writableLocation(QStandardPaths::ApplicationsLocation));
  for (const QString& name : menu.entryList({QStringLiteral("*.desktop")}, QDir::Files)) {
    const QString program = QString::fromStdString(lhw::startedProgram(read(menu.filePath(name))));
    if (QDir::isAbsolutePath(program) && QFileInfo(program).canonicalFilePath() == running)
      return QFileInfo(name).completeBaseName();
  }
  return own;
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
  return write(
      file,
      lhw::autostartEntry(command, "lhwmon",
                          QCoreApplication::translate("AppControl", "Linux hardware monitor").toStdString(), kAppId),
      error);
}

QString menuEntryFile() {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
      .filePath(QStringLiteral("applications/%1.desktop").arg(QLatin1String(kAppId)));
}

bool menuEntryAvailable() {
  return !launchContext().appImage.empty() &&
         (!QFileInfo::exists(menuEntryFile()) || lhw::ownMenuEntry(read(menuEntryFile())));
}

bool menuEntryEnabled() { return lhw::ownMenuEntry(read(menuEntryFile())); }

bool setMenuEntry(bool enabled, QString* error) {
  const QString file = menuEntryFile(), icon = menuIconFile();
  if (!enabled) {
    if (!menuEntryEnabled()) return true;
    QFile::remove(icon);
    if (QFile::remove(file)) return true;
    if (error) *error = QCoreApplication::translate("AppControl", "Cannot remove %1.").arg(file);
    return false;
  }
  if (!menuEntryAvailable()) {
    if (error) *error = QCoreApplication::translate("AppControl", "Not available in this installation.");
    return false;
  }
  // By its path: a desktop can take long to notice a new icon by its name.
  QDir().mkpath(QFileInfo(icon).absolutePath());
  const QPixmap picture = QIcon(QStringLiteral(":/icons/app.svg")).pixmap(QSize(256, 256), 1.0);
  const std::string shown = !picture.isNull() && picture.save(icon) ? icon.toStdString() : std::string(kAppId);
  return write(file, lhw::menuEntry(kDesktopEntry, {launchContext().appImage}, shown), error);
}

void followAppImage() {
  if (launchContext().appImage.empty()) return;
  if (menuEntryEnabled() && leftBehind(read(menuEntryFile()))) setMenuEntry(true, nullptr);
  if (autostartEnabled() && leftBehind(read(autostartFile()))) setAutostart(true, nullptr);
}

QString settingsFile() { return QSettings().fileName(); }

QString resultsFolder() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation); }

QString cacheFolder() { return QStandardPaths::writableLocation(QStandardPaths::CacheLocation); }

QString startFolder(const QString& folder) {
  QFileInfo at(folder);
  while (!at.isDir() && at.path() != at.filePath()) at.setFile(at.path());
  return at.filePath();
}

QString historyFolder() {
  // Qt has a name for this place only from 6.7 on. An older Flatpak does not
  // give the sandbox one of its own: there, with the results.
  QString state = qEnvironmentVariable("XDG_STATE_HOME");
  if (!QDir::isAbsolutePath(state))
    state = qEnvironmentVariableIsEmpty("FLATPAK_ID")
                ? QDir::home().filePath(QStringLiteral(".local/state"))
                : QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
  return QDir(state).filePath(
      QStringLiteral("%1/%2/history").arg(QCoreApplication::organizationName(), QCoreApplication::applicationName()));
}

QStringList resetPaths(const ResetOptions& options) {
  QStringList paths{settingsFile(), cacheFolder()};
  if (QFileInfo::exists(historyFolder())) paths << historyFolder();
  if (QFileInfo::exists(autostartFile())) paths << autostartFile();
  if (menuEntryEnabled()) paths << menuEntryFile() << menuIconFile();
  if (options.results) paths << resultsFolder();
  if (options.token) paths << RemoteService::tokenFile();
  return paths;
}

void requestRestart() { pending().restart = true; }

void requestReset(const ResetOptions& options) {
  pending().reset = options;
  pending().restart = true;
}

void requestRestore(const SettingsCopy& copy) {
  pending().copy = copy;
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
  if (p.copy) {
    if (!p.copy->restore()) std::fprintf(stderr, "lhwmon: cannot write %s\n", qPrintable(settingsFile()));
    p.copy.reset();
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
