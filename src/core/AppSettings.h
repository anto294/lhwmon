#pragma once

// The plain parts of the Settings page and of "Reset app", kept out of Qt
// so the tests can check them: the interface language, the refresh
// interval, the autostart entry, how to start the app again and how its
// stored data is removed.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace lhw {

// The interface language: the desktop's, or one chosen.
enum class UiLanguage { System, English, Italian };

const char* uiLanguageId(UiLanguage language);  // "system", "en", "it"
std::optional<UiLanguage> parseUiLanguage(const std::string& id);
// The translation to load for a language: "" for English (the source
// language), "it" for Italian; System gives std::nullopt, the desktop's.
std::optional<std::string> uiLanguageTranslation(UiLanguage language);

// The refresh intervals offered, in milliseconds.
const std::vector<int>& refreshIntervals();
constexpr int kDefaultRefreshMs = 1000;
// The offered interval nearest to `ms` (a value saved by hand, or from an
// older version).
int nearestRefreshInterval(int ms);

// One argument of a desktop entry's Exec key, quoted as the Desktop Entry
// Specification asks (and with % doubled, which Exec reserves).
std::string quoteExecArg(const std::string& arg);
// ~/.config/autostart/<app id>.desktop: starts `command` when the user
// logs in.
std::string autostartEntry(const std::vector<std::string>& command, const std::string& name, const std::string& comment,
                           const std::string& icon);

// The app's entry in the desktop's menu for a copy no package installed:
// the one the packages install (`packaged`), with what starts this copy and
// its icon. Where the program is gone (TryExec) the desktop leaves it out.
std::string menuEntry(const std::string& packaged, const std::vector<std::string>& command, const std::string& icon);
// Whether a desktop entry is one of menuEntry()'s, and not made by others.
bool ownMenuEntry(const std::string& entry);
// The program an entry of ours starts; "" when it cannot be told.
std::string entryProgram(const std::string& entry);
// That of anybody's entry, past what only prepares its environment:
// "env NAME=value /the/program".
std::string startedProgram(const std::string& entry);

// Where the running copy came from, to start it again.
struct LaunchContext {
  std::string appImage;    // $APPIMAGE: the AppImage file itself
  std::string flatpakId;   // $FLATPAK_ID inside the Flatpak sandbox
  std::string executable;  // this binary
};
// The command that starts a new copy of the app: the AppImage file (its
// mount goes away with this process), a new Flatpak sandbox through the
// portal (this one ends with the process), or the binary.
std::vector<std::string> relaunchCommand(const LaunchContext& context);
// The command for the autostart entry; empty inside the Flatpak, where
// the desktop's own settings start apps at login.
std::vector<std::string> autostartCommand(const LaunchContext& context);

// Removes each path, a file or a whole folder; a missing one is fine.
struct RemoveOutcome {
  int removed = 0;
  std::vector<std::string> failed;  // "path: reason"
};
// Only absolute paths whose name, or whose folder's name, has "lhwmon" in
// it are removed; any other is refused and listed as failed.
RemoveOutcome removePaths(const std::vector<std::filesystem::path>& paths);
// The test removePaths applies.
bool appOwnedPath(const std::filesystem::path& path);

// Bytes in the files under `path` (0 if missing).
uint64_t diskUsage(const std::filesystem::path& path);

}  // namespace lhw
