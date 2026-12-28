#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "Ed25519.h"
#include "Score.h"

// A run of the score as a file: to keep it, and to take it by hand to where
// scores are compared (lhwmon sends nothing). JSON that anybody can read, with
// every round of every measure in it, so that whoever reads it can work the
// points out again; and never a name, a serial number, an address, or a date
// closer than the month.
//
// Official builds seal it: they sign it with a key of their own, made for that
// one build, which the project has signed in turn (docs/SCORE.md). A figure
// changed afterwards breaks the seal.
namespace lhw {

struct ScoreComputer {
  std::string processor;  // "AMD Ryzen 5 5600X 6-Core Processor"
  int sockets = 0, cores = 0, threads = 0;
  std::string memory;  // "64 GB DDR4-3600"; "" unknown
  std::string model;   // the laptop, or the board: "ROG STRIX B550-F GAMING"
};
struct ScoreSoftware {
  std::string version;  // of lhwmon
  std::string package;  // "appimage-x86_64"; "source" when it is nobody's
  std::string code;     // scoreCodeName()
  std::string system;   // "Arch Linux"
  std::string kernel;   // "7.3.11": without what somebody may have called it
};

struct ScoreRun {
  std::string scale = kScoreScale;
  std::string month;  // "2026-12"
  ScoreComputer computer;
  ScoreSoftware software;
  ScoreConditions conditions;
  ScoreRounds rounds;
};

// What an official build signs with.
struct ScoreSealer {
  Ed25519Seed seed{};
  std::string certificate;       // the project's signature of scoreCertificateText()
  std::string version, package;  // what it was made for
};
// "0.12.0:appimage-x86_64:<seed>:<certificate>", the last two in base64, as
// ci/score-seal.sh writes it for a build. Nullopt when it is anything else.
std::optional<ScoreSealer> parseScoreSealer(const std::string& text);
// What the project signs for a build.
std::string scoreCertificateText(const std::string& version, const std::string& package, const Ed25519Key& key);

// The text of the file. With a sealer, the version and the package are its own.
std::string writeScore(ScoreRun run, const ScoreSealer* sealer = nullptr);

enum class ScoreSeal {
  None,    // a build nobody answers for
  Good,    // as the official build wrote it
  Broken,  // changed since, or never sealed by one
};
enum class ScoreReadError { None, NotAScore, OtherScale, Damaged };

struct ScoreReading {
  ScoreRun run;
  ScorePoints points;  // worked out here, whatever the file says
  ScoreSeal seal = ScoreSeal::None;
  bool addsUp = true;  // see scoreAddsUp()
};
inline constexpr size_t kLargestScoreFile = 256 << 10;
// `authority` is the project's key, scoreAuthority() but for the tests; without
// one, no seal is good.
std::optional<ScoreReading> readScore(std::string_view text, const Ed25519Key* authority,
                                      ScoreReadError* error = nullptr);

// Whether a run can be what it says: all the cores no faster than so many times
// one, a clock that exists, rounds that differ as real ones do. Not a proof: a
// site that knows the processor can tell much more.
bool scoreAddsUp(const ScoreRun& run);

// The project's public key for the seals, packaging/score/authority.pub.
const Ed25519Key* scoreAuthority();
// What this build seals with; null for one that is not official.
const ScoreSealer* scoreSealer();

}  // namespace lhw
