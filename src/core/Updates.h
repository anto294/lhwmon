#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "AppSettings.h"
#include "Ed25519.h"
#include "SysFs.h"
#include "SystemInfo.h"

// New versions of lhwmon: comparing version numbers and finding, among the
// files of a release, the one for the way this copy was installed. The
// request itself is the app's (src/ui/UpdateChecker). Nothing is installed
// unasked; only the AppImage can replace itself, at the press of a button
// (src/ui/AppImageUpdater), and only with a file the project signed.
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
  AppImage,  // one file, which can replace itself
  Package,   // a system package: the binary is in /usr/bin
  Other,     // built from source
};
InstallKind installKind(const LaunchContext& context);

// The file of `release` that updates this copy; null when none does for
// certain (another distribution, a build from source, the Flatpak). `arch`
// is "x86_64" or "arm64".
const ReleaseAsset* updateAsset(const Release& release, InstallKind kind, const OsRelease& os, const std::string& arch);

// The command that updates this copy, when the system does it: `flatpak
// update`, or the package manager where packages.drsprojects.app was added to
// its repositories. Empty when the file has to be downloaded.
std::string updateCommand(const SysFs& fs, InstallKind kind);

// Only the project's own pages over https are ever opened, whatever the
// answer says.
bool trustedReleaseUrl(const std::string& url);

// What an AppImage needs to replace itself: the new file, the list of
// checksums and the signature of that list. Nullopt for any other kind of
// installation, and for a release without them.
struct SelfUpdate {
  ReleaseAsset file;
  ReleaseAsset checksums;  // SHA256SUMS
  ReleaseAsset signature;  // SHA256SUMS.sig: its Ed25519 signature, in base64
};
std::optional<SelfUpdate> selfUpdate(const Release& release, InstallKind kind, const std::string& arch);

// The public half of the key releases are signed with, the same as
// packaging/appimage/update-key.pub. It can never change without leaving
// behind every AppImage already out.
const Ed25519Key& updateKey();

// The SHA-256 (64 lowercase hex digits) of `file` in a signed SHA256SUMS,
// whose first line is "# lhwmon <version>": the version is signed too, so
// an old release cannot be passed off as a new one.
struct SignedChecksum {
  enum class Status { Ok, BadSignature, OtherVersion, NotListed };
  Status status = Status::BadSignature;
  std::string sha256;  // only when Ok
};
SignedChecksum signedChecksum(const std::string& list, const std::string& signature, const Ed25519Key& key,
                              const std::string& version, const std::string& file);

// Once a day; also when the last check is in the future (the clock was
// wrong then). Times in seconds since the epoch, 0: never checked.
constexpr int64_t kUpdateCheckSeconds = 24 * 60 * 60;
bool updateCheckDue(int64_t lastCheck, int64_t now);

}  // namespace lhw
