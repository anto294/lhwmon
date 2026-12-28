#pragma once

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "ScoreWork.h"

// The score: how fast a computer is, in points, to compare it with another or
// with itself after a change. The rules are in docs/SCORE.md; here is what of
// them is arithmetic. Running it is ScoreRunner's, the file ScoreFile's.
namespace lhw {

// Points of two scales are never compared. Those below 1 are experimental:
// there will be others until many people use them.
inline constexpr const char* kScoreScale = "0.1";
inline constexpr int kScoreRounds = 24;

enum class ScorePart { OneCore, AllCores, Memory };
inline constexpr int kScoreParts = 3;

enum class ScoreJob {
  // On one core, then on all of them.
  Compile,
  Compress,
  Script,
  Database,
  Encrypt,
  Text,
  Image,
  Path,
  Compute,
  // The two halves of the memory.
  Bandwidth,
  Access,
};
inline constexpr int kScoreCoreJobs = 9;

struct ScoreMeasure {
  std::string id;  // as in the file: "one.pack", "all.pack", "memory.read", "access.64K"
  ScorePart part;
  ScoreJob job;
  const char* unit;
  bool higherIsBetter;
  double thousand;  // the value that is worth 1000 points
};
// All those that count, in the order they are taken in each round.
const std::vector<ScoreMeasure>& scoreMeasures();
const ScoreMeasure* scoreMeasure(const std::string& id);

// Measured too, first of each round, and worth nothing: millions of cycles a
// second of the core at work, which tells whether the rest is possible.
inline constexpr const char* kScoreClock = "clock";

// "pack", as in "one.pack" and "all.pack".
const char* scoreTaskName(ScoreTask task);
// The bytes of the walks through the memory, "access.16K" to "access.256M".
inline constexpr std::array<size_t, 8> kScoreWalks = {size_t{16} << 10, size_t{64} << 10, size_t{256} << 10,
                                                      size_t{1} << 20,  size_t{4} << 20,  size_t{16} << 20,
                                                      size_t{64} << 20, size_t{256} << 20};
std::string scoreWalkId(size_t bytes);

// What a run measured: for each measure, its value in every round.
using ScoreRounds = std::map<std::string, std::vector<double>>;

// Four digits, as many as are written in the file and as mean something.
double scoreRounded(double value);

// The best round: whatever disturbs a run can only slow it down. 0: none.
double scoreBest(const ScoreMeasure& measure, const std::vector<double>& rounds);
double scoreWorth(const ScoreMeasure& measure, double value);

struct ScorePoints {
  double total = 0;
  std::array<double, kScoreParts> parts{};
  std::array<double, kScoreCoreJobs> one{}, all{};  // by ScoreJob
  double bandwidth = 0, access = 0;
};
// Nullopt when a measure is missing, or is no speed at all.
std::optional<ScorePoints> scorePoints(const ScoreRounds& rounds);
// The points of a job: in ScorePart::Memory, of its two halves.
double scoreJobPoints(const ScorePoints& points, ScorePart part, ScoreJob job);

// Rounds that were clearly slower than the others: heat, a power limit,
// something else at work. They cost nothing, but say how steady the run was.
int scoreSlowRounds(const ScoreRounds& rounds);

// What a run was made in.
struct ScoreConditions {
  double others = 0;          // what other programs used of the processor, %
  int used = 0, present = 0;  // logical processors: those that worked, those there are
  double granted = 100;       // how much of them the system gave while they all worked, %
  bool largePages = true;
  bool virtualMachine = false;
  bool battery = false;
  bool clocksAgree = true;
  double counterMhz = 0;  // of the processor's own clock, to be checked against its model
  std::string governor;   // "powersave", "balance_performance", "balanced": only told
  std::string preference;
  std::string profile;
  bool operator==(const ScoreConditions& o) const {
    return others == o.others && used == o.used && present == o.present && granted == o.granted &&
           largePages == o.largePages && virtualMachine == o.virtualMachine && battery == o.battery &&
           clocksAgree == o.clocksAgree && counterMhz == o.counterMhz && governor == o.governor &&
           preference == o.preference && profile == o.profile;
  }
};

// Why the points of a run are not official.
enum class ScoreFlaw { OtherPrograms, MissingProcessors, Limited, SmallPages, VirtualMachine, Battery, Clocks };
std::vector<ScoreFlaw> scoreFlaws(const ScoreConditions& conditions);
inline constexpr double kScoreOthersLimit = 5;    // %
inline constexpr double kScoreGrantedLimit = 90;  // %

}  // namespace lhw
