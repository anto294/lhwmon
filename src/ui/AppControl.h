#pragma once

// App-wide settings that are not about one page (interface language,
// refresh interval, starting at login, being in the desktop's menu) and the
// ways the app ends to start again: a restart (a new language), "Reset app",
// which removes everything lhwmon stored first, and a copy of the settings,
// put in their place first. All run after the window is gone, from main(), so
// nothing writes its settings back afterwards.

#include <QString>

#include "AppSettings.h"

struct SettingsCopy;

namespace app {

lhw::LaunchContext launchContext();
// The entry in the desktop's menu this copy is started from, without
// ".desktop": on Wayland the desktop finds the icon of the window by it.
// lhwmon's own, but for an AppImage that some tool put there its way.
QString desktopFileName();
// Where the single-copy lock and socket live: the runtime directory, or in
// the Flatpak its per-app part, which every copy of the sandbox shares.
QString instanceDir();

// "ui/language"; applied at the next start.
lhw::UiLanguage language();
void setLanguage(lhw::UiLanguage language);
// The language the running window was started in.
lhw::UiLanguage startedLanguage();
void setStartedLanguage(lhw::UiLanguage language);

// "ui/interval", in milliseconds: one of lhw::refreshIntervals().
int refreshInterval();
void setRefreshInterval(int ms);

// ~/.config/autostart/io.github.anto294.lhwmon.desktop
QString autostartFile();
// False inside the Flatpak: the desktop's own settings start apps there.
bool autostartAvailable();
bool autostartEnabled();
bool setAutostart(bool enabled, QString* error);

// The AppImage in the desktop's menu, with its icon:
// ~/.local/share/applications/io.github.anto294.lhwmon.desktop. The
// packages have an entry of their own.
QString menuEntryFile();
// False unless this is an AppImage, or when the file is not lhwmon's own
// (some tools put AppImages in the menu by themselves).
bool menuEntryAvailable();
bool menuEntryEnabled();
bool setMenuEntry(bool enabled, QString* error);
// At start: the entry in the menu and the one that starts lhwmon at login
// follow an AppImage that was moved or renamed, once the file they start is
// gone.
void followAppImage();

// Where lhwmon keeps what it stores.
QString settingsFile();   // every setting, per machine where it matters
QString resultsFolder();  // benchmark and disk benchmark runs
QString cacheFolder();    // rebuilt as needed
// The readings of the last days, for the graphs, a folder per computer:
// ~/.local/state/lhwmon/lhwmon/history.
QString historyFolder();

// Where to begin choosing a file or a folder: in `folder` or, until it is
// made, in the nearest one above it. A dialog takes one that is not there for
// the name of a file.
QString startFolder(const QString& folder);

struct ResetOptions {
  bool results = false;  // the saved benchmark and disk benchmark runs
  bool token = false;    // the remote monitoring token
};
// What a reset removes, for the confirmation.
QStringList resetPaths(const ResetOptions& options);

// Ask main() to start the app again once the window has closed; with a
// reset, after removing what lhwmon stored; with a copy of the settings, after
// putting it in their place.
void requestRestart();
void requestReset(const ResetOptions& options);
void requestRestore(const SettingsCopy& copy);
bool restartRequested();

// Called by main() after the window is destroyed: does what was requested,
// then starts the app again. Problems go to stderr; returns false when it could
// not be started.
bool finish();

}  // namespace app
