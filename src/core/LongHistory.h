#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "History.h"

namespace lhw {

// The history past the last hour: not every sample, but what each channel
// did in every minute, kept in files so that it outlives the app.

// What a channel did over a stretch of time; NaN when it had no value.
struct Digest {
  static constexpr float kNone = std::numeric_limits<float>::quiet_NaN();
  float mean = kNone, min = kNone, max = kNone;

  static Digest of(double value);
  bool valid() const { return mean == mean; }
};

// The digests of many channels, a row for each stretch of time, oldest first.
// Channels that never had a value take no room.
class DigestHistory {
 public:
  enum class Full {
    DropOldest,  // the last `capacity` rows
    Thin,        // everything, each row covering twice the time as often as it takes
  };
  explicit DigestHistory(size_t channels = 0, size_t capacity = 7 * 24 * 60, Full full = Full::DropOldest);

  // `values` has one entry per channel, missing ones count as none. Rows come
  // in time order; one that does not goes to its place, and joins the one of
  // the same time where there is one.
  void put(double time, const std::vector<Digest>& values);
  // Makes room for channels that came later.
  void grow(size_t channels);
  // Seconds from a row to the next while nothing is missing.
  void setStep(double seconds) { step_ = seconds; }
  double step() const { return step_ * static_cast<double>(perRow_); }

  size_t channels() const { return columns_.size(); }
  size_t size() const { return times_.size(); }
  bool empty() const { return times_.empty(); }
  double time(size_t i) const;
  Digest at(size_t channel, size_t i) const;
  // First row with time >= t (size() when none).
  size_t lowerBound(double t) const;
  // The row nearest to t, or size() when empty.
  size_t nearest(double t) const;

 private:
  void thin();

  size_t capacity_;
  Full full_;
  std::vector<double> times_;
  std::vector<std::vector<Digest>> columns_;  // shorter than times_: nothing since
  double step_ = 60;
  size_t perRow_ = 1, inLast_ = 0;  // rows put in each row, and in the last one so far
};

// As those of History.h; only rows from before `until`.
std::vector<Bucket> bucketize(const DigestHistory& h, size_t channel, double t0, double t1, size_t n,
                              double until = std::numeric_limits<double>::infinity());
bool rangeOf(const DigestHistory& h, size_t channel, double t0, double t1, double& lo, double& hi);

// A minute (since the epoch) of every channel.
struct MinuteRow {
  int64_t minute = 0;
  std::vector<Digest> values;
  // Where it stands on a chart.
  double middle() const { return static_cast<double>(minute) * 60 + 30; }
};

// Turns samples into minutes.
class MinuteMeter {
 public:
  // Takes a sample, and gives the minute before it once that is over.
  std::optional<MinuteRow> push(double time, const std::vector<double>& values);
  // The minute under way as far as it went, for when the app closes.
  std::optional<MinuteRow> finish();

 private:
  struct Sum {
    double total = 0, min = 0, max = 0;
    unsigned count = 0;
  };
  int64_t minute_ = 0;
  std::vector<Sum> sums_;
  bool any_ = false;
};

// The files: a folder with one per day (UTC), plain text. After a line that
// starts a run of the app come the names of its channels, then a line for each
// minute with the channels that did something else than in the minute before:
//
//   lhwmon readings 1
//   run
//   channel 0 cpu:load
//   29969754 0=12.3,1,99.8 4=45     (mean, lowest, highest; one number: all the same)
//   29969755 0=10.1,2,31 4=-        (-: no value any more)
//
// A line cut short by a crash or a full disk costs that line alone: what is
// written next makes it end in "~".
class MinuteFiles {
 public:
  // Files from more than `days` days before the one written are deleted, and
  // those of days to come; but only once there is another day close to it. A
  // clock that is wrong for a while (a flat battery on the board) makes every
  // other day look too old, or not here yet.
  MinuteFiles(std::string folder, int days);
  // Adds rows, in time order, of the channels named `ids` (only ever longer
  // from one call to the next). False, and `error`, when they cannot be written.
  bool append(const std::vector<std::string>& ids, const std::vector<MinuteRow>& rows, std::string* error);

  // What the files hold from the day of `from` to that of `to` (seconds), for
  // the channels named `ids`; others are left out.
  static void read(const std::string& folder, const std::vector<std::string>& ids, double from, double to,
                   DigestHistory& out);
  // The day files there, oldest first, and the day a name stands for (days
  // since the epoch; -1: not one of them).
  static std::vector<std::string> list(const std::string& folder);
  static int64_t dayOf(const std::string& name);
  static std::string nameOf(int64_t day);

 private:
  bool open(int64_t day, std::string* error);

  std::string folder_;
  int days_;
  int64_t day_ = -1;
  uint64_t size_ = 0;              // of the file after the last write: another's changes start a new run
  std::vector<std::string> last_;  // what was written last for each channel, "" nothing yet
};

// Reads one such file into `out`; anything it cannot make sense of is skipped.
void parseMinutes(const std::string& text, const std::vector<std::string>& ids, DigestHistory& out);

}  // namespace lhw
