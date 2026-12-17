#include "Updates.h"

#include <algorithm>
#include <array>
#include <sstream>

namespace lhw {

namespace {

struct Version {
  std::array<int, 4> parts{};
  std::string pre;  // "rc1"; empty for a release
};

std::optional<Version> parseVersion(const std::string& text) {
  Version v;
  size_t i = !text.empty() && text[0] == 'v' ? 1 : 0;
  for (size_t n = 0;; n++) {
    if (n == v.parts.size()) return std::nullopt;
    const size_t start = i;
    int value = 0;
    while (i < text.size() && text[i] >= '0' && text[i] <= '9') {
      if (i - start >= 6) return std::nullopt;
      value = value * 10 + (text[i++] - '0');
    }
    if (i == start) return std::nullopt;
    v.parts[n] = value;
    if (i == text.size()) return v;
    if (text[i] == '-') {
      v.pre = text.substr(i + 1);
      if (v.pre.empty()) return std::nullopt;
      return v;
    }
    if (text[i++] != '.') return std::nullopt;
  }
}

bool endsWith(const std::string& s, const std::string& end) {
  return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}

bool like(const OsRelease& os, const std::string& id) {
  return os.id == id || (" " + os.idLike + " ").find(" " + id + " ") != std::string::npos;
}

// The settings of a package manager name the packages repository, outside of
// comments, and do not turn it off.
bool repositoryOn(const SysFs& fs, const std::string& path) {
  std::istringstream in(fs.readText(path).value_or(std::string()));
  bool named = false;
  for (std::string line; std::getline(in, line);) {
    line.erase(std::remove_if(line.begin(), line.end(), [](char c) { return c == ' ' || c == '\t' || c == '\r'; }),
               line.end());
    if (line.empty() || line[0] == '#') continue;
    if (line == "enabled=0" || line == "Enabled:no") return false;
    if (line.find("https://packages.drsprojects.app/") != std::string::npos) named = true;
  }
  return named;
}

}  // namespace

std::optional<int> compareVersions(const std::string& a, const std::string& b) {
  const auto va = parseVersion(a), vb = parseVersion(b);
  if (!va || !vb) return std::nullopt;
  for (size_t i = 0; i < va->parts.size(); i++)
    if (va->parts[i] != vb->parts[i]) return va->parts[i] < vb->parts[i] ? -1 : 1;
  if (va->pre == vb->pre) return 0;
  if (va->pre.empty()) return 1;
  if (vb->pre.empty()) return -1;
  return va->pre < vb->pre ? -1 : 1;
}

InstallKind installKind(const LaunchContext& context) {
  if (!context.flatpakId.empty()) return InstallKind::Flatpak;
  if (!context.appImage.empty()) return InstallKind::AppImage;
  return context.executable == "/usr/bin/lhwmon" ? InstallKind::Package : InstallKind::Other;
}

const ReleaseAsset* updateAsset(const Release& release, InstallKind kind, const OsRelease& os,
                                const std::string& arch) {
  const bool arm = arch == "arm64";
  if (!arm && arch != "x86_64") return nullptr;
  std::string end;
  if (kind == InstallKind::AppImage) {
    end = "-linux-" + arch + ".AppImage";
  } else if (kind == InstallKind::Package) {
    // Packages are built for one version of a distribution: the name must
    // match exactly. Arch and what is based on it have no versions.
    const std::string rpmArch = arm ? ".aarch64.rpm" : ".x86_64.rpm";
    if (os.id == "debian" || os.id == "ubuntu")
      end = "." + os.id + os.versionId + (arm ? "_arm64.deb" : "_amd64.deb");
    else if (os.id == "fedora")
      end = ".fc" + os.versionId + rpmArch;
    else if (os.id == "opensuse-tumbleweed")
      end = ".tumbleweed" + rpmArch;
    else if (os.id == "opensuse-leap")
      end = ".leap" + os.versionId + rpmArch;
    else if (like(os, "arch"))
      end = arm ? "-aarch64.pkg.tar.zst" : "-x86_64.pkg.tar.zst";
  }
  if (end.empty()) return nullptr;
  const auto it = std::find_if(release.assets.begin(), release.assets.end(),
                               [&end](const ReleaseAsset& a) { return endsWith(a.name, end); });
  return it == release.assets.end() ? nullptr : &*it;
}

std::string updateCommand(const SysFs& fs, InstallKind kind) {
  if (kind == InstallKind::Flatpak) return "flatpak update";
  if (kind != InstallKind::Package) return {};
  // The files the repository's page has the user write. One that was switched
  // off there (a distribution upgrade does that) brings no updates.
  if (repositoryOn(fs, "/etc/apt/sources.list.d/drsprojects.sources"))
    return "sudo apt update && sudo apt install lhwmon";
  if (repositoryOn(fs, "/etc/yum.repos.d/drsprojects.repo")) return "sudo dnf upgrade --refresh lhwmon";
  if (repositoryOn(fs, "/etc/zypp/repos.d/drsprojects.repo")) return "sudo zypper refresh && sudo zypper update lhwmon";
  if (repositoryOn(fs, "/etc/pacman.conf")) return "sudo pacman -Syu";
  return {};
}

std::optional<SelfUpdate> selfUpdate(const Release& release, InstallKind kind, const std::string& arch) {
  if (kind != InstallKind::AppImage) return std::nullopt;
  const auto named = [&release](const char* name) {
    return std::find_if(release.assets.begin(), release.assets.end(),
                        [name](const ReleaseAsset& a) { return a.name == name; });
  };
  const ReleaseAsset* file = updateAsset(release, kind, {}, arch);
  const auto checksums = named("SHA256SUMS"), signature = named("SHA256SUMS.sig");
  if (!file || checksums == release.assets.end() || signature == release.assets.end()) return std::nullopt;
  return SelfUpdate{*file, *checksums, *signature};
}

const Ed25519Key& updateKey() {
  static constexpr Ed25519Key kKey{0x25, 0xa2, 0xc6, 0x42, 0x21, 0xd3, 0xcd, 0x0a, 0xde, 0xaa, 0x5f,
                                   0x16, 0x24, 0xc3, 0x72, 0x59, 0x2e, 0xe2, 0xdc, 0x9d, 0x6f, 0x6d,
                                   0x70, 0x39, 0x36, 0xc2, 0x70, 0x17, 0x6d, 0x9c, 0x93, 0xb6};
  return kKey;
}

SignedChecksum signedChecksum(const std::string& list, const std::string& signature, const Ed25519Key& key,
                              const std::string& version, const std::string& file) {
  using Status = SignedChecksum::Status;
  // Nothing in the list is looked at before its signature.
  if (!ed25519Verify(list, signature, key)) return {Status::BadSignature, {}};
  std::istringstream in(list);
  std::string line;
  if (version.empty() || !std::getline(in, line) || line != "# lhwmon " + version) return {Status::OtherVersion, {}};
  while (std::getline(in, line)) {
    // "<64 hex digits>  <name>", as sha256sum writes it.
    if (line.size() <= 66 || line.compare(64, 2, "  ") != 0 || line.compare(66, std::string::npos, file) != 0) continue;
    std::string sum = line.substr(0, 64);
    if (sum.find_first_not_of("0123456789abcdef") == std::string::npos) return {Status::Ok, std::move(sum)};
  }
  return {Status::NotListed, {}};
}

bool trustedReleaseUrl(const std::string& url) {
  static const std::string kBase = "https://github.com/anto294/lhwmon/releases/";
  return url.rfind(kBase, 0) == 0 && url.find("..") == std::string::npos &&
         std::all_of(url.begin(), url.end(), [](char c) { return c > ' ' && c < 0x7f; });
}

bool updateCheckDue(int64_t lastCheck, int64_t now) {
  return lastCheck <= 0 || lastCheck > now || now - lastCheck >= kUpdateCheckSeconds;
}

}  // namespace lhw
