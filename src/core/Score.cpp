#include "Score.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace lhw {

namespace {

// The table of 1000 points: what the reference computer does, a Ryzen 5 5600X
// (docs/SCORE.md). The scale is this, the formulas below, and the code in
// score/: nothing else.
struct TaskRow {
  const char* name;
  const char* unit;
  double one, all;
  ScoreTask task;
  ScoreJob job;
};
constexpr TaskRow kTaskTable[kScoreTasks] = {
    {"compile", "MB/s", 187, 1460, ScoreTask::Compile, ScoreJob::Compile},
    {"pack", "MB/s", 547, 5310, ScoreTask::Pack, ScoreJob::Compress},
    {"unpack", "MB/s", 3450, 26400, ScoreTask::Unpack, ScoreJob::Compress},
    {"script.small", "run/s", 1070, 7420, ScoreTask::ScriptSmall, ScoreJob::Script},
    {"script.large", "run/s", 971, 6310, ScoreTask::ScriptLarge, ScoreJob::Script},
    {"database", "krow/s", 7390, 55100, ScoreTask::Database, ScoreJob::Database},
    {"aes", "MB/s", 9960, 58900, ScoreTask::Aes, ScoreJob::Encrypt},
    {"sha3", "MB/s", 581, 3350, ScoreTask::Sha3, ScoreJob::Encrypt},
    {"words", "MB/s", 450, 3400, ScoreTask::Words, ScoreJob::Text},
    {"soften", "Mpoint/s", 4650, 30700, ScoreTask::Soften, ScoreJob::Image},
    {"path", "search/s", 172, 1550, ScoreTask::Path, ScoreJob::Path},
    {"wide", "GFLOPS", 75.5, 435, ScoreTask::Wide, ScoreJob::Compute},
    {"trace", "picture/s", 1690, 12600, ScoreTask::Trace, ScoreJob::Compute},
};
constexpr double kBandwidthTable[3] = {42.1, 19.6, 13};  // GB/s: read, write, copy
constexpr double kAccessTable[kScoreWalks.size()] = {0.845, 2.54, 2.54, 7.8, 9.53, 9.91, 58.6, 72.8};  // ns

double geometric(const std::vector<double>& values) {
  double sum = 0;
  for (const double v : values) sum += std::log(v);
  return values.empty() ? 0 : std::exp(sum / static_cast<double>(values.size()));
}

}  // namespace

const char* scoreTaskName(ScoreTask task) {
  for (const TaskRow& t : kTaskTable)
    if (t.task == task) return t.name;
  return "";
}

std::string scoreWalkId(size_t bytes) {
  const bool mega = bytes >= size_t{1} << 20;
  return "access." + std::to_string(bytes >> (mega ? 20 : 10)) + (mega ? "M" : "K");
}

const std::vector<ScoreMeasure>& scoreMeasures() {
  static const std::vector<ScoreMeasure> all = [] {
    std::vector<ScoreMeasure> v;
    for (const TaskRow& t : kTaskTable)
      v.push_back({std::string("one.") + t.name, ScorePart::OneCore, t.job, t.unit, true, t.one});
    for (const TaskRow& t : kTaskTable)
      v.push_back({std::string("all.") + t.name, ScorePart::AllCores, t.job, t.unit, true, t.all});
    static const char* const ways[] = {"memory.read", "memory.write", "memory.copy"};
    for (size_t i = 0; i < 3; i++)
      v.push_back({ways[i], ScorePart::Memory, ScoreJob::Bandwidth, "GB/s", true, kBandwidthTable[i]});
    for (size_t i = 0; i < kScoreWalks.size(); i++)
      v.push_back({scoreWalkId(kScoreWalks[i]), ScorePart::Memory, ScoreJob::Access, "ns", false, kAccessTable[i]});
    return v;
  }();
  return all;
}

const ScoreMeasure* scoreMeasure(const std::string& id) {
  for (const ScoreMeasure& m : scoreMeasures())
    if (m.id == id) return &m;
  return nullptr;
}

double scoreRounded(double value) {
  if (!std::isfinite(value) || value == 0) return 0;
  // Four digits and a power of ten, both exact: put together by one operation
  // they give the number nearest to what is written, which is then read back
  // as the same one.
  const int exponent = static_cast<int>(std::floor(std::log10(std::fabs(value)))) - 3;
  double power = 1;
  for (int i = 0; i < std::abs(exponent); i++) power *= 10;
  return exponent < 0 ? std::round(value * power) / power : std::round(value / power) * power;
}

double scoreBest(const ScoreMeasure& measure, const std::vector<double>& rounds) {
  if (rounds.empty()) return 0;
  const auto [low, high] = std::minmax_element(rounds.begin(), rounds.end());
  return *low > 0 ? (measure.higherIsBetter ? *high : *low) : 0;
}

double scoreWorth(const ScoreMeasure& measure, double value) {
  if (!(value > 0) || !std::isfinite(value)) return 0;
  return 1000 * (measure.higherIsBetter ? value / measure.thousand : measure.thousand / value);
}

std::optional<ScorePoints> scorePoints(const ScoreRounds& rounds) {
  // By part and job, the points of its measures.
  std::map<std::pair<ScorePart, ScoreJob>, std::vector<double>> measured;
  for (const ScoreMeasure& m : scoreMeasures()) {
    const auto it = rounds.find(m.id);
    const double points = it == rounds.end() ? 0 : scoreWorth(m, scoreBest(m, it->second));
    if (!(points > 0)) return std::nullopt;
    measured[{m.part, m.job}].push_back(points);
  }
  ScorePoints p;
  std::array<std::vector<double>, kScoreParts> parts;
  for (const auto& [where, points] : measured) {
    const double job = geometric(points);
    const auto at = static_cast<size_t>(where.second);
    if (where.first == ScorePart::OneCore)
      p.one[at] = job;
    else if (where.first == ScorePart::AllCores)
      p.all[at] = job;
    else
      (where.second == ScoreJob::Bandwidth ? p.bandwidth : p.access) = job;
    parts[static_cast<size_t>(where.first)].push_back(job);
  }
  for (size_t i = 0; i < parts.size(); i++) p.parts[i] = geometric(parts[i]);
  p.total = geometric({p.parts.begin(), p.parts.end()});
  return p;
}

double scoreJobPoints(const ScorePoints& points, ScorePart part, ScoreJob job) {
  if (part == ScorePart::Memory)
    return job == ScoreJob::Bandwidth ? points.bandwidth : job == ScoreJob::Access ? points.access : 0;
  const auto at = static_cast<size_t>(job);
  if (at >= points.one.size()) return 0;
  return part == ScorePart::OneCore ? points.one[at] : points.all[at];
}

int scoreSlowRounds(const ScoreRounds& rounds) {
  std::vector<double> speed;  // of each round, next to the best of every measure
  size_t measures = 0;
  for (const ScoreMeasure& m : scoreMeasures()) {
    const auto it = rounds.find(m.id);
    const double best = it == rounds.end() ? 0 : scoreBest(m, it->second);
    if (!(best > 0)) return 0;
    speed.resize(std::max(speed.size(), it->second.size()));
    for (size_t r = 0; r < it->second.size(); r++) speed[r] -= std::fabs(std::log(it->second[r] / best));
    measures++;
  }
  return static_cast<int>(std::count_if(speed.begin(), speed.end(), [measures](double sum) {
    return measures > 0 && std::exp(sum / static_cast<double>(measures)) < 0.9;
  }));
}

std::vector<ScoreFlaw> scoreFlaws(const ScoreConditions& c) {
  std::vector<ScoreFlaw> flaws;
  if (!(c.others <= kScoreOthersLimit)) flaws.push_back(ScoreFlaw::OtherPrograms);
  if (c.used < c.present || c.used <= 0) flaws.push_back(ScoreFlaw::MissingProcessors);
  if (!(c.granted >= kScoreGrantedLimit)) flaws.push_back(ScoreFlaw::Limited);
  if (!c.largePages) flaws.push_back(ScoreFlaw::SmallPages);
  if (c.virtualMachine) flaws.push_back(ScoreFlaw::VirtualMachine);
  if (c.battery) flaws.push_back(ScoreFlaw::Battery);
  if (!c.clocksAgree) flaws.push_back(ScoreFlaw::Clocks);
  return flaws;
}

}  // namespace lhw
