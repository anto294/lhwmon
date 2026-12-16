#include <clocale>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "SensorLog.h"
#include "TestSupport.h"

using lhw::LogColumn;
using lhw::LogFormat;
using lhw::LogOptions;
using lhw::SensorLog;

namespace {

// 2026-12-08 23:59:58 UTC.
constexpr double kT0 = 1796774398;

// Runs the test body in UTC (and puts the old zone back).
class Utc {
 public:
  Utc() {
    if (const char* tz = std::getenv("TZ")) old_ = tz, had_ = true;
    setenv("TZ", "UTC", 1);
    tzset();
  }
  ~Utc() {
    if (had_)
      setenv("TZ", old_.c_str(), 1);
    else
      unsetenv("TZ");
    tzset();
  }

 private:
  std::string old_;
  bool had_ = false;
};

std::string slurp(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream os;
  os << in.rdbuf();
  return os.str();
}

std::vector<LogColumn> columns() {
  LogColumn temp{"chip/temp1", "CPU · Tctl [°F]", "Tctl", "°F", 1.8, 32, 1};
  LogColumn fan{"chip/fan1", "Board · Fan, \"rear\" [RPM]", "Fan, \"rear\"", "RPM", 1, 0, 0};
  return {temp, fan};
}

}  // namespace

TEST(sensorlog_names_and_times) {
  Utc utc;
  CHECK_EQ(lhw::isoLocalTime(kT0 + 0.25), std::string("2026-12-08T23:59:58.250+00:00"));
  CHECK_EQ(lhw::isoLocalTime(kT0 + 0.9996), std::string("2026-12-08T23:59:59.000+00:00"));  // rounds up
  CHECK_EQ(lhw::logFileName("lhwmon", kT0, LogFormat::Csv), std::string("lhwmon-2026-12-08_23-59-58.csv"));
  CHECK_EQ(lhw::logFileName("x", kT0, LogFormat::JsonLines), std::string("x-2026-12-08_23-59-58.jsonl"));
  setenv("TZ", "CET-1", 1);
  tzset();
  CHECK_EQ(lhw::isoLocalTime(kT0), std::string("2026-12-09T00:59:58.000+01:00"));

  test::FakeRoot root;
  for (const char* name :
       {"lhwmon-2026-12-08_10-00-00-10.csv", "lhwmon-2026-12-08_10-00-00.csv", "lhwmon-2026-12-08_10-00-00-2.csv",
        "lhwmon-2026-12-07_23-00-00.csv", "lhwmon-2026-12-07_23-00-00.jsonl", "lhwmon-notes.csv",
        "other-2026-12-07_23-00-00.csv", "lhwmon-2026-12-07_23-00-00-x.csv",
        "lhwmon-2026-12-07_23-00-00-99999999999999999999999.csv"})
    root.put(std::string("/") + name, "");
  const auto files = lhw::logFiles(root.root(), "lhwmon", LogFormat::Csv);
  CHECK_EQ(files.size(), size_t(4));
  CHECK_EQ(std::filesystem::path(files[0]).filename().string(), std::string("lhwmon-2026-12-07_23-00-00.csv"));
  CHECK_EQ(std::filesystem::path(files[1]).filename().string(), std::string("lhwmon-2026-12-08_10-00-00.csv"));
  CHECK_EQ(std::filesystem::path(files[3]).filename().string(), std::string("lhwmon-2026-12-08_10-00-00-10.csv"));
}

TEST(sensorlog_csv_session) {
  Utc utc;
  // Qt sets the user's locale: numbers must keep their dot anyway.
  const char* old = std::setlocale(LC_NUMERIC, nullptr);
  const std::string saved = old ? old : "C";
  std::setlocale(LC_NUMERIC, "it_IT.UTF-8");

  test::FakeRoot root;
  LogOptions o;
  o.directory = root.root() + "/logs";  // created on start
  SensorLog log(o, columns());
  CHECK(log.start(kT0, "idle"));
  CHECK(log.running());
  CHECK(log.sample(kT0 + 1, {50.0, 1200.4}));
  CHECK(log.sample(kT0 + 1.5, {std::nan("")}));  // short row: gaps
  CHECK(log.marker(kT0 + 1.5, "game, \"on\""));
  log.stop(kT0 + 1.75);
  CHECK(!log.running());
  CHECK_EQ(log.samples(), uint64_t(2));
  CHECK_EQ(log.filesOpened(), 1);
  const std::string text = slurp(log.path());
  CHECK_EQ(text, std::string("time,event,CPU · Tctl [°F],\"Board · Fan, \"\"rear\"\" [RPM]\"\n"
                             "2026-12-08T23:59:58.000+00:00,start: idle,,\n"
                             "2026-12-08T23:59:59.000+00:00,,122.0,1200\n"
                             "2026-12-08T23:59:59.500+00:00,,,\n"
                             "2026-12-08T23:59:59.500+00:00,\"marker: game, \"\"on\"\"\",,\n"
                             "2026-12-08T23:59:59.750+00:00,end,,\n"));
  CHECK_EQ(log.fileBytes(), uint64_t(text.size()));
  CHECK(!log.sample(kT0 + 2, {1, 2}));  // stopped

  // A second session in the same second gets its own file.
  CHECK(log.start(kT0));
  CHECK(log.path().find("-2.csv") != std::string::npos);
  std::setlocale(LC_NUMERIC, saved.c_str());
}

TEST(sensorlog_json_lines) {
  Utc utc;
  test::FakeRoot root;
  LogOptions o;
  o.directory = root.root();
  o.format = LogFormat::JsonLines;
  SensorLog log(o, columns());
  CHECK(log.start(kT0));
  CHECK(log.sample(kT0 + 1, {-0.01, std::nan("")}));
  CHECK(log.marker(kT0 + 1, "a\\b\n"));
  log.stop(kT0 + 2);
  CHECK_EQ(slurp(log.path()),
           std::string("{\"time\":\"2026-12-08T23:59:58.000+00:00\",\"event\":\"start\",\"columns\":["
                       "{\"id\":\"chip/temp1\",\"name\":\"Tctl\",\"unit\":\"°F\"},"
                       "{\"id\":\"chip/fan1\",\"name\":\"Fan, \\\"rear\\\"\",\"unit\":\"RPM\"}]}\n"
                       "{\"time\":\"2026-12-08T23:59:59.000+00:00\",\"values\":{\"chip/temp1\":32.0,"
                       "\"chip/fan1\":null}}\n"
                       "{\"time\":\"2026-12-08T23:59:59.000+00:00\",\"event\":\"marker\",\"text\":\"a\\\\b\\n\"}\n"
                       "{\"time\":\"2026-12-09T00:00:00.000+00:00\",\"event\":\"end\"}\n"));
}

TEST(sensorlog_rotation_and_pruning) {
  Utc utc;
  test::FakeRoot root;
  root.put("/lhwmon-2026-01-01_00-00-00.csv", "old");
  root.put("/lhwmon-2026-01-02_00-00-00.csv", "old");
  root.put("/notes.csv", "mine");
  LogOptions o;
  o.directory = root.root();
  o.daily = true;
  o.keepFiles = 2;
  SensorLog log(o, columns());
  CHECK(log.start(kT0));
  // Starting pruned to two files: the new one and the newest old one.
  auto files = lhw::logFiles(root.root(), "lhwmon", LogFormat::Csv);
  CHECK_EQ(files.size(), size_t(2));
  CHECK(std::filesystem::exists(root.root() + "/lhwmon-2026-01-02_00-00-00.csv"));
  CHECK(std::filesystem::exists(root.root() + "/notes.csv"));
  const std::string first = log.path();
  CHECK(log.sample(kT0 + 1, {40, 900}));
  CHECK_EQ(log.path(), first);
  CHECK(log.sample(kT0 + 3, {41, 910}));  // past midnight: new file
  CHECK(log.path() != first);
  CHECK_EQ(log.filesOpened(), 2);
  CHECK_EQ(log.samples(), uint64_t(2));
  CHECK(slurp(log.path()).find("2026-12-09T00:00:01.000+00:00,continued,,\n") != std::string::npos);
  files = lhw::logFiles(root.root(), "lhwmon", LogFormat::Csv);
  CHECK_EQ(files.size(), size_t(2));
  CHECK_EQ(files[0], first);
  log.stop(kT0 + 4);

  // By size: every sample past the limit opens a new file.
  test::FakeRoot sized;
  o.directory = sized.root();
  o.daily = false;
  o.keepFiles = 0;
  o.maxBytes = 100;
  SensorLog small(o, columns());
  CHECK(small.start(kT0));
  for (int i = 1; i <= 4; i++) CHECK(small.sample(kT0 + 2 * i, {40, 900}));
  CHECK(small.filesOpened() > 1);
  CHECK_EQ(lhw::logFiles(sized.root(), "lhwmon", LogFormat::Csv).size(), size_t(small.filesOpened()));
  small.stop(kT0 + 10);
}

TEST(sensorlog_errors) {
  test::FakeRoot root;
  root.put("/file", "not a folder");
  LogOptions o;
  o.directory = root.root() + "/file/logs";
  SensorLog log(o, columns());
  CHECK(!log.start(kT0));
  CHECK(!log.running());
  CHECK(!log.error().empty());
  CHECK(!log.marker(kT0, "x"));
}
