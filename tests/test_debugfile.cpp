#include <algorithm>
#include <numeric>

#include "DebugFile.h"
#include "Edid.h"
#include "Hwmon.h"
#include "Memory.h"
#include "SystemInfo.h"
#include "TestSupport.h"

using namespace lhw;
using namespace lhw::debugfile;

namespace {

const DebugEntry* find(const DebugFile& f, const std::string& path) {
  for (const auto& e : f.entries)
    if (e.path == path) return &e;
  return nullptr;
}

unsigned sum(const std::vector<uint8_t>& b, size_t block) {
  const auto from = b.begin() + static_cast<std::ptrdiff_t>(block * 128);
  return std::accumulate(from, from + 128, 0U) % 256U;
}

// An EDID with a serial number, a serial string, a name, then a CTA-861
// and a DisplayID extension.
std::vector<uint8_t> edid() {
  std::vector<uint8_t> b(384, 0);
  std::fill(b.begin() + 1, b.begin() + 7, uint8_t{0xFF});
  b[8] = 0x1E, b[9] = 0x6D, b[10] = 0x5B, b[11] = 0x55;
  b[12] = 0x74, b[13] = 0x68, b[14] = 0x07, b[15] = 0x03;
  b[16] = 3, b[17] = 31, b[18] = 1, b[19] = 4, b[20] = 0x80, b[21] = 48, b[22] = 27;
  const auto text = [&b](size_t at, uint8_t tag, const std::string& s) {
    b[at + 3] = tag;
    std::copy(s.begin(), s.end(), b.begin() + static_cast<std::ptrdiff_t>(at + 5));
  };
  text(72, 0xFF, "SN12345678\n");
  text(90, 0xFC, "LG FULL HD\n");
  text(108, 0xFE, "OWNER NAME\n");
  b[126] = 2;
  b[128] = 0x70, b[140] = 0x55;
  b[256] = 0x02, b[257] = 3, b[258] = 4;
  for (const size_t block : {size_t{0}, size_t{1}, size_t{2}})
    b[block * 128 + 127] = static_cast<uint8_t>((256U - sum(b, block)) % 256U);
  return b;
}

// A machine full of things that must not get out.
void furnish(const test::FakeRoot& r) {
  r.put("/etc/os-release", "NAME=\"Arch Linux\"\nID=arch");
  r.put("/proc/sys/kernel/hostname", "secret-host");
  r.put("/proc/sys/kernel/osrelease", "7.3.6-arch1-1");
  r.put("/proc/version", "Linux version 7.3.6 (secret-user@secret-host)");
  r.put("/proc/cmdline",
        "BOOT_IMAGE=/vmlinuz root=UUID=0a1b2c3d-1111-2222-3333-444455556666 rw quiet ip=192.168.7.9 "
        "acpi_enforce_resources=lax cryptdevice=/dev/sda2:secret-volume amdgpu.ppfeaturemask=0xffffffff");
  r.put("/proc/cpuinfo", "processor\t: 0\nmodel name\t: AMD Ryzen 5 5600X\nSerial\t\t: 10000000secretserial");
  r.put("/proc/modules", "nct6775 45056 0 - Live 0xffffffffc0a51000\nk10temp 16384 0 - Live 0xffffffffc0b51000");
  r.put("/proc/interrupts",
        "           CPU0       CPU1\n  9:   5  0  IO-APIC  acpi\n 60:  1 1 secret-device\n"
        "MCE:          2          1   Machine check exceptions");
  r.put("/proc/self/mounts", "/dev/sda1 /home/secret-user ext4 rw 0 0");
  const std::string dmi = "/sys/devices/virtual/dmi/id";
  r.put(dmi + "/board_name", "B550-A PRO");
  r.put(dmi + "/board_serial", "secret-board");
  r.put(dmi + "/product_uuid", "secret-uuid");
  r.put(dmi + "/chassis_asset_tag", "secret-tag");
  r.link("/sys/class/dmi/id", dmi);

  const std::string chip = "/sys/devices/platform/nct6775.656";
  r.put(chip + "/hwmon/hwmon2/name", "nct6798");
  r.put(chip + "/hwmon/hwmon2/temp1_input", "41000");
  r.put(chip + "/hwmon/hwmon2/temp1_label", "SYSTIN");
  r.put(chip + "/hwmon/hwmon2/in0_input", "1024");
  r.put(chip + "/hwmon/hwmon2/pwm1", "128");
  r.put(chip + "/hwmon/hwmon2/uevent", "secret-uevent");
  r.link(chip + "/hwmon/hwmon2/device", chip);
  r.mkdir("/sys/bus/platform/drivers/nct6775");
  r.link(chip + "/driver", "/sys/bus/platform/drivers/nct6775");
  r.link("/sys/class/hwmon/hwmon2", chip + "/hwmon/hwmon2");

  const std::string pci = "/sys/devices/pci0000:00/0000:00:01.0";
  r.put(pci + "/vendor", "0x1002");
  r.put(pci + "/device", "0x73df");
  r.put(pci + "/class", "0x030000");
  r.put(pci + "/unique_id", "secret-unique");
  r.put(pci + "/current_link_speed", "16.0 GT/s PCIe");
  r.put(pci + "/power/runtime_status", "active");
  r.put(pci + "/gpu_od/fan_ctrl/fan_curve", "OD_FAN_CURVE:\n0: 0C 0%");
  r.put("/sys/module/amdgpu/parameters/ppfeaturemask", "0xfff7bfff");
  r.link("/sys/bus/pci/devices/0000:00:01.0", pci);
  r.mkdir(pci + "/drm/card1");
  r.link("/sys/class/drm/card1", pci + "/drm/card1");
  r.link(pci + "/drm/card1/device", pci);
  const auto screen = edid();
  r.put(pci + "/drm/card1/card1-DP-1/status", "connected");
  r.put(pci + "/drm/card1/card1-DP-1/edid", std::string(screen.begin(), screen.end()), false);
  r.link("/sys/class/drm/card1-DP-1", pci + "/drm/card1/card1-DP-1");

  const std::string usb = pci + "/usb1/1-1";
  r.put(usb + "/idVendor", "05ac");
  r.put(usb + "/idProduct", "12a8");
  r.put(usb + "/product", "secret-user's phone");
  r.put(usb + "/serial", "secret-usb");
  r.link("/sys/bus/usb/devices/1-1", usb);

  const std::string net = usb + "/net/enx0a1b2c3d4e5f";
  r.put(net + "/address", "0a:1b:2c:3d:4e:5f");
  r.put(net + "/operstate", "up");
  r.link(net + "/device", usb);
  r.link("/sys/class/net/enx0a1b2c3d4e5f", net);
  r.put("/sys/devices/virtual/net/secret-vpn/operstate", "up");
  r.link("/sys/class/net/secret-vpn", "/sys/devices/virtual/net/secret-vpn");

  const std::string disk = pci + "/nvme/nvme0";
  r.put(disk + "/model", "WD_BLACK SN770 1TB");
  r.put(disk + "/serial", "secret-disk");
  r.put(disk + "/subsysnqn", "secret-nqn");
  r.put(disk + "/nvme0n1/size", "1953525168");
  r.put(disk + "/nvme0n1/wwid", "secret-wwid");
  r.put(disk + "/nvme0n1/nvme0n1p1/partition", "1");
  r.put(disk + "/nvme0n1/nvme0n1p1/uevent", "PARTNAME=secret-partition");
  r.link(disk + "/nvme0n1/device", disk);
  r.link("/sys/class/nvme/nvme0", disk);
  r.link("/sys/block/nvme0n1", disk + "/nvme0n1");
  r.put("/sys/devices/virtual/block/dm-0/dm/name", "secret-lvm");
  r.link("/sys/block/dm-0", "/sys/devices/virtual/block/dm-0");

  const std::string pad =
      "/sys/devices/virtual/misc/uhid/0005:054C:0CE6.0003/power_supply/pad-battery-0a:1b:2c:3d:4e:5f";
  r.put(pad + "/type", "Battery");
  r.put(pad + "/scope", "Device");
  r.put(pad + "/capacity", "80");
  r.put(pad + "/model_name", "secret-user's headset");
  r.put(pad + "/serial_number", "secret-pad");
  r.link("/sys/class/power_supply/pad-battery-0a:1b:2c:3d:4e:5f", pad);
}

}  // namespace

TEST(debugfile_holds_the_hardware_and_no_secrets) {
  test::FakeRoot r;
  furnish(r);
  const std::string text = formatDebugFile(collectDebugFile(SysFs(r.root())), "1.2.3");
  CHECK(text.find("secret") == std::string::npos);
  for (const char* id : {"0a:1b:2c:3d:4e:5f", "0a1b2c3d", "192.168", "SN12345678", "OWNER NAME", "ffffffffc0"})
    CHECK(text.find(id) == std::string::npos);
  for (const char* useful :
       {"lhwmon 1.2.3", "B550-A PRO", "|SYSTIN", "|WD_BLACK SN770 1TB", "acpi_enforce_resources=lax",
        "amdgpu.ppfeaturemask=0xffffffff", "|0xfff7bfff", "|OD_FAN_CURVE:", "Machine check exceptions", "nct6775 45056",
        "AMD Ryzen 5 5600X", "|05ac"})
    CHECK(text.find(useful) != std::string::npos);
}

TEST(debugfile_stands_in_for_the_machine) {
  test::FakeRoot r;
  furnish(r);
  const SysFs original(r.root());
  std::string error;
  const auto parsed = parseDebugFile(formatDebugFile(collectDebugFile(original), "1"), &error);
  CHECK_EQ(error, std::string());
  CHECK(parsed.has_value());
  const test::FakeRoot copy;
  CHECK(unpackDebugFile(*parsed, copy.root(), &error));
  const SysFs fs(copy.root());

  const auto before = discoverHwmon(original), after = discoverHwmon(fs);
  CHECK_EQ(before.size(), after.size());
  CHECK_EQ(after[0].id, before[0].id);
  CHECK_EQ(after[0].devicePath, before[0].devicePath);
  CHECK_EQ(after[0].sensors.size(), before[0].sensors.size());
  for (size_t i = 0; i < after[0].sensors.size(); i++) {
    CHECK_EQ(after[0].sensors[i].label, before[0].sensors[i].label);
    CHECK_NEAR(readSensor(fs, after[0].sensors[i]).value_or(-1),
               readSensor(original, before[0].sensors[i]).value_or(-2), 1e-9);
  }
  CHECK_EQ(fs.linkName("/sys/class/hwmon/hwmon2/device/driver"), std::string("nct6775"));
  CHECK_EQ(readOsRelease(fs).prettyName, readOsRelease(original).prettyName);
  const auto monitors = readMonitors(fs);
  CHECK_EQ(monitors.size(), size_t(1));
  CHECK_EQ(monitors[0].edid.name, std::string("LG FULL HD"));
  // Collecting it again gives the same.
  CHECK_EQ(formatDebugFile(collectDebugFile(fs), "1").size(), formatDebugFile(*parsed, "1").size());
}

TEST(debugfile_leaves_a_sleeping_device_alone) {
  test::FakeRoot r;
  furnish(r);
  r.put("/sys/devices/pci0000:00/0000:00:01.0/power/runtime_status", "suspended");
  const DebugFile f = collectDebugFile(SysFs(r.root()));
  const std::string dev = "/sys/devices/pci0000:00/0000:00:01.0";
  CHECK(find(f, dev + "/vendor") != nullptr);
  CHECK(find(f, dev + "/power/runtime_status") != nullptr);
  CHECK(find(f, dev + "/current_link_speed") == nullptr);
}

TEST(debugfile_refuses_what_is_not_one) {
  CHECK(!pathAllowed(""));
  const std::string head = "lhwmon debug file 1\n";
  std::string error;
  CHECK(parseDebugFile(head, &error).has_value());
  CHECK(parseDebugFile(head + "text /proc/stat\r\n|cpu 1 2\r\n", &error)->entries[0].data == "cpu 1 2");
  for (const std::string& bad :
       {std::string(), std::string("hello\n"), head + "|x\n", head + "what /sys/a\n", head + "text\n", head + "text \n",
        head + "text /etc/passwd\n|x\n", head + "text /sys/../etc/passwd\n|x\n", head + "text sys/a\n",
        head + "text /sys/a/./b\n", head + "text /sys//a\n", head + "link /sys/a\n|/etc/passwd\n",
        head + "link /sys/a\n|/sys/../../home\n", head + "link /sys/a\n", head + "hex /sys/a\n|0g\n",
        head + "dir /sys/a\n|x\n", head + "text /home/user/.profile\n|x\n"}) {
    error.clear();
    CHECK(!parseDebugFile(bad, &error).has_value());
    CHECK(!error.empty());
  }
}

// Whatever a file says, nothing is written outside its folder.
TEST(debugfile_unpacks_inside_its_folder) {
  const test::FakeRoot r;
  r.put("/outside/kept", "kept");
  r.mkdir("/in");
  const std::string in = r.root() + "/in";
  std::string error;
  DebugFile f;
  f.entries.push_back({DebugEntry::Kind::Link, "/sys/a", "/sys/b"});
  f.entries.push_back({DebugEntry::Kind::Text, "/sys/a/x", "1"});  // a folder where the link would go
  f.entries.push_back({DebugEntry::Kind::Text, "/sys/c", "2"});
  f.entries.push_back({DebugEntry::Kind::Text, "/sys/c/d", "3"});  // a file in the place of a folder
  f.entries.push_back({DebugEntry::Kind::Link, "/sys/loop", "/sys/loop"});
  CHECK(unpackDebugFile(f, in, &error));
  CHECK_EQ(SysFs(in).readText("/sys/a/x").value_or(""), std::string("1"));
  f.entries = {{DebugEntry::Kind::Text, "/sys/../../outside/kept", "gone"}};
  CHECK(!unpackDebugFile(f, in, &error));
  f.entries = {{DebugEntry::Kind::Link, "/sys/out", "/../outside"}};
  CHECK(!unpackDebugFile(f, in, &error));
  CHECK_EQ(SysFs(r.root()).readText("/outside/kept").value_or(""), std::string("kept"));
  CHECK(!unpackDebugFile(f, r.root() + "/missing", &error));
}

TEST(debugfile_scrubs_text) {
  CHECK_EQ(scrub("a 0A:1b:2c:3d:4e:5f b"), std::string("a 00:00:00:00:00:00 b"));
  CHECK_EQ(scrub("/x/dev_0A_1B_2C_3D_4E_5F/y"), std::string("/x/dev_00:00:00:00:00:00/y"));
  CHECK_EQ(scrub("/sys/class/net/enx0a1b2c3d4e5f/speed"), std::string("/sys/class/net/enx000000000000/speed"));
  CHECK_EQ(scrub("root=UUID=0a1b2c3d-1111-2222-3333-444455556666"),
           std::string("root=UUID=00000000-0000-0000-0000-000000000000"));
  // What only looks like it stays: PCI and HID addresses, numbers.
  for (const char* same : {"/sys/devices/pci0000:00/0000:00:01.3/0000:02:00.2/0000:03:08.0", "0005:054C:0CE6.0003",
                           "  a\n\n\tb  \n", "12345678901234567890", ""})
    CHECK_EQ(scrub(same), std::string(same));
  CHECK(scrub(std::string(5000, 'a')).empty());
  CHECK_EQ(scrubCommandLine("root=/dev/sda1 quiet\tuser=me nvme_core.default_ps_max_latency_us=0"),
           std::string("quiet nvme_core.default_ps_max_latency_us=0"));
}

TEST(debugfile_scrubs_edid_and_spd) {
  const auto clean = scrubEdid(edid());
  CHECK_EQ(clean.size(), size_t(256));  // the DisplayID block went
  CHECK_EQ(clean[126], uint8_t{1});
  CHECK_EQ(sum(clean, 0), 0U);
  CHECK_EQ(sum(clean, 1), 0U);
  const auto e = decodeEdid(clean);
  CHECK(e.has_value());
  CHECK_EQ(e->name, std::string("LG FULL HD"));
  CHECK(scrubEdid({}).empty());
  CHECK(scrubEdid(std::vector<uint8_t>(128, 1)).empty());

  std::vector<uint8_t> ddr4(512, 0xAA);
  ddr4[2] = 0x0C;
  const auto spd = scrubSpd(ddr4);
  CHECK_EQ(spd.size(), size_t(512));
  CHECK_EQ(spd[321], uint8_t{0xAA});
  for (size_t i = 322; i < 329; i++) CHECK_EQ(spd[i], uint8_t{0});
  CHECK_EQ(spd[329], uint8_t{0xAA});  // the part number
  std::vector<uint8_t> ddr5(1024, 0xAA);
  ddr5[2] = 0x12;
  for (size_t i = 517; i < 521; i++) CHECK_EQ(scrubSpd(ddr5)[i], uint8_t{0});
  CHECK_EQ(scrubSpd(ddr5)[521], uint8_t{0xAA});
  CHECK(scrubSpd(std::vector<uint8_t>(512, 7)).empty());  // a kind not known

  // A USB device's capabilities: the number that is its own goes, the rest stays.
  const std::vector<uint8_t> bos = {5, 15, 32, 0, 2, 7, 16, 2, 30, 244, 0,  0,  20, 16, 4,  0,
                                    1, 2,  3,  4, 5, 6, 7,  8, 9,  10,  11, 12, 13, 14, 15, 16};
  auto anonymous = bos;
  std::fill(anonymous.begin() + 15, anonymous.end(), uint8_t{0});
  CHECK(scrubBos(bos) == anonymous);
  CHECK(scrubBos({}).empty());
  CHECK_EQ(scrubBos(std::vector<uint8_t>(bos.begin(), bos.begin() + 20)).size(), size_t(20));  // cut short
}
