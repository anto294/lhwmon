#include "CpuDetails.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <sstream>
#include <tuple>

namespace lhw {

namespace {

const std::string kCpuDir = "/sys/devices/system/cpu";

std::string readTrim(const SysFs& fs, const std::string& path) { return trim(fs.readText(path).value_or("")); }

std::vector<std::string> words(const std::string& s) {
  std::vector<std::string> out;
  std::istringstream in(s);
  std::string w;
  while (in >> w) out.push_back(w);
  return out;
}

double khzToMhz(const std::optional<int64_t>& v) { return v && *v > 0 ? static_cast<double>(*v) / 1000.0 : 0.0; }

bool isCpuEntry(const std::string& e) {
  if (!startsWith(e, "cpu") || e.size() < 4) return false;
  return std::all_of(e.begin() + 3, e.end(), [](unsigned char c) { return std::isdigit(c); });
}

bool parseNonNegative(const std::string& s, int& out) {
  if (s.empty() || s.size() > 6) return false;
  int v = 0;
  for (unsigned char c : s) {
    if (!std::isdigit(c)) return false;
    v = v * 10 + (c - '0');
  }
  out = v;
  return true;
}

}  // namespace

std::vector<int> parseCpuList(const std::string& text) {
  std::set<int> out;
  std::string part;
  std::istringstream in(trim(text));
  while (std::getline(in, part, ',')) {
    part = trim(part);
    const auto dash = part.find('-');
    int a = 0, b = 0;
    if (dash == std::string::npos) {
      if (parseNonNegative(part, a)) out.insert(a);
    } else if (parseNonNegative(part.substr(0, dash), a) && parseNonNegative(part.substr(dash + 1), b) && a <= b &&
               b - a < 65536) {
      for (int i = a; i <= b; i++) out.insert(i);
    }
  }
  return {out.begin(), out.end()};
}

std::vector<LogicalCpu> readLogicalCpus(const SysFs& fs) {
  // Hybrid Intel parts register one PMU per core type with its CPU list.
  std::map<int, const char*> types;
  for (const auto& [pmu, type] : {std::pair{"cpu_core", "P"}, {"cpu_atom", "E"}, {"cpu_lowpower", "LP"}})
    for (const int i : parseCpuList(fs.readText(std::string("/sys/devices/") + pmu + "/cpus").value_or("")))
      types.emplace(i, type);

  std::vector<LogicalCpu> out;
  for (const std::string& e : fs.list(kCpuDir)) {
    if (!isCpuEntry(e)) continue;
    const std::string dir = kCpuDir + "/" + e;
    // cpu0 usually has no "online" file: it cannot be taken offline.
    if (fs.readInt(dir + "/online").value_or(1) == 0) continue;
    LogicalCpu c;
    c.index = std::stoi(e.substr(3));
    c.package = static_cast<int>(fs.readInt(dir + "/topology/physical_package_id").value_or(0));
    c.die = static_cast<int>(fs.readInt(dir + "/topology/die_id").value_or(0));
    c.core = static_cast<int>(fs.readInt(dir + "/topology/core_id").value_or(c.index));
    for (const char* list : {"/topology/core_cpus_list", "/topology/thread_siblings_list"}) {
      const std::vector<int> threads = parseCpuList(fs.readText(dir + list).value_or(""));
      if (threads.empty()) continue;
      c.coreFirst = threads.front();
      break;
    }
    c.maxMhz = khzToMhz(fs.readInt(dir + "/cpufreq/cpuinfo_max_freq"));
    auto rank = fs.readInt(dir + "/cpufreq/amd_pstate_prefcore_ranking");
    if (!rank) rank = fs.readInt(dir + "/acpi_cppc/highest_perf");
    if (rank && *rank > 0 && *rank < 100000) c.perfRank = static_cast<int>(*rank);
    if (const auto type = types.find(c.index); type != types.end()) c.coreType = type->second;
    out.push_back(c);
  }
  std::sort(out.begin(), out.end(), [](const LogicalCpu& a, const LogicalCpu& b) { return a.index < b.index; });
  return out;
}

std::vector<PhysicalCore> groupCores(const std::vector<LogicalCpu>& cpus) {
  std::map<std::tuple<int, int, int>, PhysicalCore> byKey;
  for (size_t i = 0; i < cpus.size(); i++) {
    const LogicalCpu& c = cpus[i];
    PhysicalCore& pc = byKey[{c.package, c.die, c.coreFirst >= 0 ? c.coreFirst : c.core}];
    pc.package = c.package;
    pc.core = c.core;
    pc.threads.push_back(i);
    if (pc.coreType.empty()) pc.coreType = c.coreType;
  }
  std::vector<PhysicalCore> out;
  out.reserve(byKey.size());
  for (auto& kv : byKey) {
    kv.second.number = out.empty() || out.back().package != kv.second.package ? 0 : out.back().number + 1;
    out.push_back(std::move(kv.second));
  }

  // Preferred cores: highest firmware rank, only meaningful when ranks
  // differ, and not for the kinds of a hybrid CPU: those have a name already.
  int hi = -1;
  std::string best;
  for (const LogicalCpu& c : cpus) {
    if (c.perfRank <= hi) continue;
    hi = c.perfRank;
    best = c.coreType;
  }
  if (std::any_of(cpus.begin(), cpus.end(),
                  [&](const LogicalCpu& c) { return c.perfRank >= 0 && c.perfRank < hi && c.coreType == best; })) {
    for (PhysicalCore& pc : out) {
      for (size_t t : pc.threads) {
        if (cpus[t].perfRank == hi) pc.preferred = true;
      }
    }
  }
  return out;
}

CpuPower readCpuPower(const SysFs& fs) {
  CpuPower p;
  const std::string freq = kCpuDir + "/cpu0/cpufreq/";
  p.driver = readTrim(fs, freq + "scaling_driver");
  p.governor = readTrim(fs, freq + "scaling_governor");
  p.governors = words(readTrim(fs, freq + "scaling_available_governors"));
  p.epp = readTrim(fs, freq + "energy_performance_preference");
  p.epps = words(readTrim(fs, freq + "energy_performance_available_preferences"));
  p.hwMinMhz = khzToMhz(fs.readInt(freq + "cpuinfo_min_freq"));
  // The fastest core's: cpu0 is one of the slow ones on most ARM boards.
  for (const std::string& e : fs.list(kCpuDir))
    if (isCpuEntry(e))
      p.hwMaxMhz = std::max(p.hwMaxMhz, khzToMhz(fs.readInt(kCpuDir + "/" + e + "/cpufreq/cpuinfo_max_freq")));
  p.scalingMinMhz = khzToMhz(fs.readInt(freq + "scaling_min_freq"));
  p.scalingMaxMhz = khzToMhz(fs.readInt(freq + "scaling_max_freq"));
  p.baseMhz = khzToMhz(fs.readInt(freq + "base_frequency"));
  if (p.baseMhz <= 0) {
    if (auto nominal = fs.readInt(kCpuDir + "/cpu0/acpi_cppc/nominal_freq"); nominal && *nominal > 0)
      p.baseMhz = static_cast<double>(*nominal);  // already MHz
  }

  if (startsWith(p.driver, "amd-pstate"))
    p.driverMode = readTrim(fs, kCpuDir + "/amd_pstate/status");
  else if (p.driver == "intel_pstate" || p.driver == "intel_cpufreq")
    p.driverMode = readTrim(fs, kCpuDir + "/intel_pstate/status");

  // Boost: global switch (acpi-cpufreq, amd-pstate), intel_pstate's
  // inverted no_turbo, or the per-policy switch on newer kernels.
  if (auto b = fs.readInt(kCpuDir + "/cpufreq/boost"))
    p.boost = *b != 0;
  else if (auto nt = fs.readInt(kCpuDir + "/intel_pstate/no_turbo"))
    p.boost = *nt == 0;
  else if (auto pb = fs.readInt(freq + "boost"))
    p.boost = *pb != 0;

  p.smtControl = readTrim(fs, kCpuDir + "/smt/control");
  if (auto a = fs.readInt(kCpuDir + "/smt/active")) p.smtActive = *a != 0;

  p.idleDriver = readTrim(fs, kCpuDir + "/cpuidle/current_driver");
  if (p.idleDriver == "none") p.idleDriver.clear();  // cpuidle present but no driver (VMs)
  p.idleGovernor = readTrim(fs, kCpuDir + "/cpuidle/current_governor_ro");
  if (p.idleGovernor.empty()) p.idleGovernor = readTrim(fs, kCpuDir + "/cpuidle/current_governor");
  for (const std::string& st : fs.list(kCpuDir + "/cpu0/cpuidle")) {
    if (!startsWith(st, "state")) continue;
    const std::string name = readTrim(fs, kCpuDir + "/cpu0/cpuidle/" + st + "/name");
    if (!name.empty()) p.idleStates.push_back(name);
  }
  return p;
}

bool sameCpuPower(const CpuPower& a, const CpuPower& b) {
  const auto modes = [](const CpuPower& p) {
    return std::tie(p.driver, p.driverMode, p.governor, p.governors, p.epp, p.epps, p.boost, p.smtControl, p.smtActive,
                    p.idleDriver, p.idleGovernor, p.idleStates);
  };
  const auto clocks = [](const CpuPower& p) {
    return std::tie(p.hwMinMhz, p.hwMaxMhz, p.scalingMinMhz, p.scalingMaxMhz, p.baseMhz);
  };
  return modes(a) == modes(b) && clocks(a) == clocks(b);
}

VulnState classifyVulnerability(const std::string& status) {
  const std::string s = trim(status);
  if (s.empty()) return VulnState::Unknown;
  if (startsWith(s, "Not affected")) return VulnState::NotAffected;
  // "KVM: Vulnerable" and "Processor vulnerable" are what the iTLB multihit
  // flaw says for itself.
  for (const char* bad : {"Vulnerable", "KVM: Vulnerable", "Processor vulnerable"})
    if (startsWith(s, bad)) return VulnState::Vulnerable;
  if (s.find("Mitigation") != std::string::npos) return VulnState::Mitigated;
  return VulnState::Unknown;
}

std::string vulnerabilityTitle(const std::string& id) {
  static const std::map<std::string, std::string> kNames = {
      {"gather_data_sampling", "Downfall (GDS)"},
      {"ghostwrite", "GhostWrite"},
      {"indirect_target_selection", "Indirect Target Selection"},
      {"itlb_multihit", "iTLB multihit"},
      {"l1tf", "L1TF (Foreshadow)"},
      {"mds", "MDS (ZombieLoad)"},
      {"meltdown", "Meltdown"},
      {"mmio_stale_data", "MMIO Stale Data"},
      {"old_microcode", "Old microcode"},
      {"reg_file_data_sampling", "Register File Data Sampling"},
      {"retbleed", "Retbleed"},
      {"spec_rstack_overflow", "Inception (SRSO)"},
      {"spec_store_bypass", "Speculative Store Bypass"},
      {"spectre_v1", "Spectre v1"},
      {"spectre_v2", "Spectre v2"},
      {"srbds", "SRBDS (CrossTalk)"},
      {"tsa", "Transient Scheduler Attacks"},
      {"tsx_async_abort", "TSX Async Abort"},
      {"vmscape", "VMScape"},
  };
  if (auto it = kNames.find(id); it != kNames.end()) return it->second;
  std::string t = id;
  std::replace(t.begin(), t.end(), '_', ' ');
  if (!t.empty()) t[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(t[0])));
  return t;
}

std::vector<Vulnerability> readVulnerabilities(const SysFs& fs) {
  std::vector<Vulnerability> out;
  const std::string dir = kCpuDir + "/vulnerabilities";
  for (const std::string& id : fs.list(dir)) {
    auto text = fs.readText(dir + "/" + id);
    if (!text) continue;
    Vulnerability v;
    v.id = id;
    v.title = vulnerabilityTitle(id);
    v.status = trim(*text);
    v.state = classifyVulnerability(v.status);
    out.push_back(std::move(v));
  }
  const auto rank = [](VulnState s) {
    switch (s) {
      case VulnState::Vulnerable:
        return 0;
      case VulnState::Unknown:
        return 1;
      case VulnState::Mitigated:
        return 2;
      case VulnState::NotAffected:
        return 3;
    }
    return 4;
  };
  std::stable_sort(out.begin(), out.end(), [&](const Vulnerability& a, const Vulnerability& b) {
    if (rank(a.state) != rank(b.state)) return rank(a.state) < rank(b.state);
    return a.title < b.title;
  });
  return out;
}

namespace {

// `spec`: flags that must all be present, joined by '+'; alternatives for
// one requirement separated by '|' ("asimd|neon").
bool hasSpec(const std::set<std::string>& flags, const std::string& spec) {
  std::istringstream all(spec);
  std::string req;
  while (std::getline(all, req, '+')) {
    std::istringstream alts(req);
    std::string alt;
    bool any = false;
    while (std::getline(alts, alt, '|')) any = any || flags.count(alt) > 0;
    if (!any) return false;
  }
  return true;
}

bool isArmFlags(const std::set<std::string>& f) { return f.count("asimd") || f.count("neon") || f.count("evtstrm"); }

}  // namespace

std::vector<IsaFeature> instructionSets(const std::vector<std::string>& flagList) {
  const std::set<std::string> f(flagList.begin(), flagList.end());
  if (f.empty()) return {};
  struct Def {
    const char* name;
    const char* spec;
  };
  static const Def kX86[] = {
      {"x86-64", "lm"},
      {"MMX", "mmx"},
      {"SSE", "sse"},
      {"SSE2", "sse2"},
      {"SSE3", "pni"},
      {"SSSE3", "ssse3"},
      {"SSE4.1", "sse4_1"},
      {"SSE4.2", "sse4_2"},
      {"SSE4a", "sse4a"},
      {"AVX", "avx"},
      {"AVX2", "avx2"},
      {"FMA3", "fma"},
      {"FMA4", "fma4"},
      {"F16C", "f16c"},
      {"AVX-512", "avx512f"},
      {"AVX-512 VNNI", "avx512_vnni"},
      {"AVX-512 BF16", "avx512_bf16"},
      {"AVX-VNNI", "avx_vnni"},
      {"AMX", "amx_tile"},
      {"AES-NI", "aes"},
      {"VAES", "vaes"},
      {"PCLMULQDQ", "pclmulqdq"},
      {"VPCLMULQDQ", "vpclmulqdq"},
      {"SHA", "sha_ni"},
      {"BMI1", "bmi1"},
      {"BMI2", "bmi2"},
      {"ADX", "adx"},
      {"POPCNT", "popcnt"},
      {"LZCNT", "abm"},
      {"MOVBE", "movbe"},
      {"RDRAND", "rdrand"},
      {"RDSEED", "rdseed"},
      {"TSX", "rtm"},
      {"NX", "nx"},
      {"SMEP", "smep"},
      {"SMAP", "smap"},
      {"CET", "user_shstk|ibt"},
      {"SGX", "sgx"},
      {"SME", "sme"},
      {"SEV", "sev"},
  };
  static const Def kArm[] = {
      {"FP", "fp|vfp|vfpv3|vfpv4"},
      {"NEON", "asimd|neon"},
      {"AES", "aes"},
      {"PMULL", "pmull"},
      {"SHA1", "sha1"},
      {"SHA2", "sha2"},
      {"SHA3", "sha3"},
      {"SHA512", "sha512"},
      {"CRC32", "crc32"},
      {"LSE atomics", "atomics"},
      {"FP16", "fphp"},
      {"DotProd", "asimddp"},
      {"BF16", "bf16"},
      {"I8MM", "i8mm"},
      {"SVE", "sve"},
      {"SVE2", "sve2"},
      {"PAC", "paca"},
      {"BTI", "bti"},
      {"MTE", "mte"},
  };
  std::vector<IsaFeature> out;
  if (isArmFlags(f)) {
    for (const Def& d : kArm) out.push_back({d.name, hasSpec(f, d.spec)});
    return out;
  }
  for (const Def& d : kX86) out.push_back({d.name, hasSpec(f, d.spec)});
  // Hardware virtualisation: name it after what the CPU has.
  if (f.count("svm"))
    out.push_back({"AMD-V", true});
  else if (f.count("vmx"))
    out.push_back({"VT-x", true});
  else
    out.push_back({"VT-x / AMD-V", false});
  return out;
}

int x86Level(const std::vector<std::string>& flagList) {
  const std::set<std::string> f(flagList.begin(), flagList.end());
  // x86-64 psABI levels; cpuinfo spells SSE3 "pni" and LZCNT "abm".
  static const char* const kV1 = "lm+cmov+cx8+fpu+fxsr+mmx+syscall+sse+sse2";
  static const char* const kV2 = "cx16+lahf_lm+popcnt+pni+sse4_1+sse4_2+ssse3";
  static const char* const kV3 = "avx+avx2+bmi1+bmi2+f16c+fma+abm+movbe+xsave";
  static const char* const kV4 = "avx512f+avx512bw+avx512cd+avx512dq+avx512vl";
  if (!hasSpec(f, kV1)) return 0;
  if (!hasSpec(f, kV2)) return 1;
  if (!hasSpec(f, kV3)) return 2;
  if (!hasSpec(f, kV4)) return 3;
  return 4;
}

}  // namespace lhw
