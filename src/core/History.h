#pragma once

#include <cstddef>
#include <functional>
#include <limits>
#include <string>
#include <vector>

namespace lhw {

// Time-stamped samples of many channels in one ring buffer: the data
// behind the graph workspace. Times are seconds (any epoch) and must not
// go backwards; NaN values are gaps.
class History {
 public:
  History(size_t channels, size_t capacity);

  // `values` has one entry per channel; missing ones count as NaN.
  void push(double time, const std::vector<double>& values);
  void clear();
  // Makes room for channels that came later, after the others; so far they
  // have no values.
  void grow(size_t channels);

  size_t channels() const { return channels_; }
  size_t capacity() const { return capacity_; }
  size_t size() const { return count_; }
  bool empty() const { return count_ == 0; }
  // i = 0 is the oldest sample held, size()-1 the newest.
  double time(size_t i) const;
  double value(size_t channel, size_t i) const;
  // First sample with time >= t (size() when none).
  size_t lowerBound(double t) const;
  // The sample nearest to t, or size() when empty.
  size_t nearest(double t) const;

  static double nan() { return std::numeric_limits<double>::quiet_NaN(); }

 private:
  size_t physical(size_t i) const { return (start_ + i) % capacity_; }

  size_t channels_, capacity_;
  std::vector<double> times_;
  std::vector<double> values_;  // capacity_ rows of channels_ values
  size_t start_ = 0, count_ = 0;
};

// One column of a chart: the range and the mean of the samples that fall in
// it. NaN when the column has no valid sample.
struct Bucket {
  double min = History::nan(), max = History::nan(), mean = History::nan();
};

// Splits [t0, t1] into n columns and gives each the min/max of one channel (a
// chart that follows the readings ends with the newest, at t1 itself),
// so a chart draws an hour of samples in a few hundred pixels without
// losing short spikes.
std::vector<Bucket> bucketize(const History& h, size_t channel, double t0, double t1, size_t n);

// Min/max of one channel over [t0, t1]; false when there is no valid sample.
bool rangeOf(const History& h, size_t channel, double t0, double t1, double& lo, double& hi);

// Round axis marks between lo and hi (steps of 1, 2 or 5 × 10^n), at most
// about `maxTicks` of them.
std::vector<double> niceTicks(double lo, double hi, int maxTicks);

// The scale of a chart whose readings go from `lo` to `hi`: at least `least`
// high, with round numbers at its ends and halfway.
struct Scale {
  double lo = 0, hi = 1;
  bool operator==(const Scale& o) const { return lo == o.lo && hi == o.hi; }
};
Scale roundScale(double lo, double hi, double least);

// One CSV column: a channel, its header, and value * scale + offset (for
// unit conversions such as °C to °F).
struct CsvColumn {
  size_t channel = 0;
  std::string header;
  double scale = 1.0, offset = 0.0;
  int decimals = 3;
};

// The samples in [t0, t1] as CSV: a "time" column (timeText of each
// sample's time) and one column per entry. Dot decimals, empty cells for
// gaps, headers quoted when needed.
std::string historyCsv(const History& h, const std::vector<CsvColumn>& columns, double t0, double t1,
                       const std::function<std::string(double)>& timeText);

}  // namespace lhw
