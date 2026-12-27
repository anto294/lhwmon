#include "History.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <utility>

namespace lhw {

History::History(size_t channels, size_t capacity)
    : channels_(channels),
      capacity_(std::max<size_t>(capacity, 1)),
      times_(capacity_, nan()),
      values_(capacity_ * channels, nan()) {}

void History::push(double time, const std::vector<double>& values) {
  size_t row;
  if (count_ < capacity_) {
    row = physical(count_);
    count_++;
  } else {
    row = start_;
    start_ = (start_ + 1) % capacity_;
  }
  times_[row] = time;
  for (size_t c = 0; c < channels_; c++) values_[row * channels_ + c] = c < values.size() ? values[c] : nan();
}

void History::clear() {
  start_ = 0;
  count_ = 0;
}

void History::grow(size_t channels) {
  if (channels <= channels_) return;
  std::vector<double> values(capacity_ * channels, nan());
  for (size_t row = 0; row < capacity_; row++)
    std::copy_n(values_.begin() + static_cast<std::ptrdiff_t>(row * channels_), channels_,
                values.begin() + static_cast<std::ptrdiff_t>(row * channels));
  values_ = std::move(values);
  channels_ = channels;
}

double History::time(size_t i) const { return i < count_ ? times_[physical(i)] : nan(); }

double History::value(size_t channel, size_t i) const {
  if (i >= count_ || channel >= channels_) return nan();
  return values_[physical(i) * channels_ + channel];
}

size_t History::lowerBound(double t) const {
  size_t lo = 0, hi = count_;
  while (lo < hi) {
    const size_t mid = (lo + hi) / 2;
    if (time(mid) < t)
      lo = mid + 1;
    else
      hi = mid;
  }
  return lo;
}

size_t History::nearest(double t) const {
  if (count_ == 0) return 0;
  const size_t i = lowerBound(t);
  if (i == 0) return 0;
  if (i == count_) return count_ - 1;
  return t - time(i - 1) <= time(i) - t ? i - 1 : i;
}

std::vector<Bucket> bucketize(const History& h, size_t channel, double t0, double t1, size_t n) {
  std::vector<Bucket> out(n);
  if (n == 0 || !(t1 > t0)) return out;
  const double width = (t1 - t0) / static_cast<double>(n);
  std::vector<unsigned> count(n, 0);
  for (size_t i = h.lowerBound(t0); i < h.size(); i++) {
    const double t = h.time(i);
    if (t >= t1) break;
    const double v = h.value(channel, i);
    if (!std::isfinite(v)) continue;
    const auto col = std::min(n - 1, static_cast<size_t>((t - t0) / width));
    Bucket& b = out[col];
    if (count[col]++ == 0) {
      b = {v, v, v};
    } else {
      b.min = std::min(b.min, v);
      b.max = std::max(b.max, v);
      b.mean += (v - b.mean) / count[col];
    }
  }
  return out;
}

bool rangeOf(const History& h, size_t channel, double t0, double t1, double& lo, double& hi) {
  bool any = false;
  for (size_t i = h.lowerBound(t0); i < h.size() && h.time(i) <= t1; i++) {
    const double v = h.value(channel, i);
    if (!std::isfinite(v)) continue;
    lo = any ? std::min(lo, v) : v;
    hi = any ? std::max(hi, v) : v;
    any = true;
  }
  return any;
}

Scale roundScale(double lo, double hi, double least) {
  if (!std::isfinite(lo) || !std::isfinite(hi) || hi < lo) return {0, std::isfinite(least) && least > 0 ? least : 1};
  const double want = std::max(hi - lo, std::isfinite(least) && least > 0 ? least : 1e-9) / 2;
  double mag = std::pow(10.0, std::floor(std::log10(want)));
  // Half of the scale is a number said at a glance, and so is where it begins.
  for (int i = 0; i < 12; i++) {
    for (const double m : {1.0, 1.5, 2.0, 2.5, 3.0, 4.0, 5.0, 7.5}) {
      const double half = mag * m, begins = m < 2 ? mag / 2 : mag;
      if (half < want * (1 - 1e-9)) continue;
      const double first = std::floor(lo / begins + 1e-9) * begins;
      const double last = first + 2 * half;
      if (last >= hi - half * 1e-9 && last > first) return {first == 0 ? 0.0 : first, last};
    }
    mag *= 10;
  }
  return {lo, hi > lo ? hi : lo + 1};  // so far from zero that no step shows
}

std::vector<double> niceTicks(double lo, double hi, int maxTicks) {
  std::vector<double> ticks;
  if (!std::isfinite(lo) || !std::isfinite(hi) || hi <= lo || maxTicks < 2) return ticks;
  const double rough = (hi - lo) / (maxTicks - 1);
  const double mag = std::pow(10.0, std::floor(std::log10(rough)));
  double step = mag * 10;
  for (double m : {1.0, 2.0, 5.0}) {
    if (mag * m >= rough) {
      step = mag * m;
      break;
    }
  }
  // Counted, not t += step: far from zero a step below the spacing of
  // doubles (1e17 .. 1e17 + 16) would leave t where it is forever. A step
  // is at least (hi - lo) / (maxTicks - 1), so maxTicks + 1 marks cover it.
  const double first = std::ceil(lo / step - 1e-9);
  for (int k = 0; k <= maxTicks; k++) {
    const double t = (first + k) * step;
    if (t > hi + step * 1e-9) break;
    if (!ticks.empty() && t <= ticks.back()) continue;
    ticks.push_back(std::abs(t) < step * 1e-9 ? 0.0 : t);
  }
  return ticks;
}

namespace {

std::string csvField(const std::string& s) {
  if (s.find_first_of(",\"\n\r") == std::string::npos) return s;
  std::string out = "\"";
  for (char c : s) {
    if (c == '"') out += '"';
    out += c;
  }
  return out + "\"";
}

std::string csvNumber(double v, int decimals) {
  if (!std::isfinite(v)) return {};
  // to_chars ignores the locale (Qt sets the user's, which may use a comma).
  char buf[64];
  const auto r = std::to_chars(buf, buf + sizeof buf, v, std::chars_format::fixed, std::clamp(decimals, 0, 9));
  return r.ec == std::errc() ? std::string(buf, r.ptr) : std::string();
}

}  // namespace

std::string historyCsv(const History& h, const std::vector<CsvColumn>& columns, double t0, double t1,
                       const std::function<std::string(double)>& timeText) {
  std::string out = "time";
  for (const auto& c : columns) out += "," + csvField(c.header);
  out += "\n";
  for (size_t i = h.lowerBound(t0); i < h.size() && h.time(i) <= t1; i++) {
    out += csvField(timeText(h.time(i)));
    for (const auto& c : columns) {
      const double v = h.value(c.channel, i);
      out += "," + csvNumber(std::isfinite(v) ? v * c.scale + c.offset : v, c.decimals);
    }
    out += "\n";
  }
  return out;
}

}  // namespace lhw
