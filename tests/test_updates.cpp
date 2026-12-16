#include "TestSupport.h"
#include "Updates.h"

using namespace lhw;

TEST(updates_compare_versions) {
  CHECK_EQ(compareVersions("0.6.0", "0.7.0").value_or(9), -1);
  CHECK_EQ(compareVersions("0.10.0", "0.9.9").value_or(9), 1);
  CHECK_EQ(compareVersions("v0.6.0", "0.6.0").value_or(9), 0);
  CHECK_EQ(compareVersions("0.6", "0.6.0").value_or(9), 0);
  CHECK_EQ(compareVersions("0.6.1", "0.6").value_or(9), 1);
  // A pre-release comes before its release.
  CHECK_EQ(compareVersions("0.7.0-rc1", "0.7.0").value_or(9), -1);
  CHECK_EQ(compareVersions("0.7.0", "0.7.0-rc1").value_or(9), 1);
  CHECK_EQ(compareVersions("0.7.0-rc1", "0.7.0-rc2").value_or(9), -1);
  CHECK_EQ(compareVersions("0.7.0-rc1", "0.6.0").value_or(9), 1);
  for (const char* bad : {"", "v", "latest", "0..1", "0.6.", "0.6.0-", "0.6.0 ", "1.2.3.4.5", "99999999999.0", "-1.0"})
    CHECK(!compareVersions(bad, "0.6.0").has_value());
}

TEST(updates_install_kind) {
  CHECK(installKind({"", "io.github.anto294.lhwmon", "/app/bin/lhwmon"}) == InstallKind::Flatpak);
  CHECK(installKind({"/home/u/lhwmon.AppImage", "", "/tmp/.mount_x/usr/bin/lhwmon"}) == InstallKind::AppImage);
  CHECK(installKind({"", "", "/usr/bin/lhwmon"}) == InstallKind::Package);
  CHECK(installKind({"", "", "/home/u/lhwmon/build/lhwmon"}) == InstallKind::Other);
}

TEST(updates_asset_for_this_system) {
  Release r;
  r.version = "0.7.0";
  for (const char* name :
       {"SHA256SUMS", "lhwmon-0.7.0-1-x86_64.pkg.tar.zst", "lhwmon-0.7.0-1.fc45.aarch64.rpm",
        "lhwmon-0.7.0-1.fc45.x86_64.rpm", "lhwmon-0.7.0-1.tumbleweed.x86_64.rpm", "lhwmon-0.7.0-1.leap16.0.x86_64.rpm",
        "lhwmon-0.7.0-aur.tar.gz", "lhwmon-linux-arm64.AppImage", "lhwmon-linux-x86_64.AppImage",
        "lhwmon_0.7.0-1.debian13_amd64.deb", "lhwmon_0.7.0-1.debian13_arm64.deb",
        "lhwmon_0.7.0-1.ubuntu24.04_amd64.deb"})
    r.assets.push_back({name, std::string("https://example.org/") + name});
  const auto name = [&r](InstallKind kind, const char* id, const char* version, const char* arch,
                         const char* idLike = "") {
    OsRelease os;
    os.id = id;
    os.versionId = version;
    os.idLike = idLike;
    const ReleaseAsset* a = updateAsset(r, kind, os, arch);
    return a ? a->name : std::string();
  };
  const auto pkg = InstallKind::Package;
  CHECK_EQ(name(InstallKind::AppImage, "fedora", "45", "x86_64"), std::string("lhwmon-linux-x86_64.AppImage"));
  CHECK_EQ(name(InstallKind::AppImage, "debian", "13", "arm64"), std::string("lhwmon-linux-arm64.AppImage"));
  CHECK_EQ(name(pkg, "debian", "13", "arm64"), std::string("lhwmon_0.7.0-1.debian13_arm64.deb"));
  CHECK_EQ(name(pkg, "ubuntu", "24.04", "x86_64"), std::string("lhwmon_0.7.0-1.ubuntu24.04_amd64.deb"));
  CHECK_EQ(name(pkg, "fedora", "45", "x86_64"), std::string("lhwmon-0.7.0-1.fc45.x86_64.rpm"));
  CHECK_EQ(name(pkg, "opensuse-tumbleweed", "20261215", "x86_64"), std::string("lhwmon-0.7.0-1.tumbleweed.x86_64.rpm"));
  CHECK_EQ(name(pkg, "opensuse-leap", "16.0", "x86_64"), std::string("lhwmon-0.7.0-1.leap16.0.x86_64.rpm"));
  CHECK_EQ(name(pkg, "arch", "", "x86_64"), std::string("lhwmon-0.7.0-1-x86_64.pkg.tar.zst"));
  CHECK_EQ(name(pkg, "endeavouros", "", "x86_64", "arch"), std::string("lhwmon-0.7.0-1-x86_64.pkg.tar.zst"));
  // Nothing certain: the release page instead.
  CHECK_EQ(name(pkg, "fedora", "46", "x86_64"), std::string());
  CHECK_EQ(name(pkg, "ubuntu", "", "x86_64"), std::string());
  CHECK_EQ(name(pkg, "linuxmint", "22", "x86_64", "ubuntu debian"), std::string());
  CHECK_EQ(name(pkg, "arch", "", "arm64"), std::string());
  CHECK_EQ(name(pkg, "debian", "13", "riscv64"), std::string());
  CHECK_EQ(name(InstallKind::Flatpak, "debian", "13", "x86_64"), std::string());
  CHECK_EQ(name(InstallKind::Other, "debian", "13", "x86_64"), std::string());
}

TEST(updates_only_the_projects_pages) {
  CHECK(trustedReleaseUrl("https://github.com/anto294/lhwmon/releases/tag/v0.7.0"));
  CHECK(trustedReleaseUrl("https://github.com/anto294/lhwmon/releases/download/v0.7.0/lhwmon-linux-x86_64.AppImage"));
  for (const char* bad :
       {"", "http://github.com/anto294/lhwmon/releases/tag/v1", "https://github.com/other/lhwmon/releases/tag/v1",
        "https://github.com.example.org/anto294/lhwmon/releases/", "file:///etc/passwd",
        "https://github.com/anto294/lhwmon/releases/../../../other", "https://github.com/anto294/lhwmon/releases/a b"})
    CHECK(!trustedReleaseUrl(bad));
}

TEST(updates_once_a_day) {
  const int64_t now = 1800000000;
  CHECK(updateCheckDue(0, now));
  CHECK(!updateCheckDue(now, now));
  CHECK(!updateCheckDue(now - kUpdateCheckSeconds + 1, now));
  CHECK(updateCheckDue(now - kUpdateCheckSeconds, now));
  CHECK(updateCheckDue(now + 100, now));
}
