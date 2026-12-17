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

TEST(updates_command_of_the_package_manager) {
  const auto command = [](const char* path, const char* text, InstallKind kind = InstallKind::Package) {
    test::FakeRoot r;
    r.put(path, text);
    return updateCommand(SysFs(r.root()), kind);
  };
  const char* apt = "/etc/apt/sources.list.d/drsprojects.sources";
  const char* sources =
      "Types: deb\nURIs: https://packages.drsprojects.app/apt/\nSuites: trixie\nComponents: main\n"
      "Signed-By: /etc/apt/keyrings/drsprojects.gpg\n";
  CHECK_EQ(command(apt, sources), std::string("sudo apt update && sudo apt install lhwmon"));
  CHECK_EQ(command(apt, (std::string("Enabled: no\n") + sources).c_str()), std::string());
  CHECK_EQ(command("/etc/yum.repos.d/drsprojects.repo",
                   "[drsprojects]\nbaseurl=https://packages.drsprojects.app/rpm/fedora/45/$basearch\nenabled=1\n"),
           std::string("sudo dnf upgrade --refresh lhwmon"));
  CHECK_EQ(command("/etc/yum.repos.d/drsprojects.repo",
                   "[drsprojects]\nbaseurl=https://packages.drsprojects.app/rpm/fedora/45/$basearch\nenabled = 0\n"),
           std::string());
  const char* zypp = "/etc/zypp/repos.d/drsprojects.repo";
  CHECK_EQ(command(zypp,
                   "[drsprojects]\nbaseurl=https://packages.drsprojects.app/rpm/opensuse/leap$releasever/$basearch\n"
                   "enabled=1\nautorefresh=1\n"),
           std::string("sudo zypper refresh && sudo zypper update lhwmon"));
  CHECK_EQ(command(zypp,
                   "[drsprojects]\nenabled=0\nautorefresh=1\n"
                   "baseurl=https://packages.drsprojects.app/rpm/opensuse/tumbleweed/$basearch\n"),
           std::string());
  const char* server = "[drsprojects]\nSigLevel = Required\nServer = https://packages.drsprojects.app/arch/$arch\n";
  CHECK_EQ(command("/etc/pacman.conf", server), std::string("sudo pacman -Syu"));
  CHECK_EQ(command("/etc/pacman.conf", "[core]\n#Server = https://packages.drsprojects.app/arch/$arch\n"),
           std::string());
  // The system's package manager has no part in the others.
  CHECK_EQ(command("/etc/pacman.conf", server, InstallKind::AppImage), std::string());
  CHECK_EQ(command("/etc/pacman.conf", server, InstallKind::Other), std::string());
  CHECK_EQ(command("/etc/hostname", "x\n", InstallKind::Flatpak), std::string("flatpak update"));
}

TEST(updates_appimage_needs_signed_checksums) {
  Release r;
  r.version = "0.8.0";
  for (const char* name : {"lhwmon-linux-arm64.AppImage", "lhwmon-linux-x86_64.AppImage", "SHA256SUMS"})
    r.assets.push_back({name, std::string("https://example.org/") + name});
  // 0.7.0 and older: no signature, the file is downloaded by hand.
  CHECK(!selfUpdate(r, InstallKind::AppImage, "x86_64"));
  r.assets.push_back({"SHA256SUMS.sig", "https://example.org/SHA256SUMS.sig"});
  const auto u = selfUpdate(r, InstallKind::AppImage, "x86_64");
  CHECK(u.has_value());
  CHECK_EQ(u->file.name, std::string("lhwmon-linux-x86_64.AppImage"));
  CHECK_EQ(u->checksums.name, std::string("SHA256SUMS"));
  CHECK_EQ(u->signature.url, std::string("https://example.org/SHA256SUMS.sig"));
  CHECK_EQ(selfUpdate(r, InstallKind::AppImage, "arm64")->file.name, std::string("lhwmon-linux-arm64.AppImage"));
  CHECK(!selfUpdate(r, InstallKind::AppImage, "riscv64"));
  for (const InstallKind kind : {InstallKind::Flatpak, InstallKind::Package, InstallKind::Other})
    CHECK(!selfUpdate(r, kind, "x86_64"));
}

TEST(updates_signed_checksums) {
  // Signed by openssl with a key made for this test and thrown away.
  const Ed25519Key key{0xee, 0x7a, 0xe7, 0xb6, 0x6c, 0xf9, 0x18, 0x7a, 0x26, 0xbd, 0x2d, 0xe9, 0x75, 0xfa, 0x00, 0x95,
                       0x01, 0x8d, 0xd9, 0x3b, 0xbe, 0x65, 0x10, 0xee, 0x69, 0x4d, 0xda, 0xbe, 0x92, 0xcb, 0xb5, 0x37};
  const unsigned char raw[65] =
      "\xf7\x03\x0f\xb6\x97\xa8\xd9\xd3\x6d\x95\xef\x18\x6c\x48\xb0\x63\x60\x67\xe1\xad\x50\x1e\xd0\x79"
      "\x7d\x0b\x22\x92\x27\xeb\xef\xec\x3a\x97\xa7\xda\x97\x1f\x37\x30\xec\x65\x11\xa9\x56\x55\x7f\xa9"
      "\x66\x8c\x89\x65\x1d\xb3\x88\x62\xcc\x69\x4a\xbc\x2d\xec\x86\x0e";
  const std::string signature(reinterpret_cast<const char*>(raw), 64);
  const std::string sum = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
  const std::string list = "# lhwmon 0.8.0\n" + std::string(64, 'a') + "  lhwmon-linux-arm64.AppImage\n" + sum +
                           "  lhwmon-linux-x86_64.AppImage\n" + std::string(64, 'Z') + "  short\n";
  const std::string file = "lhwmon-linux-x86_64.AppImage";
  using Status = SignedChecksum::Status;

  const SignedChecksum good = signedChecksum(list, signature, key, "0.8.0", file);
  CHECK(good.status == Status::Ok);
  CHECK_EQ(good.sha256, sum);
  // An old release, signed as it is, announced as a newer one.
  CHECK(signedChecksum(list, signature, key, "0.9.0", file).status == Status::OtherVersion);
  CHECK(signedChecksum(list, signature, key, "", file).status == Status::OtherVersion);
  CHECK(signedChecksum(list, signature, key, "0.8.0", "x86_64.AppImage").status == Status::NotListed);
  CHECK(signedChecksum(list, signature, key, "0.8.0", "").status == Status::NotListed);
  CHECK(signedChecksum(list, signature, key, "0.8.0", "short").status == Status::NotListed);  // not a checksum
  // Another list, signature or key.
  std::string forged = list;
  forged[forged.find("0123")] = 'f';
  const SignedChecksum bad = signedChecksum(forged, signature, key, "0.8.0", file);
  CHECK(bad.status == Status::BadSignature);
  CHECK(bad.sha256.empty());
  CHECK(signedChecksum(list, "", key, "0.8.0", file).status == Status::BadSignature);
  CHECK(signedChecksum(list, signature, updateKey(), "0.8.0", file).status == Status::BadSignature);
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
