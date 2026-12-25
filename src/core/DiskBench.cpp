#include "DiskBench.h"

#include <fcntl.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cinttypes>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <set>

#include "SysFs.h"

namespace lhw {

namespace {

constexpr uint32_t kMiB = 1U << 20U;
constexpr uint32_t kPatternBytes = kMiB;  // the pattern repeats every MiB
using Clock = std::chrono::steady_clock;

uint64_t splitmix(uint64_t& x) {
  uint64_t z = (x += 0x9e3779b97f4a7c15ULL);
  z = (z ^ (z >> 30U)) * 0xbf58476d1ce4e5b9ULL;
  z = (z ^ (z >> 27U)) * 0x94d049bb133111ebULL;
  return z ^ (z >> 31U);
}

const uint8_t* patternBase() {
  static const std::vector<uint8_t> base = [] {
    std::vector<uint8_t> b(kPatternBytes);
    uint64_t seed = 0x6c68776d6f6e;  // fixed: a file written by one run reads back the same in the next
    for (size_t i = 0; i < b.size(); i += 8) {
      const uint64_t v = splitmix(seed);
      std::memcpy(b.data() + i, &v, 8);
    }
    return b;
  }();
  return base.data();
}

constexpr uint64_t kStampKey = 0xd6e8feb86659fd93ULL;

struct AlignedFree {
  void operator()(void* p) const { std::free(p); }
};
using Buffer = std::unique_ptr<uint8_t, AlignedFree>;

Buffer aligned(size_t size) {
  void* p = nullptr;
  if (::posix_memalign(&p, kDiskPage, std::max<size_t>(size, kDiskPage)) != 0) return nullptr;
  std::memset(p, 0, std::max<size_t>(size, kDiskPage));
  return Buffer(static_cast<uint8_t*>(p));
}

// pread/pwrite of a whole block, retried on EINTR.
ssize_t transfer(int fd, bool write, uint8_t* buf, size_t size, uint64_t offset) {
  for (;;) {
    const ssize_t n = write ? ::pwrite(fd, buf, size, static_cast<off_t>(offset))
                            : ::pread(fd, buf, size, static_cast<off_t>(offset));
    if (n < 0 && errno == EINTR) continue;
    return n;
  }
}

double since(Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); }

void fillTarget(DiskTarget& t, int fd, bool direct, std::string* error) {
  struct stat st{};
  if (::fstat(fd, &st) != 0) {
    t.openErrno = errno;
    *error = lhw::errnoText(errno);
    ::close(fd);
    return;
  }
  if (S_ISBLK(st.st_mode)) {
    uint64_t size = 0;
    int logical = 0;
    if (::ioctl(fd, BLKGETSIZE64, &size) != 0) size = 0;
    if (::ioctl(fd, BLKSSZGET, &logical) != 0 || logical <= 0) logical = 512;
    t.span = size;
    t.logicalBlock = static_cast<uint32_t>(logical);
  } else if (S_ISREG(st.st_mode)) {
    // Files: direct I/O wants the file system's block, 4 KiB covers them.
    t.span = static_cast<uint64_t>(st.st_size) / kDiskPage * kDiskPage;
    t.logicalBlock = kDiskPage;
  } else {
    *error = "not a drive or a file";
    t.openErrno = ENODEV;
    ::close(fd);
    return;
  }
  if (t.span < kMiB) {
    *error = "too small to measure";
    t.openErrno = EINVAL;
    ::close(fd);
    return;
  }
  if (!direct) ::posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
  t.fd = fd;
  t.direct = direct;
}

}  // namespace

const std::vector<DiskTestSpec>& diskTests() {
  static const std::vector<DiskTestSpec> tests = {
      {"read.seq.q8", false, true, kMiB, 8},     {"read.seq.q1", false, true, kMiB, 1},
      {"read.rand.q32", false, false, 4096, 32}, {"read.rand.q1", false, false, 4096, 1},
      {"read.access", false, false, 0, 1},       {"write.seq.q8", true, true, kMiB, 8},
      {"write.seq.q1", true, true, kMiB, 1},     {"write.rand.q32", true, false, 4096, 32},
      {"write.rand.q1", true, false, 4096, 1},
  };
  return tests;
}

const DiskTestSpec* diskSpec(const std::string& id) {
  for (const auto& s : diskTests()) {
    if (id == s.id) return &s;
  }
  return nullptr;
}

void DiskSample::add(const DiskSample& more) {
  ops += more.ops;
  bytes += more.bytes;
  seconds += more.seconds;
  latencySum += more.latencySum;
  latencyMax = std::max(latencyMax, more.latencyMax);
  next = more.next;
  if (!more.ok && ok) {
    ok = false;
    error = more.error;
  }
}

std::string formatDiskSample(const DiskSample& s) {
  auto us = [](double seconds) { return static_cast<uint64_t>(std::llround(seconds * 1e6)); };
  char buf[160];
  std::snprintf(buf, sizeof buf, "%" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64 " %" PRIu64, s.ops, s.bytes,
                us(s.seconds), us(s.latencySum), us(s.latencyMax), s.next);
  return buf;
}

std::optional<DiskSample> parseDiskSample(const std::string& text) {
  uint64_t v[6];
  const char* p = text.c_str();
  for (uint64_t& x : v) {
    while (*p == ' ') p++;
    if (*p < '0' || *p > '9') return std::nullopt;
    char* end = nullptr;
    errno = 0;
    x = std::strtoull(p, &end, 10);
    if (errno != 0 || end == p) return std::nullopt;
    p = end;
  }
  while (*p == ' ') p++;
  if (*p != '\0') return std::nullopt;
  DiskSample s;
  s.ops = v[0];
  s.bytes = v[1];
  s.seconds = static_cast<double>(v[2]) / 1e6;
  s.latencySum = static_cast<double>(v[3]) / 1e6;
  s.latencyMax = static_cast<double>(v[4]) / 1e6;
  s.next = v[5];
  return s;
}

void diskPattern(uint64_t offset, uint8_t* out, size_t size) {
  const uint8_t* base = patternBase();
  for (size_t p = 0; p + kDiskPage <= size; p += kDiskPage) {
    const uint64_t at = offset + p;
    std::memcpy(out + p, base + at % kPatternBytes, kDiskPage);
    const uint64_t check = at ^ kStampKey;
    std::memcpy(out + p, &at, 8);
    std::memcpy(out + p + 8, &check, 8);
  }
}

bool diskPatternMatches(uint64_t offset, const uint8_t* data, size_t size) {
  const uint8_t* base = patternBase();
  for (size_t p = 0; p + kDiskPage <= size; p += kDiskPage) {
    const uint64_t at = offset + p;
    const uint64_t check = at ^ kStampKey;
    if (std::memcmp(data + p, &at, 8) != 0 || std::memcmp(data + p + 8, &check, 8) != 0) return false;
    if (std::memcmp(data + p + 16, base + at % kPatternBytes + 16, kDiskPage - 16) != 0) return false;
  }
  return true;
}

DiskTarget openDiskForReading(const std::string& path, std::string* error) {
  DiskTarget t;
  std::string scratch;
  if (!error) error = &scratch;
  bool direct = true;
  int fd = ::open(path.c_str(), O_RDONLY | O_DIRECT | O_CLOEXEC | O_NOFOLLOW);
  if (fd < 0 && errno == EINVAL) {  // no direct I/O here (tmpfs)
    direct = false;
    fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
  }
  if (fd < 0) {
    t.openErrno = errno;
    *error = errno == ENOENT ? "no such device" : lhw::errnoText(errno);
    return t;
  }
  fillTarget(t, fd, direct, error);
  return t;
}

DiskTarget openDiskScratch(const std::string& directory, uint64_t size, std::string* error) {
  DiskTarget t;
  std::string scratch;
  if (!error) error = &scratch;
  size = size / kMiB * kMiB;
  if (size < kMiB) {
    *error = "no room for a test file";
    t.openErrno = ENOSPC;
    return t;
  }
  bool direct = true;
  int fd = ::open(directory.c_str(), O_TMPFILE | O_RDWR | O_DIRECT | O_CLOEXEC, 0600);
  if (fd < 0 && errno == EINVAL) {
    direct = false;
    fd = ::open(directory.c_str(), O_TMPFILE | O_RDWR | O_CLOEXEC, 0600);
  }
  if (fd < 0 && (errno == EOPNOTSUPP || errno == EISDIR || errno == EINVAL)) {
    // No O_TMPFILE on this file system: a named file, deleted at once.
    std::string name = directory + "/.lhwmon-disk-benchmark-XXXXXX";
    fd = ::mkostemp(name.data(), O_CLOEXEC);
    if (fd >= 0) {
      ::unlink(name.c_str());
      const int flags = ::fcntl(fd, F_GETFL);
      direct =
          flags >= 0 &&
          ::fcntl(fd, F_SETFL, static_cast<int>(static_cast<unsigned>(flags) | static_cast<unsigned>(O_DIRECT))) == 0;
    }
  }
  if (fd < 0) {
    t.openErrno = errno;
    *error = lhw::errnoText(errno);
    return t;
  }
  // Reserve the space now, so the test does not run out of it halfway.
  int rc = ::posix_fallocate(fd, 0, static_cast<off_t>(size));
  if (rc == EOPNOTSUPP || rc == EINVAL) rc = ::ftruncate(fd, static_cast<off_t>(size)) == 0 ? 0 : errno;
  if (rc != 0) {
    t.openErrno = rc;
    *error = lhw::errnoText(rc);
    ::close(fd);
    return t;
  }
  fillTarget(t, fd, direct, error);
  return t;
}

void closeDiskTarget(DiskTarget& target) {
  if (target.fd >= 0) ::close(target.fd);
  target.fd = -1;
}

void DiskPages::mark(uint64_t offset, uint64_t size) {
  for (uint64_t at = offset; at + kDiskPage <= offset + size; at += kDiskPage)
    if (const auto page = static_cast<size_t>(at / kDiskPage); page < count_)
      written_[page].store(true, std::memory_order_relaxed);
}

bool DiskPages::empty() const {
  return std::none_of(written_.begin(), written_.end(),
                      [](const std::atomic<bool>& w) { return w.load(std::memory_order_relaxed); });
}

DiskSample runDiskTest(const DiskTarget& target, const DiskTestSpec& spec, double seconds, uint64_t start,
                       const std::atomic<bool>* cancel, DiskPages* written) {
  DiskSample out;
  const uint32_t block = spec.block ? spec.block : std::max<uint32_t>(target.logicalBlock, 512);
  if (target.fd < 0 || target.span < block || (spec.write && block % kDiskPage != 0)) {
    out.ok = false;
    out.error = "nothing to measure";
    return out;
  }
  const uint64_t blocks = target.span / block;
  const uint64_t first = (start / block) % blocks;

  // Wake the drive (a disk may be spun down) before the clock starts.
  if (!spec.write) {
    Buffer warm = aligned(block);
    if (!warm || transfer(target.fd, false, warm.get(), block, first * block) != static_cast<ssize_t>(block)) {
      out.ok = false;
      out.error = warm ? lhw::errnoText(errno) : "out of memory";
      return out;
    }
  }

  struct Lane {
    uint64_t ops = 0;
    double latencySum = 0, latencyMax = 0;
    std::string error;
  };
  const int depth = std::max(1, spec.depth);
  std::vector<Lane> lanes(static_cast<size_t>(depth));
  std::atomic<uint64_t> counter{0};
  std::atomic<bool> failed{false};
  const Clock::time_point begin = Clock::now();
  const Clock::time_point deadline =
      begin + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(seconds));

  auto body = [&](int lane) {
    Lane& me = lanes[static_cast<size_t>(lane)];
    Buffer buf = aligned(block);
    if (!buf) {
      me.error = "out of memory";
      failed = true;
      return;
    }
    uint64_t rng = start ^ (0x2545f4914f6cdd1dULL * static_cast<uint64_t>(lane + 1));
    while (!failed.load(std::memory_order_relaxed) && !(cancel && cancel->load(std::memory_order_relaxed))) {
      const Clock::time_point t0 = Clock::now();
      if (t0 >= deadline) break;
      const uint64_t index =
          spec.sequential ? (first + counter.fetch_add(1, std::memory_order_relaxed)) % blocks : splitmix(rng) % blocks;
      const uint64_t offset = index * block;
      if (spec.write) diskPattern(offset, buf.get(), block);
      const Clock::time_point t1 = spec.write ? Clock::now() : t0;
      if (transfer(target.fd, spec.write, buf.get(), block, offset) != static_cast<ssize_t>(block)) {
        me.error = errno != 0 ? lhw::errnoText(errno) : "short transfer";
        failed = true;
        return;
      }
      const double took = since(t1);
      if (written && spec.write) written->mark(offset, block);
      me.ops++;
      me.latencySum += took;
      me.latencyMax = std::max(me.latencyMax, took);
    }
  };
  std::vector<std::thread> threads;
  threads.reserve(static_cast<size_t>(depth - 1));
  try {
    for (int i = 1; i < depth; i++) threads.emplace_back(body, i);
  } catch (const std::exception&) {  // fewer at a time would measure something else
    lanes[0].error = "cannot start a thread";
    failed = true;
  }
  body(0);
  for (auto& t : threads) t.join();
  // Writes count only once they are on the drive.
  if (spec.write && ::fdatasync(target.fd) != 0 && lanes[0].error.empty()) lanes[0].error = lhw::errnoText(errno);
  out.seconds = since(begin);

  for (const Lane& l : lanes) {
    out.ops += l.ops;
    out.latencySum += l.latencySum;
    out.latencyMax = std::max(out.latencyMax, l.latencyMax);
    if (!l.error.empty() && out.ok) {
      out.ok = false;
      out.error = l.error;
    }
  }
  out.bytes = out.ops * block;
  out.next = spec.sequential ? ((first + counter.load()) % blocks) * block : 0;
  return out;
}

DiskSample verifyDiskScratch(const DiskTarget& target, const DiskPages& written, const std::atomic<bool>* cancel) {
  DiskSample out;
  Buffer buf = aligned(kMiB);
  if (target.fd < 0 || !buf) {
    out.ok = false;
    out.error = "nothing to check";
    return out;
  }
  // From the drive, not from memory.
  if (!target.direct) ::posix_fadvise(target.fd, 0, 0, POSIX_FADV_DONTNEED);
  const Clock::time_point begin = Clock::now();
  constexpr size_t kMost = kMiB / kDiskPage;
  for (size_t page = 0; page < written.size() && out.ok;) {
    if (cancel && cancel->load()) break;
    if (!written.has(page)) {
      page++;
      continue;
    }
    size_t pages = 1;
    while (pages < kMost && written.has(page + pages)) pages++;
    const uint64_t at = static_cast<uint64_t>(page) * kDiskPage;
    const size_t n = pages * kDiskPage;
    const ssize_t got = transfer(target.fd, false, buf.get(), n, at);
    if (got != static_cast<ssize_t>(n)) {
      out.ok = false;
      out.error = got < 0 ? lhw::errnoText(errno) : "short transfer";
      break;
    }
    for (size_t i = 0; i < pages && out.ok; i++) {
      if (diskPatternMatches(at + i * kDiskPage, buf.get() + i * kDiskPage, kDiskPage)) continue;
      out.ok = false;
      out.error = "different data read back at byte " + std::to_string(at + i * kDiskPage);
    }
    if (out.ok) {
      out.ops++;
      out.bytes += n;
    }
    page += pages;
  }
  out.seconds = since(begin);
  return out;
}

int filesystemOf(const std::vector<MountedFs>& filesystems, const std::string& path) {
  int best = -1;
  size_t bestLength = 0;
  for (size_t i = 0; i < filesystems.size(); i++) {
    for (const std::string& mp : filesystems[i].mountpoints) {
      const bool inside = mp == "/" || path == mp ||
                          (path.size() > mp.size() && path.compare(0, mp.size(), mp) == 0 && path[mp.size()] == '/');
      if (inside && (best < 0 || mp.size() > bestLength)) {
        best = static_cast<int>(i);
        bestLength = mp.size();
      }
    }
  }
  return best;
}

int filesystemHolding(const SysFs& fs, const std::vector<MountedFs>& filesystems, const std::string& path) {
  std::error_code ec;
  std::string real = std::filesystem::canonical(fs.resolve(path), ec).string();
  if (ec) return -1;
  if (!fs.root().empty()) {
    const std::string root = std::filesystem::canonical(fs.root(), ec).string();
    if (ec || (real != root && !startsWith(real, root + "/"))) return -1;
    real = real == root ? "/" : real.substr(root.size());
  }
  const std::set<std::string> mounted = mountPoints(fs);
  if (mounted.empty()) return filesystemOf(filesystems, real);
  // The mount point it is under: the first one met going up.
  std::string mountpoint = real;
  while (mounted.count(mountpoint) == 0) {
    const size_t slash = mountpoint.rfind('/');
    if (slash == std::string::npos || mountpoint == "/") return -1;
    mountpoint = slash == 0 ? "/" : mountpoint.substr(0, slash);
  }
  for (size_t i = 0; i < filesystems.size(); i++) {
    const auto& at = filesystems[i].mountpoints;
    if (std::find(at.begin(), at.end(), mountpoint) != at.end()) return static_cast<int>(i);
  }
  return -1;
}

uint64_t diskScratchSize(const FsUsage& usage, uint64_t wanted) {
  const uint64_t margin = std::max<uint64_t>(uint64_t{1} << 30U, usage.total / 20);
  if (usage.available <= margin) return 0;
  const uint64_t size = std::min(wanted, usage.available - margin) / kMiB * kMiB;
  return size >= (uint64_t{64} << 20U) ? size : 0;
}

// ---- DiskBenchRunner ----------------------------------------------------

DiskBenchRunner::~DiskBenchRunner() { cancel(); }

bool DiskBenchRunner::start(const DiskBenchConfig& config, std::string* error) {
  cancel();
  DiskBenchConfig c = config;
  c.tests.erase(std::remove_if(c.tests.begin(), c.tests.end(),
                               [&c](const std::string& id) {
                                 const DiskTestSpec* s = diskSpec(id);
                                 return !s || (s->write && c.writeDirectory.empty());
                               }),
                c.tests.end());
  if (c.tests.empty()) {
    if (error) *error = "no test chosen";
    return false;
  }
  c.secondsPerTest = std::clamp(c.secondsPerTest, 0.1, 120.0);
  config_ = std::move(c);
  {
    std::lock_guard<std::mutex> lock(mutex_);
    results_.clear();
    error_.clear();
    progress_ = {};
    progress_.total = static_cast<int>(config_.tests.size());
  }
  readNext_ = 0;
  cancel_ = false;
  verifyFailed_ = false;
  finished_ = false;
  thread_ = std::thread([this] { run(); });
  return true;
}

void DiskBenchRunner::cancel() {
  cancel_ = true;
  if (thread_.joinable()) thread_.join();
}

DiskProgress DiskBenchRunner::progress() const {
  std::lock_guard<std::mutex> lock(mutex_);
  DiskProgress p = progress_;
  if (!p.current.empty() && p.current != "verify")
    p.fraction = std::clamp(since(testStart_) / config_.secondsPerTest, 0.0, 1.0);
  return p;
}

std::vector<DiskResult> DiskBenchRunner::results() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return results_;
}

std::string DiskBenchRunner::error() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return error_;
}

void DiskBenchRunner::publish(DiskResult r) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!r.sample.ok && error_.empty()) error_ = r.sample.error;
  results_.push_back(std::move(r));
}

void DiskBenchRunner::setCurrent(const std::string& id, int done) {
  std::lock_guard<std::mutex> lock(mutex_);
  progress_.current = id;
  progress_.done = done;
  testStart_ = Clock::now();
}

DiskResult DiskBenchRunner::readTest(const DiskTestSpec& spec, DiskTarget& target, bool& triedOpen,
                                     std::string& openError) {
  DiskResult r;
  r.id = spec.id;
  if (!triedOpen) {
    triedOpen = true;
    target = openDiskForReading(config_.devicePath, &openError);
  }
  // Sequential reads continue where the last one stopped; random ones get
  // a seed of their own.
  const uint64_t seed = 0x51ed2701ULL * (static_cast<uint64_t>(spec.depth) + 7);
  if (target.fd >= 0) {
    r.direct = target.direct;
    r.sample = runDiskTest(target, spec, config_.secondsPerTest, spec.sequential ? readNext_ : seed, &cancel_);
  } else if (config_.helper && target.openErrno == EACCES) {
    r.viaHelper = true;
    double left = config_.secondsPerTest;
    uint64_t start = spec.sequential ? readNext_ : seed;
    bool any = false;
    while (left > 0.02 && !cancel_.load()) {
      const int ms = static_cast<int>(std::clamp(left, 0.02, 0.5) * 1000);
      std::string e;
      const auto answer = config_.helper(
          "disk-read " + config_.drive + " " + spec.id + " " + std::to_string(ms) + " " + std::to_string(start), &e);
      std::optional<DiskSample> part;
      if (answer) part = parseDiskSample(*answer);
      if (!part) {
        r.sample.ok = false;
        r.sample.error = answer ? "the helper gave an unreadable answer" : e;
        break;
      }
      if (!any) {
        r.sample = *part;
        any = true;
      } else {
        r.sample.add(*part);
      }
      left -= ms / 1000.0;
      start = spec.sequential ? part->next : start + 0x9e3779b9ULL;
    }
    if (!any && r.sample.ok) {
      r.sample.ok = false;
      r.sample.error = "stopped";
    }
  } else {
    r.sample.ok = false;
    r.sample.error = openError;
  }
  if (spec.sequential) readNext_ = r.sample.next;
  return r;
}

void DiskBenchRunner::run() {
  DiskTarget device;
  bool triedOpen = false;
  std::string openError;
  DiskTarget scratch;
  bool triedScratch = false;
  std::string scratchError;
  uint64_t writeNext = 0;
  std::unique_ptr<DiskPages> written;
  int done = 0;
  for (const DiskTestSpec& spec : diskTests()) {
    if (cancel_.load()) break;
    if (std::find(config_.tests.begin(), config_.tests.end(), spec.id) == config_.tests.end()) continue;
    setCurrent(spec.id, done);
    DiskResult r;
    if (!spec.write) {
      r = readTest(spec, device, triedOpen, openError);
    } else {
      r.id = spec.id;
      if (!triedScratch) {
        triedScratch = true;
        scratch = openDiskScratch(config_.writeDirectory, config_.writeBytes, &scratchError);
        if (scratch.fd >= 0) written = std::make_unique<DiskPages>(scratch.span);
      }
      if (scratch.fd < 0) {
        r.sample.ok = false;
        r.sample.error = scratchError;
      } else {
        r.direct = scratch.direct;
        const uint64_t seed = 0x7f4a7c15ULL * (static_cast<uint64_t>(spec.depth) + 3);
        r.sample = runDiskTest(scratch, spec, config_.secondsPerTest, spec.sequential ? writeNext : seed, &cancel_,
                               written.get());
        if (spec.sequential) writeNext = r.sample.next;
      }
    }
    if (cancel_.load()) break;  // a cut-short test is no result
    publish(std::move(r));
    done++;
  }
  if (scratch.fd >= 0 && !written->empty() && !cancel_.load()) {
    setCurrent("verify", done);
    const DiskSample v = verifyDiskScratch(scratch, *written, &cancel_);
    if (!v.ok) {
      verifyFailed_ = true;
      std::lock_guard<std::mutex> lock(mutex_);
      error_ = v.error;
    }
  }
  closeDiskTarget(device);
  closeDiskTarget(scratch);  // already deleted: closing frees the space
  {
    std::lock_guard<std::mutex> lock(mutex_);
    progress_.current.clear();
    progress_.done = done;
  }
  finished_ = true;
}

}  // namespace lhw
