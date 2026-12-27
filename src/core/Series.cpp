#include "Series.h"

#include <algorithm>
#include <cmath>

namespace lhw {

Series::Series(size_t capacity) : buf_(capacity == 0 ? 1 : capacity, nan()) {}

void Series::push(double value) {
  revision_++;
  buf_[head_] = value;
  head_ = (head_ + 1) % buf_.size();
  if (count_ < buf_.size()) count_++;
  if (!std::isfinite(value)) return;
  if (samples_ == 0) {
    min_ = max_ = value;
  } else {
    if (value < min_) min_ = value;
    if (value > max_) max_ = value;
  }
  sum_ += value;
  samples_++;
}

void Series::reset() {
  revision_++;
  std::fill(buf_.begin(), buf_.end(), nan());
  head_ = count_ = samples_ = 0;
  min_ = max_ = sum_ = 0;
}

double Series::at(size_t i) const {
  if (i >= count_) return nan();
  const size_t start = (head_ + buf_.size() - count_) % buf_.size();
  return buf_[(start + i) % buf_.size()];
}

double Series::last() const { return count_ ? at(count_ - 1) : nan(); }

bool Series::historyRange(double& lo, double& hi) const {
  bool any = false;
  for (size_t i = 0; i < count_; i++) {
    const double v = at(i);
    if (!std::isfinite(v)) continue;
    if (!any) {
      lo = hi = v;
      any = true;
    } else {
      if (v < lo) lo = v;
      if (v > hi) hi = v;
    }
  }
  return any;
}

}  // namespace lhw
