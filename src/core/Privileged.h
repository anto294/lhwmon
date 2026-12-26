#pragma once

#include <sys/types.h>

#include <array>
#include <atomic>
#include <csignal>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "DrmUsage.h"
#include "FanControl.h"
#include "SysFs.h"

// Privileged operations: everything lhwmon needs root for goes through one
// small, line-based protocol served by lhwmon-helper. The UI never runs as
// root itself; it starts the helper through pkexec (or directly when it is
// already root) and talks to it over a pipe.
//
// The helper accepts a fixed set of requests whose arguments are validated
// names and numbers, never paths or commands:
//
//   hello <version>                  -> ok lhwmon-helper <version>
//   ping                             -> ok                (watchdog keep-alive)
//   pwm-mode <hwmonN> <ch> <mode>    -> ok                (pwmCH_enable = mode, 0..7; 1, manual, is also
//                                                          fine for an output that has no pwmCH_enable)
//   pwm <hwmonN> <ch> <duty>         -> ok                (pwmCH = duty, 0..255; the mode goes back to
//                                                          manual first if something else changed it)
//   fan-curve <hwmonN> <temp>:<duty> ...
//                                    -> ok                (a graphics card that drives its fan by itself: along
//                                                          this curve, as near as the card allows; see
//                                                          fitCardCurve() of FanControl.h. Degrees and %, up to
//                                                          16 points)
//   restore <hwmonN> <ch>            -> ok                (back to the saved state; on "err restore failed"
//                                                          the channel is still ours, to be asked again)
//   restore-all                      -> ok
//   rapl                             -> ok <zone>=<uj> ...  (powercap energy counters)
//   msr <cpu> <register>             -> ok 0x<value>      (allow-listed registers only)
//   nvme-health <nvmeN>              -> ok <hex>          (SMART / health log page, 512 bytes)
//   ata-smart <sdX>                  -> ok <hex> <hex>    (SMART data and thresholds, 512 bytes each;
//                                                          "err standby" for a spun-down disk, left asleep)
//   disk-read <disk> <test> <ms> <start>
//                                    -> ok <sample>       (one chunk of a read test of DiskBench.h on
//                                                          /dev/<disk>, opened read-only; ms 10..2000)
//   charge <battery> <type> <start> <end>
//                                    -> ok <type> <start> <end>
//                                                         (how a battery is charged, as formatChargePlan()
//                                                          of Power.h: what to change, then what its driver
//                                                          made of it. Unlike the fans it is meant to last,
//                                                          and stays when the helper goes)
//   gpu-clients <pci address>        -> ok <ms> <client>...
//                                                         (what every program has had of a graphics card's
//                                                          engines, as formatDrmClients() of DrmUsage.h, and
//                                                          when: milliseconds since the start)
//   bg <request>                     -> ok <id>           (one of the five requests above, run in
//                                                          the background; "err busy" past kMaxJobs, or
//                                                          while the same one is still waiting)
//   result <id>                      -> ok wait, or ok done <answer>
//   quit                             -> ok, then exit
//
// A drive can take seconds to answer, a failing one much longer, and some
// laptops one second for a charge limit: the app always asks for these through
// "bg", so that fans, pings and the watchdog never wait for one.
//
// Errors come back as "err <message>". Fans fail safe: the first time a
// channel is touched its pwmN_enable and pwmN are saved, and every channel
// goes back to that state when the client says so, when the client goes
// away (pipe closed: exit or crash), on SIGTERM/SIGINT/SIGHUP, when the
// watchdog sees no request for a while, and when the helper itself crashes
// (rescue()). A channel that cannot be put back to automatic runs at full
// speed, and is tried again as long as the helper lives.
namespace lhw::priv {

constexpr int kProtocolVersion = 4;
constexpr size_t kMaxLine = 256;
constexpr size_t kMaxJobs = 8;

// "hwmon0".."hwmon99999"; nothing else names a hwmon device.
bool validHwmonName(const std::string& name);
// "nvme0".."nvme999": NVMe controllers (character devices).
bool validNvmeName(const std::string& name);
// "sda".."sdzzz": SCSI-layer disks (SATA and USB drives).
bool validScsiDiskName(const std::string& name);
// Whole drives the disk benchmark may read: "nvme0n1", "sda", "mmcblk0",
// "vda", "xvda" (no partitions, no device-mapper).
bool validBlockDiskName(const std::string& name);
// Registers the helper will read: thermal, RAPL and P-state status MSRs
// of Intel and AMD CPUs. Everything else is refused.
bool msrAllowed(uint32_t reg);

// Runs the requests against the real system (root "") or a test tree.
class Executor {
 public:
  explicit Executor(SysFs fs);
  ~Executor();  // restores every touched fan channel
  Executor(const Executor&) = delete;
  Executor& operator=(const Executor&) = delete;

  // One request line (no newline) -> one response line (no newline).
  std::string handle(const std::string& line);
  // Puts every touched channel back; returns how many were restored. The
  // others are kept, to be tried again: controlling() stays true.
  int restoreAll();
  // restoreAll() for the last time: a few tries, for a chip busy just then.
  void restoreForGood();
  // The same from a signal handler, in a process about to die: nothing but
  // open, write and close, on texts made ready when a channel was touched.
  void rescue() const noexcept;
  // True while some fan channel is away from its saved state.
  bool controlling() const { return !saved_.empty(); }
  bool quitRequested() const { return quit_; }

 private:
  // How a channel was when it was first touched.
  struct Saved {
    std::string hwmon;
    std::string device;  // what hwmonN was: the number may go to another chip once this one is gone
    int channel = 0;
    std::optional<int64_t> enable;  // nullopt: the output has no pwmN_enable
    std::optional<int64_t> duty;
    bool enableKnown = true;  // false: write-only, or not readable then: taken for automatic
    bool manual = false;      // set to manual since
    // The curve of a graphics card instead, and the lines that put it back.
    std::optional<fan::CardCurve> card;
    std::vector<std::string> back;
    int rescue = -1;  // its place in rescue_, -1 none
  };
  // What puts it back, ready for rescue().
  struct Rescue {
    std::atomic<bool> armed{false};
    std::array<char, 192> dutyPath{}, enablePath{};
    std::array<char, 24> duty{}, enable{};
    std::array<char, 192> curvePath{};
    std::array<char, 256> curve{};  // its lines, each to be written by itself
  };
  std::string pwmPath(const std::string& hwmon, int channel, bool enable) const;
  std::string deviceOf(const std::string& hwmon) const;
  // The channel's saved state, saved now if this is the first time.
  Saved* save(const std::string& hwmon, int channel, std::string* error);
  void forget(std::vector<Saved>::iterator it);
  bool restore(const Saved& s) const;
  // The channel is still (or again) as it was found.
  bool asFound(const Saved& s) const;
  std::string setFan(const std::string& hwmon, int channel, bool mode, int value);
  static std::string curvePath(const std::string& hwmon);
  Saved* saveCurve(const std::string& hwmon, std::string* error);
  std::string setCurve(const std::string& hwmon, const std::vector<fan::CurvePoint>& wanted);
  std::string readRapl() const;
  std::string readMsr(int cpu, uint32_t reg) const;
  // The requests that may take long: a drive that does not answer, every
  // file of every process.
  struct Cards {
    std::mutex mutex;
    DrmClients clients;
    std::mutex battery;  // one change of its charge at a time
  };
  static std::string slowAnswer(const SysFs& fs, Cards& cards, const std::vector<std::string>& w);
  std::string startJob(const std::string& request);
  std::string jobResult(uint64_t id);

  // A request running in a thread of its own, which shares the ownership:
  // one stuck in the kernel is left behind, not waited for.
  struct Job {
    std::vector<std::string> request;
    std::mutex mutex;
    bool done = false;
    std::string answer;
  };

  SysFs fs_;
  std::vector<Saved> saved_;
  std::array<Rescue, 64> rescue_;
  std::shared_ptr<Cards> cards_ = std::make_shared<Cards>();  // shared with the jobs, which may outlive this
  std::map<uint64_t, std::shared_ptr<Job>> jobs_;
  uint64_t nextJob_ = 1;
  bool quit_ = false;
};

// Writes `text` to a sysfs attribute (root-prefixed through `fs`).
bool writeAttribute(const SysFs& fs, const std::string& path, const std::string& text, std::string* error);

struct ServeOptions {
  int watchdogMs = 10000;  // restore fans after this long without a request
  // Set from a signal handler to stop the loop (SIGTERM, ...); may be null.
  const volatile std::sig_atomic_t* stop = nullptr;
};
// The helper's main loop: reads requests from `inFd`, answers on `outFd`,
// until EOF, "quit" or *stop. Restores all fans before returning.
void serve(int inFd, int outFd, Executor& executor, const ServeOptions& options);

// Client side: one helper process and the pipes to it. Thread-safe: the
// sampler thread and the UI thread may both send requests.
class HelperClient {
 public:
  HelperClient() = default;
  ~HelperClient();  // closes the pipe: the helper restores fans and exits
  HelperClient(const HelperClient&) = delete;
  HelperClient& operator=(const HelperClient&) = delete;

  // Spawns `argv` and waits (up to `timeoutMs`, which must cover a polkit
  // password prompt) for the hello answer.
  bool start(const std::vector<std::string>& argv, int timeoutMs, std::string* error);
  // Sends one request; on "ok" returns the rest of the answer line.
  std::optional<std::string> request(const std::string& line, int timeoutMs = 3000, std::string* error = nullptr);

  // Requests to a drive, run in the background by the helper ("bg"): other
  // requests go through meanwhile, and a drive that never answers does not
  // cost the helper. submit() gives the job to poll() until it is done.
  std::optional<uint64_t> submit(const std::string& line, std::string* error = nullptr);
  struct JobAnswer {
    bool done = false;
    std::optional<std::string> payload;  // as request() would return it
    std::string error;
  };
  JobAnswer poll(uint64_t job);
  // submit(), then poll() until done or `timeoutMs` have gone by.
  std::optional<std::string> requestInBackground(const std::string& line, int timeoutMs, std::string* error = nullptr);

  // True from the hello answer until the helper goes away; never waits,
  // not even for a start() that is waiting for the password.
  bool running() const { return running_; }
  // Also ends a start() still waiting.
  void stop();

 private:
  void stopLocked();
  std::optional<std::string> requestLocked(const std::string& line, int timeoutMs, std::string* error);
  std::optional<std::string> readLine(int timeoutMs, std::string* error);
  bool reap(int timeoutMs);

  std::mutex mutex_;
  std::atomic<bool> running_{false};
  std::atomic<bool> cancelStart_{false};
  pid_t pid_ = -1;
  int toHelper_ = -1;
  int fromHelper_ = -1;
  std::string buffer_;
};

// How to start the helper. `helperPath` is lhwmon-helper next to the app
// (or in libexec); `appImage` is $APPIMAGE when running from one: root
// cannot enter the user's FUSE mount, so pkexec runs the AppImage itself
// with --helper, and it mounts its own copy. Already root: no pkexec.
std::vector<std::string> helperCommand(const std::string& helperPath, const std::string& appImage, bool isRoot,
                                       const std::string& pkexec = "/usr/bin/pkexec");

// "intel-rapl:0=123 intel-rapl:0:0=45" -> {zone: microjoules}.
std::map<std::string, uint64_t> parseRapl(const std::string& payload);

}  // namespace lhw::priv
