#include <cerrno>
#include <clocale>
#include <cmath>

#include "Devices.h"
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
  r.put("/sys/zero", "010");
  r.put("/sys/nine", "09");
  r.put("/sys/empty", "", false);
  SysFs fs(r.root());
  CHECK_EQ(fs.readText("/sys/a").value(), std::string("hello"));
  CHECK_EQ(fs.readInt("/sys/n").value(), 42);
  CHECK_EQ(fs.readInt("/sys/neg").value(), -59000);
  CHECK_EQ(fs.readInt("/sys/hex").value(), 0x1002);
  CHECK(!fs.readInt("/sys/bad"));
  CHECK_EQ(fs.readInt("/sys/zero").value(), 10);  // decimal, not octal
  CHECK_EQ(fs.readInt("/sys/nine").value(), 9);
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

TEST(format_compact_fits_a_tray_icon) {
  CHECK_EQ(lhw::formatCompact(45.4, 3), std::string("45"));
  CHECK_EQ(lhw::formatCompact(45.6, 3), std::string("46"));
  CHECK_EQ(lhw::formatCompact(3.46, 3), std::string("3.5"));
  CHECK_EQ(lhw::formatCompact(3.46, 3, ','), std::string("3,5"));
  CHECK_EQ(lhw::formatCompact(3.0, 3), std::string("3"));
  CHECK_EQ(lhw::formatCompact(9.97, 3), std::string("10"));
  CHECK_EQ(lhw::formatCompact(100, 3), std::string("100"));
  CHECK_EQ(lhw::formatCompact(1234, 3), std::string("1k"));
  CHECK_EQ(lhw::formatCompact(1234, 4), std::string("1234"));
  CHECK_EQ(lhw::formatCompact(12345, 4), std::string("12k"));
  CHECK_EQ(lhw::formatCompact(1500, 3), std::string("2k"));
  CHECK_EQ(lhw::formatCompact(1500000, 4), std::string("1.5M"));
  CHECK_EQ(lhw::formatCompact(-5.2, 3), std::string("-5"));
  CHECK_EQ(lhw::formatCompact(-0.02, 3), std::string("0"));
  CHECK_EQ(lhw::formatCompact(0.04, 3), std::string("0"));
  CHECK_EQ(lhw::formatCompact(std::nan(""), 3), std::string("-"));
  CHECK_EQ(lhw::formatCompact(1e18, 4), std::string("1000000T"));  // the shortest it has
}

TEST(parse_double_ignores_locale) {
  // Qt sets LC_NUMERIC from the environment; a comma locale must not turn
  // "2.5" into 2. Checked under one when the system has it.
  const char* comma[] = {"it_IT.UTF-8", "de_DE.UTF-8", "fr_FR.UTF-8", "it_IT.utf8", "de_DE.utf8"};
  bool switched = false;
  for (const char* l : comma) {
    if (std::setlocale(LC_NUMERIC, l)) {
      switched = true;
      break;
    }
  }
  const char* end = nullptr;
  const char* text = " 2.5 GT/s PCIe";
  CHECK_NEAR(lhw::parseDouble(text, &end), 2.5, 1e-12);
  CHECK(*end == ' ');
  CHECK_NEAR(lhw::parseDouble("1.5"), 1.5, 1e-12);
  CHECK_NEAR(lhw::parseDouble("-55."), -55, 1e-12);
  CHECK_NEAR(lhw::parseDouble("2581Mhz"), 2581, 1e-12);
  const char* none = "abc";
  CHECK_NEAR(lhw::parseDouble(none, &end), 0, 0);
  CHECK(end == none);
  CHECK_NEAR(lhw::parseLinkSpeed("2.5 GT/s PCIe"), 2.5, 1e-12);
  if (switched) std::setlocale(LC_NUMERIC, "C");
}

// Inside a Flatpak, /etc, /usr and /lib are the runtime's: the host's copies
// under /run/host win when they exist, everything else reads as usual.
TEST(sysfs_flatpak_reads_host_paths) {
  test::FakeRoot r;
  r.put("/etc/os-release", "NAME=\"KDE Runtime\"");
  r.put("/run/host/os-release", "NAME=\"Arch Linux\"");
  r.put("/usr/share/hwdata/pci.ids", "runtime");
  r.put("/run/host/usr/share/hwdata/pci.ids", "host");
  r.put("/usr/share/only-in-runtime", "runtime");
  r.put("/lib/modules/6.1/modules.dep", "runtime");
  r.put("/run/host/lib/modules/7.3/modules.dep", "host");
  r.put("/sys/class/hwmon/hwmon0/name", "k10temp");

  SysFs plain(r.root());
  CHECK(!plain.sandboxed());
  CHECK_EQ(plain.readText("/etc/os-release").value(), std::string("NAME=\"KDE Runtime\""));

  SysFs fs(r.root());
  fs.setHostRoot("/run/host");
  CHECK(fs.sandboxed());
  CHECK_EQ(fs.readText("/etc/os-release").value(), std::string("NAME=\"Arch Linux\""));
  CHECK_EQ(fs.readText("/usr/share/hwdata/pci.ids").value(), std::string("host"));
  CHECK_EQ(fs.readText("/usr/share/only-in-runtime").value(), std::string("runtime"));
  CHECK_EQ(fs.list("/lib/modules").size(), size_t(1));
  CHECK_EQ(fs.list("/lib/modules")[0], std::string("7.3"));
  CHECK_EQ(fs.readText("/sys/class/hwmon/hwmon0/name").value(), std::string("k10temp"));
}

TEST(errno_text_is_the_message) {
  CHECK(!lhw::errnoText(ENOENT).empty());
  CHECK(lhw::errnoText(ENOENT) != lhw::errnoText(EACCES));
  CHECK(!lhw::errnoText(99999).empty());
}

TEST(valid_utf8_replaces_only_bad_bytes) {
  const std::string bad = "\xef\xbf\xbd";
  for (const char* good : {"", "plain", "\xc3\xa8", "\xe2\x82\xac", "\xf0\x9f\x94\x94", "\xed\x9f\xbf"})
    CHECK_EQ(lhw::validUtf8(good), std::string(good));
  CHECK_EQ(lhw::validUtf8("caf\xe9"), "caf" + bad);                     // Latin-1
  CHECK_EQ(lhw::validUtf8("\xe2\x82"), bad + bad);                      // cut short
  CHECK_EQ(lhw::validUtf8("\xc0\xaf"), bad + bad);                      // overlong
  CHECK_EQ(lhw::validUtf8("\xed\xa0\x80"), bad + bad + bad);            // surrogate
  CHECK_EQ(lhw::validUtf8("\xf4\x90\x80\x80"), bad + bad + bad + bad);  // past the last character
}
