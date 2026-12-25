#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "Devices.h"
#include "SysFs.h"

// Drives, what is on them and how busy they are, all without root: the
// topology from /sys/block, names and file systems from udev's database
// (/run/udev/data), mount points from /proc/self/mounts, space from
// statvfs and activity from /sys/block/<disk>/stat. Drive health (SMART)
// needs root and comes through the helper; see Smart.h.
namespace lhw {

// A partition, a whole-disk file system, or a device built on top of one
// (an unlocked LUKS container, an LVM volume, a RAID array).
struct Volume {
  std::string name;    // kernel name: "nvme0n1p2", "sda", "dm-0", "md0"
  std::string devNum;  // "259:2"
  int number = 0;      // partition number; 0 for a whole disk or a mapped device
  uint64_t start = 0;  // bytes from the start of the disk (partitions)
  uint64_t size = 0;
  std::string partName;  // GPT partition name
  std::string partType;  // GPT type GUID, or MBR type as "0x83"
  std::string mapper;    // device-mapper name ("luks-…", "vg-root") or md array name
  std::string layer;     // what a mapped device is: "crypt", "lvm", "raid", "dm" or ""
  std::string fsType;    // "btrfs", "ext4", "vfat", "swap", "crypto_LUKS", "LVM2_member", ...
  std::string fsLabel, fsUuid, fsVersion;
  std::vector<std::string> mountpoints;  // shortest first ("/" before "/home")
  bool readOnly = false;                 // mounted read-only
  bool swapActive = false;               // in /proc/swaps
  std::vector<Volume> children;          // devices built on this one
};

struct Drive {
  std::string name;    // "nvme0n1", "sda", "mmcblk0"
  std::string devNum;  // "259:0"
  std::string model, vendor, serial, firmware, wwid;
  std::string transport;  // as diskTransport()
  uint64_t size = 0;
  bool removable = false, rotational = false, readOnly = false;
  int rpm = 0;  // spinning drives that say (udev's ATA data)
  int logicalBlock = 0, physicalBlock = 0;
  std::string scheduler;                 // active I/O scheduler, "none" for NVMe usually
  std::string partTable, partTableUuid;  // "gpt" / "dos"
  std::string controller;                // NVMe controller, "nvme0" (SMART goes there)
  PciAddress pci;                        // NVMe: the controller's PCI function
  std::string controllerName;            // NVMe: from pci.ids (set by the caller, which has the database)
  PcieLink linkNow, linkMax;             // NVMe: PCIe link
  std::string sataSpeed;                 // SATA: negotiated link, "6.0 Gbps"
  int usbSpeedMbps = 0;                  // USB: the port's speed
  std::string hwmonPath;                 // temperature sensor (nvme, drivetemp), "" if none
  std::vector<Volume> volumes;           // partitions, or the whole-disk file system
};

// Every drive (not loop, zram, device-mapper, ...), with its volumes.
std::vector<Drive> readDrives(const SysFs& fs);
// Whether two readings show the same drives with the same things on them.
// The PCIe link does not count: it slows down at rest.
bool sameDrives(const std::vector<Drive>& a, const std::vector<Drive>& b);
// Tells a drive from another that gets its name ("sdb") once it is unplugged.
std::string driveIdentity(const Drive& drive);

// "E:KEY=VALUE" lines of a udev database entry.
std::map<std::string, std::string> parseUdevProperties(const std::string& text);
// udev's and blkid's "\x20" escapes back to bytes.
std::string decodeUdevEscapes(const std::string& s);

struct MountEntry {
  std::string source, mountpoint, fsType, options;
  bool readOnly = false;
};
// /proc/mounts format, with the octal escapes ("\040") decoded.
std::vector<MountEntry> parseMounts(const std::string& text);

// A mounted file system, once per volume (btrfs subvolumes mounted in
// several places share one entry).
struct MountedFs {
  size_t drive = 0;    // index in the readDrives() result
  std::string volume;  // kernel name of the volume
  std::string fsType, label;
  std::vector<std::string> mountpoints;  // the first one is the main one
  uint64_t size = 0;
  // A RAID or LVM volume spread over several drives is listed with each;
  // true past the first, for lists of file systems rather than of drives.
  bool repeated = false;
};
std::vector<MountedFs> mountedFilesystems(const std::vector<Drive>& drives);

struct FsUsage {
  uint64_t total = 0, free = 0, available = 0;  // available: what an ordinary user may still write
  uint64_t used() const { return total > free ? total - free : 0; }
  // Used share as the usual tools show it: used / (used + available).
  double usedFraction() const;
};
// Where something is mounted right now. Empty when the system's own table
// cannot be seen (a sandbox).
std::set<std::string> mountPoints(const SysFs& fs);
// statvfs() of a mount point (under the SysFs root). Of a folder nothing is
// mounted on any more it would be the space of the file system above.
std::optional<FsUsage> readFsUsage(const SysFs& fs, const std::string& mountpoint);

// /sys/block/<disk>/stat.
struct BlockStat {
  uint64_t readIos = 0, readSectors = 0, writeIos = 0, writeSectors = 0;
  uint64_t discardSectors = 0;
  uint64_t inFlight = 0;
  uint64_t ioTicksMs = 0;  // time with I/O in progress
  uint64_t readBytes() const { return readSectors * 512; }
  uint64_t writeBytes() const { return writeSectors * 512; }
};
std::optional<BlockStat> parseBlockStat(const std::string& text);

struct DriveActivity {
  double readBps = kNaN, writeBps = kNaN;
  double readIops = kNaN, writeIops = kNaN;
  double busy = kNaN;  // 0..100, share of the interval with I/O in progress
};
// Rates between successive stat readings; the first reading, a clock that
// did not move or counters that went backwards give no values.
class DriveActivityMeter {
 public:
  DriveActivity update(const BlockStat& stat, double nowSeconds);

 private:
  std::optional<BlockStat> prev_;
  double prevTime_ = 0;
};

// Drive temperature from its hwmon sensor, °C; NaN when there is none.
double readDriveTemperature(const SysFs& fs, const Drive& drive);

}  // namespace lhw
