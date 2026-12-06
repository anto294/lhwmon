#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "SysFs.h"

namespace lhw {

// Vendor/device name database in the pci.ids / usb.ids format
// (https://pci-ids.ucw.cz). Distros keep it in different places
// (hwdata on Arch/Fedora, pciutils/usbutils on Debian), and some minimal
// installs have none: names then fall back to the numeric ids.
class IdDatabase {
 public:
  // Parses the text of a pci.ids/usb.ids file. Classes (C lines) and
  // everything after them are ignored.
  void parse(const std::string& text);
  // Loads the first readable file among `paths`. Returns false if none.
  bool loadFirst(const SysFs& fs, const std::vector<std::string>& paths);

  bool empty() const { return vendors_.empty(); }
  std::string vendor(uint16_t vendor) const;
  std::string device(uint16_t vendor, uint16_t device) const;
  std::string subsystem(uint16_t vendor, uint16_t device, uint16_t subVendor, uint16_t subDevice) const;

 private:
  std::unordered_map<uint32_t, std::string> vendors_;
  std::unordered_map<uint32_t, std::string> devices_;     // vendor<<16 | device
  std::unordered_map<uint64_t, std::string> subsystems_;  // (vendor<<16|device)<<32 | subv<<16 | subd
};

// Standard locations of pci.ids / usb.ids across distributions.
std::vector<std::string> defaultPciIdsPaths();
std::vector<std::string> defaultUsbIdsPaths();

// Device-name cleanup for display: pci.ids often reads
// "Navi 22 [Radeon RX 6700/6700 XT/6750 XT / 6800M/6850M XT]"; the
// bracketed marketing name is what users know, so prefer it.
std::string marketingName(const std::string& pciIdsName);

// A maker's name without its legal form, for display: "Realtek
// Semiconductor Corp." -> "Realtek", "Genesys Logic, Inc." -> "Genesys
// Logic", "Advanced Micro Devices, Inc. [AMD]" -> "AMD".
std::string vendorShortName(const std::string& name);

}  // namespace lhw
