#pragma once

#include <QString>
#include <optional>
#include <vector>

#include "CpuDetails.h"
#include "DeviceTree.h"
#include "Devices.h"
#include "Edid.h"
#include "Firmware.h"
#include "Gpu.h"
#include "Memory.h"
#include "Network.h"
#include "OsInfo.h"
#include "PciIds.h"
#include "Rapl.h"
#include "Storage.h"
#include "SysFs.h"
#include "SystemInfo.h"

// Static facts about the machine, read once at startup (they do not change
// while the app runs): what the Summary page and, later, the report show.
struct SystemProfile {
  lhw::OsRelease os;
  lhw::KernelInfo kernel;
  lhw::DmiInfo dmi;
  std::vector<std::pair<std::string, std::string>> dmiFields;  // every readable SMBIOS field
  lhw::FirmwareInfo firmware;
  std::optional<lhw::TpmInfo> tpm;
  std::vector<lhw::SuperIoChip> superIo;
  lhw::PlatformInfo platform;
  lhw::CpuInfo cpu;
  lhw::CpuPower cpuPower;
  bool cpuEnergyMeter = false;        // RAPL package zones exist (readable or through the helper)
  std::vector<lhw::LogicalCpu> cpus;  // online, same order as the sampler's per-CPU arrays
  std::vector<lhw::Vulnerability> vulnerabilities;
  std::vector<lhw::GpuInfo> gpus;
  std::vector<lhw::GpuDetails> gpuDetails;  // same order as gpus
  lhw::Nvml::Status nvmlStatus = lhw::Nvml::Status::NotTried;
  std::vector<lhw::Monitor> monitors;
  std::vector<lhw::DiskInfo> disks;
  std::vector<lhw::Drive> drives;           // with partitions and file systems
  std::vector<lhw::MountedFs> filesystems;  // mounted, indexes into drives
  std::vector<lhw::NetInterface> nics;      // physical
  std::vector<lhw::NetInterface> networks;  // physical, then virtual; with names and driver details
  std::vector<lhw::PciDevice> pciDevices;   // every PCI function, in tree order
  std::vector<lhw::UsbDevice> usbDevices;   // at startup, in tree order
  uint64_t memTotal = 0;
  std::vector<lhw::MemoryModule> modules;  // from the SPD EEPROMs, when readable
  QString arch;                            // "x86_64"
  QString desktop;                         // "KDE", "GNOME", ...
  QString session;                         // "wayland" / "x11"
  // Operating system details (the OS page).
  lhw::KernelBuild kernelBuild;
  std::string commandLine;
  lhw::KernelSecurity security;
  lhw::InitSystem init;
  std::vector<lhw::PackageCount> packages;
  std::string desktopVersion;          // "6.2.4"
  std::string timezone;                // "Europe/Rome"
  int64_t bootTime = 0;                // Unix seconds
  std::vector<lhw::BootRecord> boots;  // newest first

  // Settings are kept per machine: the board's maker and model.
  QString machineKey() const;

  static SystemProfile read(const lhw::SysFs& fs, const lhw::IdDatabase& pciIds, const lhw::IdDatabase& usbIds);
};

// "Core 3", or "S1 · Core 3" with several sockets: the same on every page.
QString physicalCoreName(const lhw::PhysicalCore& core, bool severalSockets);
