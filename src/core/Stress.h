#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace lhw {

class SysFs;
struct CpuInfo;

// Stability test: loads that keep the processor, its caches and the memory
// busy and check every result, so an unstable machine (overclock, undervolt,
// failing memory, overheating) shows up as errors and not only as heat.
//
//   Cpu     integer arithmetic, shifts, multiplies and divisions
//   Fpu     floating point (multiply, add, divide, square root)
//   Cache   a working set the size of a core's L2, written and read back
//   Memory  a large share of free memory, written and read back
//   SmallFft  fast Fourier transforms of 1K to 16K points (16 to 256 KiB:
//             inside the core's caches): the most heat and power per core,
//             finds an unstable core voltage or clock
//   LargeFft  transforms of 64K to 512K points (4 to 32 MiB a thread with
//             their buffers): the cores, the memory controller and the
//             memory together
//   Matrix    dense matrix multiplication (384 x 384, doubles) with a
//             register-blocked kernel: fused multiply-add near the
//             processor's peak, the highest power draw, for the power
//             delivery and the cooling
//
// Every kernel is deterministic: the integer and floating-point ones are
// compared with the result each thread got for the same input when the test
// started; the pattern ones with the pattern itself. The transforms are
// also run back (forward then inverse must give the input again) and the
// matrix product must match a checksum, so even a first wrong answer shows.
enum class StressKind { Cpu = 0, Fpu = 1, Cache = 2, Memory = 3, SmallFft = 4, LargeFft = 5, Matrix = 6 };
inline constexpr int kStressKinds = 7;

// The vector instructions the transforms and the matrix use (Fpu picks
// AVX2 + FMA by itself where present). Wider vectors draw more power, so a setting that holds
// with one may fail with another. x86-64 only; elsewhere always Auto.
enum class StressIsa { Auto = 0, Avx512 = 1, Avx2 = 2, Sse2 = 3 };
bool stressIsaAvailable(StressIsa isa);
StressIsa resolveIsa(StressIsa isa);       // Auto: the widest available
const char* stressIsaName(StressIsa isa);  // "AVX-512", "AVX2 + FMA", "SSE2", "" for Auto

// The kernels, exposed for the tests.
uint64_t integerKernel(uint64_t seed, int rounds);
uint64_t floatKernel(uint64_t seed, int rounds);
// Word `index` of the test pattern for `seed`: every word differs, and so
// does every pass (seed), so stale data never reads as correct.
uint64_t patternWord(size_t index, uint64_t seed);
void fillPattern(uint64_t* words, size_t count, uint64_t seed);
// Words that do not hold the pattern; the first one's index in `firstBad`.
size_t verifyPattern(const uint64_t* words, size_t count, uint64_t seed, size_t* firstBad = nullptr);

// Forward then inverse transform of `points` complex values (a power of
// two) made from `seed`; returns a hash of the result and, in `error`, the
// largest difference from the input (about 1e-15 on a healthy machine).
// `work` keeps the buffers and twiddle factors between calls.
struct FftWork {
  std::vector<double> re, im, tempRe, tempIm, twiddleRe, twiddleIm;
};
uint64_t fftKernel(uint64_t seed, size_t points, StressIsa isa, FftWork& work, double* error);
// C = A x B for n x n matrices made from `seed`; returns a hash of C and,
// in `error`, the relative difference between the sum of C and the same
// sum worked out from the sums of A's columns and B's rows.
struct MatrixWork {
  std::vector<double> a, b, c, panel;
};
uint64_t matrixKernel(uint64_t seed, int n, StressIsa isa, MatrixWork& work, double* error);

struct StressConfig {
  std::array<bool, kStressKinds> kinds{{true, true, true, false}};
  int threads = 0;            // 0 = one per logical CPU
  uint64_t memoryBytes = 0;   // Memory: all threads together
  uint64_t cacheBytes = 0;    // Cache: per thread; 0 = 256 KiB
  int sliceMs = 1000;         // time on one load before the thread moves to the next
  bool lowerPriority = true;  // nice the workers, so the desktop stays usable
  StressIsa isa = StressIsa::Auto;
  // Variable load: every thread runs and rests together, in steps of
  // 0.1 to 2 seconds, so the power draw jumps up and down.
  bool variableLoad = false;
  // Core by core: a single thread on one core at a time (the logical CPU
  // listed for it), `coreSeconds` each, round and round. One core alone
  // runs at its highest boost clock, where per-core settings fail.
  std::vector<int> cores;
  double coreSeconds = 0;
};

// Core by core: how long each core has run and what it got wrong.
struct CoreRun {
  int cpu = 0;
  double seconds = 0;
  uint64_t errors = 0;
};

struct StressError {
  enum class What {
    Unrepeatable,  // the same calculation run twice in a row disagreed
    Differs,       // a calculation gave another result than at the start
    Pattern,       // memory or cache words read back wrong
    RoundTrip,     // a transform run back did not give its input, or a product missed its checksum
  };
  StressKind kind = StressKind::Cpu;
  What what = What::Differs;
  int thread = 0;
  int input = 0;            // Differs: which of the inputs
  uint64_t words = 0;       // Pattern: how many words were wrong
  uint64_t byteOffset = 0;  // Pattern: the first wrong word, in the thread's buffer
  uint64_t expected = 0, read = 0;
  double deviation = 0;  // RoundTrip: how far off
  int cpu = -1;          // core by core: the logical CPU the thread was on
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
  // Core by core: the logical CPU in use (-1 otherwise) and every core's
  // time and errors so far, in the order of config.cores.
  int currentCpu() const { return currentCpu_.load(); }
  std::vector<CoreRun> coreRuns() const;
  StressIsa isa() const { return isa_; }

 private:
  // One worker's own state: the reference results it has established and
  // its cache-sized buffer.
  struct WorkerState {
    std::array<uint64_t, 8> intRef{}, fpRef{};
    uint32_t intKnown = 0, fpKnown = 0;  // bit s: reference for input s established
    std::vector<uint64_t> cache;
    // Transforms and matrix: reference per (kind, size, input).
    std::map<uint64_t, uint64_t> refs;
    FftWork fft;
    MatrixWork matrix;
  };
  void worker(int index);
  // Moves the calling thread to `cpu`; false where that is not allowed.
  static bool pinTo(int cpu);
  // Variable load: whether this moment is a resting one.
  bool resting() const;
  bool checked(int index, StressKind kind, uint64_t key, uint64_t got, double error, double limit, WorkerState& w,
               const std::function<uint64_t()>& again);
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
  StressIsa isa_ = StressIsa::Auto;
  std::chrono::steady_clock::time_point started_;
  std::atomic<int> currentCpu_{-1};
  std::vector<CoreRun> coreRuns_;  // guarded by errorMutex_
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

// Where a test stops by itself unless the user says otherwise, in °C. 95: a
// processor gets there when its cooling is not up to the load. Not so the
// Ryzen 7000 and 9000 made of desktop parts: they go faster until they are at
// the limit AMD gave them, and stay there. Theirs is 5 °C above it, where
// their own control would have failed.
double stressTemperatureLimit(const CpuInfo& cpu);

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
