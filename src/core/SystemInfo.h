#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "SysFs.h"

namespace lhw {

// /etc/os-release (or /usr/lib/os-release), parsed per os-release(5).
struct OsRelease {
  std::string prettyName;  // "Arch Linux", "Ubuntu 24.04.1 LTS"
  std::string name, version, id, versionId, buildId;
  std::string idLike;           // "debian", "rhel fedora": what it is based on
  std::string versionCodename;  // "noble", "bookworm"
  std::string variant;          // "Workstation", "KDE Plasma Desktop"
  std::string homeUrl, documentationUrl, supportUrl, bugReportUrl;
  std::string ansiColor;  // "38;2;23;147;209" or "0;36": the distribution's colour
  std::string logo;       // icon name: "archlinux-logo"
};
std::map<std::string, std::string> parseOsReleaseText(const std::string& text);
OsRelease readOsRelease(const SysFs& fs);

struct KernelInfo {
  std::string release;  // "6.12.1-arch1-1"
  std::string version;  // "#1 SMP PREEMPT_DYNAMIC ..."
  std::string hostname;
};
KernelInfo readKernelInfo(const SysFs& fs);

// SMBIOS data the kernel exposes without root (/sys/class/dmi/id). Serial
// numbers and the UUID are root-only and deliberately not read.
struct DmiInfo {
  std::string sysVendor, productName, productVersion, productFamily, productSku;
  std::string boardVendor, boardName, boardVersion;
  std::string biosVendor, biosVersion, biosDate, biosRelease;
  std::string chassisVendor, chassisVersion;
  int chassisType = 0;  // SMBIOS chassis type code
};
DmiInfo readDmi(const SysFs& fs);
// "Desktop", "Notebook", ... for an SMBIOS chassis type, "" if unknown.
const char* chassisTypeName(int type);
// True for strings vendors leave as placeholders ("To be filled by O.E.M.",
// "System Product Name", "Default string", ...): the UI hides them.
bool isPlaceholder(const std::string& value);

struct CacheInfo {
  int level = 0;
  std::string type;  // "Data", "Instruction", "Unified"
  uint64_t sizeBytes = 0;
  int instances = 0;  // how many separate caches of this kind (per core, per CCX, ...)
  int ways = 0;
  int lineSize = 0;
  int sharing = 0;        // logical CPUs on each one (the most, if they differ); 0 unknown
  std::vector<int> cpus;  // the logical CPUs that have it: not all of them, on a hybrid processor
};

struct CpuInfo {
  std::string model;   // "AMD Ryzen 5 5600X 6-Core Processor"
  std::string vendor;  // "AuthenticAMD", "GenuineIntel", or the ARM implementer
  int family = -1, modelNumber = -1, stepping = -1;
  std::string microcode;
  int packages = 0;
  int cores = 0;    // physical cores, all packages
  int threads = 0;  // logical CPUs online
  double minMhz = 0, maxMhz = 0, baseMhz = 0;
  std::string scalingDriver, governor;
  std::vector<std::string> flags;
  std::vector<CacheInfo> caches;  // L1d, L1i, L2, L3 ...; one for each size, where cores differ
  std::string bugs;
  // ARM: what the device tree / cpuinfo "Model" line calls the machine
  // ("Raspberry Pi 4 Model B Rev 1.4"); empty on PCs.
  std::string machine;
};
CpuInfo parseCpuInfoText(const std::string& text);
CpuInfo readCpuInfo(const SysFs& fs);

// ARM cores from the cpuinfo "CPU implementer" / "CPU part" codes:
// (0x41, 0xd0c) -> "Neoverse N1". Empty when the part is not known.
std::string armImplementerName(int implementer);
std::string armPartName(int implementer, int part);

// Short vendor name: "AuthenticAMD" -> "AMD".
std::string cpuVendorName(const std::string& vendorId);

}  // namespace lhw
