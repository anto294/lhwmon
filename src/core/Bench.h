#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "SystemInfo.h"

namespace lhw {

// Benchmarks: how fast the memory, the caches and the processor are, as
// numbers to compare with earlier runs (after a change of settings, memory
// timings, cooling, kernel) or with another machine. Every test checks its
// own result, so a figure from a machine that computes wrong is never shown
// as a valid one.
enum class BenchGroup { Memory = 0, Cache = 1, Processor = 2, Crypto = 3, Compression = 4 };
inline constexpr int kBenchGroups = 5;

struct BenchSpec {
  const char* id;  // stable, saved with the results: "memory.read"
  BenchGroup group;
  const char* unit;  // "GB/s", "ns", "Mop/s", "GFLOPS", "MB/s"
  bool higherIsBetter;
  bool allThreads;  // runs on every thread (otherwise on one)
};

// Every test, in the order they run and are shown:
//   memory.read / .write / .copy   GB/s, all threads, a buffer well over the caches
//   memory.latency                 ns, one thread, random reads across that buffer
//   cache.l1/.l2/.l3.read          GB/s, all threads, a working set inside that level
//   cache.l1/.l2/.l3.latency       ns, one thread
//   cpu.integer.single / .multi    Mop/s: millions of rounds of an integer mix
//                                  (multiply, divide, shift, popcount, branches)
//   cpu.fma.single / .multi        GFLOPS: double-precision multiply-add
//   crypto.aes256                  MB/s, AES-256 in counter mode, all threads
//   crypto.sha3-256                MB/s, SHA3-256, all threads
//   compress.pack / .unpack        MB/s of uncompressed data, LZ77, all threads
const std::vector<BenchSpec>& benchTests();
const BenchSpec* benchSpec(const std::string& id);

// How much better `now` is than `before`, in percent: positive better,
// negative worse, whichever way the unit goes. 0 when either is missing.
double benchChange(const BenchSpec& spec, double before, double now);

// ---- Building blocks, exposed for the tests -------------------------------

// AES-256 (FIPS 197). Uses the processor's AES instructions (x86 AES-NI,
// ARMv8 crypto extension) where present, unless `software`.
class Aes256 {
 public:
  explicit Aes256(const uint8_t key[32], bool software = false);
  void encryptBlock(const uint8_t in[16], uint8_t out[16]) const;
  // Counter mode: XORs `data` with the key stream of blocks nonce || counter
  // (both big-endian); the same call encrypts and decrypts.
  void ctr(uint8_t* data, size_t size, uint64_t nonce, uint64_t counter) const;
  bool hardware() const { return hardware_; }
  static bool hardwareAvailable();

 private:
  alignas(16) uint8_t roundKeys_[240];
  bool hardware_ = false;
};

// SHA3-256 (FIPS 202).
void sha3_256(const uint8_t* data, size_t size, uint8_t digest[32]);

// A fast LZ77 compressor (byte-oriented, 64 KiB window). Decompression
// returns false on damaged input or when it does not fill `outSize` exactly.
std::vector<uint8_t> lzCompress(const uint8_t* data, size_t size);
bool lzDecompress(const uint8_t* data, size_t size, uint8_t* out, size_t outSize);

// Text-like test data (words, numbers, punctuation) that compresses about
// as well as ordinary documents do.
std::vector<uint8_t> benchText(size_t size, uint64_t seed);

// What each thread of a cache bandwidth test works on.
struct CacheWork {
  int cpu = -1;        // the logical CPU to run on; -1 any
  uint64_t bytes = 0;  // its own buffer
};
// One entry for each thread of a test of the cache at `level`: buffers that
// all together stay in those caches, and that each core's own caches below
// cannot hold. With a thread for every logical CPU each is given its CPU,
// as the cores of a hybrid processor need different amounts; those without
// a cache at that level get none. Empty: no such level.
std::vector<CacheWork> cacheWork(const std::vector<CacheInfo>& caches, int level, int threads);

// ---- Running ----------------------------------------------------------------

struct BenchConfig {
  std::vector<std::string> tests;  // ids; empty = all
  int threads = 0;                 // 0 = one per logical CPU
  double secondsPerTest = 1.0;
  uint64_t memoryBytes = 0;       // the memory tests' buffer; 0 = 512 MiB
  std::vector<CacheInfo> caches;  // the processor's, to size the cache tests
};

struct BenchResult {
  std::string id;
  double value = 0;
  bool ok = true;           // false: the test computed a wrong result (value not valid)
  uint64_t workingSet = 0;  // bytes the test works on (memory and cache tests)
  bool perThread = false;   // workingSet is each thread's
  double ratio = 0;         // compression: uncompressed / compressed size
  std::string engine;       // AES: "AES-NI", "ARMv8 Crypto" or "" (plain code)
};

struct BenchProgress {
  int done = 0, total = 0;
  std::string current;  // the test running, "" when none
};

// Runs the tests on a thread of its own, one after the other.
class BenchRunner {
 public:
  BenchRunner() = default;
  ~BenchRunner();
  BenchRunner(const BenchRunner&) = delete;
  BenchRunner& operator=(const BenchRunner&) = delete;

  // False (with `error`) when no known test is chosen or the memory cannot
  // be reserved; a run in progress is cancelled first.
  bool start(const BenchConfig& config, std::string* error = nullptr);
  // Stops at the next check (a few ms) and waits for the thread.
  void cancel();
  bool running() const { return !finished_.load(); }
  bool cancelled() const { return cancel_.load(); }
  int threads() const { return threads_; }
  BenchProgress progress() const;
  std::vector<BenchResult> results() const;  // the tests finished so far

 private:
  // A chunk of work of a test's thread; returns the units done (bytes,
  // steps, rounds, flops), 0 when the result was wrong.
  using Batch = std::function<uint64_t()>;
  struct Measured {
    double perSecond = 0;
    bool ok = true;
  };
  void run();
  BenchResult runTest(const BenchSpec& spec);
  // `make(i)` runs on thread i before the clock starts: it prepares the
  // thread's data and returns its batch.
  Measured parallel(int threads, const std::function<Batch(int)>& make) const;
  Measured latency(size_t bytes) const;

  BenchConfig config_;
  std::vector<const BenchSpec*> queue_;
  int threads_ = 0;
  std::thread thread_;
  std::atomic<bool> cancel_{false};
  std::atomic<bool> finished_{true};
  mutable std::mutex mutex_;
  std::vector<BenchResult> results_;
  BenchProgress progress_;
};

// ---- Saved runs ---------------------------------------------------------

struct BenchRun {
  int64_t time = 0;    // Unix time
  std::string label;   // the user's name for it; may be empty
  std::string cpu;     // processor model
  std::string system;  // "Arch Linux, kernel 6.17.1"
  int threads = 0;
  std::map<std::string, double> values;  // test id -> result (valid ones only)
};

// A text file of runs, oldest first; unknown lines are skipped, so files
// from newer versions still load.
std::string serializeBenchRuns(const std::vector<BenchRun>& runs);
std::vector<BenchRun> parseBenchRuns(const std::string& text);

}  // namespace lhw
