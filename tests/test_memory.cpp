#include <filesystem>

#include "Memory.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

// A real DDR4 module (Corsair 2x16 GB kit, 3600 C18 XMP), non-zero bytes only.
std::vector<uint8_t> ddr4Spd() {
  static const std::pair<int, uint8_t> bytes[] = {
      {0, 0x23},   {1, 0x10},   {2, 0x0C},   {3, 0x02},   {4, 0x86},   {5, 0x29},   {7, 0x08},   {12, 0x01},
      {13, 0x03},  {14, 0x80},  {18, 0x06},  {19, 0x0C},  {20, 0xFF},  {21, 0xFF},  {22, 0x03},  {24, 0x6C},
      {25, 0x6C},  {26, 0x6C},  {27, 0x11},  {28, 0x01},  {29, 0x6E},  {30, 0x30},  {31, 0x11},  {32, 0xF0},
      {33, 0x0A},  {34, 0x20},  {35, 0x08},  {37, 0xA8},  {38, 0x1E},  {39, 0x30},  {40, 0x2B},  {60, 0x16},
      {61, 0x36},  {62, 0x16},  {63, 0x36},  {64, 0x16},  {65, 0x36},  {66, 0x16},  {67, 0x36},  {70, 0x2B},
      {71, 0x0C},  {72, 0x2B},  {73, 0x0C},  {74, 0x2B},  {75, 0x0C},  {76, 0x2B},  {77, 0x0C},  {83, 0x5A},
      {117, 0xED}, {120, 0xF6}, {121, 0xF6}, {122, 0xF6}, {123, 0xF6}, {126, 0x0E}, {127, 0x82}, {128, 0x11},
      {129, 0x11}, {254, 0xB6}, {255, 0xFF}, {320, 0x02}, {321, 0x9E}, {329, 0x43}, {330, 0x4D}, {331, 0x48},
      {332, 0x33}, {333, 0x32}, {334, 0x47}, {335, 0x58}, {336, 0x34}, {337, 0x4D}, {338, 0x32}, {339, 0x5A},
      {340, 0x33}, {341, 0x36}, {342, 0x30}, {343, 0x30}, {344, 0x43}, {345, 0x31}, {346, 0x38}, {350, 0x80},
      {351, 0x2C}, {384, 0x0C}, {385, 0x4A}, {386, 0x01}, {387, 0x20}, {393, 0xA3}, {396, 0x05}, {397, 0xFF},
      {398, 0xFF}, {399, 0x03}, {401, 0x50}, {402, 0x62}, {403, 0x62}, {404, 0x10}, {405, 0xBA}, {406, 0x1D},
      {407, 0x30}, {408, 0x11}, {409, 0xF0}, {410, 0x0A}, {411, 0x20}, {412, 0x08}, {414, 0xB0}, {415, 0x20},
      {416, 0x2D}, {425, 0xBF}, {426, 0x94}, {427, 0xCD}, {428, 0xE4}, {429, 0xE4}, {430, 0xFE}, {431, 0xBB},
  };
  std::vector<uint8_t> spd(512, 0);
  for (const auto& [i, b] : bytes) spd[static_cast<size_t>(i)] = b;
  return spd;
}

// A synthetic DDR5-4800 16 GB UDIMM (one rank of x8 16 Gbit dies) with an EXPO block.
std::vector<uint8_t> ddr5Spd() {
  std::vector<uint8_t> s(1024, 0);
  s[0] = 0x30;
  s[2] = 0x12;
  s[3] = 0x02;
  s[4] = 0x04;
  s[6] = 0x20;
  const auto ps = [&](size_t at, int v) {
    s[at] = static_cast<uint8_t>(v & 0xFF);
    s[at + 1] = static_cast<uint8_t>(v >> 8);
  };
  ps(20, 416);
  ps(30, 16666);
  ps(32, 16666);
  ps(34, 16666);
  ps(36, 32000);
  s[234] = 0x00;
  s[235] = 0x22;
  s[512] = 0x80;
  s[513] = 0xCE;
  s[515] = 0x23;
  s[516] = 0x15;
  const std::string part = "M323R2GA3BB0-CQKOL";
  for (size_t i = 0; i < part.size(); i++) s[521 + i] = static_cast<uint8_t>(part[i]);
  s[552] = 0x80;
  s[553] = 0xCE;
  s[0x340] = 'E';
  s[0x341] = 'X';
  s[0x342] = 'P';
  s[0x343] = 'O';
  return s;
}

}  // namespace

TEST(spd_ddr4_real_module) {
  auto m = decodeSpd(ddr4Spd());
  CHECK(m.has_value());
  CHECK_EQ(m->type, std::string("DDR4"));
  CHECK_EQ(m->formFactor, std::string("UDIMM"));
  CHECK_EQ(m->sizeBytes, uint64_t(16) << 30);
  CHECK_EQ(m->ranks, 1);
  CHECK_EQ(m->chipWidth, 8);
  CHECK_EQ(m->dieGbit, 16);
  CHECK_EQ(m->dataWidth, 64);
  CHECK(!m->ecc);
  CHECK_EQ(m->manufacturer, std::string("Corsair"));
  CHECK_EQ(m->dramManufacturer, std::string("Micron"));
  CHECK_EQ(m->partNumber, std::string("CMH32GX4M2Z3600C18"));
  CHECK_EQ(m->year, 0);  // not stated by this vendor
  // JEDEC: DDR4-2666 18-18-18-43 at 1.2 V.
  CHECK_EQ(m->jedec.speed, 2666);
  CHECK_EQ(m->jedec.cl, 18);
  CHECK_EQ(m->jedec.trcd, 18);
  CHECK_EQ(m->jedec.trp, 18);
  CHECK_EQ(m->jedec.tras, 43);
  CHECK_NEAR(m->jedec.voltage, 1.2, 1e-9);
  // XMP profile 1: 3600 18-22-22-42 at 1.35 V, as the part number says.
  CHECK(m->hasXmp);
  CHECK_EQ(m->xmp.size(), size_t(1));
  CHECK_EQ(m->xmp[0].speed, 3600);
  CHECK_EQ(m->xmp[0].cl, 18);
  CHECK_EQ(m->xmp[0].trcd, 22);
  CHECK_EQ(m->xmp[0].trp, 22);
  CHECK_EQ(m->xmp[0].tras, 42);
  CHECK_NEAR(m->xmp[0].voltage, 1.35, 1e-9);
}

TEST(spd_ddr5_jedec) {
  auto m = decodeSpd(ddr5Spd());
  CHECK(m.has_value());
  CHECK_EQ(m->type, std::string("DDR5"));
  CHECK_EQ(m->formFactor, std::string("UDIMM"));
  CHECK_EQ(m->sizeBytes, uint64_t(16) << 30);
  CHECK_EQ(m->ranks, 1);
  CHECK_EQ(m->chipWidth, 8);
  CHECK_EQ(m->dataWidth, 64);  // two 32-bit subchannels
  CHECK_EQ(m->jedec.speed, 4800);
  CHECK_EQ(m->jedec.cl, 40);
  CHECK_EQ(m->jedec.trcd, 40);
  CHECK_EQ(m->jedec.tras, 77);
  CHECK_EQ(m->manufacturer, std::string("Samsung"));
  CHECK_EQ(m->partNumber, std::string("M323R2GA3BB0-CQKOL"));
  CHECK_EQ(m->year, 2023);
  CHECK_EQ(m->week, 15);
  CHECK(m->hasExpo);
  CHECK(!m->hasXmp);
}

TEST(spd_rejects_garbage) {
  CHECK(!decodeSpd(std::vector<uint8_t>(512, 0xFF)));
  CHECK(!decodeSpd(std::vector<uint8_t>(16, 0)));
  std::vector<uint8_t> ddr3(256, 0);
  ddr3[2] = 0x0B;
  auto m = decodeSpd(ddr3);
  CHECK(m.has_value());
  CHECK_EQ(m->type, std::string("DDR3"));
  CHECK_EQ(m->sizeBytes, uint64_t(0));  // recognised, not decoded
}

TEST(speed_snaps_to_rated_grades) {
  CHECK_EQ(speedFromTck(750), 2666);
  CHECK_EQ(speedFromTck(625), 3200);
  CHECK_EQ(speedFromTck(556), 3600);
  CHECK_EQ(speedFromTck(468), 4266);
  CHECK_EQ(speedFromTck(682), 2933);
  CHECK_EQ(speedFromTck(416), 4800);
  CHECK_EQ(speedFromTck(312), 6400);
  CHECK_EQ(speedFromTck(0), 0);
}

TEST(jedec_manufacturer_codes) {
  CHECK_EQ(jedecManufacturer(0x80, 0x2C), std::string("Micron"));
  CHECK_EQ(jedecManufacturer(0x01, 0x98), std::string("Kingston"));
  CHECK_EQ(jedecManufacturer(0x04, 0xCD), std::string("G.Skill"));
  CHECK_EQ(jedecManufacturer(0x85, 0x9B), std::string("Crucial"));
  CHECK_EQ(jedecManufacturer(0x07, 0x12), std::string("JEDEC bank 8, 0x12"));
  CHECK_EQ(jedecManufacturer(0x00, 0x00), std::string(""));
}

TEST(memory_modules_from_sysfs) {
  test::FakeRoot r;
  const std::vector<uint8_t> spd = ddr4Spd();
  const std::string blob(spd.begin(), spd.end());
  for (const char* dev : {"1-0050", "1-0052"}) {
    r.put(std::string("/sys/devices/pci0000:00/i2c-1/") + dev + "/name", "ee1004");
    r.put(std::string("/sys/devices/pci0000:00/i2c-1/") + dev + "/eeprom", blob, false);
    r.link(std::string("/sys/bus/i2c/devices/") + dev, std::string("../../../devices/pci0000:00/i2c-1/") + dev);
  }
  // Only slot 0 has its thermal sensor.
  r.put("/sys/devices/pci0000:00/i2c-1/1-0018/name", "jc42");
  r.link("/sys/bus/i2c/devices/1-0018", "../../../devices/pci0000:00/i2c-1/1-0018");
  // Unrelated i2c device.
  r.put("/sys/devices/pci0000:00/i2c-1/1-0036/name", "something");
  r.link("/sys/bus/i2c/devices/1-0036", "../../../devices/pci0000:00/i2c-1/1-0036");

  auto mods = readMemoryModules(SysFs(r.root()));
  CHECK_EQ(mods.size(), size_t(2));
  CHECK_EQ(mods[0].device, std::string("1-0050"));
  CHECK_EQ(mods[0].slot, 0);
  CHECK_EQ(mods[0].sensorDevice, std::string("/sys/devices/pci0000:00/i2c-1/1-0018"));
  CHECK_EQ(mods[1].slot, 2);
  CHECK(mods[1].sensorDevice.empty());
  CHECK_EQ(mods[1].partNumber, std::string("CMH32GX4M2Z3600C18"));
}

TEST(meminfo_fields_in_order) {
  auto f = parseMemInfoFields("MemTotal: 100 kB\nZswap: 4 kB\nHugePages_Total: 3\nbogus line\n");
  CHECK_EQ(f.size(), size_t(3));
  CHECK_EQ(f[0].first, std::string("MemTotal"));
  CHECK_EQ(f[0].second, uint64_t(102400));
  CHECK_EQ(f[1].first, std::string("Zswap"));
  CHECK_EQ(f[2].second, uint64_t(3));  // a count, not kB
}

TEST(swaps_parse) {
  auto s = parseSwaps(
      "Filename\t\t\t\tType\t\tSize\t\tUsed\t\tPriority\n"
      "/dev/zram0                              partition\t32873468\t1024\t\t100\n"
      "/mnt/my\\040disk/swapfile file 1048576 0 -2\n");
  CHECK_EQ(s.size(), size_t(2));
  CHECK_EQ(s[0].path, std::string("/dev/zram0"));
  CHECK_EQ(s[0].size, uint64_t(32873468) * 1024);
  CHECK_EQ(s[0].used, uint64_t(1024) * 1024);
  CHECK_EQ(s[0].priority, 100);
  CHECK_EQ(s[1].path, std::string("/mnt/my disk/swapfile"));
  CHECK_EQ(s[1].type, std::string("file"));
  CHECK_EQ(s[1].priority, -2);
}

TEST(zram_and_zswap) {
  test::FakeRoot r;
  r.put("/sys/block/zram0/disksize", "8589934592");
  r.put("/sys/block/zram0/comp_algorithm", "lzo-rle lzo lz4 [zstd]");
  r.put("/sys/block/zram0/mm_stat", "  4096000  1024000  1200000  0  1300000  10  0  0  0");
  r.put("/sys/block/zram1/disksize", "0");  // not set up
  r.mkdir("/sys/block/sda");
  auto z = readZram(SysFs(r.root()));
  CHECK_EQ(z.size(), size_t(1));
  CHECK_EQ(z[0].name, std::string("zram0"));
  CHECK_EQ(z[0].algorithm, std::string("zstd"));
  CHECK_EQ(z[0].diskSize, uint64_t(8589934592ull));
  CHECK_EQ(z[0].original, uint64_t(4096000));
  CHECK_EQ(z[0].compressed, uint64_t(1024000));
  CHECK_EQ(z[0].memUsed, uint64_t(1200000));

  CHECK(!readZswap(SysFs(r.root())));
  r.put("/sys/module/zswap/parameters/enabled", "Y");
  r.put("/sys/module/zswap/parameters/compressor", "zstd");
  r.put("/sys/module/zswap/parameters/max_pool_percent", "20");
  auto zs = readZswap(SysFs(r.root()));
  CHECK(zs.has_value());
  CHECK(zs->enabled);
  CHECK_EQ(zs->compressor, std::string("zstd"));
  CHECK_EQ(zs->maxPoolPercent, 20);
}

TEST(spd_cache_reads_only_the_identity_of_known_modules) {
  test::FakeRoot root;
  const auto image = ddr4Spd();
  const auto putImage = [&root](const std::vector<uint8_t>& spd) {
    root.put("/sys/bus/i2c/devices/1-0050/eeprom", std::string(spd.begin(), spd.end()), false);
  };
  root.put("/sys/bus/i2c/devices/1-0050/name", "ee1004");
  putImage(image);
  const SysFs fs(root.root());
  const uint64_t size = readMemoryModules(fs).at(0).sizeBytes;
  CHECK(size > 0);

  // First start: read in full, remembered.
  SpdCache cache;
  bool changed = false;
  CHECK_EQ(readMemoryModules(fs, &cache, &changed).size(), size_t(1));
  CHECK(changed);
  CHECK_EQ(cache.entries.size(), size_t(1));
  CHECK(cache.entries.at("1-0050").image == image);

  // A byte outside the identity changes: the cached image is used.
  auto edited = image;
  edited[4] = static_cast<uint8_t>(edited[4] + 1);  // density
  putImage(edited);
  auto mods = readMemoryModules(fs, &cache, &changed);
  CHECK(!changed);
  CHECK_EQ(mods.at(0).sizeBytes, size);
  CHECK(readMemoryModules(fs).at(0).sizeBytes != size);  // what a full read gives

  // Another module (part number differs): read in full again.
  edited[340] = 'X';
  putImage(edited);
  mods = readMemoryModules(fs, &cache, &changed);
  CHECK(changed);
  CHECK(mods.at(0).sizeBytes != size);
  CHECK(cache.entries.at("1-0050").image == edited);

  // Saved and loaded back; a damaged file is an empty cache.
  const std::string file = root.root() + "/spd.cache";
  CHECK(cache.save(file));
  const SpdCache loaded = SpdCache::load(file);
  CHECK_EQ(loaded.entries.size(), size_t(1));
  CHECK(loaded.entries.at("1-0050").identity == cache.entries.at("1-0050").identity);
  CHECK(loaded.entries.at("1-0050").image == edited);
  root.put("/spd.cache", "lhwmon-spd-cache 1\n1-0050 zz 00");
  CHECK(SpdCache::load(file).entries.empty());
  CHECK(SpdCache::load(root.root() + "/missing").entries.empty());

  // The module is gone: so is its entry.
  std::filesystem::remove_all(root.root() + "/sys/bus/i2c/devices/1-0050");
  CHECK(readMemoryModules(fs, &cache, &changed).empty());
  CHECK(changed);
  CHECK(cache.entries.empty());
}

TEST(spd_identity_of_unknown_types_is_empty) {
  test::FakeRoot root;
  std::vector<uint8_t> ddr3(256, 0);
  ddr3[2] = 0x0B;
  root.put("/eeprom", std::string(ddr3.begin(), ddr3.end()), false);
  const SysFs fs(root.root());
  CHECK(spdIdentity(fs, "/eeprom").empty());
  CHECK(spdIdentity(fs, "/missing").empty());
}

// What udev keeps of the firmware's list of the modules.
TEST(memory_installed) {
  const test::FakeRoot none;
  CHECK_EQ(readInstalledMemory(SysFs(none.root())).bytes, uint64_t{0});
  const auto read = [](const std::string& text) {
    const test::FakeRoot root;
    root.put("/run/udev/data/+dmi:id", text);
    return readInstalledMemory(SysFs(root.root()));
  };
  const std::string first =
      "E:MEMORY_DEVICE_0_SIZE=8589934592\nE:MEMORY_DEVICE_0_TYPE=DDR5\nE:MEMORY_DEVICE_0_SPEED_MTS=5600\n";
  const InstalledMemory one = read(first);
  CHECK_EQ(one.bytes, uint64_t{8} << 30);
  CHECK_EQ(one.modules, 1);
  CHECK_EQ(one.type, "DDR5");
  CHECK_EQ(one.speed, 5600);
  // The speed they run at, not the one they could; the empty slots do not count.
  const InstalledMemory two = read(first +
                                   "E:MEMORY_DEVICE_0_CONFIGURED_SPEED_MTS=4800\nE:MEMORY_DEVICE_1_TYPE=Unknown\n"
                                   "E:MEMORY_DEVICE_3_SIZE=8589934592\nE:MEMORY_DEVICE_3_TYPE=DDR5\n"
                                   "E:MEMORY_DEVICE_3_CONFIGURED_SPEED_MTS=4800");
  CHECK_EQ(two.modules, 2);
  CHECK_EQ(two.speed, 4800);
  // Different ones have no speed in common, and a virtual machine says nothing.
  const InstalledMemory mixed = read(first +
                                     "E:MEMORY_DEVICE_1_SIZE=8589934592\nE:MEMORY_DEVICE_1_TYPE=DDR5\n"
                                     "E:MEMORY_DEVICE_1_SPEED_MTS=4800");
  CHECK_EQ(mixed.bytes, uint64_t{16} << 30);
  CHECK(mixed.type.empty() && mixed.speed == 0);
  CHECK_EQ(read("E:MEMORY_DEVICE_0_SIZE=17179869184\nE:MEMORY_DEVICE_0_TYPE=RAM").type, "");
}
