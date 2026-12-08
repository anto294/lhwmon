#include "Stress.h"

#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <new>

#include "SysFs.h"

namespace lhw {

namespace {

// Round counts that keep one round in the low milliseconds, so stop() and
// the move to the next load are never long in coming.
constexpr int kIntRounds = 1 << 18;
constexpr int kFloatRounds = 4096;
constexpr int kSeeds = 8;
constexpr size_t kBlockWords = size_t{1} << 17;  // 1 MiB of memory between stop checks
constexpr size_t kMaxLoggedErrors = 32;

uint64_t splitmix(uint64_t x) {
  x += 0x9E3779B97F4A7C15ULL;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
  return x ^ (x >> 31);
}

uint64_t rotl(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }

uint64_t seedFor(uint64_t round) { return splitmix(0x5EED0000ULL + (round % kSeeds)); }

StressError patternError(StressKind kind, int thread, uint64_t words, size_t first, uint64_t seed, uint64_t read) {
  StressError e;
  e.kind = kind;
  e.what = StressError::What::Pattern;
  e.thread = thread;
  e.words = words;
  e.byteOffset = static_cast<uint64_t>(first) * sizeof(uint64_t);
  e.expected = patternWord(first, seed);
  e.read = read;
  return e;
}

}  // namespace

uint64_t StressCounters::totalErrors() const {
  uint64_t n = 0;
  for (uint64_t e : errors) n += e;
  return n;
}

uint64_t integerKernel(uint64_t seed, int rounds) {
  uint64_t a = seed | 1;
  uint64_t b = splitmix(seed) | 1;
  uint64_t c = ~seed;
  uint64_t h = 0;
  for (int i = 0; i < rounds; i++) {
    a = a * 6364136223846793005ULL + 1442695040888963407ULL;
    b ^= b << 13;
    b ^= b >> 7;
    b ^= b << 17;
    c += (a >> 33) / ((b & 0xFFFF) | 1);
    h = rotl(h ^ a ^ c, 29) + static_cast<uint64_t>(__builtin_popcountll(b));
    if ((h & 1) != 0)
      c ^= a;
    else
      c -= b;
  }
  return h ^ a ^ b ^ c;
}

// The x86-64 build also gets an AVX2/FMA copy of the floating-point kernel,
// picked at load time where the processor has it: that is the load that
// heats a modern core the most. Each thread compares with itself, so the
// two copies giving different (equally valid) results does not matter.
#if defined(__x86_64__) && defined(__GNUC__) && !defined(__clang__) && defined(__linux__)
__attribute__((target_clones("arch=x86-64-v3", "default")))
#endif
uint64_t floatKernel(uint64_t seed, int rounds) {
  constexpr int kLanes = 128;
  double x[kLanes];
  double y[kLanes];
  for (int i = 0; i < kLanes; i++) {
    // Start points in (0.1, 0.9): the logistic map below stays in (0, 1).
    const double u = static_cast<double>(splitmix(seed + static_cast<uint64_t>(i)) >> 11) * 0x1p-53;
    x[i] = 0.1 + 0.8 * u;
    y[i] = 1.0 + u;
  }
  for (int r = 0; r < rounds; r++) {
    for (int i = 0; i < kLanes; i++) {
      const double v = 3.9 * x[i] * (1.0 - x[i]);
      x[i] = v;
      y[i] = y[i] * 0.5 + std::sqrt(v) / (1.0 + v);
    }
  }
  uint64_t h = seed;
  for (int i = 0; i < kLanes; i++) {
    uint64_t bx = 0;
    uint64_t by = 0;
    std::memcpy(&bx, &x[i], sizeof bx);
    std::memcpy(&by, &y[i], sizeof by);
    h = splitmix(h ^ bx) ^ by;
  }
  return h;
}

uint64_t patternWord(size_t index, uint64_t seed) {
  return splitmix(seed ^ (static_cast<uint64_t>(index) * 0xD6E8FEB86659FD93ULL));
}

void fillPattern(uint64_t* words, size_t count, uint64_t seed) {
  for (size_t i = 0; i < count; i++) words[i] = patternWord(i, seed);
}

size_t verifyPattern(const uint64_t* words, size_t count, uint64_t seed, size_t* firstBad) {
  size_t bad = 0;
  for (size_t i = 0; i < count; i++) {
    if (words[i] != patternWord(i, seed)) {
      if (bad == 0 && firstBad) *firstBad = i;
      bad++;
    }
  }
  return bad;
}

StressEngine::~StressEngine() { stop(); }

bool StressEngine::start(const StressConfig& config, std::string* error) {
  stop();
  config_ = config;
  enabled_.clear();
  for (int k = 0; k < kStressKinds; k++) {
    if (!config.kinds[static_cast<size_t>(k)]) continue;
    if (static_cast<StressKind>(k) == StressKind::Memory && config.memoryBytes < (uint64_t{1} << 20)) continue;
    enabled_.push_back(static_cast<StressKind>(k));
  }
  if (enabled_.empty()) {
    if (error) *error = "no load selected";
    return false;
  }
  int n = config.threads > 0 ? config.threads : static_cast<int>(std::thread::hardware_concurrency());
  n = std::max(n, 1);

  memory_.reset();
  memoryWords_ = 0;
  if (std::find(enabled_.begin(), enabled_.end(), StressKind::Memory) != enabled_.end()) {
    // Whole per-thread regions; not touched here (the workers write them),
    // so reserving even many GiB returns at once.
    const size_t per = static_cast<size_t>(config.memoryBytes / sizeof(uint64_t)) / static_cast<size_t>(n);
    memoryWordsPerThread_ = per;
    memoryWords_ = per * static_cast<size_t>(n);
    memory_.reset(new (std::nothrow) uint64_t[memoryWords_]);
    if (!memory_) {
      memoryWords_ = 0;
      if (error) *error = "not enough memory";
      return false;
    }
  }

  for (auto& r : rounds_) r = 0;
  for (auto& e : errors_) e = 0;
  {
    const std::lock_guard<std::mutex> lock(errorMutex_);
    errorLog_.clear();
  }
  stop_ = false;
  threadCount_ = n;
  workers_.reserve(static_cast<size_t>(n));
  for (int i = 0; i < n; i++) workers_.emplace_back(&StressEngine::worker, this, i);
  return true;
}

void StressEngine::stop() {
  stop_ = true;
  for (auto& t : workers_) {
    if (t.joinable()) t.join();
  }
  workers_.clear();
  memory_.reset();
  memoryWords_ = memoryWordsPerThread_ = 0;
}

StressCounters StressEngine::counters() const {
  StressCounters c;
  for (size_t k = 0; k < kStressKinds; k++) {
    c.rounds[k] = rounds_[k].load();
    c.errors[k] = errors_[k].load();
  }
  return c;
}

std::vector<StressError> StressEngine::errors() const {
  const std::lock_guard<std::mutex> lock(errorMutex_);
  return errorLog_;
}

void StressEngine::report(const StressError& e, uint64_t count) {
  errors_[static_cast<size_t>(e.kind)] += count;
  const std::lock_guard<std::mutex> lock(errorMutex_);
  if (errorLog_.size() < kMaxLoggedErrors) errorLog_.push_back(e);
}

void StressEngine::worker(int index) {
  // Below the desktop: the test still gets every idle cycle.
  if (config_.lowerPriority) ::setpriority(PRIO_PROCESS, static_cast<id_t>(::syscall(SYS_gettid)), 10);
  WorkerState state;
  // Threads start on different loads, so a mix runs at any moment.
  size_t k = static_cast<size_t>(index) % enabled_.size();
  uint64_t round = static_cast<uint64_t>(index);
  const auto slice = std::chrono::milliseconds(std::max(config_.sliceMs, 10));
  while (!stop_) {
    const StressKind kind = enabled_[k];
    const auto until = std::chrono::steady_clock::now() + slice;
    do {
      if (!runRound(index, kind, round, state)) break;
      round++;
    } while (!stop_ && std::chrono::steady_clock::now() < until);
    k = (k + 1) % enabled_.size();
  }
}

bool StressEngine::runRound(int index, StressKind kind, uint64_t round, WorkerState& w) {
  const auto ki = static_cast<size_t>(kind);
  switch (kind) {
    case StressKind::Cpu:
    case StressKind::Fpu: {
      // The first time a thread meets an input it runs it twice: the two
      // must agree, and that result is the reference from then on.
      const bool isInt = kind == StressKind::Cpu;
      auto& ref = isInt ? w.intRef : w.fpRef;
      uint32_t& have = isInt ? w.intKnown : w.fpKnown;
      const size_t s = round % kSeeds;
      const uint64_t seed = seedFor(round);
      const auto run = [&] { return isInt ? integerKernel(seed, kIntRounds) : floatKernel(seed, kFloatRounds); };
      const uint64_t got = run();
      const uint32_t refBit = uint32_t{1} << s;
      if ((have & refBit) == 0) {
        const uint64_t again = run();
        if (again != got) {
          StressError e;
          e.kind = kind;
          e.what = StressError::What::Unrepeatable;
          e.thread = index;
          e.input = static_cast<int>(s);
          report(e, 1);
        } else {
          ref[s] = got;
          have |= refBit;
        }
      } else if (got != ref[s]) {
        StressError e;
        e.kind = kind;
        e.what = StressError::What::Differs;
        e.thread = index;
        e.input = static_cast<int>(s);
        e.expected = ref[s];
        e.read = got;
        report(e, 1);
      }
      rounds_[ki]++;
      return true;
    }
    case StressKind::Cache: {
      std::vector<uint64_t>& cache = w.cache;
      if (cache.empty()) {
        const uint64_t bytes = config_.cacheBytes ? config_.cacheBytes : uint64_t{256} * 1024;
        cache.resize(std::max<size_t>(static_cast<size_t>(bytes / sizeof(uint64_t)), 512));
      }
      for (int pass = 0; pass < 16 && !stop_; pass++) {
        const uint64_t seed =
            splitmix((round << 8) ^ static_cast<uint64_t>(pass) ^ (static_cast<uint64_t>(index) << 40));
        fillPattern(cache.data(), cache.size(), seed);
        size_t first = 0;
        if (const size_t bad = verifyPattern(cache.data(), cache.size(), seed, &first); bad > 0) {
          report(patternError(kind, index, bad, first, seed, cache[first]), bad);
        }
      }
      rounds_[ki]++;
      return !stop_;
    }
    case StressKind::Memory: {
      const size_t per = memoryWordsPerThread_;
      if (per == 0) return false;
      uint64_t* base = memory_.get() + per * static_cast<size_t>(index);
      const uint64_t seed = splitmix(round ^ (static_cast<uint64_t>(index) << 48) ^ 0xA5A5A5A5ULL);
      // The pattern is a function of the absolute word index: fill and
      // verify in blocks, checking for stop() between them.
      for (size_t at = 0; at < per; at += kBlockWords) {
        if (stop_) return false;
        const size_t n = std::min(kBlockWords, per - at);
        for (size_t i = 0; i < n; i++) base[at + i] = patternWord(at + i, seed);
      }
      uint64_t bad = 0;
      size_t first = 0;
      for (size_t at = 0; at < per; at += kBlockWords) {
        if (stop_) return false;
        const size_t n = std::min(kBlockWords, per - at);
        for (size_t i = 0; i < n; i++) {
          if (base[at + i] != patternWord(at + i, seed)) {
            if (bad == 0) first = at + i;
            bad++;
          }
        }
      }
      if (bad > 0) {
        report(patternError(kind, index, bad, first, seed, base[first]), bad);
      }
      rounds_[ki]++;
      return true;
    }
  }
  return false;
}

void ThrottleDetector::reset() {
  start_ = -1;
  recent_.clear();
  best_ = lowest_ = 0;
  dropped_ = false;
  drops_ = 0;
  lastCount_.reset();
  counted_ = 0;
}

std::vector<ThrottleEvent> ThrottleDetector::push(const LoadSample& s) {
  std::vector<ThrottleEvent> out;
  if (start_ < 0) start_ = s.t;
  if (s.throttleCount) {
    if (lastCount_ && *s.throttleCount > *lastCount_) {
      ThrottleEvent e;
      e.kind = ThrottleEvent::Kind::Counter;
      e.t = s.t;
      e.count = *s.throttleCount - *lastCount_;
      e.temp = s.cpuTemp;
      counted_ += e.count;
      out.push_back(e);
    }
    lastCount_ = s.throttleCount;
  }
  if (!(s.cpuMhz > 0) || s.t - start_ < warmup_) return out;
  recent_.push_back(s.cpuMhz);
  if (recent_.size() > window_) recent_.erase(recent_.begin());
  if (recent_.size() < window_) return out;
  double sum = 0;
  for (double v : recent_) sum += v;
  const double avg = sum / static_cast<double>(recent_.size());
  best_ = std::max(best_, avg);
  lowest_ = lowest_ > 0 ? std::min(lowest_, avg) : avg;
  // Back within half the margin counts as recovered: no flapping around
  // the threshold.
  const double recovered = 1.0 - (1.0 - dropRatio_) / 2;
  if (!dropped_ && avg < best_ * dropRatio_) {
    dropped_ = true;
    drops_++;
    ThrottleEvent e;
    e.kind = ThrottleEvent::Kind::ClockDrop;
    e.t = s.t;
    e.fromMhz = best_;
    e.toMhz = avg;
    e.temp = s.cpuTemp;
    out.push_back(e);
  } else if (dropped_ && avg >= best_ * recovered) {
    dropped_ = false;
    ThrottleEvent e;
    e.kind = ThrottleEvent::Kind::Recovered;
    e.t = s.t;
    e.fromMhz = best_;
    e.toMhz = avg;
    e.temp = s.cpuTemp;
    out.push_back(e);
  }
  return out;
}

std::optional<uint64_t> readThrottleCount(const SysFs& fs) {
  // Core counters add up over the CPUs; the package one repeats on every
  // CPU of the package, so only the highest counts.
  uint64_t cores = 0;
  uint64_t package = 0;
  bool any = false;
  for (const std::string& e : fs.list("/sys/devices/system/cpu")) {
    if (e.size() < 4 || e.compare(0, 3, "cpu") != 0 || !std::isdigit(static_cast<unsigned char>(e[3]))) continue;
    const std::string base = "/sys/devices/system/cpu/" + e + "/thermal_throttle/";
    if (auto c = fs.readInt(base + "core_throttle_count")) {
      cores += static_cast<uint64_t>(std::max<int64_t>(*c, 0));
      any = true;
    }
    if (auto p = fs.readInt(base + "package_throttle_count")) {
      package = std::max(package, static_cast<uint64_t>(std::max<int64_t>(*p, 0)));
      any = true;
    }
  }
  if (!any) return std::nullopt;
  return cores + package;
}

uint64_t newGpuThrottle(uint64_t before, uint64_t now) {
  constexpr uint64_t kMeaningful = kGpuPowerCap | kGpuHeatReasons | kGpuPowerBrake;
  return now & ~before & kMeaningful;
}

}  // namespace lhw
