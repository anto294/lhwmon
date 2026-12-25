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
  CHECK_EQ(c.model, std::string("Raspberry Pi 4 Model B Rev 1.4"));  // part unknown: falls back to the machine
  CHECK_EQ(c.machine, std::string("Raspberry Pi 4 Model B Rev 1.4"));
  CHECK_EQ(c.vendor, std::string("ARM"));
  CHECK_EQ(c.flags.size(), size_t(2));
}

TEST(cpuinfo_arm_core_names) {
  // Single core type (cloud Neoverse V2).
  std::string v2;
  for (int i = 0; i < 4; i++)
    v2 +=
        "processor : " + std::to_string(i) + "\nFeatures : fp asimd sve2\nCPU implementer : 0x41\nCPU part : 0xd4f\n\n";
  CpuInfo c = parseCpuInfoText(v2);
  CHECK_EQ(c.model, std::string("ARM Neoverse V2"));
  CHECK_EQ(c.vendor, std::string("ARM"));
  CHECK(c.machine.empty());

  // big.LITTLE: 4 x A55 + 4 x A76, board name kept separately.
  std::string bl;
  for (int i = 0; i < 8; i++)
    bl += "processor : " + std::to_string(i) + "\nCPU implementer : 0x41\nCPU part : " + (i < 4 ? "0xd05" : "0xd0b") +
          "\n\n";
  bl += "Model : Radxa ROCK 5B\n";
  CpuInfo b = parseCpuInfoText(bl);
  CHECK_EQ(b.model, std::string("4× Cortex-A55 + 4× Cortex-A76"));
  CHECK_EQ(b.machine, std::string("Radxa ROCK 5B"));

  // Unknown implementer: raw code kept, no invented model.
  CpuInfo u = parseCpuInfoText("processor : 0\nCPU implementer : 0x99\nCPU part : 0x123\n");
  CHECK_EQ(u.vendor, std::string("ARM implementer 0x99"));
  CHECK(u.model.empty());
  // Codes no register can hold (a garbled file) are no core.
  CHECK(parseCpuInfoText("processor : 0\nCPU implementer : 104104\nCPU part : 0xd0c\n").model.empty());
  CHECK_EQ(armPartName(0x41, 0xd0c), std::string("Neoverse N1"));
  CHECK(armPartName(0x41, 0xfff).empty());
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

// A hybrid processor: 2 fast cores of two threads, a cluster of 4 small ones.
TEST(cpu_caches_of_a_hybrid_processor) {
  test::FakeRoot r;
  r.put("/proc/cpuinfo", "processor : 0\nmodel name : X\n");
  const auto cache = [&r](int cpu, int index, int level, const std::string& type, const std::string& size,
                          const std::string& shared) {
    const std::string b = "/sys/devices/system/cpu/cpu" + std::to_string(cpu) + "/cache/index" + std::to_string(index);
    r.put(b + "/level", std::to_string(level));
    r.put(b + "/type", type);
    r.put(b + "/size", size);
    r.put(b + "/shared_cpu_list", shared);
  };
  for (int cpu = 0; cpu < 8; cpu++) {
    const std::string topology = "/sys/devices/system/cpu/cpu" + std::to_string(cpu) + "/topology/";
    const bool fast = cpu < 4;
    const std::string own = !fast ? std::to_string(cpu) : cpu < 2 ? "0-1" : "2-3";
    r.put(topology + "physical_package_id", "0");
    r.put(topology + "core_id", std::to_string(fast ? cpu / 2 : cpu));
    r.put(topology + "core_cpus_list", own);
    cache(cpu, 0, 1, "Data", fast ? "48K" : "32K", own);
    cache(cpu, 1, 1, "Instruction", fast ? "32K" : "64K", own);
    cache(cpu, 2, 2, "Unified", fast ? "2048K" : "4096K", fast ? own : "4-7");
    cache(cpu, 3, 3, "Unified", "24576K", "0-7");
  }
  const CpuInfo c = readCpuInfo(SysFs(r.root()));
  CHECK_EQ(c.cores, 6);
  CHECK_EQ(c.threads, 8);
  CHECK_EQ(c.caches.size(), size_t(7));
  const auto is = [&c](size_t i, int level, const char* type, uint64_t kib, int instances, int sharing) {
    const CacheInfo& k = c.caches[i];
    CHECK_EQ(k.level, level);
    CHECK_EQ(k.type, std::string(type));
    CHECK_EQ(k.sizeBytes, kib * 1024);
    CHECK_EQ(k.instances, instances);
    CHECK_EQ(k.sharing, sharing);
    CHECK_EQ(k.cpus.size(), static_cast<size_t>(instances * sharing));
  };
  is(0, 1, "Data", 48, 2, 2);
  is(1, 1, "Data", 32, 4, 1);
  is(2, 1, "Instruction", 32, 2, 2);
  is(3, 1, "Instruction", 64, 4, 1);
  is(4, 2, "Unified", 2048, 2, 2);
  is(5, 2, "Unified", 4096, 1, 4);
  is(6, 3, "Unified", 24576, 1, 8);
}
