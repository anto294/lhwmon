#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "Storage.h"

// Disk benchmark: how fast a drive reads and writes, past every cache of
// the system (O_DIRECT), sequentially in big blocks and at random in small
// ones.
//
// Reading never changes anything: it goes to the whole drive, opened
// read-only. That needs read access to /dev/<drive>, which ordinary users
// lack, so without it the reads go through lhwmon-helper ("disk-read", see
// Privileged.h) in short chunks.
//
// Writing goes only to a scratch file in a folder the user can write to,
// never to the drive itself. The file is created already deleted
// (O_TMPFILE, or unlinked at once), so nothing is left behind even after a
// crash, and every byte written is read back and checked at the end.
namespace lhw {

struct DiskTestSpec {
  const char* id;  // "read.seq.q8", ..., "write.rand.q1"
  bool write;
  bool sequential;
  uint32_t block;  // bytes; 0: the drive's logical block (access time)
  int depth;       // requests in flight
};
// Reads first (sequential, random, access time), then writes.
const std::vector<DiskTestSpec>& diskTests();
const DiskTestSpec* diskSpec(const std::string& id);

constexpr uint32_t kDiskPage = 4096;  // pattern and alignment unit

struct DiskSample {
  uint64_t ops = 0, bytes = 0;
  double seconds = 0;     // measured time, the final flush included for writes
  double latencySum = 0;  // seconds, summed over the ops
  double latencyMax = 0;
  uint64_t next = 0;  // sequential tests: where the next chunk starts
  bool ok = true;
  std::string error;

  double megabytesPerSecond() const { return seconds > 0 ? static_cast<double>(bytes) / seconds / 1e6 : 0; }
  double iops() const { return seconds > 0 ? static_cast<double>(ops) / seconds : 0; }
  double latency() const { return ops > 0 ? latencySum / static_cast<double>(ops) : 0; }  // mean, seconds
  // Adds a later chunk of the same test.
  void add(const DiskSample& more);
};
// "ops bytes us latency-sum-us latency-max-us next", the helper's answer.
std::string formatDiskSample(const DiskSample& s);
std::optional<DiskSample> parseDiskSample(const std::string& text);

// What the write tests put at `offset` (both multiples of kDiskPage):
// incompressible bytes stamped with their own offset, so a block written to
// the wrong place, a stale one or a zeroed one is caught on read-back.
void diskPattern(uint64_t offset, uint8_t* out, size_t size);
bool diskPatternMatches(uint64_t offset, const uint8_t* data, size_t size);

struct DiskTarget {
  int fd = -1;
  uint64_t span = 0;          // bytes the tests may touch
  uint32_t logicalBlock = 0;  // the smallest direct read
  bool direct = false;        // O_DIRECT took: no page cache in the way
  int openErrno = 0;          // why opening failed (EACCES: no permission)
};
// A block device or a file, read-only, O_DIRECT when the file system takes
// it (tmpfs does not: then direct is false). fd < 0 on failure, with
// `error` and openErrno (EACCES: ask the helper).
DiskTarget openDiskForReading(const std::string& path, std::string* error);
// A scratch file of `size` bytes in `directory`, already deleted, space
// reserved. fd < 0 on failure.
DiskTarget openDiskScratch(const std::string& directory, uint64_t size, std::string* error);
void closeDiskTarget(DiskTarget& target);

// The pages of a scratch file that the write tests have written: these, and
// no others, must read back the same. Any thread may mark.
class DiskPages {
 public:
  explicit DiskPages(uint64_t bytes) : count_(static_cast<size_t>(bytes / kDiskPage)), written_(count_) {}
  void mark(uint64_t offset, uint64_t size);
  bool has(size_t page) const { return page < count_ && written_[page].load(std::memory_order_relaxed); }
  size_t size() const { return count_; }
  bool empty() const;

 private:
  size_t count_;
  std::vector<std::atomic<bool>> written_;
};

// Runs one test against `target` for `seconds` (or until `cancel`).
// Sequential tests start at `start` and wrap around the span; random ones
// seed their offsets with it. Writes take their bytes from diskPattern()
// and are marked in `written` as they succeed.
DiskSample runDiskTest(const DiskTarget& target, const DiskTestSpec& spec, double seconds, uint64_t start,
                       const std::atomic<bool>* cancel = nullptr, DiskPages* written = nullptr);
// Reads the written pages back and checks them against diskPattern(); ok
// false with the offset in `error` at the first one that differs.
DiskSample verifyDiskScratch(const DiskTarget& target, const DiskPages& written,
                             const std::atomic<bool>* cancel = nullptr);

// The mounted file system (index into `filesystems`) holding `path`: the
// one with the longest mount point that is a prefix of it; -1 if none.
int filesystemOf(const std::vector<MountedFs>& filesystems, const std::string& path);
// The same for the folder `path` really is, now: links are followed ("/home"
// can lead to another drive) and every mount counts, so that a folder on a
// network share, in memory or on a pool of drives is on none of them. -1
// too when there is no such folder.
int filesystemHolding(const SysFs& fs, const std::vector<MountedFs>& filesystems, const std::string& path);
// Space the scratch file may take: what the user may still write, less a
// margin (1 GiB or 5 % of the file system, the larger), never more than
// `wanted`. 0 when it does not fit.
uint64_t diskScratchSize(const FsUsage& usage, uint64_t wanted);

struct DiskBenchConfig {
  std::string drive;       // kernel name, "nvme0n1"
  std::string devicePath;  // "/dev/nvme0n1" (tests: a file)
  std::vector<std::string> tests;
  double secondsPerTest = 5;
  std::string writeDirectory;  // the write tests' folder ("" skips them)
  uint64_t writeBytes = uint64_t{1} << 30U;
  // Sends a helper request and returns the rest of its "ok" line; set when
  // the helper runs. Used for the reads when the drive cannot be opened.
  std::function<std::optional<std::string>(const std::string& request, std::string* error)> helper;
};

struct DiskResult {
  std::string id;
  DiskSample sample;
  bool viaHelper = false;
  bool direct = true;
};

struct DiskProgress {
  int done = 0, total = 0;
  std::string current;  // test id, "verify" while the written data is checked
  double fraction = 0;  // of the current test
};

// Runs a config's tests on a thread of its own, one after another.
class DiskBenchRunner {
 public:
  DiskBenchRunner() = default;
  ~DiskBenchRunner();
  DiskBenchRunner(const DiskBenchRunner&) = delete;
  DiskBenchRunner& operator=(const DiskBenchRunner&) = delete;

  bool start(const DiskBenchConfig& config, std::string* error = nullptr);
  void cancel();
  bool running() const { return !finished_.load(); }
  DiskProgress progress() const;
  std::vector<DiskResult> results() const;
  // Set when the written data did not read back the same: the drive, its
  // cable or the memory corrupts data.
  bool verifyFailed() const { return verifyFailed_.load(); }
  // Empty when every test could run; otherwise why the first one could not.
  std::string error() const;

 private:
  void run();
  DiskResult readTest(const DiskTestSpec& spec, DiskTarget& target, bool& triedOpen, std::string& openError);
  void publish(DiskResult r);
  void setCurrent(const std::string& id, int done);

  DiskBenchConfig config_;
  uint64_t readNext_ = 0;  // where the next sequential read starts
  std::thread thread_;
  std::atomic<bool> cancel_{false};
  std::atomic<bool> finished_{true};
  std::atomic<bool> verifyFailed_{false};
  std::chrono::steady_clock::time_point testStart_;
  mutable std::mutex mutex_;
  std::vector<DiskResult> results_;
  DiskProgress progress_;
  std::string error_;
};

}  // namespace lhw
