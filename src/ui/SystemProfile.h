#pragma once

#include <QString>
#include <vector>

#include "CpuDetails.h"
#include "Devices.h"
#include "Memory.h"
#include "PciIds.h"
#include "SysFs.h"
#include "SystemInfo.h"

// Static facts about the machine, read once at startup (they do not change
// while the app runs): what the Summary page and, later, the report show.
struct SystemProfile {
  lhw::OsRelease os;
  lhw::KernelInfo kernel;
  lhw::DmiInfo dmi;
  lhw::CpuInfo cpu;
  lhw::CpuPower cpuPower;
  std::vector<lhw::LogicalCpu> cpus;  // online, same order as the sampler's per-CPU arrays
  std::vector<lhw::Vulnerability> vulnerabilities;
  std::vector<lhw::GpuInfo> gpus;
  std::vector<lhw::DiskInfo> disks;
  std::vector<lhw::NetInterface> nics;
  uint64_t memTotal = 0;
  std::vector<lhw::MemoryModule> modules;  // from the SPD EEPROMs, when readable
  QString arch;                            // "x86_64"
  QString desktop;                         // "KDE", "GNOME", ...
  QString session;                         // "wayland" / "x11"

  static SystemProfile read(const lhw::SysFs& fs, const lhw::IdDatabase& pciIds);
};
