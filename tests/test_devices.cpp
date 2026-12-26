#include "Devices.h"
#include "Network.h"
#include "PciIds.h"
#include "Storage.h"
#include "TestSupport.h"

using namespace lhw;

namespace {
const char* kIds =
    "# comment\n"
    "1002  Advanced Micro Devices, Inc. [AMD/ATI]\n"
    "\t73df  Navi 22 [Radeon RX 6700/6700 XT/6750 XT / 6800M/6850M XT]\n"
    "\t\t1da2 e445  Sapphire Pulse Radeon RX 6700 XT\n"
    "10de  NVIDIA Corporation\n"
    "\t2684  AD102 [GeForce RTX 4090]\n"
    "C 03  Display controller\n"
    "\t00  VGA compatible controller\n";
}

TEST(pci_ids_lookup) {
  IdDatabase db;
  db.parse(kIds);
  CHECK_EQ(db.vendor(0x10de), std::string("NVIDIA Corporation"));
  CHECK_EQ(db.device(0x1002, 0x73df), std::string("Navi 22 [Radeon RX 6700/6700 XT/6750 XT / 6800M/6850M XT]"));
  CHECK_EQ(db.subsystem(0x1002, 0x73df, 0x1da2, 0xe445), std::string("Sapphire Pulse Radeon RX 6700 XT"));
  CHECK_EQ(db.device(0x1002, 0xffff), std::string());
  CHECK_EQ(db.vendor(0x0003), std::string());  // class section not parsed as a vendor
  CHECK_EQ(marketingName("AD102 [GeForce RTX 4090]"), std::string("GeForce RTX 4090"));
  CHECK_EQ(marketingName("Plain name"), std::string("Plain name"));
  CHECK_EQ(marketingName("odd ]["), std::string("odd ]["));
}

TEST(pci_ids_load_first_existing) {
  test::FakeRoot r;
  r.put("/usr/share/misc/pci.ids", kIds);
  IdDatabase db;
  CHECK(db.loadFirst(SysFs(r.root()), defaultPciIdsPaths()));
  IdDatabase none;
  test::FakeRoot empty;
  CHECK(!none.loadFirst(SysFs(empty.root()), defaultPciIdsPaths()));
}

TEST(gpus_from_drm) {
  test::FakeRoot r;
  const std::string dev = "/sys/devices/pci0000:00/0000:00:03.1/0000:0b:00.0";
  r.put(dev + "/vendor", "0x1002");
  r.put(dev + "/device", "0x73df");
  r.put(dev + "/subsystem_vendor", "0x1da2");
  r.put(dev + "/subsystem_device", "0xe445");
  r.put(dev + "/mem_info_vram_total", "12868124672");
  r.mkdir("/sys/bus/pci/drivers/amdgpu");
  r.link(dev + "/driver", "/sys/bus/pci/drivers/amdgpu");
  r.mkdir(dev + "/drm/card1");
  r.link(dev + "/drm/card1/device", "../../../0000:0b:00.0");
  r.link("/sys/class/drm/card1", dev + "/drm/card1");
  r.mkdir("/sys/class/drm/card1-DP-1");
  r.mkdir("/sys/class/drm/renderD128");
  IdDatabase db;
  db.parse(kIds);
  auto gpus = readGpus(SysFs(r.root()), db);
  CHECK_EQ(gpus.size(), size_t(1));
  CHECK_EQ(gpus[0].name, std::string("AMD Radeon RX 6700/6700 XT/6750 XT / 6800M/6850M XT"));
  CHECK_EQ(gpus[0].boardName, std::string("Sapphire Pulse Radeon RX 6700 XT"));
  CHECK_EQ(gpus[0].pci.driver, std::string("amdgpu"));
  CHECK_EQ(gpus[0].pci.slot, std::string("0000:0b:00.0"));
  CHECK_EQ(gpus[0].vramBytes, uint64_t(12868124672ULL));

  IdDatabase empty;  // no pci.ids installed: numeric fallback
  auto g2 = readGpus(SysFs(r.root()), empty);
  CHECK_EQ(g2[0].name, std::string("AMD GPU 1002:73df"));
}

TEST(disks_filtered_and_classified) {
  test::FakeRoot r;
  auto disk = [&](const std::string& name, const std::string& real, const std::string& size) {
    r.put(real + "/size", size);
    r.link("/sys/block/" + name, real);
  };
  disk("nvme0n1", "/sys/devices/pci0000:00/0000:01:00.0/nvme/nvme0/nvme0n1", "976773168");
  r.put("/sys/devices/pci0000:00/0000:01:00.0/nvme/nvme0/nvme0n1/device/model", "CT500P2SSD8   ");
  disk("sda", "/sys/devices/pci0000:00/0000:00:17.0/ata1/host0/target0:0:0/0:0:0:0/block/sda", "1000");
  r.put("/sys/devices/pci0000:00/0000:00:17.0/ata1/host0/target0:0:0/0:0:0:0/block/sda/queue/rotational", "1");
  disk("sdb", "/sys/devices/pci0000:00/usb2/2-1/host1/block/sdb", "0");  // empty card reader
  disk("loop0", "/sys/devices/virtual/block/loop0", "100");
  disk("zram0", "/sys/devices/virtual/block/zram0", "100");
  disk("zd0", "/sys/devices/virtual/block/zd0", "100");          // a ZFS volume
  disk("bcache0", "/sys/devices/virtual/block/bcache0", "100");  // a cached disk, next to the real one
  const auto disks = readDrives(SysFs(r.root()));
  CHECK_EQ(disks.size(), size_t(2));
  CHECK_EQ(disks[0].name, std::string("nvme0n1"));
  CHECK_EQ(disks[0].model, std::string("CT500P2SSD8"));
  CHECK_EQ(disks[0].size, uint64_t(976773168ULL) * 512);
  CHECK_EQ(disks[0].transport, std::string("NVMe"));
  CHECK_EQ(disks[1].transport, std::string("SATA"));
  CHECK(disks[1].rotational);
}

TEST(net_physical_only) {
  test::FakeRoot r;
  r.put("/sys/class/net/enp7s0/address", "aa:bb:cc:dd:ee:ff");
  r.put("/sys/class/net/enp7s0/operstate", "up");
  r.put("/sys/class/net/enp7s0/speed", "1000");
  r.mkdir("/sys/class/net/enp7s0/device");
  r.put("/sys/class/net/wlan0/operstate", "down");
  r.put("/sys/class/net/wlan0/speed", "-1");
  r.mkdir("/sys/class/net/wlan0/device");
  r.mkdir("/sys/class/net/wlan0/wireless");
  r.put("/sys/class/net/lo/operstate", "unknown");
  auto nics = readNetInterfaces(SysFs(r.root()));
  CHECK_EQ(nics.size(), size_t(2));
  CHECK_EQ(nics[0].speedMbps, 1000);
  CHECK(nics[1].wireless);
  CHECK_EQ(nics[1].speedMbps, -1);
}
