#include "LongHistory.h"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string_view>
#include <system_error>
#include <unordered_map>

#include "SysFs.h"

namespace fs = std::filesystem;

namespace lhw {

namespace {

constexpr int kMinutesPerDay = 24 * 60;
constexpr const char* kHeader = "lhwmon readings 1";
// More channels than any computer has: a damaged file must not ask for more memory.
constexpr size_t kMaxChannels = 8192;

// `b` after `a`, which stands for `count` times as much.
Digest joined(const Digest& a, const Digest& b, double count = 1) {
  if (!a.valid()) return b;
  if (!b.valid()) return a;
  return {static_cast<float>(a.mean + (b.mean - a.mean) / (count + 1)), std::min(a.min, b.min), std::max(a.max, b.max)};
}

// Days since the epoch and dates (proleptic Gregorian calendar, UTC).
int64_t daysFromDate(int64_t y, int m, int d) {
  y -= m <= 2;
  const int64_t era = (y >= 0 ? y : y - 399) / 400;
  const int64_t yoe = y - era * 400;
  const int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

std::string dateFromDays(int64_t z) {
  z += 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const int64_t doe = z - era * 146097;
  const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const int64_t mp = (5 * doy + 2) / 153;
  const int64_t d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9;
  char out[32];
  std::snprintf(out, sizeof out, "%04d-%02d-%02d", static_cast<int>(yoe + era * 400 + (m <= 2)), static_cast<int>(m),
                static_cast<int>(d));
  return out;
}

int64_t dayOfMinute(int64_t minute) { return (minute >= 0 ? minute : minute - (kMinutesPerDay - 1)) / kMinutesPerDay; }

// Four digits are more than a chart shows; to_chars ignores the locale.
std::string shortNumber(float v) {
  char buf[32];
  const auto r = std::to_chars(buf, buf + sizeof buf, v, std::chars_format::general, 4);
  return {buf, r.ptr};
}

std::string digestText(const Digest& d) {
  if (!d.valid()) return "-";
  const std::string mean = shortNumber(d.mean), min = shortNumber(d.min), max = shortNumber(d.max);
  return min == mean && max == mean ? mean : mean + "," + min + "," + max;
}

template <typename T>
bool number(std::string_view s, T& out) {
  const auto r = std::from_chars(s.data(), s.data() + s.size(), out);
  return r.ec == std::errc() && r.ptr == s.data() + s.size();
}

// "12.3,1,99.8", "45" or "-".
bool parseDigest(std::string_view s, Digest& out) {
  out = {};
  if (s == "-") return true;
  float v[3];
  size_t n = 0;
  while (n < 3) {
    const size_t comma = s.find(',');
    if (!number(s.substr(0, comma), v[n]) || !std::isfinite(v[n])) return false;
    n++;
    if (comma == std::string_view::npos) break;
    s.remove_prefix(comma + 1);
    if (n == 3) return false;
  }
  if (n == 2) return false;
  out = n == 1 ? Digest{v[0], v[0], v[0]} : Digest{v[0], std::min(v[0], v[1]), std::max(v[0], v[2])};
  return true;
}

}  // namespace

Digest Digest::of(double value) {
  if (!std::isfinite(value)) return {};
  const auto v = static_cast<float>(value);
  return {v, v, v};
}

// ---- DigestHistory -------------------------------------------------------

DigestHistory::DigestHistory(size_t channels, size_t capacity, Full full)
    : capacity_(std::max<size_t>(capacity + capacity % 2, 2)), full_(full), columns_(channels) {}

void DigestHistory::grow(size_t channels) {
  if (channels > columns_.size()) columns_.resize(channels);
}

double DigestHistory::time(size_t i) const { return i < times_.size() ? times_[i] : Digest::kNone; }

Digest DigestHistory::at(size_t channel, size_t i) const {
  if (channel >= columns_.size() || i >= columns_[channel].size()) return {};
  return columns_[channel][i];
}

size_t DigestHistory::lowerBound(double t) const {
  return static_cast<size_t>(std::lower_bound(times_.begin(), times_.end(), t) - times_.begin());
}

size_t DigestHistory::nearest(double t) const {
  if (times_.empty()) return 0;
  const size_t i = lowerBound(t);
  if (i == 0) return 0;
  if (i == times_.size()) return i - 1;
  return t - times_[i - 1] <= times_[i] - t ? i - 1 : i;
}

void DigestHistory::put(double time, const std::vector<Digest>& values) {
  if (!std::isfinite(time)) return;
  const auto join = [&](size_t row, double count) {
    for (size_t c = 0; c < std::min(columns_.size(), values.size()); c++) {
      if (!values[c].valid()) continue;
      if (columns_[c].size() <= row) columns_[c].resize(row + 1);
      columns_[c][row] = joined(columns_[c][row], values[c], count);
    }
  };
  if (full_ == Full::Thin) {
    if (inLast_ > 0 && inLast_ < perRow_) {
      join(times_.size() - 1, static_cast<double>(inLast_++));
      return;
    }
    if (times_.size() >= capacity_) thin();
    // A clock that was set back: at the end all the same.
    if (!times_.empty()) time = std::max(time, times_.back());
    inLast_ = 1;
  } else if (const size_t i = lowerBound(time); i < times_.size()) {
    if (times_[i] != time) {
      times_.insert(times_.begin() + static_cast<std::ptrdiff_t>(i), time);
      for (auto& column : columns_)
        if (column.size() > i) column.insert(column.begin() + static_cast<std::ptrdiff_t>(i), Digest{});
    }
    join(i, 1);
    return;
  }
  // Room for a day at a time, not for twice what is there.
  if (times_.size() == times_.capacity()) times_.reserve(times_.size() + kMinutesPerDay);
  times_.push_back(time);
  for (size_t c = 0; c < std::min(columns_.size(), values.size()); c++) {
    if (!values[c].valid()) continue;
    auto& column = columns_[c];
    if (column.capacity() < times_.size()) column.reserve(times_.capacity());
    column.resize(times_.size() - 1);
    column.push_back(values[c]);
  }
  // A day at a time here as well: the front of a vector is not cheap to take off.
  const size_t extra = std::min<size_t>(kMinutesPerDay, capacity_);
  if (full_ == Full::DropOldest && times_.size() >= capacity_ + extra) {
    const auto old = static_cast<std::ptrdiff_t>(times_.size() - capacity_);
    times_.erase(times_.begin(), times_.begin() + old);
    for (auto& column : columns_)
      column.erase(column.begin(), column.begin() + std::min(old, static_cast<std::ptrdiff_t>(column.size())));
  }
}

void DigestHistory::thin() {
  const size_t rows = times_.size() / 2;
  for (size_t i = 0; i < rows; i++) times_[i] = times_[2 * i];
  times_.resize(rows);
  for (auto& column : columns_) {
    const size_t half = std::min(rows, (column.size() + 1) / 2);
    for (size_t i = 0; i < half; i++)
      column[i] = joined(column[2 * i], 2 * i + 1 < column.size() ? column[2 * i + 1] : Digest{});
    column.resize(half);
  }
  perRow_ *= 2;
}

std::vector<Bucket> bucketize(const DigestHistory& h, size_t channel, double t0, double t1, size_t n, double until) {
  std::vector<Bucket> out(n);
  if (n == 0 || !(t1 > t0)) return out;
  const double width = (t1 - t0) / static_cast<double>(n);
  std::vector<unsigned> count(n, 0);
  for (size_t i = h.lowerBound(t0); i < h.size() && h.time(i) <= t1 && h.time(i) < until; i++) {
    const Digest d = h.at(channel, i);
    if (!d.valid()) continue;
    const auto col = std::min(n - 1, static_cast<size_t>((h.time(i) - t0) / width));
    Bucket& b = out[col];
    if (count[col]++ == 0) {
      b = {d.min, d.max, d.mean};
      continue;
    }
    b.min = std::min(b.min, static_cast<double>(d.min));
    b.max = std::max(b.max, static_cast<double>(d.max));
    b.mean += (d.mean - b.mean) / count[col];
  }
  return out;
}

bool rangeOf(const DigestHistory& h, size_t channel, double t0, double t1, double& lo, double& hi) {
  bool any = false;
  for (size_t i = h.lowerBound(t0); i < h.size() && h.time(i) <= t1; i++) {
    const Digest d = h.at(channel, i);
    if (!d.valid()) continue;
    lo = any ? std::min(lo, static_cast<double>(d.min)) : d.min;
    hi = any ? std::max(hi, static_cast<double>(d.max)) : d.max;
    any = true;
  }
  return any;
}

// ---- MinuteMeter ---------------------------------------------------------

std::optional<MinuteRow> MinuteMeter::push(double time, const std::vector<double>& values) {
  if (!std::isfinite(time)) return std::nullopt;
  const auto minute = static_cast<int64_t>(std::floor(time / 60));
  std::optional<MinuteRow> done;
  if (any_ && minute != minute_) done = finish();
  minute_ = minute;
  any_ = true;
  if (values.size() > sums_.size()) sums_.resize(values.size());
  for (size_t c = 0; c < values.size(); c++) {
    const double v = values[c];
    if (!std::isfinite(v)) continue;
    Sum& s = sums_[c];
    s.min = s.count ? std::min(s.min, v) : v;
    s.max = s.count ? std::max(s.max, v) : v;
    s.total += v;
    s.count++;
  }
  return done;
}

std::optional<MinuteRow> MinuteMeter::finish() {
  if (!any_) return std::nullopt;
  MinuteRow row;
  row.minute = minute_;
  row.values.reserve(sums_.size());
  for (Sum& s : sums_) {
    row.values.push_back(
        s.count ? Digest{static_cast<float>(s.total / s.count), static_cast<float>(s.min), static_cast<float>(s.max)}
                : Digest{});
    s = {};
  }
  any_ = false;
  return row;
}

// ---- MinuteFiles ---------------------------------------------------------

MinuteFiles::MinuteFiles(std::string folder, int days) : folder_(std::move(folder)), days_(std::max(days, 1)) {}

std::string MinuteFiles::nameOf(int64_t day) { return "readings-" + dateFromDays(day) + ".txt"; }

int64_t MinuteFiles::dayOf(const std::string& name) {
  int y = 0, m = 0, d = 0;
  if (std::sscanf(name.c_str(), "readings-%4d-%2d-%2d", &y, &m, &d) != 3 || y < 1970 || m < 1 || m > 12) return -1;
  const int64_t day = daysFromDate(y, m, d);
  return nameOf(day) == name ? day : -1;  // no 31st of February, nothing after the end
}

std::vector<std::string> MinuteFiles::list(const std::string& folder) {
  std::vector<std::string> names;
  std::error_code ec;
  for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string name = it->path().filename().string();
    if (dayOf(name) >= 0) names.push_back(name);
  }
  std::sort(names.begin(), names.end());
  return names;
}

bool MinuteFiles::open(int64_t day, std::string* error) {
  std::error_code ec;
  // When a computer was on, and how busy, is its owner's business.
  if (fs::create_directories(folder_, ec)) fs::permissions(folder_, fs::perms::owner_all, ec);
  const uint64_t size = fs::file_size(fs::path(folder_) / nameOf(day), ec);
  // Nobody else is expected to write here; whoever does (or empties the
  // folder) must not make lines out of what was written before.
  if (day != day_ || ec || size != size_) last_.clear();
  if (day != day_) {
    const auto names = list(folder_);
    const bool sure = std::any_of(names.begin(), names.end(), [&](const std::string& name) {
      return dayOf(name) < day && dayOf(name) >= day - days_;
    });
    for (const std::string& name : names) {
      std::error_code gone;
      if (sure && (dayOf(name) < day - days_ || dayOf(name) > day + 1)) fs::remove(fs::path(folder_) / name, gone);
    }
  }
  day_ = day;
  size_ = ec ? 0 : size;
  if (fs::is_directory(folder_, ec)) return true;
  if (error) *error = "cannot create the folder " + folder_;
  return false;
}

bool MinuteFiles::append(const std::vector<std::string>& ids, const std::vector<MinuteRow>& rows, std::string* error) {
  for (size_t i = 0; i < rows.size();) {
    const int64_t day = dayOfMinute(rows[i].minute);
    if (!open(day, error)) return false;
    std::string text;
    if (last_.empty()) {
      // If a crash cut the last line short, that says so.
      text = size_ == 0 ? std::string(kHeader) + "\nrun\n" : "~\nrun\n";
    }
    for (; i < rows.size() && dayOfMinute(rows[i].minute) == day; i++) {
      std::string line = std::to_string(rows[i].minute);
      const auto& values = rows[i].values;
      for (size_t c = 0; c < std::min(ids.size(), values.size()); c++) {
        std::string now = digestText(values[c]);
        if (c >= last_.size()) last_.resize(c + 1);
        if (now == last_[c] || (last_[c].empty() && now == "-")) continue;
        if (last_[c].empty()) text += "channel " + std::to_string(c) + " " + ids[c] + "\n";
        line += " " + std::to_string(c) + "=" + now;
        last_[c] = std::move(now);
      }
      text += line + "\n";
    }
    const std::string path = (fs::path(folder_) / nameOf(day)).string();
    std::FILE* f = std::fopen(path.c_str(), "ae");
    const bool ok = f && std::fwrite(text.data(), 1, text.size(), f) == text.size() && std::fflush(f) == 0;
    const int why = errno;
    if (f) std::fclose(f);
    if (!ok) {
      if (error) *error = path + ": " + errnoText(why);
      last_.clear();
      return false;
    }
    size_ += text.size();
  }
  return true;
}

void MinuteFiles::read(const std::string& folder, const std::vector<std::string>& ids, double from, double to,
                       DigestHistory& out) {
  const auto day = [](double seconds) { return static_cast<int64_t>(std::floor(seconds / 60 / kMinutesPerDay)); };
  for (const std::string& name : list(folder)) {
    if (dayOf(name) < day(from) || dayOf(name) > day(to)) continue;
    std::ifstream in(fs::path(folder) / name, std::ios::binary);
    parseMinutes({std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()}, ids, out);
  }
}

void parseMinutes(const std::string& text, const std::vector<std::string>& ids, DigestHistory& out) {
  std::unordered_map<std::string_view, size_t> known;
  for (size_t i = 0; i < ids.size(); i++) known.emplace(ids[i], i);
  constexpr size_t kUnknown = static_cast<size_t>(-1);
  std::vector<size_t> channel;  // of each number in the file, its place in `ids`
  std::vector<Digest> now(ids.size());

  std::string_view rest(text);
  while (!rest.empty()) {
    const size_t end = rest.find('\n');
    if (end == std::string_view::npos) break;  // cut short
    std::string_view line = rest.substr(0, end);
    rest.remove_prefix(end + 1);
    if (line.empty() || line.back() == '~') continue;
    if (line == "run") {
      channel.clear();
      std::fill(now.begin(), now.end(), Digest{});
      continue;
    }
    if (line.rfind("channel ", 0) == 0) {
      line.remove_prefix(8);
      const size_t space = line.find(' ');
      size_t n = 0;
      if (space == std::string_view::npos || !number(line.substr(0, space), n) || n >= kMaxChannels) continue;
      if (channel.size() <= n) channel.resize(n + 1, kUnknown);
      const auto it = known.find(line.substr(space + 1));
      channel[n] = it == known.end() ? kUnknown : it->second;
      continue;
    }
    const size_t space = line.find(' ');
    MinuteRow row;
    if (!number(line.substr(0, space), row.minute) || row.minute < 0 || row.minute > int64_t{1} << 40) continue;
    while (space != std::string_view::npos && !line.empty()) {
      const size_t next = line.find(' ');
      if (next == std::string_view::npos) break;
      line.remove_prefix(next + 1);
      const std::string_view word = line.substr(0, line.find(' '));
      const size_t equals = word.find('=');
      size_t n = 0;
      Digest d;
      if (equals == std::string_view::npos || !number(word.substr(0, equals), n) || n >= channel.size() ||
          channel[n] == kUnknown || !parseDigest(word.substr(equals + 1), d))
        continue;
      now[channel[n]] = d;
    }
    out.put(row.middle(), now);
  }
}

}  // namespace lhw
