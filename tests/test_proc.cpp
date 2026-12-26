#include "ProcStats.h"
#include "TestSupport.h"

using namespace lhw;

TEST(procstat_parses_total_and_cores) {
  const std::string text =
      "cpu  100 10 50 800 40 5 5 0 7 0\n"
      "cpu0 50 5 25 400 20 2 3 0 0 0\n"
      "cpu1 50 5 25 400 20 3 2 0 0 0\n"
      "intr 12345\nctxt 999\n";
  ProcStat st = parseProcStat(text);
  CHECK_EQ(st.cores.size(), size_t(2));
  CHECK_EQ(st.all.idle, uint64_t(840));
  CHECK_EQ(st.all.busy, uint64_t(170));  // guest (7) not double-counted
  // One taken offline has no line: the others keep their numbers.
  st = parseProcStat("cpu  1 0 0 1\ncpu0 1 0 0 1\ncpu2 1 0 0 1\ncpu11 1 0 0 1\n");
  CHECK_EQ(st.cores.size(), size_t(3));
  CHECK(st.numbers == std::vector<int>({0, 2, 11}));
}

TEST(cpu_usage_from_deltas) {
  CpuTimes a{100, 900}, b{150, 950};
  CHECK_NEAR(cpuUsage(a, b).value(), 50.0, 1e-9);
  CHECK(!cpuUsage(a, a));  // no time elapsed
  CHECK(!cpuUsage(b, a));  // counters went backwards
  CHECK_NEAR(cpuUsage({0, 0}, {10, 0}).value(), 100.0, 1e-9);
}

TEST(meminfo_parses_and_derives_used) {
  const std::string text =
      "MemTotal:       16000000 kB\nMemFree:         1000000 kB\nMemAvailable:    6000000 kB\n"
      "Buffers:          200000 kB\nCached:          4000000 kB\nSwapTotal:       2000000 kB\nSwapFree:        1500000 "
      "kB\n";
  MemInfo m = parseMemInfo(text);
  CHECK_EQ(m.total, uint64_t(16000000) * 1024);
  CHECK_EQ(m.used(), uint64_t(10000000) * 1024);
  CHECK_EQ(m.swapUsed(), uint64_t(500000) * 1024);
}

TEST(meminfo_without_memavailable_falls_back) {
  MemInfo m = parseMemInfo("MemTotal: 1000 kB\nMemFree: 100 kB\nBuffers: 50 kB\nCached: 250 kB\n");
  CHECK_EQ(m.available, uint64_t(400) * 1024);
}

TEST(meminfo_missing_file_is_nullopt) {
  test::FakeRoot r;
  CHECK(!readMemInfo(SysFs(r.root())));
  r.put("/proc/meminfo", "garbage");
  CHECK(!readMemInfo(SysFs(r.root())));
}

TEST(uptime_and_loadavg) {
  test::FakeRoot r;
  r.put("/proc/uptime", "12345.67 99999.00");
  r.put("/proc/loadavg", "0.52 0.48 0.40 2/1234 56789");
  SysFs fs(r.root());
  CHECK_NEAR(readUptime(fs).value(), 12345.67, 1e-6);
  auto l = readLoadAvg(fs).value();
  CHECK_NEAR(l.one, 0.52, 1e-9);
  CHECK_EQ(l.total, 1234);
  r.put("/proc/loadavg", "nope");
  CHECK(!readLoadAvg(fs));
}

TEST(cpu_frequencies_cpufreq_and_fallback) {
  test::FakeRoot r;
  r.put("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", "3700000");
  r.put("/sys/devices/system/cpu/cpu1/cpufreq/scaling_cur_freq", "4650000");
  r.mkdir("/sys/devices/system/cpu/cpufreq");
  auto f = readCpuFrequencies(SysFs(r.root()));
  CHECK_EQ(f.size(), size_t(2));
  CHECK_EQ(f[1].first, 1);
  CHECK_NEAR(f[1].second, 4650.0, 1e-9);

  test::FakeRoot vm;
  vm.mkdir("/sys/devices/system/cpu/cpu0");
  vm.put("/proc/cpuinfo", "processor : 0\ncpu MHz : 2994.374\n\nprocessor : 2\ncpu MHz : 2994.375\n");
  auto g = readCpuFrequencies(SysFs(vm.root()));
  CHECK_EQ(g.size(), size_t(2));
  CHECK_NEAR(g[0].second, 2994.374, 1e-6);
  CHECK_EQ(g[1].first, 2);
}

TEST(proc_usage_of_other_programs) {
  // Ten seconds of four processors at 100 ticks a second, half of it busy.
  const CpuTimes before{1000, 5000}, after{3000, 7000};
  CHECK_NEAR(othersUsage(before, after, 0, 100).value_or(-1), 50, 1e-9);
  CHECK_NEAR(othersUsage(before, after, 12, 100).value_or(-1), 20, 1e-9);
  CHECK_NEAR(othersUsage(before, after, 20, 100).value_or(-1), 0, 1e-9);
  CHECK_NEAR(othersUsage(before, after, 20.5, 100).value_or(-1), 0, 1e-9);  // rounded ticks: never negative
  CHECK(!othersUsage(after, before, 1, 100));
  CHECK(!othersUsage(before, before, 1, 100));
  CHECK(!othersUsage(before, after, 1, 0));
}
