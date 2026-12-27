#pragma once

#include <cstddef>
#include <limits>
#include <vector>

namespace lhw {

// Fixed-capacity history of one live value plus running statistics since
// the last reset(): what a sensor row shows as Current / Min / Max /
// Average and draws as a sparkline. NaN samples (a failed read) are kept in
// the history as gaps but do not touch the statistics.
class Series {
 public:
  explicit Series(size_t capacity = 300);

  void push(double value);
  void reset();  // clears statistics and history

  // Grows with every push() and reset(): whether there is something new to draw.
  size_t revision() const { return revision_; }

  size_t capacity() const { return buf_.size(); }
  size_t size() const { return count_; }
  // i = 0 is the oldest sample still held, size()-1 the newest.
  double at(size_t i) const;
  double last() const;  // NaN when empty

  bool hasStats() const { return samples_ > 0; }
  double min() const { return min_; }
  double max() const { return max_; }
  double average() const { return samples_ ? sum_ / static_cast<double>(samples_) : nan(); }
  // Min/max of the samples currently held in the history (for chart scaling).
  bool historyRange(double& lo, double& hi) const;

  static double nan() { return std::numeric_limits<double>::quiet_NaN(); }

 private:
  std::vector<double> buf_;
  size_t head_ = 0;  // next write position
  size_t count_ = 0;
  double min_ = 0, max_ = 0, sum_ = 0;
  size_t samples_ = 0;
  size_t revision_ = 0;
};

}  // namespace lhw
