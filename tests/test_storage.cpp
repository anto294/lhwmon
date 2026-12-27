#include <cmath>

#include "Smart.h"
#include "Storage.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

void putLe(std::vector<uint8_t>& b, size_t offset, uint64_t v, size_t bytes) {
  for (size_t i = 0; i < bytes; i++) b[offset + i] = static_cast<uint8_t>(v >> (8 * i));
}

// One 12-byte attribute slot of a SMART data sector.
void putAttribute(std::vector<uint8_t>& d, size_t slot, int id, int flags, int value, int worst, uint64_t raw) {
  const size_t o = 2 + slot * 12;
  d[o] = static_cast<uint8_t>(id);
  putLe(d, o + 1, static_cast<uint64_t>(flags), 2);
  d[o + 3] = static_cast<uint8_t>(value);
  d[o + 4] = static_cast<uint8_t>(worst);
  putLe(d, o + 5, raw, 6);
}

void putThreshold(std::vector<uint8_t>& t, size_t slot, int id, int threshold) {
  t[2 + slot * 12] = static_cast<uint8_t>(id);
  t[2 + slot * 12 + 1] = static_cast<uint8_t>(threshold);
}

void fixChecksum(std::vector<uint8_t>& d) {
  uint8_t sum = 0;
  for (size_t i = 0; i < 511; i++) sum = static_cast<uint8_t>(sum + d[i]);
  d[511] = static_cast<uint8_t>(0x100 - sum);
}

}  // namespace

TEST(storage_parsers) {
  const auto u = parseUdevProperties(
      "S:disk/by-uuid/0627\nI:3206942\nE:ID_FS_TYPE=btrfs\nE:ID_FS_LABEL_ENC=My\\x20Data\nE:ID_PART_ENTRY_NAME="
      "EFI\\x20system\\x20partition\nE:BROKEN\n");
  CHECK_EQ(u.size(), size_t(3));
  CHECK_EQ(u.at("ID_FS_TYPE"), std::string("btrfs"));
  CHECK_EQ(decodeUdevEscapes(u.at("ID_FS_LABEL_ENC")), std::string("My Data"));
  CHECK_EQ(decodeUdevEscapes(u.at("ID_PART_ENTRY_NAME")), std::string("EFI system partition"));
  CHECK_EQ(decodeUdevEscapes("a\\x2"), std::string("a\\x2"));  // truncated escape stays as is

  const auto m = parseMounts(
      "/dev/nvme0n1p2 / btrfs rw,relatime,subvol=/@ 0 0\n"
      "/dev/sdb1 /run/media/me/My\\040Stick vfat ro,nosuid 0 0\n"
      "proc /proc proc rw 0 0\n"
      "garbage\n");
  CHECK_EQ(m.size(), size_t(3));
  CHECK_EQ(m[1].mountpoint, std::string("/run/media/me/My Stick"));
  CHECK(m[1].readOnly);
  CHECK(!m[0].readOnly);

  const auto st = parseBlockStat(
      " 1439354    45155 128326004  1217503 31558244    28945 1305890916 73612923        0  2951853 76071356   100570 "
      "       0 189286280   629352   191406   611576");
  CHECK(st.has_value());
  CHECK_EQ(st->readIos, uint64_t(1439354));
  CHECK_EQ(st->readBytes(), uint64_t(128326004) * 512);
  CHECK_EQ(st->writeSectors, uint64_t(1305890916));
  CHECK_EQ(st->ioTicksMs, uint64_t(2951853));
  CHECK_EQ(st->discardSectors, uint64_t(189286280));
  CHECK(!parseBlockStat("1 2 3").has_value());

  DriveActivityMeter meter;
  BlockStat a;
  a.readSectors = 1000;
  a.writeSectors = 0;
  a.readIos = 10;
  a.ioTicksMs = 100;
  CHECK(std::isnan(meter.update(a, 10.0).readBps));  // first reading: nothing to compare
  BlockStat b = a;
  b.readSectors += 4096;  // 2 MiB in 2 s
  b.writeSectors += 2048;
  b.readIos += 20;
  b.ioTicksMs += 500;
  const auto act = meter.update(b, 12.0);
  CHECK_NEAR(act.readBps, 1048576, 0.5);
  CHECK_NEAR(act.writeBps, 524288, 0.5);
  CHECK_NEAR(act.readIops, 10, 0.001);
  CHECK_NEAR(act.busy, 25, 0.001);
  b.readSectors = 0;  // counters reset
  b.ioTicksMs = 0;
  const auto reset = meter.update(b, 13.0);
  CHECK(std::isnan(reset.readBps));
  CHECK(std::isnan(reset.busy));  // unknown, not 100 %
}

TEST(storage_drives) {
  test::FakeRoot r;
  // NVMe: ESP + LUKS container holding the root file system.
  const std::string pci = "/sys/devices/pci0000:00/0000:00:01.1/0000:01:00.0";
  r.put(pci + "/vendor", "0xc0a9");
  r.put(pci + "/device", "0x540a");
  r.put(pci + "/current_link_speed", "8.0 GT/s PCIe");
  r.put(pci + "/current_link_width", "4");
  r.put(pci + "/max_link_speed", "8.0 GT/s PCIe");
  r.put(pci + "/max_link_width", "4");
  const std::string ctrl = pci + "/nvme/nvme0";
  r.link("/sys/class/nvme/nvme0", ctrl);
  r.link(ctrl + "/device", pci);
  r.put(ctrl + "/model", "CT500P2SSD8                              ");
  r.put(ctrl + "/serial", "2107E4F99DE4");
  r.put(ctrl + "/firmware_rev", "P2CR012 ");
  r.put(ctrl + "/hwmon0/temp1_input", "38850");
  const std::string ns = ctrl + "/nvme0n1";
  r.link("/sys/block/nvme0n1", ns);
  r.link(ns + "/device", ctrl);
  r.put(ns + "/dev", "259:0");
  r.put(ns + "/size", "976773168");
  r.put(ns + "/removable", "0");
  r.put(ns + "/ro", "0");
  r.put(ns + "/wwid", "eui.6479a788400001b8");
  r.put(ns + "/queue/rotational", "0");
  r.put(ns + "/queue/scheduler", "[none] mq-deadline kyber");
  r.put(ns + "/queue/logical_block_size", "512");
  r.put(ns + "/queue/physical_block_size", "512");
  r.put(ns + "/stat", "1 0 8 0 1 0 8 0 0 1 1");
  r.put(ns + "/nvme0n1p1/partition", "1");
  r.put(ns + "/nvme0n1p1/dev", "259:1");
  r.put(ns + "/nvme0n1p1/start", "2048");
  r.put(ns + "/nvme0n1p1/size", "2097152");
  r.put(ns + "/nvme0n1p2/partition", "2");
  r.put(ns + "/nvme0n1p2/dev", "259:2");
  r.put(ns + "/nvme0n1p2/start", "2099200");
  r.put(ns + "/nvme0n1p2/size", "974671872");
  r.mkdir(ns + "/nvme0n1p2/holders");
  r.link(ns + "/nvme0n1p2/holders/dm-0", "/sys/devices/virtual/block/dm-0");
  r.link("/sys/block/dm-0", "/sys/devices/virtual/block/dm-0");
  r.put("/sys/devices/virtual/block/dm-0/dev", "254:0");
  r.put("/sys/devices/virtual/block/dm-0/size", "974639104");
  r.put("/sys/devices/virtual/block/dm-0/dm/name", "luks-0627fb12");
  r.put("/sys/devices/virtual/block/dm-0/dm/uuid", "CRYPT-LUKS2-0627fb12-luks-0627fb12");
  r.put("/run/udev/data/b259:0",
        "E:ID_PART_TABLE_TYPE=gpt\nE:ID_PART_TABLE_UUID=50e45dc3\nE:ID_SERIAL_SHORT=2107E4F99DE4");
  r.put("/run/udev/data/b259:1",
        "E:ID_FS_TYPE=vfat\nE:ID_FS_VERSION=FAT32\nE:ID_PART_ENTRY_NAME=EFI\\x20system\\x20partition\n"
        "E:ID_PART_ENTRY_TYPE=c12a7328-f81f-11d2-ba4b-00a0c93ec93b");
  r.put("/run/udev/data/b259:2", "E:ID_FS_TYPE=crypto_LUKS\nE:ID_PART_ENTRY_TYPE=4f68bce3-e8cd-4db1-96e7-fbcaf984b709");
  r.put("/run/udev/data/b254:0", "E:ID_FS_TYPE=btrfs\nE:ID_FS_LABEL=arch\nE:ID_FS_UUID=aaaa-bbbb");

  // SATA: a hard disk with an ext4 file system straight on it, not mounted.
  const std::string ata = "/sys/devices/pci0000:00/0000:00:17.0/ata3";
  const std::string sda = ata + "/host2/target2:0:0/2:0:0:0/block/sda";
  r.link("/sys/block/sda", sda);
  r.put(sda + "/dev", "8:0");
  r.put(sda + "/size", "7814037168");
  r.put(sda + "/queue/rotational", "1");
  r.put(sda + "/queue/scheduler", "mq-deadline [bfq] none");
  r.put(ata + "/host2/target2:0:0/2:0:0:0/model", "WDC WD40EFRX-68N");
  r.put(ata + "/host2/target2:0:0/2:0:0:0/vendor", "ATA     ");
  r.link(sda + "/device", ata + "/host2/target2:0:0/2:0:0:0");
  r.put(ata + "/host2/target2:0:0/2:0:0:0/hwmon/hwmon7/temp1_input", "33000");
  r.put(ata + "/link3/ata_link/link3/sata_spd", "6.0 Gbps");
  r.put(
      "/run/udev/data/b8:0",
      "E:ID_FS_TYPE=ext4\nE:ID_FS_LABEL_ENC=Backup\\x20disk\nE:ID_ATA_ROTATION_RATE_RPM=5400\nE:ID_REVISION=82.00A82\n"
      "E:ID_SERIAL_SHORT=WD-WCC7K1234567");

  // USB stick on a 5 Gbps port, mounted.
  const std::string usb = "/sys/devices/pci0000:00/0000:00:14.0/usb2/2-1";
  const std::string sdb = usb + "/2-1:1.0/host5/target5:0:0/5:0:0:0/block/sdb";
  r.put(usb + "/idVendor", "0781");
  r.put(usb + "/speed", "5000");
  r.link("/sys/block/sdb", sdb);
  r.put(sdb + "/dev", "8:16");
  r.put(sdb + "/size", "60063744");
  r.put(sdb + "/removable", "1");
  r.put(sdb + "/sdb1/partition", "1");
  r.put(sdb + "/sdb1/dev", "8:17");
  r.put(sdb + "/sdb1/size", "60061696");
  r.put("/run/udev/data/b8:16", "E:ID_VENDOR=SanDisk\nE:ID_MODEL=Ultra");
  r.put("/run/udev/data/b8:17", "E:ID_FS_TYPE=exfat\nE:ID_FS_LABEL=STICK");

  // Not drives.
  r.put("/sys/block/zram0/size", "100");
  r.put("/sys/block/loop0/size", "100");

  r.put("/proc/self/mounts",
        "/dev/mapper/luks-0627fb12 / btrfs rw,subvol=/@ 0 0\n"
        "/dev/mapper/luks-0627fb12 /home btrfs rw,subvol=/@home 0 0\n"
        "/dev/nvme0n1p1 /boot vfat rw 0 0\n"
        "/dev/sdb1 /run/media/me/STICK exfat ro,nosuid 0 0\n"
        "//nas/share /mnt/nas cifs rw 0 0\n");
  r.put("/proc/swaps", "Filename\tType\tSize\tUsed\tPriority\n/dev/zram0 partition 100 0 100\n");

  const SysFs fs(r.root());
  const auto drives = readDrives(fs);
  CHECK_EQ(drives.size(), size_t(3));

  const Drive& n = drives[0];
  CHECK_EQ(n.name, std::string("nvme0n1"));
  CHECK_EQ(n.transport, std::string("NVMe"));
  CHECK_EQ(n.model, std::string("CT500P2SSD8"));
  CHECK_EQ(n.serial, std::string("2107E4F99DE4"));
  CHECK_EQ(n.firmware, std::string("P2CR012"));
  CHECK_EQ(n.controller, std::string("nvme0"));
  CHECK_EQ(n.size, uint64_t(976773168) * 512);
  CHECK_EQ(n.scheduler, std::string("none"));
  CHECK_EQ(n.partTable, std::string("gpt"));
  CHECK_EQ(n.pci.slot, std::string("0000:01:00.0"));
  CHECK_NEAR(n.linkNow.gts, 8.0, 0.01);
  CHECK_EQ(n.linkMax.width, 4);
  CHECK_NEAR(readDriveTemperature(fs, n), 38.85, 0.001);
  CHECK_EQ(n.volumes.size(), size_t(2));
  CHECK_EQ(n.volumes[0].partName, std::string("EFI system partition"));
  CHECK_EQ(n.volumes[0].fsVersion, std::string("FAT32"));
  CHECK_EQ(n.volumes[0].start, uint64_t(2048) * 512);
  CHECK_EQ(n.volumes[0].mountpoints.size(), size_t(1));
  const Volume& luks = n.volumes[1];
  CHECK_EQ(luks.fsType, std::string("crypto_LUKS"));
  CHECK(luks.mountpoints.empty());
  CHECK_EQ(luks.children.size(), size_t(1));
  CHECK_EQ(luks.children[0].layer, std::string("crypt"));
  CHECK_EQ(luks.children[0].mapper, std::string("luks-0627fb12"));
  CHECK_EQ(luks.children[0].fsLabel, std::string("arch"));
  CHECK_EQ(luks.children[0].mountpoints.size(), size_t(2));
  CHECK_EQ(luks.children[0].mountpoints[0], std::string("/"));

  const Drive& s = drives[1];
  CHECK_EQ(s.name, std::string("sda"));
  CHECK_EQ(s.transport, std::string("SATA"));
  CHECK(s.vendor.empty());  // "ATA" is no vendor
  CHECK(s.rotational);
  CHECK_EQ(s.rpm, 5400);
  CHECK_EQ(s.sataSpeed, std::string("6.0 Gbps"));
  CHECK_EQ(s.firmware, std::string("82.00A82"));
  CHECK_EQ(s.scheduler, std::string("bfq"));
  CHECK_NEAR(readDriveTemperature(fs, s), 33, 0.001);
  CHECK_EQ(s.volumes.size(), size_t(1));  // the whole-disk file system
  CHECK_EQ(s.volumes[0].number, 0);
  CHECK_EQ(s.volumes[0].fsLabel, std::string("Backup disk"));

  const Drive& u = drives[2];
  CHECK_EQ(u.transport, std::string("USB"));
  CHECK_EQ(u.vendor, std::string("SanDisk"));
  CHECK_EQ(u.model, std::string("Ultra"));
  CHECK_EQ(u.usbSpeedMbps, 5000);
  CHECK(u.removable);
  CHECK(u.volumes[0].readOnly);

  const auto mounted = mountedFilesystems(drives);
  CHECK_EQ(mounted.size(), size_t(3));  // /boot, / (with /home), the stick
  CHECK_EQ(mounted[0].mountpoints[0], std::string("/boot"));
  CHECK_EQ(mounted[1].volume, std::string("dm-0"));
  CHECK_EQ(mounted[1].mountpoints.size(), size_t(2));
  CHECK_EQ(mounted[2].drive, size_t(2));

  // statvfs works on any directory: the fake root itself.
  const auto usage = readFsUsage(fs, "/");
  CHECK(usage.has_value());
  CHECK(usage->total > 0);
  CHECK(usage->usedFraction() >= 0 && usage->usedFraction() <= 1);
  CHECK(!readFsUsage(fs, "/no/such/dir").has_value());
}

// An NVMe drive that may have several controllers: the kernel lists each path
// too, hidden, and the drive hangs off its subsystem, not off a controller.
TEST(storage_nvme_with_several_paths) {
  test::FakeRoot r;
  const std::string pci = "/sys/devices/pci0000:00/0000:00:1d.0/0000:03:00.0";
  const std::string ctrl = pci + "/nvme/nvme1";
  const std::string subsystem = "/sys/devices/virtual/nvme-subsystem/nvme-subsys1";
  r.put(pci + "/vendor", "0x144d");
  r.put(pci + "/device", "0xa80a");
  r.put(pci + "/class", "0x010802");
  r.put(ctrl + "/model", "SAMSUNG MZVL21T0HCLR   ");
  r.put(ctrl + "/serial", "S64ANS0T123456");
  r.put(ctrl + "/firmware_rev", "GXA7601Q");
  r.link(ctrl + "/device", pci);
  r.put(ctrl + "/hwmon2/temp1_input", "41850");
  r.link("/sys/class/nvme/nvme1", ctrl);
  r.link(subsystem + "/nvme1", ctrl);
  r.put(subsystem + "/nvme1n1/size", "2000409264");
  r.put(subsystem + "/nvme1n1/hidden", "0");
  r.link(subsystem + "/nvme1n1/device", subsystem);
  r.link("/sys/block/nvme1n1", subsystem + "/nvme1n1");
  r.put(ctrl + "/nvme1c1n1/size", "2000409264");
  r.put(ctrl + "/nvme1c1n1/hidden", "1");
  r.link(ctrl + "/nvme1c1n1/device", ctrl);
  r.link("/sys/block/nvme1c1n1", ctrl + "/nvme1c1n1");

  const SysFs fs(r.root());
  const auto drives = readDrives(fs);
  CHECK_EQ(drives.size(), size_t(1));
  CHECK_EQ(drives[0].name, std::string("nvme1n1"));
  CHECK_EQ(drives[0].controller, std::string("nvme1"));
  CHECK_EQ(drives[0].serial, std::string("S64ANS0T123456"));
  CHECK_EQ(drives[0].model, std::string("SAMSUNG MZVL21T0HCLR"));
  CHECK_EQ(drives[0].pci.slot, std::string("0000:03:00.0"));
  CHECK_NEAR(readDriveTemperature(fs, drives[0]), 41.85, 1e-9);
}

// A virtual machine's: the kernel gives the number of who made it, no name.
TEST(storage_virtual_drive) {
  test::FakeRoot r;
  const std::string device = "/sys/devices/pci0000:00/0000:00:07.0/virtio4";
  r.put(device + "/vendor", "0x1af4");
  r.put(device + "/device", "0x0002");
  r.put(device + "/block/vda/size", "524288000");
  r.link(device + "/block/vda/device", device);
  r.link("/sys/block/vda", device + "/block/vda");
  const auto drives = readDrives(SysFs(r.root()));
  CHECK_EQ(drives.size(), size_t(1));
  CHECK_EQ(drives[0].name, std::string("vda"));
  CHECK_EQ(drives[0].vendor, std::string());
  CHECK_EQ(drives[0].model, std::string());
}

// The lists are read again when something is plugged in: the same must read as
// the same, or the pages would be built again for nothing.
TEST(storage_same_drives) {
  test::FakeRoot r;
  r.put("/sys/block/sda/size", "1000215216");
  r.put("/sys/block/sda/device/model", "Samsung SSD 860");
  r.put("/sys/block/sdb/size", "60063744");
  r.put("/sys/block/sdb/dev", "8:16");
  r.put("/sys/block/sdb/device/model", "Ultra");
  r.put("/sys/block/sdb/sdb1/partition", "1");
  r.put("/sys/block/sdb/sdb1/dev", "8:17");
  r.put("/sys/block/sdb/sdb1/size", "60061696");
  const SysFs fs(r.root());
  const auto before = readDrives(fs);
  CHECK_EQ(before.size(), size_t(2));
  CHECK(sameDrives(before, readDrives(fs)));
  CHECK(!sameDrives(before, {before[0]}));
  CHECK(!sameDrives(before, {before[1], before[0]}));

  auto after = before;
  after[0].linkNow.gts = 2.5;  // it slows down at rest
  CHECK(sameDrives(before, after));
  after[1].volumes[0].mountpoints = {"/run/media/me/STICK"};
  CHECK(!sameDrives(before, after));

  // udev had not finished: the label comes a moment later.
  r.put("/run/udev/data/b8:17", "E:ID_FS_TYPE=vfat\nE:ID_FS_LABEL=STICK");
  CHECK(!sameDrives(before, readDrives(fs)));
  CHECK_EQ(driveIdentity(before[1]), driveIdentity(readDrives(fs)[1]));
  // Another stick in its place, with its name.
  r.put("/sys/block/sdb/device/model", "Cruzer");
  CHECK(driveIdentity(before[1]) != driveIdentity(readDrives(fs)[1]));
  CHECK(driveIdentity(before[0]) != driveIdentity(before[1]));

  // What is inside an unlocked volume counts too.
  auto deep = before;
  deep[1].volumes[0].children.push_back(Volume());
  auto deeper = deep;
  CHECK(sameDrives(deep, deeper));
  deeper[1].volumes[0].children[0].fsLabel = "home";
  CHECK(!sameDrives(deep, deeper));
}

TEST(storage_mount_points_now) {
  test::FakeRoot r;
  r.put("/proc/self/mounts", "/dev/sda1 / ext4 rw 0 0\n/dev/sdb1 /run/media/disk\\040one vfat rw 0 0\n");
  const auto mounted = mountPoints(SysFs(r.root()));
  CHECK_EQ(mounted.size(), size_t(2));
  CHECK_EQ(mounted.count("/run/media/disk one"), size_t(1));
}

TEST(smart_nvme_health) {
  std::vector<uint8_t> p(512, 0);
  p[0] = 0;
  putLe(p, 1, 312, 2);  // 38.85 °C
  p[3] = 100;
  p[4] = 10;
  p[5] = 7;
  putLe(p, 32, 51234567, 8);  // data units read
  putLe(p, 48, 98765432, 8);  // written: 50.57 TB
  putLe(p, 112, 1532, 8);     // power cycles
  putLe(p, 128, 12345, 8);    // hours
  putLe(p, 144, 87, 8);       // unsafe shutdowns
  putLe(p, 200, 312, 2);      // sensor 1
  putLe(p, 202, 330, 2);      // sensor 2
  auto h = parseNvmeHealth(p);
  CHECK(h.has_value());
  CHECK_NEAR(h->temperature, 38.85, 0.001);
  CHECK_EQ(h->percentUsed, 7);
  CHECK_NEAR(h->bytesWritten(), 98765432.0 * 512000, 1);
  CHECK_EQ(h->sensors.size(), size_t(2));
  CHECK_NEAR(h->sensors[1], 56.85, 0.001);
  auto d = summarize(*h);
  CHECK(d.level == DriveHealth::Level::Good);
  CHECK(d.reasons.empty());
  CHECK_NEAR(d.wearPercent, 7, 0.001);
  CHECK_NEAR(d.powerOnHours, 12345, 0.001);
  CHECK_NEAR(d.unsafeShutdowns, 87, 0.001);

  p[0] = 0x02;          // temperature warning
  putLe(p, 160, 3, 8);  // media errors
  d = summarize(*parseNvmeHealth(p));
  CHECK(d.level == DriveHealth::Level::Warning);
  CHECK_EQ(d.reasons.size(), size_t(2));
  p[0] = 0x01 | 0x08;  // spare below threshold, read-only
  d = summarize(*parseNvmeHealth(p));
  CHECK(d.level == DriveHealth::Level::Bad);
  CHECK_EQ(d.reasons[0], std::string("spare low"));
  p[0] = 0x20;  // the persistent memory region
  putLe(p, 160, 0, 8);
  d = summarize(*parseNvmeHealth(p));
  CHECK(d.level == DriveHealth::Level::Warning);
  CHECK_EQ(d.reasons.size(), size_t(1));
  CHECK(!parseNvmeHealth(std::vector<uint8_t>(100, 0)).has_value());

  // The helper protocol carries the page as hex.
  const auto back = fromHex(toHex(p));
  CHECK(back.has_value() && *back == p);
  CHECK(!fromHex("abc").has_value());
  CHECK(!fromHex("zz").has_value());
}

TEST(smart_ata_attributes) {
  std::vector<uint8_t> d(512, 0), t(512, 0);
  d[0] = 0x10;
  putAttribute(d, 0, 5, 0x33, 100, 100, 0);             // reallocated
  putAttribute(d, 1, 9, 0x32, 85, 85, 0x0012000032C8);  // 13000 hours, minutes above
  putAttribute(d, 2, 12, 0x32, 99, 99, 1532);
  putAttribute(d, 3, 194, 0x22, 64, 45, 0x002d0014001f);  // 31 °C (min 20, max 45)
  putAttribute(d, 4, 197, 0x32, 200, 200, 0);
  putAttribute(d, 5, 202, 0x30, 94, 94, 6);  // 94 % life left
  putThreshold(t, 0, 5, 10);
  putThreshold(t, 1, 9, 0);
  putThreshold(t, 2, 12, 0);
  putThreshold(t, 3, 194, 0);
  putThreshold(t, 4, 197, 0);
  putThreshold(t, 5, 202, 1);
  fixChecksum(d);

  auto s = parseAtaSmart(d, t);
  CHECK(s.has_value());
  CHECK(s->checksumOk);
  CHECK_EQ(s->attributes.size(), size_t(6));
  CHECK_EQ(s->attributes[0].threshold, 10);
  CHECK(s->attributes[0].prefail());
  CHECK_EQ(ataRawValue(s->attributes[1]), uint64_t(13000));
  CHECK_EQ(ataRawValue(s->attributes[3]), uint64_t(31));
  CHECK_EQ(ataAttributeName(197), std::string("Pending sectors"));
  CHECK(ataAttributeName(16).empty());

  auto h = summarize(*s, true);
  CHECK(h.level == DriveHealth::Level::Good);
  CHECK_NEAR(h.powerOnHours, 13000, 0.001);
  CHECK_NEAR(h.temperature, 31, 0.001);
  CHECK_NEAR(h.powerCycles, 1532, 0.001);
  CHECK_NEAR(h.wearPercent, 6, 0.001);
  CHECK(std::isnan(summarize(*s, false).wearPercent));  // a disk has no flash to wear

  // A pending sector is a warning; a pre-fail attribute under its threshold is bad.
  putAttribute(d, 4, 197, 0x32, 200, 200, 8);
  fixChecksum(d);
  h = summarize(*parseAtaSmart(d, t), true);
  CHECK(h.level == DriveHealth::Level::Warning);
  CHECK_EQ(h.reasons[0], std::string("pending sectors"));
  putAttribute(d, 0, 5, 0x33, 9, 9, 2000);
  fixChecksum(d);
  h = summarize(*parseAtaSmart(d, t), true);
  CHECK(h.level == DriveHealth::Level::Bad);
  CHECK_EQ(h.reasons[0], std::string("failing attribute"));

  // CHECK POWER MODE's answer, in both sense formats.
  std::vector<uint8_t> desc = {0x72, 0x01, 0x00, 0x1d, 0, 0, 0, 14, 0x09, 12, 0, 0, 0, 0xff, 0, 0, 0, 0, 0, 0, 0x50, 0};
  CHECK(ataSenseCount(desc) == 0xff);
  desc[13] = 0x00;
  CHECK(ataSenseCount(desc) == 0);
  const std::vector<uint8_t> fixed = {0x70, 0, 0x01, 0x00, 0x50, 0x40, 0x80, 10};
  CHECK(ataSenseCount(fixed) == 0x80);
  CHECK(!ataSenseCount({0x72, 0, 0, 0, 0, 0, 0, 0}).has_value());
  CHECK(!ataSenseCount({}).has_value());

  // No thresholds sector: the attributes still decode.
  CHECK(parseAtaSmart(d, {}).has_value());
  d[100] ^= 0xff;
  CHECK(!parseAtaSmart(d, t)->checksumOk);
  CHECK(!parseAtaSmart(std::vector<uint8_t>(512, 0), t).has_value());
}

TEST(storage_volume_over_two_drives_is_repeated) {
  Volume array;
  array.name = "md0";
  array.fsType = "ext4";
  array.mountpoints = {"/data"};
  std::vector<Drive> drives(2);
  for (size_t i = 0; i < 2; i++) {
    Volume part;
    part.name = i == 0 ? "sda1" : "sdb1";
    part.children = {array};
    drives[i].volumes = {part};
  }
  const auto mounted = mountedFilesystems(drives);
  CHECK_EQ(mounted.size(), size_t(2));  // each drive lists it
  CHECK(!mounted[0].repeated);
  CHECK(mounted[1].repeated);
}
