#include "Updates.h"

#include <algorithm>
#include <array>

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

bool trustedReleaseUrl(const std::string& url) {
  static const std::string kBase = "https://github.com/anto294/lhwmon/releases/";
  return url.rfind(kBase, 0) == 0 && url.find("..") == std::string::npos &&
         std::all_of(url.begin(), url.end(), [](char c) { return c > ' ' && c < 0x7f; });
}

bool updateCheckDue(int64_t lastCheck, int64_t now) {
  return lastCheck <= 0 || lastCheck > now || now - lastCheck >= kUpdateCheckSeconds;
}

}  // namespace lhw
