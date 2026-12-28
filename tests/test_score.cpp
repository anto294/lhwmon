#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <thread>

#include "Remote.h"
#include "Score.h"
#include "ScoreFile.h"
#include "ScoreRunner.h"
#include "TestSupport.h"

using namespace lhw;

#if defined(LHWMON_SCORE_X86)
LHW_SCORE_DECLARE(v3)
LHW_SCORE_DECLARE(v1)
#elif defined(LHWMON_SCORE_ARM)
LHW_SCORE_DECLARE(arm)
#endif
LHW_SCORE_DECLARE(source)

namespace {

struct Free {
  void operator()(uint8_t* p) const { std::free(p); }
};
std::unique_ptr<uint8_t, Free> deskMemory() {
  void* p = nullptr;
  if (::posix_memalign(&p, 4096, ScoreDesk::kBytes) != 0) throw std::bad_alloc();
  return std::unique_ptr<uint8_t, Free>(static_cast<uint8_t*>(p));
}

// The code this processor can run: what lhwmon carries, and jobs.cpp as the
// compiler of the day makes it.
std::vector<std::pair<const char*, score::Code>> codes() {
  std::vector<std::pair<const char*, score::Code>> all{{"source", LHW_SCORE_CODE(source)}};
#if defined(LHWMON_SCORE_X86)
  all.push_back({"v1", LHW_SCORE_CODE(v1)});
  if (std::string(scoreCodeName()) == "x86-64-v3") all.push_back({"v3", LHW_SCORE_CODE(v3)});
#elif defined(LHWMON_SCORE_ARM)
  all.push_back({"arm", LHW_SCORE_CODE(arm)});
#endif
  return all;
}

// A run of a computer that is worth `points` in everything, with rounds that
// differ a little.
ScoreRun sampleRun(double points = 1000) {
  ScoreRun run;
  run.month = "2026-12";
  run.computer = {"AMD Ryzen 5 5600X 6-Core Processor", 1, 6, 12, "64 GB DDR4-3600", "ROG STRIX B550-F GAMING"};
  run.software = {"0.12.0", "source", "x86-64-v3", "Arch Linux", "7.3.11"};
  run.conditions.others = 0.8;
  run.conditions.used = run.conditions.present = 12;
  run.conditions.granted = 99.7;
  run.conditions.counterMhz = 3700;
  run.conditions.governor = "powersave";
  run.conditions.preference = "balance_performance";
  run.conditions.profile = "balanced";
  const auto rounds = [](double best, bool higher) {
    std::vector<double> v;
    for (int r = 0; r < kScoreRounds; r++) {
      const double slower = 1 + 0.001 * ((r * 7 + 5) % kScoreRounds);
      v.push_back(scoreRounded(higher ? best / slower : best * slower));
    }
    v[5] = best;
    return v;
  };
  run.rounds[kScoreClock] = rounds(4650, true);
  for (const ScoreMeasure& m : scoreMeasures())
    run.rounds[m.id] =
        rounds(m.higherIsBetter ? m.thousand * points / 1000 : m.thousand / points * 1000, m.higherIsBetter);
  return run;
}

Ed25519Seed seedOf(uint8_t first) {
  Ed25519Seed s{};
  for (size_t i = 0; i < s.size(); i++) s[i] = static_cast<uint8_t>(first + 7 * i);
  return s;
}
ScoreSealer sealerOf(const Ed25519Seed& authority, const std::string& version = "0.12.0",
                     const std::string& package = "appimage-x86_64") {
  ScoreSealer s;
  s.seed = seedOf(99);
  s.version = version;
  s.package = package;
  s.certificate = ed25519Sign(scoreCertificateText(version, package, ed25519PublicKey(s.seed)), authority);
  return s;
}
std::string replaced(std::string text, const std::string& from, const std::string& to) {
  const size_t at = text.find(from);
  CHECK(at != std::string::npos);
  return text.replace(at, from.size(), to);
}

}  // namespace

// ---- The work ---------------------------------------------------------------

TEST(score_every_code_gives_the_answers) {
  CHECK(scoreCode() != nullptr);
  const auto memory = deskMemory();
  ScoreDesk desk(memory.get());
  CHECK(desk.ready());
  // In any order: nothing depends on what the job before it left behind.
  std::vector<int> order;
  for (int t = 0; t < kScoreTasks; t++) order.push_back(t);
  std::mt19937 random(7);
  for (const auto& [name, code] : codes()) {
    std::shuffle(order.begin(), order.end(), random);
    for (const int t : order) {
      const auto task = static_cast<ScoreTask>(t);
      const uint64_t frozen = desk.answer(task, *scoreCode(), scoreAesInstructions());
      if (!desk.go(task, code, scoreAesInstructions())) std::cerr << name << ": " << scoreTaskName(task) << "\n";
      CHECK(desk.go(task, code, scoreAesInstructions()));
      CHECK(desk.lookOver(task));
      CHECK_EQ(desk.answer(task, code, false), frozen);  // without instructions for AES: the same bytes
      CHECK(scoreWork(task) > 0);
    }
    CHECK_EQ(code.cycles(kScoreClockSteps), scoreCode()->cycles(kScoreClockSteps));
  }
}

TEST(score_a_wrong_answer_is_noticed) {
  const auto memory = deskMemory();
  ScoreDesk desk(memory.get());
  score::Code broken = *scoreCode();
  broken.sha3 = [](const uint8_t* in, uint64_t blocks) { return scoreCode()->sha3(in, blocks) ^ 1; };
  CHECK(!desk.go(ScoreTask::Sha3, broken, false));
  CHECK(desk.go(ScoreTask::Words, broken, false));
  // One bit of what comes out of the unpacking, which the answer alone would miss.
  broken.unpack = [](const uint8_t* in, uint64_t size, uint8_t* out) {
    const uint64_t answer = scoreCode()->unpack(in, size, out);
    out[1000] ^= 4;
    return answer;
  };
  CHECK(desk.go(ScoreTask::Unpack, broken, false));
  CHECK(!desk.lookOver(ScoreTask::Unpack));
  // One bit of what it works on.
  memory.get()[12345] ^= 1;
  CHECK(!desk.go(ScoreTask::Words, *scoreCode(), false));
}

TEST(score_memory_code_moves_everything) {
  for (const auto& [name, code] : codes()) {
    alignas(64) static uint64_t a[1024], b[1024];
    std::fill(std::begin(a), std::end(a), 0);
    code.write(a, 1024, 3);
    CHECK(std::all_of(std::begin(a), std::end(a), [](uint64_t x) { return x == 3; }));
    CHECK_EQ(code.read(a, 1024), uint64_t{3072});
    std::fill(std::begin(b), std::end(b), 0);
    a[17] = 9;
    code.copy(b, a, 1024);
    CHECK(std::memcmp(a, b, sizeof a) == 0);
    score::Step steps[3] = {{&steps[1], 0, {}}, {&steps[2], 1, {}}, {&steps[0], 2, {}}};
    CHECK_EQ(code.walk(steps, 8)->number, uint64_t{2});
  }
}

// ---- The arithmetic -----------------------------------------------------------

TEST(score_points) {
  const auto p = scorePoints(sampleRun().rounds);
  CHECK(p);
  CHECK_NEAR(p->total, 1000, 0.2);
  for (const double part : p->parts) CHECK_NEAR(part, 1000, 0.2);
  for (const double job : p->one) CHECK_NEAR(job, 1000, 0.2);
  // Twice the points, twice as fast, also where less is better.
  CHECK_NEAR(scorePoints(sampleRun(2000).rounds)->total, 2000, 0.5);
  CHECK_NEAR(scoreWorth(*scoreMeasure("one.pack"), scoreMeasure("one.pack")->thousand * 1.5), 1500, 1e-9);
  CHECK_NEAR(scoreWorth(*scoreMeasure("access.64M"), scoreMeasure("access.64M")->thousand / 2), 2000, 1e-9);
  // One measure of a job of two, in one part of three: its share, no more.
  ScoreRun run = sampleRun();
  for (double& v : run.rounds["one.pack"]) v *= 2;
  const auto q = scorePoints(run.rounds);
  CHECK_NEAR(q->one[static_cast<size_t>(ScoreJob::Compress)], 1000 * std::sqrt(2.0), 0.5);
  CHECK_NEAR(q->parts[0], 1000 * std::pow(2.0, 1.0 / 2 / kScoreCoreJobs), 0.5);
  CHECK_NEAR(q->total, 1000 * std::pow(2.0, 1.0 / 2 / kScoreCoreJobs / 3), 0.5);
  CHECK_NEAR(scoreJobPoints(*q, ScorePart::OneCore, ScoreJob::Compress), 1414, 1);
  CHECK_NEAR(scoreJobPoints(*q, ScorePart::Memory, ScoreJob::Access), 1000, 1);
  CHECK_NEAR(scoreJobPoints(*q, ScorePart::Memory, ScoreJob::Text), 0, 0);
  CHECK_NEAR(scoreJobPoints(*q, ScorePart::OneCore, ScoreJob::Access), 0, 0);
}

TEST(score_points_need_everything) {
  for (const ScoreMeasure& m : scoreMeasures()) {
    ScoreRun run = sampleRun();
    run.rounds.erase(m.id);
    CHECK(!scorePoints(run.rounds));
    run = sampleRun();
    run.rounds[m.id].clear();
    CHECK(!scorePoints(run.rounds));
    for (const double bad : {0.0, -1.0, std::nan("")}) {
      run = sampleRun();
      run.rounds[m.id][3] = bad;
      if (bad == 0.0 || bad < 0) CHECK(!scorePoints(run.rounds));
    }
  }
  CHECK(!scorePoints({}));
}

TEST(score_measures_are_named_once) {
  const auto& all = scoreMeasures();
  CHECK_EQ(all.size(), static_cast<size_t>(2 * kScoreTasks + 3) + kScoreWalks.size());
  for (const ScoreMeasure& m : all) {
    CHECK_EQ(std::count_if(all.begin(), all.end(), [&m](const ScoreMeasure& o) { return o.id == m.id; }), 1);
    CHECK(m.thousand > 0 && scoreMeasure(m.id) == &m);
  }
  CHECK_EQ(scoreWalkId(16 << 10), "access.16K");
  CHECK_EQ(scoreWalkId(1 << 20), "access.1M");
  CHECK_EQ(scoreWalkId(256 << 20), "access.256M");
  CHECK(!scoreMeasure("one.nothing") && !scoreMeasure(kScoreClock));
}

// The rules people read are those the program follows.
TEST(score_table_is_the_published_one) {
  std::ifstream in(LHWMON_SCORE_RULES);
  CHECK(in.good());
  std::string line, text;
  std::map<std::string, std::pair<double, std::string>> table;
  while (std::getline(in, line)) {
    text += line + "\n";
    if (line.rfind("| `", 0) != 0) continue;
    std::vector<std::string> cells(1);
    for (const char c : line.substr(1)) {
      if (c == '|')
        cells.emplace_back();
      else if (c != ' ' && c != '`')
        cells.back() += c;
    }
    if (cells.size() == 5) {
      table["one." + cells[0]] = {parseDouble(cells[1]), cells[3]};
      table["all." + cells[0]] = {parseDouble(cells[2]), cells[3]};
    } else if (cells.size() == 4) {
      table[cells[0]] = {parseDouble(cells[1]), cells[2]};
    }
  }
  for (const ScoreMeasure& m : scoreMeasures()) {
    if (table[m.id].first != m.thousand) std::cerr << m.id << ": " << table[m.id].first << " in the rules\n";
    CHECK(table[m.id].first == m.thousand);
    CHECK_EQ(table[m.id].second, std::string(m.unit));
  }
  CHECK(text.find("scale " + std::string(kScoreScale)) != std::string::npos);
  CHECK(text.find(std::to_string(kScoreRounds) + " rounds") != std::string::npos);
}

TEST(score_rounds_to_four_digits) {
  CHECK_NEAR(scoreRounded(1234.56), 1235, 0);
  CHECK_NEAR(scoreRounded(0.85049), 0.8505, 0);
  CHECK_NEAR(scoreRounded(98765432), 98770000, 0);
  CHECK_NEAR(scoreRounded(0.00012345678), 0.0001235, 0);
  CHECK_NEAR(scoreRounded(9999.7), 10000, 0);
  CHECK_NEAR(scoreRounded(0), 0, 0);
  CHECK_NEAR(scoreRounded(std::nan("")), 0, 0);
  std::mt19937_64 random(3);
  for (int i = 0; i < 2000; i++) {
    const double v = std::exp(std::uniform_real_distribution<>(-8, 20)(random)), r = scoreRounded(v);
    CHECK(std::fabs(r / v - 1) < 0.00051);
    CHECK(scoreRounded(r) == r);
  }
}

TEST(score_slow_rounds) {
  ScoreRun run = sampleRun();
  CHECK_EQ(scoreSlowRounds(run.rounds), 0);
  for (const ScoreMeasure& m : scoreMeasures())
    for (const size_t r : {size_t{7}, size_t{8}, size_t{20}}) run.rounds[m.id][r] *= m.higherIsBetter ? 0.8 : 1.25;
  CHECK_EQ(scoreSlowRounds(run.rounds), 3);
  // They cost no points.
  CHECK_NEAR(scorePoints(run.rounds)->total, 1000, 0.2);
}

TEST(score_flaws) {
  const ScoreConditions good = sampleRun().conditions;
  CHECK(scoreFlaws(good).empty());
  const auto flaw = [&good](const std::function<void(ScoreConditions&)>& spoil) {
    ScoreConditions c = good;
    spoil(c);
    const auto f = scoreFlaws(c);
    CHECK_EQ(f.size(), size_t{1});
    return f[0];
  };
  CHECK(flaw([](auto& c) { c.others = 5.1; }) == ScoreFlaw::OtherPrograms);
  CHECK(flaw([](auto& c) { c.others = std::nan(""); }) == ScoreFlaw::OtherPrograms);
  CHECK(flaw([](auto& c) { c.used = 11; }) == ScoreFlaw::MissingProcessors);
  CHECK(flaw([](auto& c) { c.granted = 50; }) == ScoreFlaw::Limited);
  CHECK(flaw([](auto& c) { c.largePages = false; }) == ScoreFlaw::SmallPages);
  CHECK(flaw([](auto& c) { c.virtualMachine = true; }) == ScoreFlaw::VirtualMachine);
  CHECK(flaw([](auto& c) { c.battery = true; }) == ScoreFlaw::Battery);
  CHECK(flaw([](auto& c) { c.clocksAgree = false; }) == ScoreFlaw::Clocks);
}

// ---- Taking it ----------------------------------------------------------------

TEST(score_fastest_cores) {
  const auto cpu = [](int index, int first, int rank, double mhz, const char* type = "") {
    LogicalCpu c;
    c.index = index;
    c.coreFirst = first;
    c.perfRank = rank;
    c.maxMhz = mhz;
    c.coreType = type;
    return c;
  };
  using V = std::vector<int>;
  // Six cores of two threads, two of which the firmware prefers.
  std::vector<LogicalCpu> six;
  for (int i = 0; i < 12; i++) six.push_back(cpu(i, i % 6, i % 6 == 4 ? 236 : i % 6 == 1 ? 231 : 200 - i % 6, 4650));
  V all;
  for (int i = 0; i < 12; i++) all.push_back(i);
  CHECK(scoreFastest(six, all) == V({4, 1, 0, 2}));
  // Where only some are allowed, only those: the other thread of a core will do.
  CHECK(scoreFastest(six, {3, 7, 9}) == V({7, 3}));
  // Fast and small cores: the fast ones first, whatever the ranks say.
  CHECK(scoreFastest(
            {cpu(0, 0, -1, 2000, "E"), cpu(1, 1, -1, 3900, "LP"), cpu(2, 2, -1, 5000, "P"), cpu(3, 3, -1, 5200, "P")},
            {0, 1, 2, 3}) == V({3, 2, 0, 1}));
  // Nothing known of them, or of some other computer: any one.
  CHECK(scoreFastest({}, {5, 6}) == V({5}));
  CHECK(scoreFastest(six, {40}) == V({40}));
  CHECK(scoreFastest(six, {}).empty());
}

TEST(score_virtual_machines) {
  const auto says = [](const std::string& flags, const std::string& vendor, const std::string& product) {
    const test::FakeRoot root;
    root.put("/proc/cpuinfo", "processor\t: 0\nflags\t\t: fpu vme" + flags + " avx2\n\nprocessor\t: 1\nflags\t\t: fpu");
    DmiInfo dmi;
    dmi.sysVendor = vendor;
    dmi.productName = product;
    return saysVirtualMachine(SysFs(root.root()), dmi);
  };
  CHECK(!says("", "ASUS", "ROG STRIX"));
  CHECK(says(" hypervisor", "ASUS", "ROG STRIX"));
  CHECK(!says(" hypervisorless", "ASUS", "ROG STRIX"));
  CHECK(says("", "QEMU", "Standard PC (Q35 + ICH9, 2009)"));
  CHECK(says("", "Microsoft Corporation", "Virtual Machine"));
  CHECK(!says("", "Microsoft Corporation", "Surface Laptop 5"));
  const test::FakeRoot arm;
  CHECK(!saysVirtualMachine(SysFs(arm.root()), {}));
  arm.put("/sys/hypervisor/type", "xen");
  CHECK(saysVirtualMachine(SysFs(arm.root()), {}));
}

TEST(score_memory_needed) {
  CHECK_EQ(scoreMemory(12) >> 20, uint64_t{512 + 48 + 341});
  ScoreConfig small;
  small.bandwidth = 1 << 20;
  small.longestWalk = 16 << 10;
  CHECK_EQ(scoreMemory(1, small), (uint64_t{5} << 20) + 8 * (16 << 10));
}

TEST(score_runner_takes_every_measure) {
  ScoreConfig config;
  config.rounds = 2;
  config.seconds = 0.0005;
  config.bandwidth = 4 << 20;
  config.longestWalk = 64 << 10;
  std::vector<int> cpus = scoreProcessors();
  CHECK(!cpus.empty());
  if (cpus.size() > 3) cpus.resize(3);
  config.processors = cpus;
  config.fastest = {cpus.back()};
  ScoreRunner runner;
  CHECK(!runner.running());
  std::string error;
  CHECK(runner.start(config, &error));
  double done = 0;
  while (runner.running()) {
    const ScoreProgress p = runner.progress();
    CHECK(p.done >= done && p.done <= 1 && p.rounds == 2 && p.round <= 2);
    done = p.done;
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  const ScoreFindings f = runner.findings();
  CHECK_EQ(f.error, "");
  CHECK(f.right && !runner.cancelled());
  CHECK_EQ(f.used, static_cast<int>(cpus.size()));
  CHECK(f.processorSeconds > 0 && f.counterMhz > 0 && f.granted > 0 && f.granted <= 100);
  CHECK(f.clocksAgree);
  CHECK_EQ(runner.progress().round, 2);
  CHECK_NEAR(runner.progress().done, 1, 0);
  const ScoreRounds rounds = runner.rounds();
  CHECK_EQ(rounds.size(), scoreMeasures().size() + 1);
  for (const auto& [id, values] : rounds) {
    CHECK_EQ(values.size(), size_t{2});
    for (const double v : values) CHECK(v > 0 && v == scoreRounded(v));
  }
  CHECK(scorePoints(rounds));
}

TEST(score_runner_stops_when_told) {
  ScoreConfig config;
  config.rounds = 1000;
  config.seconds = 0.001;
  config.bandwidth = 1 << 20;
  config.longestWalk = 16 << 10;
  config.processors = {scoreProcessors().front()};
  ScoreRunner runner;
  CHECK(runner.start(config));
  while (runner.running() && runner.rounds().empty()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
  CHECK(runner.running());
  runner.cancel();
  CHECK(!runner.running() && runner.cancelled());
  CHECK(runner.progress().done < 1);
  // Again, from the beginning, and gone while it runs.
  CHECK(runner.start(config));
  CHECK(!runner.cancelled());
}

// ---- The file -------------------------------------------------------------------

TEST(score_file_there_and_back) {
  const Ed25519Seed authority = seedOf(1);
  const Ed25519Key key = ed25519PublicKey(authority);
  const ScoreSealer sealer = sealerOf(authority);
  const ScoreRun run = sampleRun(1234);
  for (const ScoreSealer* s : {static_cast<const ScoreSealer*>(nullptr), &sealer}) {
    const std::string text = writeScore(run, s);
    CHECK(text.size() < 12000);
    ScoreReadError error{};
    const auto r = readScore(text, &key, &error);
    CHECK(r && error == ScoreReadError::None);
    CHECK(r->seal == (s ? ScoreSeal::Good : ScoreSeal::None));
    CHECK(r->run.rounds == run.rounds);
    CHECK(r->run.conditions == run.conditions);
    CHECK_EQ(r->run.month, "2026-12");
    CHECK_EQ(r->run.computer.processor, run.computer.processor);
    CHECK_EQ(r->run.computer.threads, 12);
    CHECK_EQ(r->run.computer.memory, run.computer.memory);
    CHECK_EQ(r->run.software.package, s ? "appimage-x86_64" : "source");
    CHECK_EQ(r->run.software.kernel, "7.3.11");
    CHECK_NEAR(r->points.total, scorePoints(run.rounds)->total, 0);
    CHECK(r->addsUp);
    // Without the project's key no seal is good.
    CHECK(readScore(text, nullptr)->seal == (s ? ScoreSeal::Broken : ScoreSeal::None));
  }
}

TEST(score_seal_breaks_at_any_change) {
  const Ed25519Seed authority = seedOf(1);
  const Ed25519Key key = ed25519PublicKey(authority);
  const std::string text = writeScore(sampleRun(), nullptr);
  const ScoreSealer sealer = sealerOf(authority);
  const std::string sealed = writeScore(sampleRun(), &sealer);
  const auto seal = [&key](const std::string& t) {
    const auto r = readScore(t, &key);
    return r ? r->seal : ScoreSeal::Broken;  // not even a file any more
  };
  CHECK(seal(sealed) == ScoreSeal::Good);
  // Any byte.
  for (size_t i = 0; i < sealed.size(); i += 13) {
    std::string bad = sealed;
    bad[i] = static_cast<char>(bad[i] ^ 1);
    CHECK(seal(bad) != ScoreSeal::Good);
  }
  // Also the bits of the last letters that say nothing.
  for (const char* end : {"=\", \"certificate", "==\", \"signature", "==\"}"}) {
    std::string bad = sealed;
    char& last = bad[bad.rfind(end) - 1];
    last = last == 'A' ? 'B' : static_cast<char>(last == 'Z' ? 'Y' : last + 1);
    CHECK(seal(bad) != ScoreSeal::Good);
  }
  // What somebody would try.
  CHECK(seal(replaced(sealed, "5600X", "9950X")) == ScoreSeal::Broken);
  CHECK(seal(replaced(sealed, "\"battery\": false", "\"battery\": true")) == ScoreSeal::Broken);
  CHECK(seal(replaced(sealed, "\"0.12.0\"", "\"0.13.0\"")) == ScoreSeal::Broken);
  CHECK(seal(replaced(sealed, ",\n \"seal\"", ",\n \"extra\": 1,\n \"seal\"")) == ScoreSeal::Broken);
  CHECK(seal(replaced(sealed, "\"}\n}\n", "\"},\n \"extra\": 1\n}\n")) == ScoreSeal::Broken);
  CHECK(seal(sealed + "\n") == ScoreSeal::Broken);
  CHECK(seal(replaced(sealed, "{\n", "{ \n")) == ScoreSeal::Broken);
  // The seal of one file on another, and one without any.
  const std::string other = writeScore(sampleRun(1500), &sealer);
  const size_t a = sealed.find(" \"seal\""), b = other.find(" \"seal\"");
  CHECK(seal(sealed.substr(0, a) + other.substr(b)) == ScoreSeal::Broken);
  CHECK(seal(text) == ScoreSeal::None);
  // Signed by a key of one's own: with its own certificate, with that of
  // another key, or for another version or package.
  const ScoreSealer forger = sealerOf(seedOf(50));
  CHECK(seal(writeScore(sampleRun(), &forger)) == ScoreSeal::Broken);
  ScoreSealer thief = sealer;
  thief.seed = seedOf(51);
  CHECK(seal(writeScore(sampleRun(), &thief)) == ScoreSeal::Broken);
  thief = sealer;
  thief.version = "0.13.0";
  CHECK(seal(writeScore(sampleRun(), &thief)) == ScoreSeal::Broken);
  thief = sealer;
  thief.package = "flatpak";
  CHECK(seal(writeScore(sampleRun(), &thief)) == ScoreSeal::Broken);
}

TEST(score_file_refused) {
  const Ed25519Key key = ed25519PublicKey(seedOf(1));
  const std::string text = writeScore(sampleRun());
  const auto why = [&key](const std::string& t) {
    ScoreReadError e{};
    CHECK(!readScore(t, &key, &e));
    return e;
  };
  CHECK(why("") == ScoreReadError::NotAScore);
  CHECK(why("lhwmon-benchmarks\t1\n") == ScoreReadError::NotAScore);
  CHECK(why("{\"format\": \"something\"}") == ScoreReadError::NotAScore);
  CHECK(why(text.substr(0, text.size() / 2)) == ScoreReadError::NotAScore);
  CHECK(why(text + std::string(kLargestScoreFile, ' ')) == ScoreReadError::NotAScore);
  CHECK(why(replaced(text, "\"scale\": \"0.1\"", "\"scale\": \"0.2\"")) == ScoreReadError::OtherScale);
  CHECK(why(replaced(text, "\"rounds\"", "\"round\"")) == ScoreReadError::Damaged);
  CHECK(why(replaced(text, "\"one.pack\"", "\"one.packs\"")) == ScoreReadError::Damaged);
  CHECK(why(replaced(text, "\"one.pack\": [", "\"one.pack\": [1, ")) == ScoreReadError::Damaged);
  CHECK(why(replaced(text, "\"one.pack\": [", "\"one.pack\": [0, ")) == ScoreReadError::Damaged);
  CHECK(why(replaced(text, "\"conditions\"", "\"condition\"")) == ScoreReadError::Damaged);
}

TEST(score_file_of_a_stranger) {
  const Ed25519Key key = ed25519PublicKey(seedOf(1));
  ScoreRun run = sampleRun();
  run.month = "yesterday";
  run.computer.processor = std::string(500, 'x') + "\n<b>bold</b>";
  run.computer.model = "two\nlines \"quoted\" \\ \xFF";
  const auto r = readScore(writeScore(run), &key);
  CHECK(r);
  CHECK_EQ(r->run.month, "");
  CHECK(r->run.computer.processor.size() <= 160);
  CHECK(r->run.computer.model.find('\n') == std::string::npos);
  CHECK(r->run.computer.model.find("\"quoted\" \\") != std::string::npos);
  // What is not said counts against it.
  const std::string silent =
      replaced(replaced(writeScore(sampleRun()), "\"battery\": false, ", ""), "\"others\": 0.8, ", "");
  const auto flaws = scoreFlaws(readScore(silent, &key)->run.conditions);
  CHECK_EQ(flaws.size(), size_t{2});
}

TEST(score_that_does_not_add_up) {
  CHECK(scoreAddsUp(sampleRun()));
  const auto spoiled = [](const std::function<void(ScoreRun&)>& spoil) {
    ScoreRun run = sampleRun();
    spoil(run);
    return !scoreAddsUp(run);
  };
  CHECK(spoiled([](ScoreRun& r) { r.conditions.used = 4; }));  // twelve threads' worth of work
  CHECK(spoiled([](ScoreRun& r) { r.conditions.used = 0; }));
  CHECK(spoiled([](ScoreRun& r) {
    for (double& v : r.rounds["all.sha3"]) v /= 20;
  }));
  CHECK(spoiled([](ScoreRun& r) {
    for (double& v : r.rounds[kScoreClock]) v *= 4;
  }));
  CHECK(spoiled([](ScoreRun& r) { r.rounds.erase(kScoreClock); }));
  CHECK(spoiled([](ScoreRun& r) { std::swap(r.rounds["access.16K"], r.rounds["access.256M"]); }));
  CHECK(spoiled([](ScoreRun& r) {  // written by hand: every round the same
    for (auto& [id, values] : r.rounds) std::fill(values.begin(), values.end(), values.front());
  }));
}

TEST(score_sealer_text) {
  const ScoreSealer s = sealerOf(seedOf(1));
  const std::string seed = base64Encode({reinterpret_cast<const char*>(s.seed.data()), s.seed.size()});
  const std::string good = "0.12.0:appimage-x86_64:" + seed + ":" + base64Encode(s.certificate);
  const auto p = parseScoreSealer(good);
  CHECK(p);
  CHECK_EQ(p->version, "0.12.0");
  CHECK_EQ(p->package, "appimage-x86_64");
  CHECK(p->seed == s.seed && p->certificate == s.certificate);
  for (const std::string& bad : {std::string(), std::string(":::"), good + ":", good.substr(1 + good.find(':')),
                                 "0.12.0:deb:" + seed + ":", "0.12.0:deb:" + seed + ":AAAA", "0.12.0:deb:AAAA:" + seed})
    CHECK(!parseScoreSealer(bad));
}

// One made by ci/score-seal.sh, which ci/test-score-seal.sh hands over here.
TEST(score_seal_of_the_script) {
  const char *text = std::getenv("LHWMON_TEST_SEAL"), *authority = std::getenv("LHWMON_TEST_AUTHORITY");
  if (!text || !authority) return;
  const auto sealer = parseScoreSealer(text);
  CHECK(sealer);
  const std::string raw = base64Decode(authority);
  CHECK_EQ(raw.size(), size_t{32});
  Ed25519Key key{};
  std::copy(raw.begin(), raw.end(), key.begin());
  const auto r = readScore(writeScore(sampleRun(), &*sealer), &key);
  CHECK(r && r->seal == ScoreSeal::Good);
  std::cout << "a seal of " << r->run.software.package << " is good\n";
}
