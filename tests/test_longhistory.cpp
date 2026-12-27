#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "LongHistory.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

// 2026-12-26 00:00 UTC, a round day.
constexpr int64_t kDay = 20813;
constexpr int64_t kMidnight = kDay * 24 * 60;
constexpr double kNow = double(kMidnight) * 60 + 3600;

std::string content(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

bool same(const Digest& d, double mean, double min, double max) {
  return std::fabs(d.mean - mean) < 1e-3 && std::fabs(d.min - min) < 1e-3 && std::fabs(d.max - max) < 1e-3;
}

}  // namespace

TEST(digests_in_time_order) {
  DigestHistory h(2, 4);
  CHECK(h.empty());
  CHECK_EQ(h.nearest(5), size_t(0));
  h.put(90, {Digest::of(1), {}});
  h.put(150, {Digest::of(2), Digest::of(20)});
  h.put(270, {Digest::of(4), {}});
  CHECK_EQ(h.size(), size_t(3));
  CHECK(!h.at(1, 0).valid());
  CHECK(same(h.at(1, 1), 20, 20, 20));
  CHECK(!h.at(1, 2).valid());
  CHECK(!h.at(7, 0).valid() && !h.at(0, 7).valid());
  // One that comes late goes to its place; one of the same time joins it.
  h.put(210, {Digest{3, 2, 9}, Digest::of(30)});
  CHECK_EQ(h.size(), size_t(4));
  CHECK_NEAR(h.time(2), 210, 1e-9);
  CHECK(same(h.at(0, 2), 3, 2, 9));
  CHECK(same(h.at(0, 3), 4, 4, 4));
  CHECK(same(h.at(1, 1), 20, 20, 20) && same(h.at(1, 2), 30, 30, 30) && !h.at(1, 3).valid());
  h.put(210, {Digest{5, 1, 6}, {}});
  CHECK_EQ(h.size(), size_t(4));
  CHECK(same(h.at(0, 2), 4, 1, 9));
  CHECK(same(h.at(1, 2), 30, 30, 30));
  CHECK_EQ(h.lowerBound(200), size_t(2));
  CHECK_EQ(h.nearest(179), size_t(1));
  CHECK_EQ(h.nearest(1e9), size_t(3));
  // Channels that come later have nothing so far.
  h.grow(3);
  h.put(330, {{}, {}, Digest::of(7)});
  CHECK(!h.at(2, 3).valid());
  CHECK(same(h.at(2, 4), 7, 7, 7));
}

TEST(digests_keep_the_last_rows) {
  DigestHistory h(1, 10);
  for (int i = 0; i < 100; i++) h.put(i * 60, {Digest::of(i)});
  CHECK(h.size() >= 10 && h.size() < 20);
  CHECK_NEAR(h.time(h.size() - 1), 99 * 60, 1e-9);
  for (size_t i = 0; i < h.size(); i++) CHECK_NEAR(h.at(0, i).mean * 60, h.time(i), 1e-3);
}

TEST(digests_thin_out_and_keep_every_peak) {
  DigestHistory h(2, 8, DigestHistory::Full::Thin);
  h.setStep(5);
  for (int i = 0; i < 1000; i++) h.put(i * 5, {Digest::of(i == 777 ? 500 : 10), i < 3 ? Digest::of(i) : Digest{}});
  CHECK(h.size() <= 8);
  CHECK_NEAR(h.step(), 5 * 128, 1e-9);
  CHECK_NEAR(h.time(0), 0, 1e-9);
  double lo = 0, hi = 0;
  CHECK(rangeOf(h, 0, 0, 5000, lo, hi));
  CHECK_NEAR(lo, 10, 1e-6);
  CHECK_NEAR(hi, 500, 1e-6);
  // The mean is that of all of them: 128 rows with the one of 500.
  const size_t peak = h.nearest(777 * 5 - 300);
  CHECK_NEAR(h.at(0, peak).max, 500, 1e-6);
  CHECK_NEAR(h.at(0, peak).mean, 10 + 490 / 128.0, 1e-3);
  // Values for a part of the time only: about the mean, all of the range.
  CHECK_NEAR(h.at(1, 0).min, 0, 1e-6);
  CHECK_NEAR(h.at(1, 0).max, 2, 1e-6);
  CHECK(!h.at(1, 1).valid());
}

TEST(digest_columns) {
  DigestHistory h(1);
  for (int i = 0; i < 6; i++) h.put(i * 60 + 30, {Digest{float(i), float(i) - 1, float(i) + 1}});
  h.put(400, {{}});
  const auto b = bucketize(h, 0, 0, 480, 4);
  CHECK_EQ(b.size(), size_t(4));
  CHECK_NEAR(b[0].min, -1, 1e-6);
  CHECK_NEAR(b[0].mean, 0.5, 1e-6);
  CHECK_NEAR(b[0].max, 2, 1e-6);
  CHECK_NEAR(b[2].mean, 4.5, 1e-6);
  CHECK(std::isnan(b[3].min) && std::isnan(b[3].mean));
  // The last row, on the right edge, is drawn: a recording ends there. Not
  // where there are samples from then on.
  CHECK_NEAR(bucketize(h, 0, 270, 330, 30)[29].mean, 5, 1e-6);
  CHECK(std::isnan(bucketize(h, 0, 270, 330, 30, 330)[29].mean));
  CHECK(bucketize(h, 0, 5, 5, 4).size() == 4);
  CHECK(bucketize(h, 0, 0, 5, 0).empty());
  // The newest rows left to the samples.
  const auto old = bucketize(h, 0, 0, 480, 4, 90);
  CHECK_NEAR(old[0].mean, 0, 1e-6);
  CHECK(std::isnan(old[1].mean));
  double lo = 0, hi = 0;
  CHECK(!rangeOf(h, 0, 390, 480, lo, hi));
  CHECK(!rangeOf(h, 9, 0, 480, lo, hi));
}

TEST(minutes_from_samples) {
  MinuteMeter m;
  CHECK(!m.finish().has_value());
  const double start = 1000 * 60;
  for (int s = 0; s < 60; s++) CHECK(!m.push(start + s, {double(s), Digest::kNone, s == 30 ? 5.0 : Digest::kNone}));
  auto row = m.push(start + 60, {100, 1});
  CHECK(row.has_value());
  CHECK_EQ(row->minute, int64_t(1000));
  CHECK_NEAR(row->middle(), start + 30, 1e-9);
  CHECK(same(row->values[0], 29.5, 0, 59));
  CHECK(!row->values[1].valid());
  CHECK(same(row->values[2], 5, 5, 5));
  // Asleep for hours: the minute before ends there, and nothing is made up.
  row = m.push(start + 7200, {50, 2});
  CHECK_EQ(row->minute, int64_t(1001));
  CHECK(same(row->values[0], 100, 100, 100));
  CHECK(!row->values[2].valid());
  row = m.finish();
  CHECK_EQ(row->minute, int64_t(1120));
  CHECK(!m.finish().has_value());
}

TEST(minute_files_there_and_back) {
  test::FakeRoot r;
  const std::string folder = r.root() + "/history/some machine";
  const std::vector<std::string> ids{"cpu:load", "nct6798/temp1", "net:wlan0:rx"};
  std::string error;
  {
    MinuteFiles files(folder, 7);
    // Around midnight: two days, two files.
    std::vector<MinuteRow> rows;
    for (int i = -3; i < 3; i++)
      rows.push_back({kMidnight + i,
                      {Digest{float(10 + i), 1, 99.75f}, Digest::of(45.123), i < 1 ? Digest{} : Digest::of(1234567)}});
    CHECK(files.append(ids, rows, &error));
    CHECK(files.append(ids, {{kMidnight + 3, {{}, Digest::of(45.123), Digest::of(1234567)}}}, &error));
  }
  CHECK(std::filesystem::status(folder).permissions() == std::filesystem::perms::owner_all);
  CHECK_EQ(MinuteFiles::list(folder).size(), size_t(2));
  CHECK_EQ(MinuteFiles::list(folder)[1], std::string("readings-2026-12-26.txt"));
  const std::string today = folder + "/readings-2026-12-26.txt";
  // Only what changes is written.
  CHECK_EQ(content(today), std::string("lhwmon readings 1\nrun\nchannel 0 cpu:load\nchannel 1 nct6798/temp1\n"
                                       "29970720 0=10,1,99.75 1=45.12\nchannel 2 net:wlan0:rx\n"
                                       "29970721 0=11,1,99.75 2=1.235e+06\n29970722 0=12,1,99.75\n29970723 0=-\n"));

  DigestHistory h(3);
  MinuteFiles::read(folder, ids, 0, kNow, h);
  CHECK_EQ(h.size(), size_t(7));
  CHECK_NEAR(h.time(0), double(kMidnight - 3) * 60 + 30, 1e-6);
  CHECK(same(h.at(0, 0), 7, 1, 99.75));
  CHECK(!h.at(2, 3).valid());
  CHECK(h.at(2, 6).valid());
  CHECK_NEAR(h.at(2, 6).mean / 1234567.0, 1, 1e-3);
  CHECK_NEAR(h.at(1, 6).mean, 45.12, 1e-3);
  CHECK(!h.at(0, 6).valid());
  // Today alone; a computer with other channels, in another order.
  DigestHistory less(2);
  MinuteFiles::read(folder, {"gone", "cpu:load"}, double(kMidnight) * 60 + 5, kNow, less);
  CHECK_EQ(less.size(), size_t(4));
  CHECK(!less.at(0, 0).valid());
  CHECK(same(less.at(1, 0), 10, 1, 99.75));
}

TEST(minute_files_after_a_crash) {
  test::FakeRoot r;
  const std::string folder = r.root() + "/history", today = folder + "/readings-2026-12-26.txt";
  const std::vector<std::string> ids{"a", "b"};
  std::string error;
  MinuteFiles first(folder, 7);
  CHECK(first.append(ids, {{kMidnight, {Digest::of(1), Digest::of(2)}}, {kMidnight + 1, {Digest::of(3), {}}}}, &error));
  // The last line was cut short; then lhwmon starts again.
  const std::string whole = content(today);
  std::ofstream(today, std::ios::binary | std::ios::trunc) << whole.substr(0, whole.size() - 5);
  MinuteFiles second(folder, 7);
  CHECK(second.append(ids, {{kMidnight + 5, {Digest::of(7), Digest::of(8)}}}, &error));
  // The one of before writes on (two copies at once): its lines still say
  // everything that they need.
  CHECK(first.append(ids, {{kMidnight + 6, {Digest::of(3), Digest::of(9)}}}, &error));
  DigestHistory h(2);
  MinuteFiles::read(folder, ids, 0, kNow, h);
  CHECK_EQ(h.size(), size_t(3));
  CHECK(same(h.at(0, 0), 1, 1, 1) && same(h.at(1, 0), 2, 2, 2));
  CHECK(same(h.at(0, 1), 7, 7, 7) && same(h.at(1, 1), 8, 8, 8));
  CHECK(same(h.at(0, 2), 3, 3, 3) && same(h.at(1, 2), 9, 9, 9));

  // The folder emptied while lhwmon runs: from there on it is whole again.
  std::filesystem::remove_all(folder);
  CHECK(first.append(ids, {{kMidnight + 7, {Digest::of(3), Digest::of(9)}}}, &error));
  DigestHistory again(2);
  MinuteFiles::read(folder, ids, 0, kNow, again);
  CHECK_EQ(again.size(), size_t(1));
  CHECK(same(again.at(0, 0), 3, 3, 3) && same(again.at(1, 0), 9, 9, 9));

  // Nowhere to write: it says so, and goes on when there is.
  std::filesystem::remove_all(folder);
  std::ofstream(folder) << "a file";
  CHECK(!first.append(ids, {{kMidnight + 8, {Digest::of(3), Digest::of(9)}}}, &error));
  CHECK(!error.empty());
  std::filesystem::remove(folder);
  CHECK(first.append(ids, {{kMidnight + 9, {Digest::of(3), Digest::of(9)}}}, &error));
  DigestHistory last(2);
  MinuteFiles::read(folder, ids, 0, kNow, last);
  CHECK(same(last.at(1, 0), 9, 9, 9));
}

TEST(minute_files_older_than_a_week_go) {
  test::FakeRoot r;
  const std::string folder = r.root() + "/history";
  for (int back : {1, 6, 7, 8, 30}) r.put("/history/" + MinuteFiles::nameOf(kDay - back), "lhwmon readings 1");
  for (const char* other : {"notes.txt", "readings-2020-01-01.txt.bak", "readings-2020-13-01.txt",
                            "readings-2021-02-31.txt", "my readings-2020-01-01.txt", "readings-1-1-1.txt"})
    r.put(std::string("/history/") + other, "mine");
  std::string error;
  MinuteFiles files(folder, 7);
  CHECK(files.append({"a"}, {{kMidnight, {Digest::of(1)}}}, &error));
  const auto left = MinuteFiles::list(folder);
  CHECK_EQ(left.size(), size_t(4));
  CHECK_EQ(left[0], MinuteFiles::nameOf(kDay - 7));
  // Nobody else's.
  CHECK_EQ(std::distance(std::filesystem::directory_iterator(folder), std::filesystem::directory_iterator()), 10);
  CHECK_EQ(MinuteFiles::nameOf(0), std::string("readings-1970-01-01.txt"));
  CHECK_EQ(MinuteFiles::dayOf("readings-2024-02-29.txt"), int64_t(19782));
  CHECK_EQ(MinuteFiles::nameOf(19782), std::string("readings-2024-02-29.txt"));
}

TEST(minute_files_with_a_wrong_clock) {
  test::FakeRoot r;
  const std::string folder = r.root() + "/history";
  const auto write = [&folder](int64_t day) {
    std::string error;
    MinuteFiles files(folder, 7);
    CHECK(files.append({"a"}, {{day * 24 * 60 + 5, {Digest::of(1)}}}, &error));
  };
  const auto there = [&folder](int64_t day) {
    const auto names = MinuteFiles::list(folder);
    return std::find(names.begin(), names.end(), MinuteFiles::nameOf(day)) != names.end();
  };
  for (int back = 7; back >= 0; back--) write(kDay - back);
  CHECK_EQ(MinuteFiles::list(folder).size(), size_t(8));
  // Started for a while in 2000, then in 2040: nothing of the week goes.
  const int64_t past = MinuteFiles::dayOf("readings-2000-01-01.txt"),
                future = MinuteFiles::dayOf("readings-2040-01-01.txt");
  write(past);
  write(past);
  write(future);
  CHECK_EQ(MinuteFiles::list(folder).size(), size_t(10));
  // What is still to come is not read.
  DigestHistory h(1);
  MinuteFiles::read(folder, {"a"}, double(kDay - 7) * 86400, kNow, h);
  CHECK_EQ(h.size(), size_t(8));
  // With the right time again, the two wrong days go like the old ones.
  write(kDay + 1);
  CHECK_EQ(MinuteFiles::list(folder).size(), size_t(8));
  CHECK(!there(past) && !there(future) && !there(kDay - 7) && there(kDay - 6) && there(kDay + 1));
  // Off for a month: the old ones go on the second day.
  write(kDay + 30);
  CHECK(there(kDay));
  write(kDay + 31);
  CHECK_EQ(MinuteFiles::list(folder).size(), size_t(2));
}

TEST(minute_files_that_make_no_sense) {
  DigestHistory h(2);
  parseMinutes("", {"a", "b"}, h);
  parseMinutes("10 0=1\n", {"a", "b"}, h);  // a channel nobody named
  CHECK_EQ(h.size(), size_t(1));
  CHECK(!h.at(0, 0).valid());
  parseMinutes(
      "run\nchannel 0 a\nchannel 1\nchannel x b\nchannel 99999999999 b\nchannel -1 b\nchannel 1 b\n"
      "20 0=1,2 1=5,4,6 0=x 1= =3 7=1 0\n21 0=nan 1=inf\n22 0=1,2,3,4\n-5 0=1\n99999999999999999999 0=1\nx\n"
      "23 0=3,9,1\n24 0=4",
      {"a", "b"}, h);
  CHECK_EQ(h.size(), size_t(5));  // 10, 20..23: the last line is cut short
  CHECK(!h.at(0, 1).valid());
  CHECK(same(h.at(1, 1), 5, 4, 6));
  CHECK(same(h.at(1, 3), 5, 4, 6));
  // The mean is never outside its range.
  CHECK(same(h.at(0, 4), 3, 3, 3));
}
