#include <utmp.h>

#include <cstring>

#include "OsInfo.h"
#include "TestSupport.h"

using namespace lhw;

TEST(os_proc_version) {
  auto b = parseProcVersion(
      "Linux version 6.12.1-arch1-1 (linux@archlinux) (gcc (GCC) 14.2.1 20240910, GNU ld (GNU Binutils) 2.43.0) "
      "#1 SMP PREEMPT_DYNAMIC Fri, 22 Nov 2024 16:04:27 +0000\n");
  CHECK_EQ(b.builder, std::string("linux@archlinux"));
  CHECK_EQ(b.compiler, std::string("gcc (GCC) 14.2.1 20240910"));
  CHECK_EQ(b.linker, std::string("GNU ld (GNU Binutils) 2.43.0"));
  CHECK_EQ(b.number, 1);
  CHECK_EQ(b.flags, std::string("SMP PREEMPT_DYNAMIC"));
  CHECK_EQ(b.date, std::string("Fri, 22 Nov 2024 16:04:27 +0000"));
  CHECK_EQ(b.preemption(), std::string("PREEMPT_DYNAMIC"));

  // Debian: the date is preceded by the package version; clang and LLD.
  b = parseProcVersion(
      "Linux version 6.1.0-27-amd64 (debian-kernel@lists.debian.org) (Debian clang version 16.0.6, LLD 16.0.6) "
      "#1 SMP PREEMPT_RT Debian 6.1.115-1 (2024-11-01)");
  CHECK_EQ(b.builder, std::string("debian-kernel@lists.debian.org"));
  CHECK_EQ(b.compiler, std::string("Debian clang version 16.0.6"));
  CHECK_EQ(b.linker, std::string("LLD 16.0.6"));
  CHECK_EQ(b.flags, std::string("SMP PREEMPT_RT"));
  CHECK_EQ(b.date, std::string("Debian 6.1.115-1 (2024-11-01)"));
  CHECK_EQ(b.preemption(), std::string("PREEMPT_RT"));

  CHECK(parseProcVersion("").compiler.empty());
}

TEST(os_command_line) {
  auto p = splitCommandLine("root=UUID=abc rw  quiet acpi_osi=\"Windows 2020\" splash\n");
  CHECK_EQ(p.size(), size_t(5));
  CHECK_EQ(p[0], std::string("root=UUID=abc"));
  CHECK_EQ(p[3], std::string("acpi_osi=Windows 2020"));
  CHECK_EQ(p[4], std::string("splash"));
  CHECK(splitCommandLine("  ").empty());
}

TEST(os_taint) {
  auto bits = taintBits(12800);  // W, O, E: a warning and an unsigned out-of-tree module
  CHECK_EQ(bits.size(), size_t(3));
  CHECK_EQ(taintLetter(bits[0]), 'W');
  CHECK_EQ(taintLetter(19), 'J');
  CHECK_EQ(taintLetter(20), 'Z');
  CHECK_EQ(taintLetter(21), '?');
  CHECK_EQ(taintLetter(bits[1]), 'O');
  CHECK_EQ(taintLetter(bits[2]), 'E');
  CHECK_EQ(taintLetter(0), 'P');
  CHECK_EQ(taintLetter(40), '?');
  CHECK(taintBits(0).empty());
}

TEST(os_modules_and_security) {
  test::FakeRoot r;
  r.put("/proc/modules",
        "nvidia_drm 147456 12 - Live 0x0000000000000000 (POE)\n"
        "drm_kms_helper 278528 1 nvidia_drm, Live 0x0000000000000000\n"
        "snd 147456 3 snd_hda_intel,snd_hda_codec,snd_pcm, Live 0x0000000000000000\n");
  r.put("/sys/module/nvidia_drm/version", "560.35.03");
  r.put("/sys/kernel/security/lockdown", "[none] integrity confidentiality");
  r.put("/sys/kernel/security/lsm", "capability,landlock,lockdown,yama,bpf");
  const SysFs fs(r.root());
  auto mods = readModules(fs);
  CHECK_EQ(mods.size(), size_t(3));
  CHECK_EQ(mods[0].name, std::string("drm_kms_helper"));  // sorted
  CHECK_EQ(mods[0].usedBy.size(), size_t(1));
  CHECK_EQ(mods[0].usedBy[0], std::string("nvidia_drm"));
  CHECK_EQ(mods[1].name, std::string("nvidia_drm"));
  CHECK_EQ(mods[1].size, uint64_t(147456));
  CHECK_EQ(mods[1].useCount, 12);
  CHECK(mods[1].usedBy.empty());
  CHECK_EQ(mods[1].taint, std::string("POE"));
  CHECK_EQ(mods[1].version, std::string("560.35.03"));
  CHECK_EQ(mods[2].usedBy.size(), size_t(3));

  auto sec = readKernelSecurity(fs);
  CHECK_EQ(sec.lockdown, std::string("none"));
  CHECK_EQ(sec.lsms.size(), size_t(5));
  CHECK_EQ(sec.lsms[1], std::string("landlock"));
}

TEST(os_init_packages_desktop) {
  CHECK_EQ(systemdVersionFromLibrary("libsystemd-shared-256.7-1.so"), std::string("256.7"));
  CHECK_EQ(systemdVersionFromLibrary("libsystemd-shared-252.so"), std::string("252"));
  CHECK(systemdVersionFromLibrary("libfoo.so").empty());

  test::FakeRoot r;
  r.put("/proc/1/comm", "systemd");
  r.put("/usr/lib/systemd/libsystemd-core-256.7-1.so", "");
  r.put("/usr/lib/systemd/libsystemd-shared-256.7-1.so", "");
  r.put("/var/lib/pacman/local/ALPM_DB_VERSION", "9");
  r.put("/var/lib/pacman/local/bash-5.2-1/desc", "");
  r.put("/var/lib/pacman/local/zstd-1.5-1/desc", "");
  r.mkdir("/var/lib/flatpak/app/org.mozilla.firefox");
  r.mkdir("/home/u/.local/share/flatpak/app/com.example.App");
  r.put("/usr/share/metainfo/org.kde.plasmashell.metainfo.xml",
        "<component><releases><release version=\"6.2.4\" date=\"2024-11-26\"/>"
        "<release version=\"6.2.3\"/></releases></component>");
  r.put("/usr/share/gnome/gnome-version.xml", "<gnome-version><platform>47</platform><minor>1</minor></gnome-version>");
  r.link("/etc/localtime", "/usr/share/zoneinfo/Europe/Rome");
  r.put("/usr/share/zoneinfo/Europe/Rome", "TZif");
  const SysFs fs(r.root());

  auto init = readInitSystem(fs);
  CHECK_EQ(init.name, std::string("systemd"));
  CHECK_EQ(init.version, std::string("256.7"));

  auto pk = readPackageCounts(fs, "/home/u");
  CHECK_EQ(pk.size(), size_t(2));
  CHECK_EQ(pk[0].manager, std::string("pacman"));
  CHECK_EQ(pk[0].count, 2);
  CHECK_EQ(pk[1].manager, std::string("flatpak"));
  CHECK_EQ(pk[1].count, 2);

  CHECK_EQ(readDesktopVersion(fs, "KDE"), std::string("6.2.4"));
  CHECK_EQ(readDesktopVersion(fs, "ubuntu:GNOME"), std::string("47.1"));
  CHECK(readDesktopVersion(fs, "XFCE").empty());
  CHECK_EQ(readTimezone(fs), std::string("Europe/Rome"));

  test::FakeRoot d;
  d.put("/proc/1/comm", "init");
  d.put("/var/lib/dpkg/status",
        "Package: a\nStatus: install ok installed\n\nPackage: b\nStatus: deinstall ok config-files\n\n"
        "Package: c\nStatus: install ok installed\n");
  d.put("/etc/timezone", "America/New_York");
  const SysFs dfs(d.root());
  CHECK_EQ(readInitSystem(dfs).name, std::string("sysvinit"));
  auto dk = readPackageCounts(dfs);
  CHECK_EQ(dk.size(), size_t(1));
  CHECK_EQ(dk[0].manager, std::string("dpkg"));
  CHECK_EQ(dk[0].count, 2);
  CHECK_EQ(readTimezone(dfs), std::string("America/New_York"));
}

namespace {

void record(std::vector<uint8_t>& out, short type, const char* user, const char* host, int64_t when) {
  utmp u{};
  u.ut_type = type;
  std::strncpy(u.ut_user, user, sizeof(u.ut_user) - 1);
  std::strncpy(u.ut_host, host, sizeof(u.ut_host) - 1);
  u.ut_tv.tv_sec = static_cast<decltype(u.ut_tv.tv_sec)>(when);
  const auto* p = reinterpret_cast<const uint8_t*>(&u);
  out.insert(out.end(), p, p + sizeof(u));
}

}  // namespace

// In a Flatpak pid 1 is bwrap: systemd is told by /run/systemd/system and
// its version comes from the host's /usr under /run/host.
TEST(os_init_in_flatpak) {
  test::FakeRoot r;
  r.put("/proc/1/comm", "bwrap");
  r.mkdir("/run/systemd/system");
  r.put("/run/host/usr/lib/systemd/libsystemd-shared-258.2-1.so", "");
  SysFs fs(r.root());
  fs.setHostRoot("/run/host");
  const auto init = readInitSystem(fs);
  CHECK_EQ(init.name, std::string("systemd"));
  CHECK_EQ(init.version, std::string("258.2"));

  test::FakeRoot bare;
  bare.put("/proc/1/comm", "bwrap");
  SysFs bfs(bare.root());
  bfs.setHostRoot("/run/host");
  CHECK(readInitSystem(bfs).name.empty());
}

TEST(os_boot_history) {
  std::vector<uint8_t> w;
  record(w, BOOT_TIME, "reboot", "6.11.1", 1000);
  record(w, USER_PROCESS, "anna", ":0", 1100);
  record(w, RUN_LVL, "shutdown", "6.11.1", 2000);  // clean
  record(w, BOOT_TIME, "reboot", "6.12.1", 3000);
  record(w, USER_PROCESS, "anna", ":0", 3500);     // then the power went
  record(w, BOOT_TIME, "reboot", "6.12.1", 5000);  // this boot

  auto boots = parseWtmp(w, 5030);
  CHECK_EQ(boots.size(), size_t(3));
  CHECK_EQ(boots[0].start, int64_t(5000));  // newest first
  CHECK(boots[0].how == BootRecord::End::Running);
  CHECK_EQ(boots[0].end, int64_t(0));
  CHECK(boots[1].how == BootRecord::End::Unclean);
  CHECK_EQ(boots[1].end, int64_t(3500));  // last sign of life
  CHECK(boots[2].how == BootRecord::End::Clean);
  CHECK_EQ(boots[2].end, int64_t(2000));
  CHECK_EQ(boots[2].kernel, std::string("6.11.1"));

  // A boot that wtmp missed: the last record is not this boot, so it ended badly.
  auto stale = parseWtmp(w, 90000);
  CHECK(stale[0].how == BootRecord::End::Unclean);
  CHECK_EQ(parseWtmp(w, 5030, 1).size(), size_t(1));

  test::FakeRoot r;
  r.put("/var/log/wtmp", std::string(w.begin(), w.end()), false);
  r.put("/proc/stat", "cpu  1 2 3\nbtime 5010\nprocesses 9\n");
  const SysFs fs(r.root());
  auto bt = readBootTime(fs);
  CHECK(bt && *bt == 5010);
  CHECK_EQ(readBootHistory(fs, *bt).size(), size_t(3));
  CHECK(readBootHistory(SysFs("/nonexistent-root"), 0).empty());
}

TEST(os_suspend_stats) {
  test::FakeRoot r;
  r.put("/sys/power/suspend_stats/success", "4");
  r.put("/sys/power/suspend_stats/fail", "1");
  r.put("/sys/power/suspend_stats/last_failed_dev", "0000:00:14.0");
  auto s = readSuspendStats(SysFs(r.root()));
  CHECK_EQ(s.success, 4);
  CHECK_EQ(s.failed, 1);
  CHECK_EQ(s.lastFailedDevice, std::string("0000:00:14.0"));
  test::FakeRoot e;
  CHECK_EQ(readSuspendStats(SysFs(e.root())).success, -1);
}
