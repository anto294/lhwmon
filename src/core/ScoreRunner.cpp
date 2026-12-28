#include "ScoreRunner.h"

#include <sched.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <time.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <memory>
#include <new>
#include <optional>
#include <system_error>
#include <utility>

#include "ProcStats.h"

#if defined(__x86_64__)
#include <cpuid.h>
#include <x86intrin.h>
#endif

namespace lhw {

namespace {

using score::Code;
using score::Step;

uint64_t mix(uint64_t x) {
  x += 0x9E3779B97F4A7C15ULL;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
  return x ^ (x >> 31);
}

// ---- Time -----------------------------------------------------------------
//
// Asked to the kernel itself: a library loaded before the others can answer
// for the C library, and slow its clock down.

int64_t kernelNanoseconds() {
  timespec t{};
#if defined(__x86_64__)
  long result = SYS_clock_gettime;
  // NOLINTNEXTLINE(portability-no-assembler)
  __asm__ volatile("syscall" : "+a"(result) : "D"(CLOCK_MONOTONIC_RAW), "S"(&t) : "rcx", "r11", "memory");
#elif defined(__aarch64__)
  register long number __asm__("x8") = SYS_clock_gettime;
  register long clock __asm__("x0") = CLOCK_MONOTONIC_RAW;
  register timespec* where __asm__("x1") = &t;
  // NOLINTNEXTLINE(portability-no-assembler)
  __asm__ volatile("svc #0" : "+r"(clock) : "r"(number), "r"(where) : "memory");
#else
  ::clock_gettime(CLOCK_MONOTONIC_RAW, &t);
#endif
  return int64_t{t.tv_sec} * 1000000000 + t.tv_nsec;
}

// The processor's own counter: next to nothing to read, so that the end of a
// measure is looked for with it.
uint64_t counter() {
#if defined(__x86_64__)
  return __rdtsc();
#elif defined(__aarch64__)
  uint64_t v = 0;
  // NOLINTNEXTLINE(portability-no-assembler)
  __asm__ volatile("isb; mrs %0, cntvct_el0" : "=r"(v));
  return v;
#else
  return static_cast<uint64_t>(kernelNanoseconds());
#endif
}

double ownSeconds() {  // of this thread
  timespec t{};
  ::clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
  return static_cast<double>(t.tv_sec) + static_cast<double>(t.tv_nsec) / 1e9;
}

double middle(std::vector<double> v) {
  if (v.empty()) return 0;
  const auto at = v.begin() + static_cast<std::ptrdiff_t>(v.size() / 2);
  std::nth_element(v.begin(), at, v.end());
  return *at;
}

// How many ticks of the counter the processor takes to say who it is. Some
// hundreds: but a virtual machine asks the computer it runs on, whatever it
// then answers, and that takes thousands.
uint64_t ticksToSayWho() {
#if defined(__x86_64__)
  uint64_t best = UINT64_MAX;
  for (int i = 0; i < 2000; i++) {
    unsigned a = 0, b = 0, c = 0, d = 0, core = 0;
    const uint64_t from = __rdtscp(&core);
    __cpuid(0, a, b, c, d);
    best = std::min<uint64_t>(best, __rdtscp(&core) - from);
  }
  return best;
#else
  return 0;
#endif
}
constexpr uint64_t kTooLongToSayWho = 800;

// ---- Memory ------------------------------------------------------------------

constexpr size_t kLargePage = size_t{2} << 20;

struct Free {
  void operator()(uint8_t* p) const { std::free(p); }
};
using Block = std::unique_ptr<uint8_t, Free>;

// In large pages, as programs that care for speed ask for it: with small ones
// a walk through the memory measures the search for its pages too.
Block allocate(size_t bytes) {
  bytes = (bytes + kLargePage - 1) / kLargePage * kLargePage;
  void* p = nullptr;
  if (::posix_memalign(&p, kLargePage, bytes) != 0) return nullptr;
#ifdef MADV_HUGEPAGE
  ::madvise(p, bytes, MADV_HUGEPAGE);
#endif
  return Block(static_cast<uint8_t*>(p));
}

// On a computer that has been on for days the free memory is in small pieces,
// and there are not enough large ones among them. Taking much of it and giving
// it back leaves whole ones: to make room, the system drops the copies it keeps
// of files.
void makeRoom(uint64_t bytes) {
#ifdef MADV_NOHUGEPAGE
  constexpr uint64_t kSpare = uint64_t{512} << 20;
  const size_t room = static_cast<size_t>(bytes + bytes / 2);
  const auto memory = readMemInfo(SysFs());
  if (!memory || memory->available < room + kSpare) return;
  void* p = ::mmap(nullptr, room, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (p == MAP_FAILED) return;
  ::madvise(p, room, MADV_NOHUGEPAGE);  // or it would be looking for large pages itself
  for (size_t i = 0; i < room; i += 4096) static_cast<volatile uint8_t*>(p)[i] = 1;
  ::munmap(p, room);
#endif
}

// Once it has been written. Where the system gives small pages, by choice or
// because the memory is in pieces, it can still be asked to join them.
void joinPages(uint8_t* p, size_t bytes) {
  constexpr int kCollapse = 25;  // MADV_COLLAPSE, Linux 6.1
  ::madvise(p, (bytes + kLargePage - 1) / kLargePage * kLargePage, kCollapse);
}

// Bytes of this program in large pages.
uint64_t largePageBytes() {
  const std::string text = SysFs().readText("/proc/self/smaps_rollup").value_or("");
  const size_t at = text.find("AnonHugePages:");
  return at == std::string::npos ? 0 : std::strtoull(text.c_str() + at + 14, nullptr, 10) * 1024;
}

// ---- The workers --------------------------------------------------------------

struct Order {
  enum class Kind { Prepare, Clock, Task, Read, Write, Copy, Walk, SayWho } kind = Kind::Prepare;
  size_t which = 0;  // the task or the walk
  double ticks = 0;  // how long
};

struct Report {
  double units = 0, seconds = 0;
  double granted = 0;  // seconds of processor
  double ticks = 0;
  bool right = false;
};

// A way through a block of memory: every line of it once, in no order.
struct Walk {
  Block memory;
  uint64_t steps = 0;
  const Step* at = nullptr;
  size_t bytes() const { return static_cast<size_t>(steps) * sizeof(Step); }
};

// What the workers share.
struct Shared {
  const Code* code = nullptr;
  bool aes = false;
  uint64_t clockAnswer = 0;
  std::array<Walk, kScoreWalks.size()> walks;
  std::atomic<bool>* cancel = nullptr;

  // They all begin together: the last one ready says go.
  std::atomic<int> ready{0};
  std::atomic<bool> go{false};
  int crew = 0;  // how many work on this order

  std::mutex mutex;
  std::condition_variable finished;
  int left = 0;
};

constexpr size_t kChunk = size_t{2} << 20;  // of the bandwidth, in one go
constexpr uint64_t kWalkSteps = 1 << 15;

class Worker {
 public:
  Worker(Shared& shared, int processor, size_t share, bool walks, size_t longestWalk)
      : shared_(shared), processor_(processor), share_(share), walks_(walks), longestWalk_(longestWalk) {
    thread_ = std::thread(&Worker::live, this);
  }
  ~Worker() {
    {
      const std::lock_guard<std::mutex> lock(mutex_);
      quit_ = true;
    }
    wake_.notify_one();
    thread_.join();
  }
  Worker(const Worker&) = delete;
  Worker& operator=(const Worker&) = delete;

  void give(const Order& order) {
    {
      const std::lock_guard<std::mutex> lock(mutex_);
      order_ = order;
      given_ = true;
    }
    wake_.notify_one();
  }
  const Report& report() const { return report_; }
  uint64_t bytes() const { return bytes_; }
  uint64_t saidWho() const { return saidWho_; }
  // Of processor, in all.
  double seconds() const { return seconds_; }

 private:
  void live() {
    for (;;) {
      Order order;
      {
        std::unique_lock<std::mutex> lock(mutex_);
        wake_.wait(lock, [this] { return quit_ || given_; });
        if (quit_) return;
        order = order_;
        given_ = false;
      }
      report_ = {};
      if (order.kind == Order::Kind::Prepare) {
        try {
          report_.right = prepare();
        } catch (const std::bad_alloc&) {
          report_.right = false;
        }
      } else if (order.kind == Order::Kind::SayWho) {
        saidWho_ = ticksToSayWho();
        report_.right = true;
      } else {
        measure(order);
      }
      seconds_ = ownSeconds();
      const std::lock_guard<std::mutex> lock(shared_.mutex);
      if (--shared_.left == 0) shared_.finished.notify_one();
    }
  }

  // Each takes its place and writes its own memory first, so that it gets the
  // one nearest to it.
  bool prepare() {
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(static_cast<size_t>(processor_), &set);
    if (::sched_setaffinity(0, sizeof set, &set) != 0) return false;
    deskMemory_ = allocate(ScoreDesk::kBytes);
    bandwidth_ = allocate(share_);
    if (!deskMemory_ || !bandwidth_) return false;
    desk_ = std::make_unique<ScoreDesk>(deskMemory_.get());
    std::fill_n(reinterpret_cast<uint64_t*>(bandwidth_.get()), share_ / sizeof(uint64_t), uint64_t{1});
    joinPages(deskMemory_.get(), ScoreDesk::kBytes);
    joinPages(bandwidth_.get(), share_);
    bytes_ = ScoreDesk::kBytes + share_;
    if (walks_) {
      for (size_t i = 0; i < kScoreWalks.size(); i++) {
        if (*shared_.cancel || !lay(shared_.walks[i], std::min(kScoreWalks[i], longestWalk_))) return false;
        bytes_ += shared_.walks[i].bytes();
      }
    }
    return desk_->ready();
  }

  static bool lay(Walk& walk, size_t bytes) {
    walk.steps = bytes / sizeof(Step);
    walk.memory = allocate(bytes);
    if (!walk.memory) return false;
    auto* steps = reinterpret_cast<Step*>(walk.memory.get());
    // The order the lines are gone through: any, all equally likely.
    std::vector<uint32_t> order(walk.steps);
    for (size_t i = 0; i < order.size(); i++) order[i] = static_cast<uint32_t>(i);
    uint64_t random = 1;
    for (size_t i = order.size() - 1; i > 0; i--) {
      random = mix(random);
      std::swap(order[i], order[random % (i + 1)]);
    }
    std::fill_n(walk.memory.get(), bytes, uint8_t{0});
    joinPages(walk.memory.get(), bytes);
    for (size_t i = 0; i < order.size(); i++) {
      Step& s = steps[order[i]];
      s.next = &steps[order[i + 1 < order.size() ? i + 1 : 0]];
      s.number = i;
    }
    walk.at = &steps[order[0]];
    return true;
  }

  // Goes once at what it has to do; returns how much it was, negative when it
  // came out wrong.
  double go(const Order& order) {
    const Code& code = *shared_.code;
    auto* words = reinterpret_cast<uint64_t*>(bandwidth_.get());
    switch (order.kind) {
      case Order::Kind::Clock:
        return code.cycles(kScoreClockSteps) == shared_.clockAnswer ? static_cast<double>(kScoreClockSteps) / 1e6 : -1;
      case Order::Kind::Task: {
        const auto task = static_cast<ScoreTask>(order.which);
        return desk_->go(task, code, shared_.aes) ? scoreWork(task) : -1;
      }
      case Order::Kind::Read: {
        const size_t chunk = next(share_);
        return code.read(words + at_ / 8, chunk / 8) == chunk / 8 ? static_cast<double>(chunk) / 1e9 : -1;
      }
      case Order::Kind::Write: {
        const size_t chunk = next(share_);
        code.write(words + at_ / 8, chunk / 8, 1);
        return static_cast<double>(chunk) / 1e9;
      }
      case Order::Kind::Copy: {
        // Both halves begin at the same place of a page: see jobs.cpp.
        const size_t half = share_ / 8192 * 4096, chunk = next(half);
        code.copy(words + (half + at_) / 8, words + at_ / 8, chunk / 8);
        return static_cast<double>(chunk) / 1e9;
      }
      case Order::Kind::Walk: {
        Walk& walk = shared_.walks[order.which];
        const uint64_t from = walk.at->number;
        walk.at = code.walk(walk.at, kWalkSteps);
        return walk.at->number == (from + kWalkSteps) % walk.steps ? static_cast<double>(kWalkSteps) : -1;
      }
      default:
        return -1;
    }
  }
  // Moves on to the next chunk of `size` bytes, and says how large it is.
  size_t next(size_t size) {
    const size_t chunk = std::min(kChunk, size / 128 * 128);
    at_ = at_ + 2 * chunk <= size ? at_ + chunk : 0;
    return chunk;
  }

  void measure(const Order& order) {
    // Once before the clock starts: what it works on is then in the caches, and
    // the core up to speed.
    bool right = true;
    if (order.kind == Order::Kind::Walk) {
      const Walk& walk = shared_.walks[order.which];
      for (int lap = 0; lap < 2; lap++) {
        const volatile uint64_t keep =
            shared_.code->read(reinterpret_cast<const uint64_t*>(walk.memory.get()), walk.bytes() / 8);
        (void)keep;
      }
    }
    right = go(order) > 0;

    if (shared_.ready.fetch_add(1) + 1 == shared_.crew) shared_.go.store(true, std::memory_order_release);
    while (!shared_.go.load(std::memory_order_acquire)) std::this_thread::yield();

    const double granted = ownSeconds();
    const int64_t t0 = kernelNanoseconds();
    const uint64_t from = counter();
    double units = 0, ticks = 0;
    while (right) {
      const double u = go(order);
      right = u > 0;
      if (right) units += u;
      ticks = static_cast<double>(counter() - from);
      if (ticks >= order.ticks || shared_.cancel->load(std::memory_order_relaxed)) break;
    }
    const int64_t t1 = kernelNanoseconds();
    report_.granted = ownSeconds() - granted;
    report_.units = units;
    report_.ticks = ticks;
    report_.seconds = static_cast<double>(t1 - t0) / 1e9;
    report_.right = right && (order.kind != Order::Kind::Task || desk_->lookOver(static_cast<ScoreTask>(order.which)));
  }

  Shared& shared_;
  int processor_;
  size_t share_;
  bool walks_;
  size_t longestWalk_;

  Block deskMemory_, bandwidth_;
  std::unique_ptr<ScoreDesk> desk_;
  size_t at_ = 0;  // in the bandwidth
  uint64_t bytes_ = 0, saidWho_ = 0;
  double seconds_ = 0;
  Report report_;

  std::mutex mutex_;
  std::condition_variable wake_;
  Order order_;
  bool given_ = false, quit_ = false;
  std::thread thread_;  // the last: it uses all the others
};

}  // namespace

std::vector<int> scoreProcessors() {
  cpu_set_t set;
  CPU_ZERO(&set);
  std::vector<int> out;
  if (::sched_getaffinity(0, sizeof set, &set) != 0) return out;
  for (int i = 0; i < CPU_SETSIZE; i++)
    if (CPU_ISSET(static_cast<size_t>(i), &set)) out.push_back(i);
  return out;
}

std::vector<int> scoreFastest(const std::vector<LogicalCpu>& cpus, const std::vector<int>& allowed) {
  std::vector<const LogicalCpu*> cores;  // one logical processor of each
  for (const LogicalCpu& cpu : cpus) {
    if (std::find(allowed.begin(), allowed.end(), cpu.index) == allowed.end()) continue;
    const bool known = std::any_of(cores.begin(), cores.end(), [&cpu](const LogicalCpu* other) {
      return cpu.coreFirst >= 0 && other->coreFirst == cpu.coreFirst;
    });
    if (!known) cores.push_back(&cpu);
  }
  const auto kind = [](const LogicalCpu& c) { return c.coreType == "LP" ? 2 : c.coreType == "E" ? 1 : 0; };
  std::stable_sort(cores.begin(), cores.end(), [&kind](const LogicalCpu* a, const LogicalCpu* b) {
    if (kind(*a) != kind(*b)) return kind(*a) < kind(*b);
    if (a->perfRank != b->perfRank) return a->perfRank > b->perfRank;
    return a->maxMhz > b->maxMhz;
  });
  std::vector<int> out;
  for (const LogicalCpu* c : cores)
    if (out.size() < 4) out.push_back(c->index);
  if (out.empty() && !allowed.empty()) out.push_back(allowed.front());
  return out;
}

uint64_t scoreMemory(size_t processors, const ScoreConfig& config) {
  uint64_t bytes = config.bandwidth + processors * ScoreDesk::kBytes;
  for (const size_t walk : kScoreWalks) bytes += std::min<uint64_t>(walk, config.longestWalk);
  return bytes;
}

bool saysVirtualMachine(const SysFs& fs, const DmiInfo& dmi) {
  if (const auto info = fs.readText("/proc/cpuinfo", 1 << 20)) {
    for (const std::string& line : splitLines(*info)) {
      if (!startsWith(line, "flags")) continue;
      if ((line + " ").find(" hypervisor ") != std::string::npos) return true;
      break;
    }
  }
  if (fs.exists("/sys/hypervisor/type") || fs.exists("/proc/device-tree/hypervisor")) return true;
  static const char* const names[] = {"QEMU",       "KVM",   "VMware",   "VirtualBox",       "Virtual Machine",
                                      "Parallels",  "Bochs", "Xen",      "Google Compute",   "OpenStack",
                                      "Apple Virt", "bhyve", "HVM domU", "Alibaba Cloud ECS"};
  for (const std::string* field : {&dmi.sysVendor, &dmi.productName, &dmi.biosVendor})
    for (const char* name : names)
      if (field->find(name) != std::string::npos) return true;
  return false;
}

ScoreRunner::~ScoreRunner() { cancel(); }

bool ScoreRunner::start(const ScoreConfig& config, std::string* error) {
  cancel();
  config_ = config;
  if (config_.processors.empty()) config_.processors = scoreProcessors();
  if (config_.fastest.empty() && !config_.processors.empty()) config_.fastest = {config_.processors.front()};
  if (!scoreCode() || config_.processors.empty()) {
    if (error) *error = "no code for this processor";
    return false;
  }
  config_.rounds = std::max(config_.rounds, 1);
  {
    const std::lock_guard<std::mutex> lock(mutex_);
    progress_ = {0, config_.rounds, {}, 0};
    rounds_.clear();
    findings_ = {};
    findings_.used = static_cast<int>(config_.processors.size());
  }
  cancel_ = false;
  finished_ = false;
  thread_ = std::thread(&ScoreRunner::run, this);
  return true;
}

void ScoreRunner::cancel() {
  if (thread_.joinable()) {
    cancel_ = true;
    thread_.join();
  }
  finished_ = true;
}

ScoreProgress ScoreRunner::progress() const {
  const std::lock_guard<std::mutex> lock(mutex_);
  return progress_;
}

ScoreRounds ScoreRunner::rounds() const {
  const std::lock_guard<std::mutex> lock(mutex_);
  return rounds_;
}

ScoreFindings ScoreRunner::findings() const {
  const std::lock_guard<std::mutex> lock(mutex_);
  return findings_;
}

void ScoreRunner::run() {
  Shared shared;
  shared.code = scoreCode();
  shared.aes = scoreAesInstructions();
  shared.cancel = &cancel_;
  uint64_t x = 1;
  for (uint64_t i = 0; i < kScoreClockSteps / 2; i++) x = (x + 0x9E3779B97F4A7C15ULL) ^ 0x9E3779B97F4A7C15ULL;
  shared.clockAnswer = x;

  const auto say = [this](const std::string& error) {
    const std::lock_guard<std::mutex> lock(mutex_);
    findings_.error = error;
  };
  const size_t n = config_.processors.size();
  // Nothing in it is smaller than what the bandwidth is read by.
  const size_t share = std::max<size_t>(static_cast<size_t>(config_.bandwidth) / n / 8192 * 8192, 8192);
  std::vector<std::unique_ptr<Worker>> workers;
  const auto alone = [this](size_t round) {
    const int cpu = config_.fastest[round % config_.fastest.size()];
    const auto it = std::find(config_.processors.begin(), config_.processors.end(), cpu);
    return it == config_.processors.end() ? size_t{0} : static_cast<size_t>(it - config_.processors.begin());
  };
  try {
    for (size_t i = 0; i < n; i++)
      workers.push_back(std::make_unique<Worker>(shared, config_.processors[i], share, i == alone(0),
                                                 static_cast<size_t>(config_.longestWalk)));
  } catch (const std::system_error&) {  // a limit on processes
    workers.clear();
    say("the system does not allow enough threads");
    finished_ = true;
    return;
  }

  // Gives an order to all the workers, or to one of them; true when all their
  // answers were right.
  const auto command = [&](const Order& order, std::optional<size_t> one) {
    shared.ready = 0;
    shared.go = false;
    shared.crew = one ? 1 : static_cast<int>(n);
    {
      const std::lock_guard<std::mutex> lock(shared.mutex);
      shared.left = shared.crew;
    }
    if (one)
      workers[*one]->give(order);
    else
      for (auto& w : workers) w->give(order);
    std::unique_lock<std::mutex> lock(shared.mutex);
    shared.finished.wait(lock, [&shared] { return shared.left == 0; });
    if (one) return workers[*one]->report().right;
    return std::all_of(workers.begin(), workers.end(), [](const auto& w) { return w->report().right; });
  };

  makeRoom(scoreMemory(n, config_));
  const int64_t kernelBegin = kernelNanoseconds();
  const uint64_t counterBegin = counter();
  const auto libraryBegin = std::chrono::steady_clock::now();
  const uint64_t largeBegin = largePageBytes();
  if (!command({}, std::nullopt)) {
    workers.clear();
    if (!cancel_) say("the memory could not be made ready");
    finished_ = true;
    return;
  }
  uint64_t bytes = 0;
  for (const auto& w : workers) bytes += w->bytes();
  const bool largePages = largePageBytes() >= largeBegin + bytes / 10 * 9;
  while (kernelNanoseconds() - kernelBegin < 50000000) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  // Ticks a second. Good enough to know when to stop; how long it really was
  // is then asked to the kernel.
  const double rate =
      static_cast<double>(counter() - counterBegin) / (static_cast<double>(kernelNanoseconds() - kernelBegin) / 1e9);

  struct Taken {
    std::string id;
    Order order;
    bool all;
  };
  std::vector<Taken> plan;
  const double ticks = config_.seconds * rate;
  plan.push_back({kScoreClock, {Order::Kind::Clock, 0, ticks}, false});
  for (const bool all : {false, true})
    for (size_t t = 0; t < kScoreTasks; t++)
      plan.push_back({std::string(all ? "all." : "one.") + scoreTaskName(static_cast<ScoreTask>(t)),
                      {Order::Kind::Task, t, ticks},
                      all});
  plan.push_back({"memory.read", {Order::Kind::Read, 0, ticks}, true});
  plan.push_back({"memory.write", {Order::Kind::Write, 0, ticks}, true});
  plan.push_back({"memory.copy", {Order::Kind::Copy, 0, ticks}, true});
  for (size_t i = 0; i < kScoreWalks.size(); i++)
    plan.push_back({scoreWalkId(kScoreWalks[i]), {Order::Kind::Walk, i, ticks / 2}, false});

  double granted = 0, wanted = 0;
  std::vector<double> rates;  // of the counter, as each measure saw it
  bool right = true;
  for (int round = 0; round < config_.rounds && right && !cancel_; round++) {
    for (size_t i = 0; i < plan.size() && right && !cancel_; i++) {
      const Taken& t = plan[i];
      {
        const std::lock_guard<std::mutex> lock(mutex_);
        progress_.measure = t.id;
        progress_.done = (round + static_cast<double>(i) / static_cast<double>(plan.size())) / config_.rounds;
      }
      const size_t one = alone(static_cast<size_t>(round));
      right = command(t.order, t.all ? std::nullopt : std::optional<size_t>(one));
      // Everybody's own speed, added up: they do not all end together.
      double value = 0;
      for (size_t w = 0; w < workers.size(); w++) {
        if (!t.all && w != one) continue;
        const Report& r = workers[w]->report();
        if (!(r.seconds > 0) || !(r.units > 0)) continue;
        value += r.units / r.seconds;
        rates.push_back(r.ticks / r.seconds);
        if (t.all) {
          granted += r.granted;
          wanted += r.seconds;
        }
      }
      if (t.order.kind == Order::Kind::Walk) value = value > 0 ? 1e9 / value : 0;
      if (!right || cancel_) break;
      const std::lock_guard<std::mutex> lock(mutex_);
      rounds_[t.id].push_back(scoreRounded(value));
    }
    const std::lock_guard<std::mutex> lock(mutex_);
    if (right && !cancel_) progress_.round = round + 1;
  }

  bool hidden = false;
  if (right && !cancel_) {
    command({Order::Kind::SayWho, 0, 0}, alone(0));
    hidden = workers[alone(0)]->saidWho() > kTooLongToSayWho;
  }
  double seconds = ownSeconds();
  for (const auto& w : workers) seconds += w->seconds();
  const double kernelSeconds = static_cast<double>(kernelNanoseconds() - kernelBegin) / 1e9;
  const double librarySeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - libraryBegin).count();
  const double wholeRate = static_cast<double>(counter() - counterBegin) / kernelSeconds;
  workers.clear();
  {
    const std::lock_guard<std::mutex> lock(mutex_);
    findings_.right = right;
    findings_.granted = wanted > 0 ? scoreRounded(std::min(100.0, 100 * granted / wanted)) : 100;
    findings_.processorSeconds = seconds;
    findings_.largePages = largePages;
    findings_.hiddenVirtualMachine = hidden;
    findings_.counterMhz = scoreRounded(wholeRate / 1e6);
    findings_.clocksAgree =
        std::fabs(librarySeconds / kernelSeconds - 1) < 0.01 && std::fabs(middle(rates) / wholeRate - 1) < 0.01;
    progress_.measure.clear();
    if (right && !cancel_) progress_.done = 1;
  }
  finished_ = true;
}

}  // namespace lhw
