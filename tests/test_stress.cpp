#include <chrono>
#include <cmath>
#include <string>
#include <thread>
#include <vector>

#include "Stress.h"
#include "SysFs.h"
#include "SystemInfo.h"
#include "TestSupport.h"

using namespace lhw;

// The checks rest on determinism: the same input, the same answer.
TEST(stress_kernels_are_deterministic) {
  CHECK_EQ(integerKernel(42, 1000), integerKernel(42, 1000));
  CHECK(integerKernel(42, 1000) != integerKernel(43, 1000));
  CHECK_EQ(floatKernel(7, 200), floatKernel(7, 200));
  CHECK(floatKernel(7, 200) != floatKernel(8, 200));
}

TEST(stress_pattern_finds_flipped_bits) {
  std::vector<uint64_t> words(4096);
  fillPattern(words.data(), words.size(), 99);
  size_t first = 12345;
  CHECK_EQ(verifyPattern(words.data(), words.size(), 99, &first), size_t(0));
  CHECK_EQ(first, size_t(12345));
  // Another pass's seed never reads as correct.
  CHECK_EQ(verifyPattern(words.data(), words.size(), 100), words.size());
  words[1000] ^= uint64_t{1} << 17;
  words[3000] ^= 1;
  CHECK_EQ(verifyPattern(words.data(), words.size(), 99, &first), size_t(2));
  CHECK_EQ(first, size_t(1000));
  CHECK(patternWord(0, 1) != patternWord(1, 1));
}

// Every load runs, counts rounds, finds nothing wrong on a healthy machine
// and stops promptly.
TEST(stress_engine_runs_and_stops) {
  StressEngine engine;
  StressConfig c;
  c.kinds = {{true, true, true, true}};
  // Several threads, each on its own block of the shared memory: a block
  // overlapping another's would read back the other's pattern.
  c.threads = 4;
  c.memoryBytes = 8u << 20;
  c.cacheBytes = 64 * 1024;
  c.sliceMs = 40;
  c.lowerPriority = false;
  std::string error;
  CHECK(engine.start(c, &error));
  CHECK(engine.running());
  CHECK_EQ(engine.threads(), 4);
  CHECK_EQ(engine.memoryBytes(), uint64_t(8u << 20));
  const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  StressCounters n;
  do {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    n = engine.counters();
  } while ((n.rounds[0] == 0 || n.rounds[1] == 0 || n.rounds[2] == 0 || n.rounds[3] == 0) &&
           std::chrono::steady_clock::now() < until);
  const auto stopAt = std::chrono::steady_clock::now();
  engine.stop();
  CHECK(std::chrono::steady_clock::now() - stopAt < std::chrono::seconds(2));
  CHECK(!engine.running());
  for (int k = 0; k < 4; k++) CHECK(n.rounds[static_cast<size_t>(k)] > 0);
  CHECK_EQ(engine.counters().totalErrors(), uint64_t(0));
  CHECK(engine.errors().empty());
}

TEST(stress_engine_refuses_nothing_to_do) {
  StressEngine engine;
  StressConfig c;
  c.kinds = {{false, false, false, true}};
  c.memoryBytes = 0;  // memory selected but no memory: nothing left
  std::string error;
  CHECK(!engine.start(c, &error));
  CHECK(!error.empty());
  CHECK(!engine.running());
}

TEST(throttle_detector_clock_drop_and_recovery) {
  ThrottleDetector d(3, 3, 0.9);
  std::vector<ThrottleEvent> all;
  double t = 0;
  const auto feed = [&](double mhz, int n) {
    for (int i = 0; i < n; i++, t += 1) {
      LoadSample s;
      s.t = t;
      s.cpuMhz = mhz;
      s.cpuTemp = 90;
      for (const auto& e : d.push(s)) all.push_back(e);
    }
  };
  feed(1000, 3);  // warm-up: ignored, even this low
  feed(4600, 10);
  CHECK(all.empty());
  CHECK_NEAR(d.highestMhz(), 4600, 0.01);
  feed(4300, 10);  // -6.5 %: a boost settling, not throttling
  CHECK(all.empty());
  feed(3800, 10);  // -17 %
  CHECK_EQ(all.size(), size_t(1));
  CHECK(all[0].kind == ThrottleEvent::Kind::ClockDrop);
  CHECK_NEAR(all[0].fromMhz, 4600, 0.01);
  CHECK(d.throttled());
  feed(3900, 5);  // still low: no new event
  CHECK_EQ(all.size(), size_t(1));
  feed(4500, 5);
  CHECK_EQ(all.size(), size_t(2));
  CHECK(all[1].kind == ThrottleEvent::Kind::Recovered);
  CHECK_EQ(d.drops(), 1);
  CHECK_NEAR(d.lowestMhz(), 3800, 0.01);
}

TEST(stress_limit_of_each_processor) {
  const auto limit = [](const char* vendor, int family, int modelNumber, const char* model) {
    lhw::CpuInfo cpu;
    cpu.vendor = vendor;
    cpu.family = family;
    cpu.modelNumber = modelNumber;
    cpu.model = model;
    return lhw::stressTemperatureLimit(cpu);
  };
  const char* amd = "AuthenticAMD";
  // Under full load they are at 95 °C by design, their laptop versions at 100.
  CHECK_EQ(limit(amd, 25, 97, "AMD Ryzen 9 7950X 16-Core Processor"), 100.0);
  CHECK_EQ(limit(amd, 26, 68, "AMD Ryzen 7 9700X 8-Core Processor"), 100.0);
  CHECK_EQ(limit(amd, 26, 68, "AMD Ryzen 7 9800X3D 8-Core Processor"), 100.0);
  CHECK_EQ(limit(amd, 25, 97, "AMD Ryzen 9 7945HX with Radeon Graphics"), 105.0);
  CHECK_EQ(limit(amd, 26, 68, "AMD Ryzen 9 9955HX 16-Core Processor"), 105.0);
  // These stop at 89.
  CHECK_EQ(limit(amd, 25, 97, "AMD Ryzen 7 7800X3D 8-Core Processor"), 95.0);
  CHECK_EQ(limit(amd, 25, 97, "AMD Ryzen 9 7945HX3D with Radeon Graphics"), 95.0);
  // Everything else as before.
  CHECK_EQ(limit(amd, 25, 33, "AMD Ryzen 9 5950X 16-Core Processor"), 95.0);
  CHECK_EQ(limit(amd, 25, 116, "AMD Ryzen 7 7840U w/ Radeon 780M Graphics"), 95.0);
  CHECK_EQ(limit("GenuineIntel", 6, 183, "Intel(R) Core(TM) i9-14900K"), 95.0);
  CHECK_EQ(lhw::stressTemperatureLimit(lhw::CpuInfo()), 95.0);
}

TEST(throttle_detector_counters) {
  ThrottleDetector d;
  LoadSample s;
  s.throttleCount = 10;
  CHECK(d.push(s).empty());  // the first reading is the baseline
  s.t = 1;
  s.throttleCount = 14;
  const auto e = d.push(s);
  CHECK_EQ(e.size(), size_t(1));
  CHECK(e[0].kind == ThrottleEvent::Kind::Counter);
  CHECK_EQ(e[0].count, uint64_t(4));
  CHECK_EQ(d.counterEvents(), uint64_t(4));
  d.reset();
  CHECK_EQ(d.counterEvents(), uint64_t(0));
}

TEST(throttle_count_from_sysfs) {
  test::FakeRoot r;
  r.put("/sys/devices/system/cpu/cpu0/thermal_throttle/core_throttle_count", "3");
  r.put("/sys/devices/system/cpu/cpu0/thermal_throttle/package_throttle_count", "7");
  r.put("/sys/devices/system/cpu/cpu1/thermal_throttle/core_throttle_count", "2");
  r.put("/sys/devices/system/cpu/cpu1/thermal_throttle/package_throttle_count", "7");
  r.mkdir("/sys/devices/system/cpu/cpufreq");
  CHECK_EQ(readThrottleCount(SysFs(r.root())).value(), uint64_t(12));
  test::FakeRoot amd;
  amd.mkdir("/sys/devices/system/cpu/cpu0/cpufreq");
  CHECK(!readThrottleCount(SysFs(amd.root())));
}

TEST(gpu_throttle_new_reasons) {
  CHECK_EQ(newGpuThrottle(0, 0x1), uint64_t(0));      // idle is no throttling
  CHECK_EQ(newGpuThrottle(0, 0x24), uint64_t(0x24));  // power cap + thermal
  CHECK_EQ(newGpuThrottle(0x4, 0x24), uint64_t(0x20));
  CHECK_EQ(newGpuThrottle(0x20, 0x20), uint64_t(0));
}

// Transforms come back to their input, on every instruction set the
// processor has, and the same input always gives the same answer.
TEST(stress_fft_round_trip_every_isa) {
  for (StressIsa isa : {StressIsa::Auto, StressIsa::Sse2, StressIsa::Avx2, StressIsa::Avx512}) {
    if (!stressIsaAvailable(isa)) continue;
    const StressIsa use = resolveIsa(isa);
    FftWork w;
    for (size_t points : {size_t{2}, size_t{1024}, size_t{1} << 14, size_t{1} << 17}) {
      double error = 1;
      const uint64_t a = fftKernel(5, points, use, w, &error);
      CHECK(error < 1e-12);
      double again = 1;
      CHECK_EQ(fftKernel(5, points, use, w, &again), a);
      CHECK(fftKernel(6, points, use, w, &again) != a);
    }
    double error = 0;
    CHECK_EQ(fftKernel(5, 1000, use, w, &error), uint64_t(0));  // not a power of two
  }
}

// The product of a few known matrices, and the checksum that catches a
// wrong one.
TEST(stress_matrix_checksum) {
  for (StressIsa isa : {StressIsa::Auto, StressIsa::Sse2, StressIsa::Avx2, StressIsa::Avx512}) {
    if (!stressIsaAvailable(isa)) continue;
    MatrixWork w;
    double error = 1;
    const uint64_t a = matrixKernel(3, 64, resolveIsa(isa), w, &error);
    CHECK(error < 1e-12);
    CHECK_EQ(matrixKernel(3, 64, resolveIsa(isa), w, &error), a);
    // C[0][0] by hand.
    double c00 = 0;
    for (size_t k = 0; k < 64; k++) c00 += w.a[k] * w.b[k * 64];
    CHECK(std::abs(w.c[0] - c00) < 1e-9);
  }
  CHECK(stressIsaAvailable(StressIsa::Auto));
  CHECK(resolveIsa(StressIsa::Auto) != StressIsa::Auto || std::string(stressIsaName(StressIsa::Auto)).empty());
}

// The overclocking loads run clean; core by core visits each core listed.
TEST(stress_engine_fft_matrix_and_core_cycling) {
  StressEngine engine;
  StressConfig c;
  c.kinds = {{false, false, false, false, true, true, true}};
  c.threads = 2;
  c.sliceMs = 50;
  c.lowerPriority = false;
  CHECK(engine.start(c));
  const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(20);
  StressCounters n;
  do {
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    n = engine.counters();
  } while ((n.rounds[4] == 0 || n.rounds[5] == 0 || n.rounds[6] == 0) && std::chrono::steady_clock::now() < until);
  engine.stop();
  CHECK(n.rounds[4] > 0 && n.rounds[5] > 0 && n.rounds[6] > 0);
  CHECK_EQ(engine.counters().totalErrors(), uint64_t(0));

  const int cpus = static_cast<int>(std::thread::hardware_concurrency());
  StressConfig cc;
  cc.kinds = {{false, false, false, false, true, false, false}};
  cc.cores = {0, cpus > 1 ? 1 : 0};
  cc.coreSeconds = 1;
  cc.lowerPriority = false;
  CHECK(engine.start(cc));
  CHECK_EQ(engine.threads(), 1);
  std::this_thread::sleep_for(std::chrono::milliseconds(2300));
  const int now = engine.currentCpu();
  engine.stop();
  const auto runs = engine.coreRuns();
  CHECK_EQ(runs.size(), size_t(2));
  CHECK(now == 0 || now == cc.cores[1]);
  for (const auto& r : runs) CHECK(r.seconds > 0.5);
  CHECK_EQ(engine.counters().totalErrors(), uint64_t(0));
}

// Variable load: work still gets done, in bursts.
TEST(stress_engine_variable_load) {
  StressEngine engine;
  StressConfig c;
  c.kinds = {{true, false, false, false, false, false, false}};
  c.threads = 2;
  c.variableLoad = true;
  c.sliceMs = 20;
  c.lowerPriority = false;
  CHECK(engine.start(c));
  std::this_thread::sleep_for(std::chrono::milliseconds(400));
  engine.stop();
  CHECK(engine.counters().rounds[0] > 0);
}
