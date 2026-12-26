#include "CpuDetails.h"
#include "ProcStats.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

const std::string kCpu = "/sys/devices/system/cpu";

// A logical CPU with topology, max clock and (optionally) a CPPC rank.
void addCpu(const test::FakeRoot& r, int n, int core, int rank = -1, bool online = true, int pkg = 0) {
  const std::string d = kCpu + "/cpu" + std::to_string(n);
  if (n > 0) r.put(d + "/online", online ? "1" : "0");
  if (!online) return;
  r.put(d + "/topology/physical_package_id", std::to_string(pkg));
  r.put(d + "/topology/die_id", "0");
  r.put(d + "/topology/core_id", std::to_string(core));
  r.put(d + "/cpufreq/cpuinfo_max_freq", "4762528");
  r.put(d + "/cpufreq/scaling_cur_freq", std::to_string(3000000 + n * 1000));
  if (rank >= 0) r.put(d + "/acpi_cppc/highest_perf", std::to_string(rank));
}

}  // namespace

TEST(cpu_list_parsing) {
  CHECK_EQ(parseCpuList("0-3,8,10-11\n").size(), size_t(7));
  CHECK_EQ(parseCpuList("5")[0], 5);
  CHECK(parseCpuList("").empty());
  CHECK(parseCpuList("x,3-1,-2,99999999").empty());
  auto v = parseCpuList("2, 0-1");
  CHECK_EQ(v.size(), size_t(3));
  CHECK_EQ(v[0], 0);
  CHECK_EQ(v[2], 2);
}

TEST(logical_cpus_smt_preferred_and_offline) {
  test::FakeRoot r;
  // 2 cores x 2 threads (cpu0/2 = core 0, cpu1/3 = core 1), cpu4 offline,
  // core 1 ranked higher by firmware.
  addCpu(r, 0, 0, 166);
  addCpu(r, 1, 1, 186);
  addCpu(r, 2, 0, 166);
  addCpu(r, 3, 1, 186);
  addCpu(r, 4, 2, -1, false);
  addCpu(r, 10, 4, 170);  // natural sort: cpu10 after cpu4
  const SysFs fs(r.root());
  auto cpus = readLogicalCpus(fs);
  CHECK_EQ(cpus.size(), size_t(5));
  CHECK_EQ(cpus[0].index, 0);
  CHECK_EQ(cpus[4].index, 10);
  CHECK_NEAR(cpus[0].maxMhz, 4762.528, 1e-6);
  CHECK_EQ(cpus[1].perfRank, 186);

  auto cores = groupCores(cpus);
  CHECK_EQ(cores.size(), size_t(3));
  CHECK_EQ(cores[0].core, 0);
  CHECK_EQ(cores[0].threads.size(), size_t(2));
  CHECK_EQ(cpus[cores[0].threads[1]].index, 2);
  CHECK(!cores[0].preferred);
  CHECK(cores[1].preferred);
  CHECK(!cores[2].preferred);

  // Frequencies skip the offline CPU too, and come with the number.
  auto mhz = readCpuFrequencies(fs);
  CHECK_EQ(mhz.size(), size_t(5));
  CHECK_EQ(mhz[4].first, 10);
  CHECK_NEAR(mhz[4].second, 3010.0, 1e-9);
}

TEST(logical_cpus_equal_ranks_and_hybrid) {
  test::FakeRoot r;
  for (int i = 0; i < 4; i++) addCpu(r, i, i, 200);
  r.put("/sys/devices/cpu_core/cpus", "0-1");
  r.put("/sys/devices/cpu_atom/cpus", "2-3");
  auto cpus = readLogicalCpus(SysFs(r.root()));
  auto cores = groupCores(cpus);
  CHECK_EQ(cores.size(), size_t(4));
  for (const auto& c : cores) CHECK(!c.preferred);  // same rank everywhere: no "best" core
  CHECK_EQ(cores[0].coreType, std::string("P"));
  CHECK_EQ(cores[3].coreType, std::string("E"));
  CHECK(groupCores({}).empty());
}

// The low-power cores of some laptops have a list of their own, and the best
// of the performance cores are told from the others of their kind alone.
TEST(logical_cpus_three_kinds_of_core) {
  test::FakeRoot r;
  const int ranks[] = {64, 66, 64, 40, 40, 20};
  for (int i = 0; i < 6; i++) addCpu(r, i, i, ranks[i]);
  r.put("/sys/devices/cpu_core/cpus", "0-2");
  r.put("/sys/devices/cpu_atom/cpus", "3-4");
  r.put("/sys/devices/cpu_lowpower/cpus", "5");
  auto cores = groupCores(readLogicalCpus(SysFs(r.root())));
  const char* const kinds[] = {"P", "P", "P", "E", "E", "LP"};
  for (size_t i = 0; i < 6; i++) {
    CHECK_EQ(cores[i].coreType, std::string(kinds[i]));
    CHECK_EQ(cores[i].preferred, i == 1);
  }
  // Performance cores all alike: none of them is a preferred one.
  r.put(kCpu + "/cpu1/acpi_cppc/highest_perf", "64");
  cores = groupCores(readLogicalCpus(SysFs(r.root())));
  for (const auto& c : cores) CHECK(!c.preferred);
}

// ARM boards: core_id starts again in each cluster, so that only the list of
// a core's threads tells cpu0 from cpu4 (here an RK3588: 4 small, 4 big).
TEST(logical_cpus_same_core_ids_in_two_clusters) {
  test::FakeRoot r;
  for (int i = 0; i < 8; i++) {
    addCpu(r, i, i % 4);
    r.put(kCpu + "/cpu" + std::to_string(i) + "/topology/core_cpus_list", std::to_string(i));
    r.put(kCpu + "/cpu" + std::to_string(i) + "/cpufreq/cpuinfo_max_freq", i < 4 ? "1800000" : "2400000");
  }
  const SysFs fs(r.root());
  const auto cpus = readLogicalCpus(fs);
  const auto cores = groupCores(cpus);
  CHECK_EQ(cores.size(), size_t(8));
  for (size_t i = 0; i < cores.size(); i++) {
    CHECK_EQ(cores[i].number, static_cast<int>(i));
    CHECK_EQ(cores[i].threads.size(), size_t(1));
    CHECK_EQ(cpus[cores[i].threads[0]].index, static_cast<int>(i));
  }
  // cpu0 is a slow one: the range is the whole processor's.
  CHECK_NEAR(readCpuPower(fs).hwMaxMhz, 2400, 1e-9);
}

TEST(logical_cpus_two_sockets) {
  test::FakeRoot r;
  // cpu0..3: one thread of each core of both sockets; cpu4..7 the others.
  for (int i = 0; i < 8; i++) {
    addCpu(r, i, i % 4 / 2, -1, true, i % 2);
    const int first = i % 4;
    r.put(kCpu + "/cpu" + std::to_string(i) + "/topology/thread_siblings_list",
          std::to_string(first) + "," + std::to_string(first + 4));
  }
  const auto cores = groupCores(readLogicalCpus(SysFs(r.root())));
  CHECK_EQ(cores.size(), size_t(4));
  CHECK_EQ(cores[0].package, 0);
  CHECK_EQ(cores[1].package, 0);
  CHECK_EQ(cores[1].number, 1);
  CHECK_EQ(cores[2].package, 1);
  CHECK_EQ(cores[2].number, 0);  // each socket counts its own
  CHECK_EQ(cores[3].threads.size(), size_t(2));
}

TEST(cpu_power_amd_pstate) {
  test::FakeRoot r;
  const std::string f = kCpu + "/cpu0/cpufreq/";
  r.put(f + "scaling_driver", "amd-pstate-epp");
  r.put(f + "scaling_governor", "powersave");
  r.put(f + "scaling_available_governors", "performance powersave");
  r.put(f + "energy_performance_preference", "balance_performance");
  r.put(f + "energy_performance_available_preferences", "default performance balance_performance power");
  r.put(f + "cpuinfo_min_freq", "573799");
  r.put(f + "cpuinfo_max_freq", "4762528");
  r.put(f + "scaling_min_freq", "1721396");
  r.put(f + "scaling_max_freq", "4762528");
  r.put(kCpu + "/cpu0/acpi_cppc/nominal_freq", "3701");
  r.put(kCpu + "/amd_pstate/status", "active");
  r.put(kCpu + "/cpufreq/boost", "1");
  r.put(kCpu + "/smt/control", "on");
  r.put(kCpu + "/smt/active", "1");
  r.put(kCpu + "/cpuidle/current_driver", "acpi_idle");
  r.put(kCpu + "/cpuidle/current_governor_ro", "menu");
  r.put(kCpu + "/cpu0/cpuidle/state0/name", "POLL");
  r.put(kCpu + "/cpu0/cpuidle/state1/name", "C1");
  r.put(kCpu + "/cpu0/cpuidle/state2/name", "C2");
  CpuPower p = readCpuPower(SysFs(r.root()));
  CHECK_EQ(p.driver, std::string("amd-pstate-epp"));
  CHECK_EQ(p.driverMode, std::string("active"));
  CHECK_EQ(p.governors.size(), size_t(2));
  CHECK_EQ(p.epp, std::string("balance_performance"));
  CHECK_EQ(p.epps.size(), size_t(4));
  CHECK(p.boost.has_value() && *p.boost);
  CHECK_NEAR(p.hwMinMhz, 573.799, 1e-9);
  CHECK_NEAR(p.scalingMinMhz, 1721.396, 1e-9);
  CHECK_NEAR(p.baseMhz, 3701.0, 1e-9);
  CHECK_EQ(p.smtControl, std::string("on"));
  CHECK(p.smtActive.has_value() && *p.smtActive);
  CHECK_EQ(p.idleGovernor, std::string("menu"));
  CHECK_EQ(p.idleStates.size(), size_t(3));
  CHECK_EQ(p.idleStates[2], std::string("C2"));
  // Another power profile.
  CHECK(sameCpuPower(p, readCpuPower(SysFs(r.root()))));
  r.put(f + "energy_performance_preference", "performance");
  CHECK(!sameCpuPower(p, readCpuPower(SysFs(r.root()))));
}

TEST(cpu_power_intel_and_empty) {
  test::FakeRoot r;
  r.put(kCpu + "/cpu0/cpufreq/scaling_driver", "intel_pstate");
  r.put(kCpu + "/cpu0/cpufreq/base_frequency", "2100000");
  r.put(kCpu + "/intel_pstate/status", "passive");
  r.put(kCpu + "/intel_pstate/no_turbo", "1");
  CpuPower p = readCpuPower(SysFs(r.root()));
  CHECK_EQ(p.driverMode, std::string("passive"));
  CHECK(p.boost.has_value() && !*p.boost);
  CHECK_NEAR(p.baseMhz, 2100.0, 1e-9);

  test::FakeRoot vm;  // no cpufreq, no smt; cpuidle without a driver
  vm.put(kCpu + "/cpuidle/current_driver", "none");
  CpuPower e = readCpuPower(SysFs(vm.root()));
  CHECK(e.idleDriver.empty());
  CHECK(e.driver.empty());
  CHECK(!e.boost.has_value());
  CHECK(!e.smtActive.has_value());
  CHECK(e.idleStates.empty());
}

TEST(vulnerabilities_classified_and_sorted) {
  CHECK(classifyVulnerability("Not affected") == VulnState::NotAffected);
  CHECK(classifyVulnerability("Mitigation: Safe RET") == VulnState::Mitigated);
  CHECK(classifyVulnerability("KVM: Mitigation: VMX disabled") == VulnState::Mitigated);
  CHECK(classifyVulnerability("Vulnerable: Clear CPU buffers attempted, no microcode") == VulnState::Vulnerable);
  CHECK(classifyVulnerability("Unknown: Dependent on hypervisor status") == VulnState::Unknown);
  CHECK(classifyVulnerability("") == VulnState::Unknown);
  CHECK_EQ(vulnerabilityTitle("spectre_v2"), std::string("Spectre v2"));
  CHECK_EQ(vulnerabilityTitle("new_thing_2030"), std::string("New thing 2030"));

  test::FakeRoot r;
  const std::string d = kCpu + "/vulnerabilities/";
  r.put(d + "meltdown", "Not affected");
  r.put(d + "spectre_v1", "Mitigation: usercopy/swapgs barriers");
  r.put(d + "mds", "Vulnerable; SMT vulnerable");
  r.put(d + "l1tf", "Not affected");
  auto v = readVulnerabilities(SysFs(r.root()));
  CHECK_EQ(v.size(), size_t(4));
  CHECK_EQ(v[0].id, std::string("mds"));
  CHECK(v[0].state == VulnState::Vulnerable);
  CHECK_EQ(v[1].id, std::string("spectre_v1"));
  CHECK_EQ(v[2].title, std::string("L1TF (Foreshadow)"));  // alphabetical among "not affected"
  CHECK_EQ(v[3].title, std::string("Meltdown"));
}

TEST(instruction_sets_and_levels) {
  // Zen 3 (Ryzen 5000) style flags, trimmed to what matters.
  const std::vector<std::string> zen3 = {
      "fpu",  "cx8",    "cmov",   "mmx",     "fxsr",   "sse",    "sse2",       "syscall",   "nx",        "lm",
      "pni",  "ssse3",  "fma",    "cx16",    "sse4_1", "sse4_2", "movbe",      "popcnt",    "aes",       "xsave",
      "avx",  "f16c",   "rdrand", "lahf_lm", "svm",    "abm",    "sse4a",      "bmi1",      "avx2",      "smep",
      "bmi2", "rdseed", "adx",    "smap",    "sha_ni", "vaes",   "vpclmulqdq", "pclmulqdq", "user_shstk"};
  CHECK_EQ(x86Level(zen3), 3);
  auto isa = instructionSets(zen3);
  auto has = [&](const std::string& n) {
    for (const auto& f : isa)
      if (f.name == n) return f.supported;
    throw test::Failure{"missing feature " + n};
  };
  CHECK(has("AVX2"));
  CHECK(has("SHA"));
  CHECK(has("CET"));
  CHECK(has("AMD-V"));
  CHECK(!has("AVX-512"));
  CHECK(!has("FMA4"));
  CHECK(!has("TSX"));

  std::vector<std::string> v4 = zen3;
  for (const char* f : {"avx512f", "avx512bw", "avx512cd", "avx512dq", "avx512vl"}) v4.push_back(f);
  CHECK_EQ(x86Level(v4), 4);
  CHECK_EQ(x86Level({"lm", "cmov", "cx8", "fpu", "fxsr", "mmx", "syscall", "sse", "sse2"}), 1);
  CHECK_EQ(x86Level({"fpu", "sse"}), 0);

  auto arm = instructionSets({"fp", "asimd", "evtstrm", "aes", "pmull", "sha1", "sha2", "crc32", "atomics"});
  CHECK(!arm.empty());
  CHECK_EQ(arm[1].name, std::string("NEON"));
  CHECK(arm[1].supported);
  CHECK_EQ(x86Level({"fp", "asimd"}), 0);
  CHECK(instructionSets({}).empty());
}
