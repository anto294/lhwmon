#include <cmath>

#include "Series.h"
#include "TestSupport.h"

using lhw::Series;

TEST(series_stats_and_wraparound) {
  Series s(3);
  CHECK(!s.hasStats());
  CHECK(std::isnan(s.last()));
  for (double v : {5.0, 1.0, 9.0, 3.0}) s.push(v);
  CHECK_EQ(s.size(), size_t(3));
  CHECK_NEAR(s.at(0), 1.0, 0);  // 5 dropped out of the history...
  CHECK_NEAR(s.last(), 3.0, 0);
  CHECK_NEAR(s.min(), 1.0, 0);  // ...but statistics cover every sample
  CHECK_NEAR(s.max(), 9.0, 0);
  CHECK_NEAR(s.average(), 4.5, 1e-12);
  double lo = 0, hi = 0;
  CHECK(s.historyRange(lo, hi));
  CHECK_NEAR(lo, 1.0, 0);
  CHECK_NEAR(hi, 9.0, 0);
  CHECK(std::isnan(s.at(7)));
}

TEST(series_nan_is_a_gap_not_a_stat) {
  Series s(4);
  s.push(Series::nan());
  CHECK(!s.hasStats());
  CHECK(std::isnan(s.average()));
  s.push(10);
  s.push(Series::nan());
  CHECK_NEAR(s.average(), 10.0, 0);
  CHECK_EQ(s.size(), size_t(3));
  // A gap and a new start are something to draw as well.
  const size_t before = s.revision();
  s.push(Series::nan());
  CHECK(s.revision() != before);
  const size_t gap = s.revision();
  s.reset();
  CHECK(s.revision() != gap);
  CHECK_EQ(s.size(), size_t(0));
  CHECK(!s.hasStats());
  double lo = 0, hi = 0;
  CHECK(!s.historyRange(lo, hi));
  Series z(0);  // degenerate capacity is clamped
  z.push(1);
  CHECK_NEAR(z.last(), 1.0, 0);
}
