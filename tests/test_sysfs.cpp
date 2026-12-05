#include "Format.h"
#include "SysFs.h"
#include "TestSupport.h"

using lhw::SysFs;

TEST(sysfs_reads_trimmed_text_and_ints) {
  test::FakeRoot r;
  r.put("/sys/a", "hello  \n\n", false);
  r.put("/sys/n", "42");
  r.put("/sys/neg", "-59000");
  r.put("/sys/hex", "0x1002");
  r.put("/sys/bad", "12abc");
  r.put("/sys/empty", "", false);
  SysFs fs(r.root());
  CHECK_EQ(fs.readText("/sys/a").value(), std::string("hello"));
  CHECK_EQ(fs.readInt("/sys/n").value(), 42);
  CHECK_EQ(fs.readInt("/sys/neg").value(), -59000);
  CHECK_EQ(fs.readInt("/sys/hex").value(), 0x1002);
  CHECK(!fs.readInt("/sys/bad"));
  CHECK(!fs.readInt("/sys/empty"));
  CHECK(!fs.readInt("/sys/missing"));
  CHECK(!fs.readText("/sys/missing"));
}

TEST(sysfs_bounded_read) {
  test::FakeRoot r;
  r.put("/big", std::string(10000, 'x'));
  SysFs fs(r.root());
  CHECK_EQ(fs.readText("/big", 100).value().size(), size_t(100));
}

TEST(sysfs_lists_naturally_sorted) {
  test::FakeRoot r;
  for (const char* n : {"hwmon10", "hwmon2", "hwmon1", "hwmon0"}) r.mkdir(std::string("/sys/class/hwmon/") + n);
  SysFs fs(r.root());
  auto l = fs.list("/sys/class/hwmon");
  CHECK_EQ(l.size(), size_t(4));
  CHECK_EQ(l[0], std::string("hwmon0"));
  CHECK_EQ(l[2], std::string("hwmon2"));
  CHECK_EQ(l[3], std::string("hwmon10"));
  CHECK(fs.list("/nope").empty());
}

TEST(sysfs_nested_relative_links_resolve) {
  // /sys/class/hwmon/hwmon0 -> ../../devices/x/hwmon/hwmon0, then
  // hwmon0/device -> ../../nvme0 (relative to the *real* dir).
  test::FakeRoot r;
  r.mkdir("/sys/devices/pci/nvme/nvme0/hwmon/hwmon0");
  r.link("/sys/devices/pci/nvme/nvme0/hwmon/hwmon0/device", "../../../nvme0");
  r.link("/sys/class/hwmon/hwmon0", "../../devices/pci/nvme/nvme0/hwmon/hwmon0");
  SysFs fs(r.root());
  CHECK_EQ(fs.linkTarget("/sys/class/hwmon/hwmon0/device"), std::string("/sys/devices/pci/nvme/nvme0"));
  CHECK_EQ(fs.linkName("/sys/class/hwmon/hwmon0/device"), std::string("nvme0"));
  CHECK_EQ(fs.linkTarget("/sys/class/hwmon/missing"), std::string());
}

TEST(natural_less_orders_digit_runs) {
  CHECK(lhw::naturalLess("cpu2", "cpu10"));
  CHECK(!lhw::naturalLess("cpu10", "cpu2"));
  CHECK(lhw::naturalLess("in9", "in10"));
  CHECK(lhw::naturalLess("a", "b"));
  CHECK(!lhw::naturalLess("x", "x"));
  CHECK(lhw::naturalLess("temp1", "temp1_label"));
  CHECK(lhw::naturalLess("x99999999999999999999998", "x99999999999999999999999"));  // no overflow
}

TEST(format_helpers) {
  CHECK_EQ(lhw::formatBytes(512), std::string("512 B"));
  CHECK_EQ(lhw::formatBytes(16ULL * 1024 * 1024 * 1024), std::string("16.0 GiB"));
  CHECK_EQ(lhw::formatBytesDecimal(500107862016ULL), std::string("500.1 GB"));
  CHECK_EQ(lhw::formatDuration(3 * 86400 + 4 * 3600 + 12 * 60), std::string("3d 4h 12m"));
  CHECK_EQ(lhw::formatDuration(750), std::string("12m 30s"));
  CHECK_EQ(lhw::formatDuration(-5), std::string("0m 00s"));
}
