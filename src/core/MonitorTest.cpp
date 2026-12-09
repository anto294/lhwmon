#include "MonitorTest.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numeric>

namespace lhw {

const std::vector<PatternSpec>& monitorPatterns() {
  static const std::vector<PatternSpec> patterns = {
      {"black-level", PatternGroup::Calibration},
      {"white-level", PatternGroup::Calibration},
      {"gamma", PatternGroup::Calibration},
      {"gray-ramp", PatternGroup::Calibration},
      {"sharpness", PatternGroup::Calibration},
      {"grid", PatternGroup::Geometry},
      {"edges", PatternGroup::Geometry},
      {"bars", PatternGroup::Colour},
      {"color-ramps", PatternGroup::Colour},
      {"white", PatternGroup::Colour},
      {"black", PatternGroup::Colour},
      {"red", PatternGroup::Colour},
      {"green", PatternGroup::Colour},
      {"blue", PatternGroup::Colour},
      {"cyan", PatternGroup::Colour},
      {"magenta", PatternGroup::Colour},
      {"yellow", PatternGroup::Colour},
      {"gray", PatternGroup::Colour},
      {"motion", PatternGroup::Motion},
  };
  return patterns;
}

int patternIndex(const std::string& id) {
  const auto& p = monitorPatterns();
  for (size_t i = 0; i < p.size(); i++) {
    if (id == p[i].id) return static_cast<int>(i);
  }
  return -1;
}

int gammaGray(double gamma) {
  if (!(gamma > 0)) return 128;
  return static_cast<int>(std::lround(255.0 * std::pow(0.5, 1.0 / gamma)));
}

std::vector<int> blackSteps(int n) {
  std::vector<int> v;
  for (int i = 1; i <= std::clamp(n, 1, 64); i++) v.push_back(i);
  return v;
}

std::vector<int> whiteSteps(int n) {
  std::vector<int> v;
  n = std::clamp(n, 1, 64);
  for (int i = n; i >= 1; i--) v.push_back(255 - i);
  return v;
}

int rampLevel(int x, int width, int steps) {
  if (width <= 1) return 0;
  x = std::clamp(x, 0, width - 1);
  if (steps < 2) return static_cast<int>(std::lround(255.0 * x / (width - 1)));
  const int band = std::min(steps - 1, static_cast<int>(static_cast<int64_t>(x) * steps / width));
  return static_cast<int>(std::lround(255.0 * band / (steps - 1)));
}

int gridStep(int width, int height) {
  if (width <= 0 || height <= 0) return 1;
  constexpr int kColumns = 24;
  const int g = std::gcd(width, height);
  int best = 0;
  int bestMiss = 0;
  for (int d = 8; d <= g; d++) {
    if (g % d != 0) continue;
    const int columns = width / d;
    if (columns < 12 || columns > 48) continue;
    const int miss = std::abs(columns - kColumns) * 2 + (columns < kColumns ? 1 : 0);  // ties: more columns
    if (best == 0 || miss < bestMiss) {
      best = d;
      bestMiss = miss;
    }
  }
  return best > 0 ? best : std::max(1, width / kColumns);
}

double frameRate(const std::vector<double>& times, double window) {
  if (times.size() < 2) return 0;
  const double last = times.back();
  size_t first = times.size() - 1;
  while (first > 0 && last - times[first - 1] <= window) first--;
  const double span = last - times[first];
  if (first == times.size() - 1 || !(span > 0)) return 0;
  return static_cast<double>(times.size() - 1 - first) / span;
}

std::vector<Rgb> colourBars() {
  constexpr uint8_t k = 191;  // 75 %
  return {{k, k, k}, {k, k, 0}, {0, k, k}, {0, k, 0}, {k, 0, k}, {k, 0, 0}, {0, 0, k}, {0, 0, 0}};
}

}  // namespace lhw
