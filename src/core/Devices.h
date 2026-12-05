#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "PciIds.h"
#include "SysFs.h"

namespace lhw {

struct PciAddress {
  uint16_t vendor = 0, device = 0, subVendor = 0, subDevice = 0;
  std::string slot;    // "0000:0b:00.0"
  std::string driver;  // bound kernel driver, "" if none
};

// Reads vendor/device/subsystem ids and the bound driver of a PCI device dir.
// Returns false when `devicePath` is not a PCI device.
bool readPciAddress(const SysFs& fs, const std::string& devicePath, PciAddress& out);

struct GpuInfo {
  std::string card;  // "card1"
  PciAddress pci;
  std::string vendorName;  // "Advanced Micro Devices, Inc. [AMD/ATI]"
  std::string name;        // "Radeon RX 6700 XT" (marketing name if known)
  std::string boardName;   // subsystem name ("Sapphire ...") if known
  uint64_t vramBytes = 0;  // amdgpu mem_info_vram_total; 0 if unknown
};
std::vector<GpuInfo> readGpus(const SysFs& fs, const IdDatabase& pciIds);

// Short vendor tag used in the UI: "AMD", "NVIDIA", "Intel", ... from a PCI vendor id.
std::string shortVendor(uint16_t pciVendor);

struct DiskInfo {
  std::string name;   // "nvme0n1", "sda"
  std::string model;  // "CT500P2SSD8"
  uint64_t sizeBytes = 0;
  bool removable = false;
  bool rotational = false;
  std::string transport;  // "NVMe", "SATA", "USB", "MMC", "Virtual", ""
};
// Whole disks only (no partitions); loop/ram/zram/device-mapper skipped.
std::vector<DiskInfo> readDisks(const SysFs& fs);

struct NetInterface {
  std::string name;  // "enp7s0"
  std::string mac;
  std::string state;  // operstate: "up", "down", "dormant", ...
  bool wireless = false;
  int speedMbps = -1;  // -1 when unknown/not linked
  std::string driver;
};
// Physical interfaces only (those with a device link); lo, bridges, veth... skipped.
std::vector<NetInterface> readNetInterfaces(const SysFs& fs);

}  // namespace lhw
