#pragma once

#include <optional>
#include <string>
#include <vector>

#include "SysFs.h"

// Processor details beyond /proc/cpuinfo: per-thread topology, frequency
// scaling and idle setup, CPU vulnerabilities and the instruction-set
// extensions. Everything here is readable without root.
namespace lhw {

// "0-3,8,10-11" (sysfs cpu lists) -> {0,1,2,3,8,10,11}. Malformed parts are skipped.
std::vector<int> parseCpuList(const std::string& text);

// One online logical CPU ("cpuN").
struct LogicalCpu {
  int index = 0;
  int package = 0;
  int die = 0;
  int core = 0;        // core_id: not contiguous, and on ARM starting again in each cluster
  int coreFirst = -1;  // the lowest CPU of its core: the same for its threads, and for no other core; -1 unknown
  double maxMhz = 0;   // cpuinfo_max_freq (differs per core on hybrid CPUs)
  // Firmware performance ranking (amd-pstate preferred-core ranking or
  // ACPI CPPC highest_perf); higher = faster core. -1 when not exposed.
  int perfRank = -1;
  // Hybrid CPUs: "P" (performance), "E" (efficiency) or "LP" (the low-power
  // efficiency cores of some laptops); "" otherwise.
  std::string coreType;
};

// Online CPUs sorted by index: the same order as the per-CPU lines of
// /proc/stat, so index i of the sampler's per-core arrays is element i here.
std::vector<LogicalCpu> readLogicalCpus(const SysFs& fs);

// Physical cores built from the logical CPUs, in package/die/core order.
struct PhysicalCore {
  int package = 0;
  int core = 0;
  int number = 0;               // its place in the package, from 0: the "Core N" people are shown
  std::vector<size_t> threads;  // positions in the readLogicalCpus() vector
  bool preferred = false;       // among the highest-ranked cores (only when ranks differ in their kind)
  std::string coreType;
};
std::vector<PhysicalCore> groupCores(const std::vector<LogicalCpu>& cpus);

// Frequency scaling, boost, SMT and idle configuration (cpu0's policy).
struct CpuPower {
  std::string driver;      // scaling_driver: "amd-pstate-epp", "intel_pstate", "acpi-cpufreq"
  std::string driverMode;  // amd_pstate/status or intel_pstate/status: "active", "passive", "guided"
  std::string governor;
  std::vector<std::string> governors;
  std::string epp;  // energy_performance_preference
  std::vector<std::string> epps;
  std::optional<bool> boost;
  double hwMinMhz = 0, hwMaxMhz = 0;            // cpuinfo_{min,max}_freq
  double scalingMinMhz = 0, scalingMaxMhz = 0;  // policy limits
  double baseMhz = 0;                           // base_frequency (intel_pstate) or CPPC nominal
  std::string smtControl;                       // "on", "off", "forceoff", "notsupported", "notimplemented"
  std::optional<bool> smtActive;
  std::string idleDriver, idleGovernor;
  std::vector<std::string> idleStates;  // "POLL", "C1", "C2", ... (cpu0)
};
CpuPower readCpuPower(const SysFs& fs);
// Whether two readings say the same of everything in it.
bool sameCpuPower(const CpuPower& a, const CpuPower& b);

enum class VulnState { NotAffected, Mitigated, Vulnerable, Unknown };

struct Vulnerability {
  std::string id;      // file name: "spectre_v2"
  std::string title;   // "Spectre v2"
  std::string status;  // kernel text: "Mitigation: Retpolines; ..."
  VulnState state = VulnState::Unknown;
};
VulnState classifyVulnerability(const std::string& status);
std::string vulnerabilityTitle(const std::string& id);
// Sorted by severity (vulnerable, unknown, mitigated, not affected), then title.
std::vector<Vulnerability> readVulnerabilities(const SysFs& fs);

// Instruction-set extensions worth showing, in display order, each marked
// supported or not from the cpuinfo flags (x86 "flags" or ARM "Features").
struct IsaFeature {
  std::string name;  // "AVX2", "AES-NI", "NEON"
  bool supported = false;
};
std::vector<IsaFeature> instructionSets(const std::vector<std::string>& flags);

// x86-64 microarchitecture level (1..4, psABI), 0 if not x86-64 or unknown.
int x86Level(const std::vector<std::string>& flags);

}  // namespace lhw
