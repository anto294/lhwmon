#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "AppSettings.h"
#include "SystemInfo.h"

// New versions of lhwmon: comparing version numbers and finding, among the
// files of a release, the one for the way this copy was installed. The
// request itself is the app's (src/ui/UpdateChecker); lhwmon never installs
// anything by itself.
namespace lhw {

// Below zero when `a` is older than `b`, zero when they are the same, above
// when newer; nullopt when either is not a version ("0.6.0", "v0.6").
// "0.7.0-rc1" comes before "0.7.0".
std::optional<int> compareVersions(const std::string& a, const std::string& b);

struct ReleaseAsset {
  std::string name;  // "lhwmon_0.7.0-1.debian13_amd64.deb"
  std::string url;
};
struct Release {
  std::string version;  // "0.7.0"
  std::string page;     // its page, with the notes
  std::vector<ReleaseAsset> assets;
};

enum class InstallKind {
  Flatpak,   // updates come from its repository
  AppImage,  // the file is replaced by hand
  Package,   // a system package: the binary is in /usr/bin
  Other,     // built from source
};
InstallKind installKind(const LaunchContext& context);

// The file of `release` that updates this copy; null when none does for
// certain (another distribution, a build from source, the Flatpak). `arch`
// is "x86_64" or "arm64".
const ReleaseAsset* updateAsset(const Release& release, InstallKind kind, const OsRelease& os, const std::string& arch);

// Only the project's own pages over https are ever opened, whatever the
// answer says.
bool trustedReleaseUrl(const std::string& url);

// Once a day; also when the last check is in the future (the clock was
// wrong then). Times in seconds since the epoch, 0: never checked.
constexpr int64_t kUpdateCheckSeconds = 24 * 60 * 60;
bool updateCheckDue(int64_t lastCheck, int64_t now);

}  // namespace lhw
