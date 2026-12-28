#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "SysFs.h"

// Memory beyond the totals in ProcStats.h: every /proc/meminfo field, swap
// devices, compressed swap (zram, zswap) and the installed modules as their
// SPD EEPROMs describe them.
namespace lhw {

// Every "Key: value [kB]" line of /proc/meminfo, in file order, values in
// bytes (page counts such as HugePages_Total stay counts).
std::vector<std::pair<std::string, uint64_t>> parseMemInfoFields(const std::string& text);

// One line of /proc/swaps.
struct SwapDevice {
  std::string path;  // "/dev/zram0", "/swapfile"
  std::string type;  // "partition", "file"
  uint64_t size = 0, used = 0;
  int priority = 0;
};
std::vector<SwapDevice> parseSwaps(const std::string& text);
std::vector<SwapDevice> readSwaps(const SysFs& fs);

// An initialised /sys/block/zramN device.
struct ZramDevice {
  std::string name;       // "zram0"
  std::string algorithm;  // the selected one ("zstd")
  uint64_t diskSize = 0;  // uncompressed capacity
  uint64_t original = 0;  // data stored, uncompressed
  uint64_t compressed = 0;
  uint64_t memUsed = 0;   // RAM taken, allocator overhead included
  uint64_t memLimit = 0;  // 0 = none
};
std::vector<ZramDevice> readZram(const SysFs& fs);

// zswap: a compressed cache in front of the swap devices.
struct ZswapInfo {
  bool enabled = false;
  std::string compressor, zpool;
  int maxPoolPercent = 0;
};
// nullopt when the kernel has no zswap.
std::optional<ZswapInfo> readZswap(const SysFs& fs);

// The memory as the firmware describes it (SMBIOS). Only root may read that,
// but udev does at start, and leaves it where everybody can: what the modules
// add up to, what they are, and the speed they run at now.
struct InstalledMemory {
  uint64_t bytes = 0;  // 0 unknown
  int modules = 0;
  std::string type;  // "DDR4", "LPDDR5"; "" when it is not said, or they differ
  int speed = 0;     // MT/s; 0 unknown
};
InstalledMemory readInstalledMemory(const SysFs& fs);

// ---- Modules (SPD) -----------------------------------------------------------

struct MemoryTimings {
  int speed = 0;  // MT/s
  int cl = 0, trcd = 0, trp = 0, tras = 0;
  double voltage = 0;  // V, 0 = not stated
};

struct MemoryModule {
  std::string device;      // i2c device, "1-0050"
  int slot = -1;           // SPD address - 0x50: the order the board wires its slots
  std::string type;        // "DDR4", "DDR5", ...
  std::string formFactor;  // "UDIMM", "SO-DIMM", "RDIMM", ...
  uint64_t sizeBytes = 0;
  int ranks = 0;
  int dataWidth = 0;  // bits, ECC excluded
  bool ecc = false;
  int chipWidth = 0;  // x4 / x8 / x16
  int dieGbit = 0;    // per die
  std::string manufacturer, dramManufacturer, partNumber;
  int year = 0, week = 0;  // manufacturing date, 0 = not stated
  MemoryTimings jedec;
  // Overclocking profiles stored by the vendor (XMP on DDR4 decoded; on
  // DDR5 only their presence is reported).
  std::vector<MemoryTimings> xmp;
  bool hasXmp = false, hasExpo = false;
  // Canonical sysfs device of the module's temperature sensor (the jc42
  // next to the EEPROM, or the spd5118 hub itself), "" when there is none.
  std::string sensorDevice;
};

// Decodes a DDR4 or DDR5 SPD image; other types come back with only `type`
// filled. nullopt for something that is not an SPD.
std::optional<MemoryModule> decodeSpd(const std::vector<uint8_t>& spd);
// SPD images read before. An EEPROM is slow to read (about 1.3 s for a
// DDR4 module's 512 bytes over SMBus), so later starts read only the few
// bytes that identify the image and take the rest from here when they match.
struct SpdCache {
  struct Entry {
    std::vector<uint8_t> identity;  // spdIdentity() when it was read
    std::vector<uint8_t> image;
  };
  std::map<std::string, Entry> entries;  // by i2c device, "1-0050"

  // A missing or damaged file gives an empty cache.
  static SpdCache load(const std::string& file);
  bool save(const std::string& file) const;
};

// The bytes that tell one SPD image from another: its type, the CRCs of
// its blocks, maker, date, serial and part number. Empty for a type
// without a known layout (then the image is always read in full).
std::vector<uint8_t> spdIdentity(const SysFs& fs, const std::string& eepromPath);

// Every module whose SPD the kernel exposes (ee1004, spd5118 drivers).
// With a cache, unchanged images come from it, and it is updated to the
// modules found (returns whether it changed through `cacheChanged`).
std::vector<MemoryModule> readMemoryModules(const SysFs& fs, SpdCache* cache = nullptr, bool* cacheChanged = nullptr);

// "Corsair" for a JEDEC JEP106 manufacturer code as SPD stores it (number
// of continuation codes, then the id byte; parity bits included).
std::string jedecManufacturer(uint8_t continuation, uint8_t id);

// Data rate from a clock period in picoseconds, snapped to the rated
// figure: 750 ps -> 2666, 625 ps -> 3200, 556 ps -> 3600.
int speedFromTck(double tckPs);

}  // namespace lhw
