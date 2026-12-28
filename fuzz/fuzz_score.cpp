// The file of a score comes from someone else's computer: reading it must never
// crash, take a figure that is none, or call good a seal that was broken. The
// input is a file by itself, and also what somebody writes over a part of a
// good one, which by chance alone would never be found.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>

#include "Json.h"
#include "ScoreFile.h"

namespace {

struct Good {
  lhw::Ed25519Key authority{};
  std::string text;
};

const Good& good() {
  static const Good g = [] {
    lhw::Ed25519Seed project{}, build{};
    project.fill(3);
    build.fill(5);
    lhw::ScoreSealer sealer;
    sealer.seed = build;
    sealer.version = "1.0.0";
    sealer.package = "fuzz";
    sealer.certificate = lhw::ed25519Sign(
        lhw::scoreCertificateText(sealer.version, sealer.package, lhw::ed25519PublicKey(build)), project);
    lhw::ScoreRun run;
    run.month = "2026-12";
    run.computer = {"AMD Ryzen 5 5600X 6-Core Processor", 1, 6, 12, "64 GB DDR4-3600", "ROG STRIX B550-F GAMING"};
    run.conditions.used = run.conditions.present = 12;
    const auto rounds = [](double best) {
      std::vector<double> v;
      for (int r = 0; r < lhw::kScoreRounds; r++) v.push_back(lhw::scoreRounded(best * (1 - 0.001 * r)));
      return v;
    };
    run.rounds[lhw::kScoreClock] = rounds(4600);
    for (const lhw::ScoreMeasure& m : lhw::scoreMeasures()) run.rounds[m.id] = rounds(m.thousand);
    return Good{lhw::ed25519PublicKey(project), lhw::writeScore(run, &sealer)};
  }();
  return g;
}

void read(const std::string& text) {
  std::string error;
  if (!lhw::parseJson(text, &error) && error.empty()) std::abort();
  const auto r = lhw::readScore(text, &good().authority);
  if (!r) return;
  if (r->seal == lhw::ScoreSeal::Good && text != good().text) std::abort();
  if (!(r->points.total > 0) || !std::isfinite(r->points.total)) std::abort();
  for (const auto& [id, values] : r->run.rounds)
    if (std::any_of(values.begin(), values.end(), [](double v) { return !(v > 0) || !std::isfinite(v); })) std::abort();
  (void)lhw::scoreFlaws(r->run.conditions);
  (void)lhw::scoreSlowRounds(r->run.rounds);
  // Written again, it says the same.
  const auto again = lhw::readScore(lhw::writeScore(r->run), &good().authority);
  if (!again || again->run.rounds != r->run.rounds || again->points.total != r->points.total) std::abort();
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  read({reinterpret_cast<const char*>(data), size});
  if (size < 4) return 0;
  std::string text = good().text;
  const size_t at = (data[0] | data[1] << 8) % text.size(), length = (data[2] | data[3] << 8) % 64;
  read(text.replace(at, length, reinterpret_cast<const char*>(data) + 4, size - 4));
  (void)lhw::parseScoreSealer({reinterpret_cast<const char*>(data), size});
  return 0;
}
