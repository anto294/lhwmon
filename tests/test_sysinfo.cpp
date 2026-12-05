#include "SystemInfo.h"
#include "TestSupport.h"

using namespace lhw;

TEST(os_release_parsing) {
  auto kv = parseOsReleaseText(
      "# c\nNAME=\"Ubuntu\"\nVERSION_ID='24.04'\nPRETTY_NAME=\"Ubuntu \\\"Noble\\\"\"\nBAD\n=x\nID=ubuntu\n");
  CHECK_EQ(kv["NAME"], std::string("Ubuntu"));
  CHECK_EQ(kv["VERSION_ID"], std::string("24.04"));
  CHECK_EQ(kv["PRETTY_NAME"], std::string("Ubuntu \"Noble\""));
  CHECK_EQ(kv["ID"], std::string("ubuntu"));
  CHECK_EQ(kv.size(), size_t(4));
}

TEST(os_release_fallback_paths) {
  test::FakeRoot r;
  CHECK_EQ(readOsRelease(SysFs(r.root())).prettyName, std::string("Linux"));
  r.put("/usr/lib/os-release", "NAME=Fedora Linux\nVERSION=\"41 (Workstation)\"");
  CHECK_EQ(readOsRelease(SysFs(r.root())).prettyName, std::string("Fedora Linux 41 (Workstation)"));
}

TEST(dmi_and_placeholders) {
  test::FakeRoot r;
  r.put("/sys/class/dmi/id/board_vendor", "ASUSTeK COMPUTER INC.");
  r.put("/sys/class/dmi/id/board_name", "ROG STRIX B550-F GAMING");
  r.put("/sys/class/dmi/id/product_name", "System Product Name");
  r.put("/sys/class/dmi/id/chassis_type", "3");
  DmiInfo d = readDmi(SysFs(r.root()));
  CHECK_EQ(d.boardName, std::string("ROG STRIX B550-F GAMING"));
  CHECK(isPlaceholder(d.productName));
  CHECK(!isPlaceholder(d.boardName));
  CHECK(isPlaceholder("To Be Filled By O.E.M."));
  CHECK(isPlaceholder("  "));
  CHECK(isPlaceholder("Rev X.0x"));
  CHECK(isPlaceholder("Rev 1.xx"));
  CHECK(!isPlaceholder("Rev 1.02"));
  CHECK_EQ(std::string(chassisTypeName(d.chassisType)), std::string("Desktop"));
  CHECK_EQ(std::string(chassisTypeName(999)), std::string(""));
}

TEST(cpuinfo_x86_topology) {
  std::string text;
  for (int p = 0; p < 4; p++) {
    text += "processor\t: " + std::to_string(p) +
            "\nvendor_id\t: AuthenticAMD\ncpu family\t: 25\nmodel\t\t: 33\n"
            "model name\t: AMD Ryzen 5 5600X 6-Core Processor\nstepping\t: 0\nmicrocode\t: 0xa201205\n"
            "physical id\t: 0\ncore id\t\t: " +
            std::to_string(p % 2) + "\nflags\t\t: fpu sse sse2 avx2\n\n";
  }
  CpuInfo c = parseCpuInfoText(text);
  CHECK_EQ(c.model, std::string("AMD Ryzen 5 5600X 6-Core Processor"));
  CHECK_EQ(c.family, 25);
  CHECK_EQ(c.modelNumber, 33);
  CHECK_EQ(c.threads, 4);
  CHECK_EQ(c.cores, 2);
  CHECK_EQ(c.packages, 1);
  CHECK_EQ(c.flags.size(), size_t(4));
  CHECK_EQ(cpuVendorName(c.vendor), std::string("AMD"));
}

TEST(cpuinfo_arm_without_model_name) {
  CpuInfo c = parseCpuInfoText(
      "processor : 0\nBogoMIPS : 108.00\nFeatures : fp asimd\nCPU implementer : 0x41\n\n"
      "processor : 1\nCPU implementer : 0x41\n\nHardware : BCM2835\nModel : Raspberry Pi 4 Model B Rev 1.4\n");
  CHECK_EQ(c.threads, 2);
  CHECK_EQ(c.cores, 2);
  CHECK_EQ(c.model, std::string("Raspberry Pi 4 Model B Rev 1.4"));
  CHECK_EQ(c.flags.size(), size_t(2));
}

TEST(cpu_sysfs_topology_and_caches) {
  test::FakeRoot r;
  r.put("/proc/cpuinfo", "processor : 0\nmodel name : X\n");
  for (int cpu = 0; cpu < 4; cpu++) {
    const std::string b = "/sys/devices/system/cpu/cpu" + std::to_string(cpu);
    r.put(b + "/topology/physical_package_id", "0");
    r.put(b + "/topology/core_id", std::to_string(cpu / 2));
    r.put(b + "/cache/index0/level", "1");
    r.put(b + "/cache/index0/type", "Data");
    r.put(b + "/cache/index0/size", "32K");
    r.put(b + "/cache/index0/shared_cpu_list", cpu < 2 ? "0-1" : "2-3");
    r.put(b + "/cache/index3/level", "3");
    r.put(b + "/cache/index3/type", "Unified");
    r.put(b + "/cache/index3/size", "32768K");
    r.put(b + "/cache/index3/shared_cpu_list", "0-3");
  }
  r.put("/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq", "4650000");
  CpuInfo c = readCpuInfo(SysFs(r.root()));
  CHECK_EQ(c.threads, 4);
  CHECK_EQ(c.cores, 2);
  CHECK_NEAR(c.maxMhz, 4650.0, 1e-9);
  CHECK_EQ(c.caches.size(), size_t(2));
  CHECK_EQ(c.caches[0].sizeBytes, uint64_t(32 * 1024));
  CHECK_EQ(c.caches[0].instances, 2);
  CHECK_EQ(c.caches[1].sizeBytes, uint64_t(32) * 1024 * 1024);
  CHECK_EQ(c.caches[1].instances, 1);
}
