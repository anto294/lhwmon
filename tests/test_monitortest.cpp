#include <set>
#include <string>
#include <vector>

#include "MonitorTest.h"
#include "TestSupport.h"

using namespace lhw;

TEST(monitortest_patterns) {
  std::set<std::string> ids;
  for (const auto& p : monitorPatterns()) CHECK(ids.insert(p.id).second);
  CHECK_EQ(patternIndex("black-level"), 0);
  CHECK_EQ(patternIndex("motion"), static_cast<int>(monitorPatterns().size()) - 1);
  CHECK_EQ(patternIndex("nope"), -1);
}

TEST(monitortest_levels) {
  CHECK_EQ(gammaGray(2.2), 186);
  CHECK_EQ(gammaGray(1.8), 174);
  CHECK_EQ(gammaGray(2.4), 191);
  CHECK_EQ(gammaGray(1.0), 128);
  CHECK_EQ(gammaGray(0), 128);
  const auto b = blackSteps(16);
  CHECK_EQ(b.size(), size_t(16));
  CHECK_EQ(b.front(), 1);
  CHECK_EQ(b.back(), 16);
  const auto w = whiteSteps(16);
  CHECK_EQ(w.front(), 239);
  CHECK_EQ(w.back(), 254);
  CHECK_EQ(rampLevel(0, 1920), 0);
  CHECK_EQ(rampLevel(1919, 1920), 255);
  CHECK_EQ(rampLevel(5000, 1920), 255);
  CHECK_EQ(rampLevel(-3, 1920), 0);
  CHECK_EQ(rampLevel(960, 1921), 128);
  // 32 bands: every band one level, ends exact.
  CHECK_EQ(rampLevel(0, 1920, 32), 0);
  CHECK_EQ(rampLevel(59, 1920, 32), 0);
  CHECK_EQ(rampLevel(60, 1920, 32), 8);
  CHECK_EQ(rampLevel(1919, 1920, 32), 255);
  CHECK_EQ(rampLevel(0, 1), 0);
}

TEST(monitortest_grid_and_rate) {
  CHECK_EQ(gridStep(1920, 1080), 60);  // 80 would not fit 1080 rows
  CHECK_EQ(gridStep(2560, 1440), 80);
  CHECK_EQ(gridStep(3840, 2160), 120);
  CHECK_EQ(gridStep(1366, 768), 1366 / 24);  // no divisor in range
  CHECK_EQ(gridStep(0, 100), 1);
  for (int w : {1280, 1600, 1920, 2560, 3440, 3840}) {
    const int s = gridStep(w, w * 9 / 16);
    CHECK(s > 0);
    CHECK(w / s >= 12 && w / s <= 48);
  }

  CHECK_EQ(frameRate({}), 0.0);
  CHECK_EQ(frameRate({1.0}), 0.0);
  std::vector<double> t;
  for (int i = 0; i <= 300; i++) t.push_back(i / 144.0);
  CHECK_NEAR(frameRate(t), 144.0, 1e-6);
  t.clear();
  for (int i = 0; i <= 120; i++) t.push_back(i / 60.0);
  CHECK_NEAR(frameRate(t, 0.5), 60.0, 1e-6);
  CHECK_EQ(colourBars().size(), size_t(8));
  CHECK_EQ(colourBars().back().r, 0);
}
