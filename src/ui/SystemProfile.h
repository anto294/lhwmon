#pragma once

#include <QString>
#include <vector>

#include "Devices.h"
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
  std::vector<lhw::GpuInfo> gpus;
  std::vector<lhw::DiskInfo> disks;
  std::vector<lhw::NetInterface> nics;
  uint64_t memTotal = 0;
  QString arch;     // "x86_64"
  QString desktop;  // "KDE", "GNOME", ...
  QString session;  // "wayland" / "x11"

  static SystemProfile read(const lhw::SysFs& fs, const lhw::IdDatabase& pciIds);
};
