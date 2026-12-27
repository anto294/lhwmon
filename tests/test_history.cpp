#include <clocale>
#include <cmath>

#include "Clock.h"
#include "History.h"
#include "TestSupport.h"

using lhw::History;

TEST(history_ring_and_lookup) {
  History h(2, 3);
  CHECK(h.empty());
  CHECK_EQ(h.lowerBound(5), size_t(0));
  for (int t = 1; t <= 4; t++) h.push(t, {double(t * 10), double(-t)});
  CHECK_EQ(h.size(), size_t(3));  // 1 dropped out
  CHECK_NEAR(h.time(0), 2.0, 0);
  CHECK_NEAR(h.value(0, 2), 40.0, 0);
  CHECK_NEAR(h.value(1, 0), -2.0, 0);
  CHECK(std::isnan(h.value(2, 0)));  // no such channel
  CHECK(std::isnan(h.time(3)));
  CHECK_EQ(h.lowerBound(0), size_t(0));
  CHECK_EQ(h.lowerBound(3), size_t(1));
  CHECK_EQ(h.lowerBound(3.5), size_t(2));
  CHECK_EQ(h.lowerBound(9), size_t(3));
  CHECK_EQ(h.nearest(3.4), size_t(1));
  CHECK_EQ(h.nearest(3.6), size_t(2));
  CHECK_EQ(h.nearest(100), size_t(2));
  h.push(5, {50});  // short row: the rest is a gap
  CHECK(std::isnan(h.value(1, 2)));
  h.clear();
  CHECK(h.empty());
}

// Sensors that come later get their place after the others.
TEST(history_grows) {
  History h(2, 3);
  for (int t = 1; t <= 4; t++) h.push(t, {double(t * 10), double(-t)});
  h.grow(3);
  CHECK_EQ(h.channels(), size_t(3));
  CHECK_EQ(h.size(), size_t(3));
  CHECK_NEAR(h.time(0), 2.0, 0);
  CHECK_NEAR(h.value(0, 2), 40.0, 0);
  CHECK_NEAR(h.value(1, 0), -2.0, 0);
  CHECK(std::isnan(h.value(2, 2)));
  h.push(5, {50, -5, 0.5});
  CHECK_NEAR(h.value(0, 1), 40.0, 0);
  CHECK_NEAR(h.value(1, 2), -5.0, 0);
  CHECK_NEAR(h.value(2, 2), 0.5, 0);
  CHECK(std::isnan(h.value(2, 1)));
  h.grow(1);  // never fewer
  CHECK_EQ(h.channels(), size_t(3));
}

TEST(history_buckets_and_range) {
  History h(1, 100);
  for (int t = 0; t < 10; t++) h.push(t, {t == 4 ? std::nan("") : double(t % 3)});
  // Values 0 1 2 0 _ 2 0 1 2 0 in two columns: [0,5) and [5,10).
  const auto b = lhw::bucketize(h, 0, 0, 10, 2);
  CHECK_EQ(b.size(), size_t(2));
  CHECK_NEAR(b[0].min, 0.0, 0);
  CHECK_NEAR(b[0].max, 2.0, 0);
  CHECK_NEAR(b[1].max, 2.0, 0);
  // The newest one, on the right edge, is in the last column.
  CHECK_NEAR(lhw::bucketize(h, 0, 2, 8, 6)[5].max, 2.0, 0);  // 1 at 7, 2 at 8
  CHECK_NEAR(lhw::bucketize(h, 0, 0, 9, 9)[8].min, 0.0, 0);  // 2 at 8, 0 at 9
  // A column with no sample stays empty.
  const auto wide = lhw::bucketize(h, 0, 0, 20, 4);
  CHECK(std::isnan(wide[3].min));
  CHECK(std::isnan(lhw::bucketize(h, 0, 5, 5, 3)[0].min));  // empty span
  double lo = 0, hi = 0;
  CHECK(lhw::rangeOf(h, 0, 3, 6, lo, hi));
  CHECK_NEAR(lo, 0.0, 0);
  CHECK_NEAR(hi, 2.0, 0);
  CHECK(!lhw::rangeOf(h, 0, 4, 4, lo, hi));  // only the gap
}

TEST(history_nice_ticks) {
  auto t = lhw::niceTicks(0, 100, 6);
  CHECK_EQ(t.size(), size_t(6));
  CHECK_NEAR(t[1], 20.0, 1e-9);
  t = lhw::niceTicks(31.2, 48.9, 5);  // step 5: 35 40 45
  CHECK_EQ(t.size(), size_t(3));
  CHECK_NEAR(t[0], 35.0, 1e-9);
  t = lhw::niceTicks(-0.3, 0.3, 4);  // step 0.2, with a clean zero
  CHECK_EQ(t.size(), size_t(3));
  CHECK_EQ(t[1], 0.0);
  CHECK(lhw::niceTicks(5, 5, 4).empty());
  // Far from zero, steps finer than the doubles there: a few distinct
  // marks, not an endless loop.
  t = lhw::niceTicks(1e17, 1e17 + 16, 5);
  CHECK(t.size() <= size_t(6));
  for (size_t i = 1; i < t.size(); i++) CHECK(t[i] > t[i - 1]);
}

TEST(history_round_scale) {
  using lhw::roundScale;
  using lhw::Scale;
  const auto is = [](const Scale& s, double lo, double hi) {
    return std::abs(s.lo - lo) < 1e-9 && std::abs(s.hi - hi) < 1e-9;
  };
  CHECK(is(roundScale(0, 100, 10), 0, 100));
  CHECK(is(roundScale(33, 67, 10), 30, 70));      // 30, 50, 70
  CHECK(is(roundScale(0, 4700, 1000), 0, 5000));  // 0, 2500, 5000
  CHECK(is(roundScale(65.4, 67.8, 4), 65, 69));   // no less high than asked
  CHECK(is(roundScale(0, 0, 1), 0, 1));           // nothing going on
  CHECK(is(roundScale(-3, 12, 1), -3, 12) || is(roundScale(-3, 12, 1), -5, 15));
  CHECK(is(roundScale(std::nan(""), 5, 4), 0, 4));
  CHECK(is(roundScale(5, 1, 4), 0, 4));
  // Whatever the readings, they are all on it, and it is not much larger.
  for (const double lo : {-40.0, 0.0, 0.003, 7.0, 64.9, 1234.0, 9.9e6})
    for (const double span : {0.0, 0.0002, 0.7, 3.0, 9.99, 10.0, 77.0, 5e5}) {
      const Scale s = roundScale(lo, lo + span, 0.0001);
      CHECK(s.lo <= lo + 1e-9 * std::abs(lo));
      CHECK(s.hi >= lo + span - 1e-9 * std::abs(lo + span));
      CHECK(s.hi > s.lo);
      CHECK(s.hi - s.lo <= 2.7 * std::max(span, 0.0001));
    }
  // So far from zero that no step shows: still a scale.
  const Scale far = roundScale(1e18, 1e18, 1);
  CHECK(far.hi > far.lo);
}

TEST(history_csv) {
  History h(2, 10);
  h.push(100, {41.25, 1200});
  h.push(101, {std::nan(""), 1210});
  h.push(102, {43.0, 1220});
  // A comma locale must not leak into the file.
  const char* old = std::setlocale(LC_NUMERIC, "it_IT.UTF-8");
  const std::string csv = lhw::historyCsv(h, {{0, "CPU, package [°F]", 1.8, 32, 1}, {1, "Fan 1 [RPM]", 1, 0, 0}}, 100.5,
                                          102, [](double t) { return std::to_string(static_cast<int>(t)); });
  if (old) std::setlocale(LC_NUMERIC, "C");
  CHECK_EQ(csv, std::string("time,\"CPU, package [°F]\",Fan 1 [RPM]\n101,,1210\n102,109.4,1220\n"));
}

TEST(steady_wall_clock_never_goes_back) {
  lhw::SteadyWallClock c;
  using I = int64_t;
  CHECK_EQ(c.map(1'000'000, 50), I(1'000'000));
  CHECK_EQ(c.map(1'001'000, 1'050), I(1'001'000));
  // The system clock is set back an hour: the times carry on.
  CHECK_EQ(c.map(1'002'000 - 3'600'000, 2'050), I(1'002'000));
  CHECK_EQ(c.map(1'003'000 - 3'600'000, 3'050), I(1'003'000));
  // Small slews within the tolerance are ignored.
  CHECK_EQ(c.map(1'005'500, 4'050), I(1'004'000));
  // Set ahead by more: it follows.
  CHECK_EQ(c.map(1'105'000, 5'050), I(1'105'000));
  CHECK_EQ(c.map(1'106'000, 6'050), I(1'106'000));
  // A boot clock passed backwards does not move it back either.
  CHECK_EQ(c.map(1'106'000, 5'000), I(1'106'000));
  CHECK(lhw::bootClockMs() > 0);
}
