#pragma once

#include <QString>
#include <functional>
#include <optional>
#include <vector>

#include "CpuDetails.h"
#include "DeviceTree.h"
#include "Devices.h"
#include "Edid.h"
#include "Firmware.h"
#include "Gpu.h"
#include "Hwmon.h"
#include "Memory.h"
#include "Network.h"
#include "OsInfo.h"
#include "PciIds.h"
#include "Rapl.h"
#include "Storage.h"
#include "SysFs.h"
#include "SystemInfo.h"

// The parts of the profile that follow what is plugged in.
struct StorageLists {
  std::vector<lhw::Drive> drives;           // with partitions and file systems
  std::vector<lhw::MountedFs> filesystems;  // mounted, indexes into drives
};
struct NetworkLists {
  std::vector<lhw::NetInterface> nics;      // physical
  std::vector<lhw::NetInterface> networks;  // physical, then virtual; with names and driver details
};

// What was plugged in, removed or mounted since the last readings, as the
// sampler found it. Only what changed is here.
struct DeviceChanges {
  // New ones: they go after the others, so that nothing that points at a
  // sensor by its place has to move. One that is gone keeps its place.
  std::vector<lhw::Chip> newChips;
  std::optional<std::vector<lhw::SuperIoChip>> superIo;
  // These take the place of the ones before.
  std::optional<StorageLists> storage;
  std::optional<NetworkLists> networks;
  std::optional<std::vector<lhw::PciDevice>> pciDevices;
  std::optional<std::vector<lhw::Monitor>> monitors;
  // Those of before, also the ones taken offline, and the ones put online since.
  std::optional<std::vector<lhw::LogicalCpu>> cpus;
  // Another governor, energy preference, limit...: what a power profile sets.
  std::optional<lhw::CpuPower> cpuPower;
  bool empty() const {
    return newChips.empty() && !superIo && !storage && !networks && !pciDevices && !monitors && !cpus && !cpuPower;
  }
};

// Facts about the machine, read at startup. Of them only the devices and the
// settings of the processor change while the app runs: see apply().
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
  bool cpuEnergyMeter = false;  // RAPL package zones (readable or through the helper), or graphics that measure it
  std::vector<lhw::LogicalCpu> cpus;  // online at some time, same order as the sampler's per-CPU arrays
  std::vector<lhw::Vulnerability> vulnerabilities;
  std::vector<lhw::GpuInfo> gpus;
  std::vector<lhw::GpuDetails> gpuDetails;  // same order as gpus
  lhw::Nvml::Status nvmlStatus = lhw::Nvml::Status::NotTried;
  std::vector<lhw::Monitor> monitors;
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
  // Takes over what changed (not the chips, which are not here).
  void apply(const DeviceChanges& changes);
};

// The names of PCI devices, asked for only when one is needed: the database
// is large, and read again each time after the start.
using PciNames = std::function<const lhw::IdDatabase&()>;
// The drives or the network interfaces now. What is among `known` already
// keeps its name and driver details: asking a network adapter for them wakes
// it up.
StorageLists readStorage(const lhw::SysFs& fs, const PciNames& names, const std::vector<lhw::Drive>& known = {});
NetworkLists readNetworks(const lhw::SysFs& fs, const PciNames& names,
                          const std::vector<lhw::NetInterface>& known = {});

// "Core 3", or "S1 · Core 3" with several sockets: the same on every page.
QString physicalCoreName(const lhw::PhysicalCore& core, bool severalSockets);
