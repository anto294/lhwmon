#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "CpuDetails.h"
#include "Score.h"
#include "SysFs.h"
#include "SystemInfo.h"

// Takes the measures of the score (docs/SCORE.md): kScoreRounds rounds, and in
// each of them every measure once, for a moment.
namespace lhw {

struct ScoreConfig {
  std::vector<int> processors;  // the logical ones to use; empty: all those the system allows
  std::vector<int> fastest;     // of them, the ones that take turns alone: see scoreFastest()
  // What follows is part of the rules: other values are for the tests.
  int rounds = kScoreRounds;
  double seconds = 0.08;                       // of a measure; half of it for the walks
  uint64_t bandwidth = uint64_t{512} << 20;    // bytes read, written and copied, all together
  uint64_t longestWalk = uint64_t{256} << 20;  // no walk goes further than this
};

// The logical processors this program may run on, by number.
std::vector<int> scoreProcessors();
// The four fastest cores, a logical processor of each, the first of all first:
// as the firmware ranks them, or else by their highest clock.
std::vector<int> scoreFastest(const std::vector<LogicalCpu>& cpus, const std::vector<int>& allowed);
// How much memory a run takes, in bytes.
uint64_t scoreMemory(size_t processors, const ScoreConfig& config = {});
// Whether this is a virtual machine, as far as it says so.
bool saysVirtualMachine(const SysFs& fs, const DmiInfo& dmi);

struct ScoreProgress {
  int round = 0, rounds = 0;  // finished, and in all
  std::string measure;        // the one being taken; "" while everything is made ready
  double done = 0;            // 0..1
};

// What the run found out about itself, see ScoreConditions.
struct ScoreFindings {
  bool right = true;  // false: an answer was wrong, and the run ended there
  std::string error;  // why there was no run at all, if there was none
  int used = 0;       // logical processors
  double granted = 100;
  double processorSeconds = 0;  // of its own threads
  bool largePages = true;
  bool clocksAgree = true;
  bool hiddenVirtualMachine = false;
  double counterMhz = 0;
};

class ScoreRunner {
 public:
  ScoreRunner() = default;
  ~ScoreRunner();
  ScoreRunner(const ScoreRunner&) = delete;
  ScoreRunner& operator=(const ScoreRunner&) = delete;

  // False (with `error`) where the score cannot be taken: no code for this
  // processor. A run in progress is cancelled first.
  bool start(const ScoreConfig& config, std::string* error = nullptr);
  // Stops within a measure and waits for the threads.
  void cancel();
  bool running() const { return !finished_.load(); }
  bool cancelled() const { return cancel_.load(); }
  ScoreProgress progress() const;
  ScoreRounds rounds() const;  // the measures taken so far
  ScoreFindings findings() const;

 private:
  void run();

  ScoreConfig config_;
  std::thread thread_;
  std::atomic<bool> cancel_{false};
  std::atomic<bool> finished_{true};
  mutable std::mutex mutex_;
  ScoreProgress progress_;
  ScoreRounds rounds_;
  ScoreFindings findings_;
};

}  // namespace lhw
