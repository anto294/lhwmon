#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "SysFs.h"

// The running operating system beyond its name: how the kernel was built
// and started, its security state, loaded modules, the init system,
// installed packages, the desktop's version and the boot history. All of
// it readable without root.
namespace lhw {

// --- Kernel --------------------------------------------------------------

// From /proc/version: "Linux version 6.12.1-arch1-1 (linux@archlinux)
// (gcc (GCC) 14.2.1 20240910, GNU ld (GNU Binutils) 2.43.0) #1 SMP
// PREEMPT_DYNAMIC Fri, 22 Nov 2024 16:04:27 +0000".
struct KernelBuild {
  std::string builder;   // "linux@archlinux"
  std::string compiler;  // "gcc (GCC) 14.2.1 20240910"
  std::string linker;    // "GNU ld (GNU Binutils) 2.43.0"
  std::string flags;     // "SMP PREEMPT_DYNAMIC"
  std::string date;      // "Fri, 22 Nov 2024 16:04:27 +0000"
  int number = 0;        // the "#1"
  // "PREEMPT_RT", "PREEMPT_DYNAMIC", "PREEMPT", "" (none, a server kernel).
  std::string preemption() const;
};
KernelBuild parseProcVersion(const std::string& text);

// The command line split into parameters, honouring double quotes:
// `a="b c" d` -> {"a=b c", "d"}.
std::vector<std::string> splitCommandLine(const std::string& line);

// Bits set in /proc/sys/kernel/tainted, lowest first, and each bit's
// letter as the kernel prints it in oops reports ("P", "O", "E", ...).
std::vector<int> taintBits(uint64_t mask);
char taintLetter(int bit);

struct KernelSecurity {
  std::string lockdown;           // "none", "integrity", "confidentiality"; "" not built in
  std::vector<std::string> lsms;  // active security modules: "capability", "landlock", "apparmor"
};
KernelSecurity readKernelSecurity(const SysFs& fs);

// --- Modules -------------------------------------------------------------

struct KernelModule {
  std::string name;
  uint64_t size = 0;  // bytes in memory
  int useCount = 0;
  std::vector<std::string> usedBy;  // modules that depend on it
  std::string state;                // "Live", "Loading", "Unloading"
  std::string version;              // MODULE_VERSION, when it declares one
  std::string taint;                // "O" (out of tree), "E" (unsigned), "P" (proprietary), ...
};
std::vector<KernelModule> parseProcModules(const std::string& text);
// /proc/modules plus version and taint from /sys/module; sorted by name.
std::vector<KernelModule> readModules(const SysFs& fs);

// --- Init, packages, desktop ---------------------------------------------

struct InitSystem {
  std::string name;     // "systemd", "openrc", "runit", "s6", "dinit", "sysvinit", or PID 1's name
  std::string version;  // systemd only: "256.7"
};
InitSystem readInitSystem(const SysFs& fs);
// "libsystemd-shared-256.7-1.so" -> "256.7", "libsystemd-shared-252.so" -> "252".
std::string systemdVersionFromLibrary(const std::string& fileName);

struct PackageCount {
  std::string manager;  // "pacman", "dpkg", "apk", "flatpak", "snap"
  int count = 0;
};
// Installed packages per package manager found; `home` adds per-user Flatpaks.
std::vector<PackageCount> readPackageCounts(const SysFs& fs, const std::string& home = "");

// The desktop's own version, from the files it installs: "6.2.4" for KDE
// Plasma, "47.1" for GNOME. `desktop` is XDG_CURRENT_DESKTOP's first entry.
std::string readDesktopVersion(const SysFs& fs, const std::string& desktop);

// "Europe/Rome", from /etc/localtime or /etc/timezone.
std::string readTimezone(const SysFs& fs);

// --- Boots ---------------------------------------------------------------

struct BootRecord {
  int64_t start = 0;   // Unix seconds
  int64_t end = 0;     // shutdown, or last sign of life when it did not shut down cleanly; 0 = still running
  std::string kernel;  // the kernel release it booted
  enum class End { Running, Clean, Unclean } how = End::Clean;
};
// Boots in /var/log/wtmp records, newest first, at most `limit`. The last
// one is Running when it started within two minutes of `bootTime`.
std::vector<BootRecord> parseWtmp(const std::vector<uint8_t>& data, int64_t bootTime, size_t limit = 50);
std::vector<BootRecord> readBootHistory(const SysFs& fs, int64_t bootTime, size_t limit = 50);
// "btime" from /proc/stat: when this boot started, Unix seconds.
std::optional<int64_t> readBootTime(const SysFs& fs);

struct SuspendStats {
  int success = -1, failed = -1;  // since this boot
  std::string lastFailedDevice;
};
SuspendStats readSuspendStats(const SysFs& fs);

// Whether the system clock is kept in step by a time server (NTP); empty
// when it cannot be told.
std::optional<bool> clockSynchronized();

}  // namespace lhw
