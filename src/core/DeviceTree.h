#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "Devices.h"
#include "PciIds.h"
#include "SysFs.h"

// Every PCI function and USB device the kernel knows about, as trees
// (parents before their children), from /sys/bus/pci and /sys/bus/usb.
// No root needed.
namespace lhw {

// --- PCI -----------------------------------------------------------------

struct PciBar {
  int index = 0;  // 0..5
  uint64_t size = 0;
  bool prefetchable = false;
  bool io = false;            // I/O ports instead of memory
  uint64_t maxResizable = 0;  // largest size it can be resized to (Resizable BAR), 0 when not resizable
};

struct PciDevice {
  PciAddress addr;         // ids, slot "0000:08:00.0", bound driver
  uint32_t classCode = 0;  // 0xCCSSPP: class, subclass, programming interface
  int revision = -1;
  std::string parent;  // slot of the bridge above it, "" on the root bus
  int depth = 0;
  PcieLink linkNow, linkMax;
  std::string powerState;  // "D0", "D3hot", "D3cold", "" unknown
  int iommuGroup = -1;
  int numaNode = -1;
  int irq = 0;
  bool bootVga = false;           // the graphics card the firmware used at boot
  std::vector<std::string> aspm;  // power-saving link states turned on: "L1", "L1.1", "L0s", ...
  std::vector<PciBar> bars;
  // Names: filled from pci.ids by readPciDevices.
  std::string vendorName, deviceName, subsystemName;

  uint8_t baseClass() const { return static_cast<uint8_t>(classCode >> 16U); }
  uint8_t subClass() const { return static_cast<uint8_t>(classCode >> 8U); }
  uint8_t progIf() const { return static_cast<uint8_t>(classCode); }
  bool isBridge() const { return baseClass() == 0x06; }
};

// Parses /sys/bus/pci/devices/X/resource: one "start end flags" line per
// region; BARs are the first six.
std::vector<PciBar> parsePciResources(const std::string& text);
// Largest size of a resourceN_resize bitmap (bit n = 2^n MB); 0 if none.
uint64_t resizableBarMax(uint64_t bitmap);

// Every PCI function, in tree order: each bridge is followed by what sits
// behind it. Names come from `pciIds` (may be empty).
std::vector<PciDevice> readPciDevices(const SysFs& fs, const IdDatabase& pciIds);
// Whether two readings show the same devices, with the same drivers.
bool samePciDevices(const std::vector<PciDevice>& a, const std::vector<PciDevice>& b);

// The parts that change while running: power state and current link (not
// read while the device sleeps, which would wake it).
struct PciLiveState {
  std::string powerState;
  PcieLink linkNow;
};
PciLiveState readPciLiveState(const SysFs& fs, const std::string& slot);

// --- USB -----------------------------------------------------------------

struct UsbInterface {
  int number = 0;
  uint8_t cls = 0, subClass = 0, protocol = 0;
  std::string driver;
  std::string netInterface;  // the network interface it provides ("wlan0"), if any
  bool wireless = false;     // ... and that interface is Wi-Fi
};

struct UsbDevice {
  std::string id;      // "3-1.3"; root hubs are "usb3"
  std::string parent;  // "3-1", "usb3"; "" for a root hub
  int depth = 0;       // 0 for a root hub
  int bus = 0, address = 0;
  int port = 0;  // port of the parent hub it is plugged into, 0 for a root hub
  bool rootHub = false;
  std::string controller;  // PCI slot of the host controller ("0000:0a:00.3"), root hubs only
  uint16_t vendor = 0, product = 0;
  std::string manufacturer, productName, serial;  // the device's own strings
  std::string vendorDb, productDb;                // usb.ids names
  uint8_t cls = 0, subClass = 0, protocol = 0;
  double speedMbps = 0;       // negotiated: 1.5, 12, 480, 5000, 10000, 20000, ...
  std::string version;        // USB version the device supports: "2.00", "3.20"
  std::string deviceVersion;  // bcdDevice: "1.00"
  int lanes = 1;              // rx/tx lanes (2 for Gen 2x2)
  bool superSpeed = false;    // can do 5 Gbit/s or more, whatever it does now
  bool fastHalf = false;      // a hub whose USB 3 half is there as well, as a device of its own
  int maxPowerMa = 0;         // what the device may draw from the bus
  bool selfPowered = false;
  bool remoteWakeup = false;
  std::string removable;      // "removable", "fixed", "unknown" / ""
  int ports = 0;              // hubs: number of downstream ports
  std::string runtimeStatus;  // "active", "suspended"
  bool autosuspend = false;   // power/control is "auto"
  std::vector<UsbInterface> interfaces;

  bool isHub() const { return cls == 0x09; }
  // The class that best says what the device is: its own, or for
  // composite devices the first meaningful interface class.
  uint8_t mainClass() const;
  // A USB 3 (or later) device running at USB 2 speed or below: plugged into
  // a USB 2 port, or through a USB 2 cable or hub.
  bool slowerThanCapable() const;
  // Drivers bound to its interfaces, each once: "usbhid", "btusb".
  std::vector<std::string> drivers() const;
};

// "500mA" -> 500.
int parseMilliamps(const std::string& text);

// Whether a device can do 5 Gbit/s or more, from its BOS (Binary Object
// Store) descriptors: on a USB 2 port it calls itself USB 2.1, and only
// these tell.
bool canSuperSpeed(const std::vector<uint8_t>& bos);

// Every USB device, in tree order (root hub, then what is plugged into it,
// depth first by port). Names from `usbIds` (may be empty).
std::vector<UsbDevice> readUsbDevices(const SysFs& fs, const IdDatabase& usbIds);

}  // namespace lhw
