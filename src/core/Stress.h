#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace lhw {

class SysFs;

// Stability test: loads that keep the processor, its caches and the memory
// busy and check every result, so an unstable machine (overclock, undervolt,
// failing memory, overheating) shows up as errors and not only as heat.
//
//   Cpu     integer arithmetic, shifts, multiplies and divisions
//   Fpu     floating point (multiply, add, divide, square root)
//   Cache   a working set the size of a core's L2, written and read back
//   Memory  a large share of free memory, written and read back
//
// Every kernel is deterministic: the integer and floating-point ones are
// compared with the result each thread got for the same input when the test
// started; the pattern ones with the pattern itself.
enum class StressKind { Cpu = 0, Fpu = 1, Cache = 2, Memory = 3 };
inline constexpr int kStressKinds = 4;

// The kernels, exposed for the tests.
uint64_t integerKernel(uint64_t seed, int rounds);
uint64_t floatKernel(uint64_t seed, int rounds);
// Word `index` of the test pattern for `seed`: every word differs, and so
// does every pass (seed), so stale data never reads as correct.
uint64_t patternWord(size_t index, uint64_t seed);
void fillPattern(uint64_t* words, size_t count, uint64_t seed);
// Words that do not hold the pattern; the first one's index in `firstBad`.
size_t verifyPattern(const uint64_t* words, size_t count, uint64_t seed, size_t* firstBad = nullptr);

struct StressConfig {
  std::array<bool, kStressKinds> kinds{{true, true, true, false}};
  int threads = 0;            // 0 = one per logical CPU
  uint64_t memoryBytes = 0;   // Memory: all threads together
  uint64_t cacheBytes = 0;    // Cache: per thread; 0 = 256 KiB
  int sliceMs = 1000;         // time on one load before the thread moves to the next
  bool lowerPriority = true;  // nice the workers, so the desktop stays usable
};

struct StressError {
  enum class What {
    Unrepeatable,  // the same calculation run twice in a row disagreed
    Differs,       // a calculation gave another result than at the start
    Pattern,       // memory or cache words read back wrong
  };
  StressKind kind = StressKind::Cpu;
  What what = What::Differs;
  int thread = 0;
  int input = 0;            // Differs: which of the inputs
  uint64_t words = 0;       // Pattern: how many words were wrong
  uint64_t byteOffset = 0;  // Pattern: the first wrong word, in the thread's buffer
  uint64_t expected = 0, read = 0;
};

struct StressCounters {
  std::array<uint64_t, kStressKinds> rounds{};  // checked rounds completed
  std::array<uint64_t, kStressKinds> errors{};  // rounds (or words, for patterns) that came out wrong
  uint64_t totalErrors() const;
};

class StressEngine {
 public:
  StressEngine() = default;
  ~StressEngine();
  StressEngine(const StressEngine&) = delete;
  StressEngine& operator=(const StressEngine&) = delete;

  // Starts the workers. False (with `error`) when no load is selected or the
  // memory cannot be reserved; a running test is stopped first.
  bool start(const StressConfig& config, std::string* error = nullptr);
  // Stops and joins the workers (each checks the flag every few ms).
  void stop();
  bool running() const { return !workers_.empty(); }

  int threads() const { return running() ? threadCount_ : 0; }
  uint64_t memoryBytes() const { return memoryWords_ * sizeof(uint64_t); }
  StressCounters counters() const;
  // The first errors (at most 32), oldest first.
  std::vector<StressError> errors() const;

 private:
  // One worker's own state: the reference results it has established and
  // its cache-sized buffer.
  struct WorkerState {
    std::array<uint64_t, 8> intRef{}, fpRef{};
    uint32_t intKnown = 0, fpKnown = 0;  // bit s: reference for input s established
    std::vector<uint64_t> cache;
  };
  void worker(int index);
  bool runRound(int index, StressKind kind, uint64_t round, WorkerState& w);
  void report(const StressError& e, uint64_t count);

  StressConfig config_;
  std::vector<StressKind> enabled_;
  std::vector<std::thread> workers_;
  std::atomic<bool> stop_{false};
  int threadCount_ = 0;  // fixed before the workers start
  std::unique_ptr<uint64_t[]> memory_;
  size_t memoryWords_ = 0;  // memoryWordsPerThread_ * threadCount_
  size_t memoryWordsPerThread_ = 0;
  std::array<std::atomic<uint64_t>, kStressKinds> rounds_{};
  std::array<std::atomic<uint64_t>, kStressKinds> errors_{};
  mutable std::mutex errorMutex_;
  std::vector<StressError> errorLog_;
};

// Throttling seen during a load: the kernel's thermal throttle counters
// going up (Intel), or the processor clock falling well below the highest it
// held under the same load.
struct LoadSample {
  double t = 0;                           // seconds
  double cpuMhz = 0;                      // average over the cores; 0 unknown
  double cpuTemp = 0;                     // °C; NaN unknown
  std::optional<uint64_t> throttleCount;  // sum of the thermal_throttle counters
};

struct ThrottleEvent {
  enum class Kind { Counter, ClockDrop, Recovered };
  Kind kind = Kind::ClockDrop;
  double t = 0;
  double fromMhz = 0, toMhz = 0;  // ClockDrop: the highest clock under load and the clock now
  double temp = 0;                // °C at the time; NaN unknown
  uint64_t count = 0;             // Counter: new throttle events
};

class ThrottleDetector {
 public:
  // Seconds of load before the clock counts (boost settles first), the
  // samples averaged, and how far below the highest average is a drop.
  explicit ThrottleDetector(double warmup = 3, size_t window = 5, double dropRatio = 0.9)
      : warmup_(warmup), window_(window), dropRatio_(dropRatio) {}
  void reset();
  std::vector<ThrottleEvent> push(const LoadSample& s);
  bool throttled() const { return dropped_; }
  double highestMhz() const { return best_; }
  double lowestMhz() const { return lowest_; }  // lowest average after warm-up; 0 none
  int drops() const { return drops_; }
  uint64_t counterEvents() const { return counted_; }

 private:
  double warmup_;
  size_t window_;
  double dropRatio_;
  double start_ = -1;
  std::vector<double> recent_;
  double best_ = 0, lowest_ = 0;
  bool dropped_ = false;
  int drops_ = 0;
  std::optional<uint64_t> lastCount_;
  uint64_t counted_ = 0;
};

// Sum of /sys/devices/system/cpu/cpu*/thermal_throttle/{core,package}_throttle_count
// (Intel only); nullopt where the kernel has none.
std::optional<uint64_t> readThrottleCount(const SysFs& fs);

// NVIDIA clock limit reasons (nvmlClocksEventReasons) a load can run into.
inline constexpr uint64_t kGpuPowerCap = 0x4;
inline constexpr uint64_t kGpuHwSlowdown = 0x8;
inline constexpr uint64_t kGpuThermal = 0x20;
inline constexpr uint64_t kGpuHwThermal = 0x40;
inline constexpr uint64_t kGpuPowerBrake = 0x80;
inline constexpr uint64_t kGpuHeatReasons = kGpuHwSlowdown | kGpuThermal | kGpuHwThermal;

// NVIDIA clock limit reasons that mean throttling under load (thermal,
// power, hardware slowdown), newly set in `now` compared with `before`.
uint64_t newGpuThrottle(uint64_t before, uint64_t now);

}  // namespace lhw
