#include <QCheckBox>
#include <QDateTime>
#include <QFile>
#include <QLabel>
#include <QPushButton>
#include <QToolButton>
#include <cmath>

#include "AppControl.h"
#include "Channels.h"
#include "Format.h"
#include "GraphsPage.h"
#include "HistoryKeeper.h"
#include "Recording.h"
#include "SensorLog.h"
#include "SensorPrefs.h"
#include "SystemProfile.h"
#include "UiTestSupport.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }

// A computer whose readings are given one by one: the processor's load, and
// its temperature through hwmon.
struct Readings {
  test::Machine machine;
  SystemProfile profile;
  SensorPrefs prefs{QStringLiteral("test")};
  ChannelCatalog catalog{profile, machine.chips, &prefs};
  double now = 0;

  void read(double time, double load) {
    now = time;
    Snapshot s = machine.snapshot();
    s.msecsSinceEpoch = std::llround(time * 1000);
    s.cpuTotal = load;
    catalog.update(s);
  }
  size_t load() const { return static_cast<size_t>(catalog.indexOf(QStringLiteral("cpu:load"))); }
};

// Minutes of `keeper` with a reading every 20 s, whose load is the minute's
// number, 90 once in each.
void run(Readings& r, HistoryKeeper& keeper, double from, int minutes) {
  for (int m = 0; m < minutes; m++)
    for (int k = 0; k < 3; k++) {
      r.read(from + m * 60 + k * 20, k == 1 ? 90 : m % 50);
      keeper.onSnapshot();
    }
}

constexpr double kNoon = 1798286400;  // 2026-12-26 12:00 UTC

QToolButton* button(const QWidget& page, const QString& text) {
  for (auto* b : page.findChildren<QToolButton*>())
    if (b->text() == text) return b;
  throw test::Failure{"no button " + text.toStdString()};
}

}  // namespace

TEST(history_of_the_graphs_outlives_the_app) {
  const QString folder = HistoryKeeper::folderFor(QStringLiteral("some machine"));
  CHECK(folder.endsWith(QStringLiteral("/history/some machine")));
  Readings r;
  {
    HistoryKeeper keeper(&r.catalog, folder);
    run(r, keeper, kNoon, 25);
    // Written ten at a time, and the rest at the end.
    CHECK_EQ(lhw::MinuteFiles::list(folder.toStdString()).size(), size_t(1));
    CHECK_EQ(keeper.digests().size(), size_t(24));
  }
  // The next day: today first, the day before once somebody looks.
  HistoryKeeper keeper(&r.catalog, folder);
  run(r, keeper, kNoon + 86400, 3);
  CHECK_EQ(keeper.digests().size(), size_t(2));
  CHECK_NEAR(keeper.oldestFile(), kNoon - 43200, 1e-6);
  int loaded = 0;
  QObject::connect(&keeper, &HistoryKeeper::loaded, &keeper, [&loaded] { loaded++; });
  keeper.need(kNoon + 86400 - 60);
  CHECK(test::waitFor([&loaded] { return loaded == 1; }));
  CHECK_EQ(keeper.digests().size(), size_t(2));
  keeper.need(kNoon + 86400 - 120);  // the same day: it is there already
  keeper.need(kNoon);
  keeper.need(kNoon - 86400 * 6);  // asked for while the other is being read
  CHECK(test::waitFor([&loaded] { return loaded == 3; }));
  const lhw::DigestHistory& d = keeper.digests();
  CHECK_EQ(d.size(), size_t(27));
  CHECK_NEAR(d.time(0), kNoon + 30, 1e-6);
  const lhw::Digest minute = d.at(r.load(), 7);
  CHECK_NEAR(minute.min, 7, 1e-3);
  CHECK_NEAR(minute.max, 90, 1e-3);
  CHECK_NEAR(minute.mean, (7 + 90 + 7) / 3.0, 0.01);
  CHECK_NEAR(d.time(25), kNoon + 86400 + 30, 1e-6);
  // Life goes on.
  run(r, keeper, kNoon + 86400 + 180, 2);
  CHECK_EQ(d.size(), size_t(29));
}

TEST(history_of_the_graphs_can_be_turned_off) {
  const QString folder = HistoryKeeper::folderFor(QStringLiteral("some machine"));
  Readings r;
  {
    HistoryKeeper keeper(&r.catalog, folder);
    run(r, keeper, kNoon - 86400, 12);
  }
  HistoryKeeper keeper(&r.catalog, folder);
  run(r, keeper, kNoon, 12);
  keeper.need(kNoon - 86400);
  CHECK(test::waitFor([&keeper] { return keeper.digests().size() == 23; }));
  CHECK(app::resetPaths({}).contains(app::historyFolder()));
  keeper.setKeeping(false);
  CHECK(!HistoryKeeper::keeping());
  CHECK(!QFile::exists(app::historyFolder()));
  CHECK(!app::resetPaths({}).contains(app::historyFolder()));
  // What this run has read stays, as it always did.
  CHECK_EQ(keeper.digests().size(), size_t(11));
  run(r, keeper, kNoon + 720, 12);
  CHECK_EQ(keeper.digests().size(), size_t(23));
  CHECK(!QFile::exists(app::historyFolder()));
  // On again: from now on, and nothing is lost of what is in memory.
  keeper.setKeeping(true);
  run(r, keeper, kNoon + 1440, 12);
  CHECK(QFile::exists(folder));
  int loaded = 0;
  QObject::connect(&keeper, &HistoryKeeper::loaded, &keeper, [&loaded] { loaded++; });
  keeper.need(kNoon - 86400 * 2);
  CHECK(test::waitFor([&loaded] { return loaded == 1; }));
  CHECK_EQ(keeper.digests().size(), size_t(35));
  keeper.setKeeping(false);
}

TEST(history_of_the_graphs_only_looked_at) {
  const QString folder = HistoryKeeper::folderFor(QStringLiteral("some machine"));
  Readings r;
  {
    HistoryKeeper none(&r.catalog, folder, HistoryKeeper::Files::None);
    run(r, none, kNoon, 30);
    CHECK_EQ(none.digests().size(), size_t(29));
    none.need(0);
  }
  CHECK(!QFile::exists(app::historyFolder()));
  {
    HistoryKeeper keeper(&r.catalog, folder);
    run(r, keeper, kNoon, 10);
  }
  const auto bytes = lhw::diskUsage(folder.toStdString());
  {
    HistoryKeeper reader(&r.catalog, folder, HistoryKeeper::Files::Read);
    run(r, reader, kNoon + 600, 20);
    reader.need(kNoon);
    CHECK(test::waitFor([&reader] { return reader.digests().size() == 29; }));
  }
  CHECK_EQ(lhw::diskUsage(folder.toStdString()), bytes);
}

// Started with the clock of a computer whose battery is flat, which is set
// right a minute later.
TEST(history_of_the_graphs_once_the_clock_is_right) {
  const QString folder = HistoryKeeper::folderFor(QStringLiteral("graphs"));
  Readings r;
  {
    HistoryKeeper keeper(&r.catalog, folder);
    run(r, keeper, kNoon - 86400, 30);
  }
  HistoryKeeper keeper(&r.catalog, folder);
  GraphsPage page(&r.catalog, &r.prefs, QStringLiteral("test"), &keeper);
  page.resize(900, 600);
  page.show();
  button(page, QStringLiteral("1 week"))->click();
  const auto read = [&](double time) {
    r.read(time, 50);
    keeper.onSnapshot();
    page.onSnapshot();
  };
  for (int i = 0; i < 70; i++) read(946728000 + i);  // 2000
  test::waitFor([] { return false; }, 100);
  CHECK(keeper.digests().size() <= 1);
  for (int i = 0; i < 5; i++) read(kNoon + i);
  CHECK(test::waitFor([&keeper] { return keeper.digests().size() >= 30; }));
  const auto* chart = page.findChildren<GraphChart*>().front();
  CHECK_NEAR(chart->t1(), kNoon + 4, 1e-6);
  CHECK(!page.grab().isNull());
  // Turned off, what stays is from when the clock was right.
  keeper.setKeeping(false);
  CHECK_EQ(keeper.digests().size(), size_t(0));
}

TEST(graphs_go_back_a_week) {
  const QString folder = HistoryKeeper::folderFor(QStringLiteral("graphs"));
  Readings r;
  {
    HistoryKeeper keeper(&r.catalog, folder);
    run(r, keeper, kNoon - 86400 * 3, 30);
  }
  HistoryKeeper keeper(&r.catalog, folder);
  GraphsPage page(&r.catalog, &r.prefs, QStringLiteral("test"), &keeper);
  page.resize(900, 600);
  page.show();
  for (int i = 0; i < 30; i++) {
    r.read(kNoon + i, 50);
    keeper.onSnapshot();
    page.onSnapshot();
  }
  auto* chart = page.findChildren<GraphChart*>().front();
  CHECK_NEAR(chart->t1() - chart->t0(), 300, 1e-6);
  CHECK(!chart->coarse());
  CHECK(!page.grab().isNull());
  button(page, QStringLiteral("1 week"))->click();
  CHECK_NEAR(chart->t1() - chart->t0(), 7 * 86400, 1e-6);
  CHECK(chart->coarse());
  CHECK(test::waitFor([&keeper] { return keeper.digests().size() >= 30; }));
  CHECK(!page.grab().isNull());

  // Back in time as far as there is something, and no further.
  emit chart->panRequested(-86400 * 2.0);
  CHECK_NEAR(chart->t1(), kNoon + 29 - 86400 * 2, 1e-3);
  emit chart->panRequested(-86400 * 30.0);
  CHECK(chart->t1() > kNoon - 86400 * 4 && chart->t1() < kNoon - 86400 * 3 + 60);
  CHECK(!page.grab().isNull());
  emit chart->liveRequested();
  CHECK_NEAR(chart->t1(), kNoon + 29, 1e-6);
  // Not past a week.
  for (int i = 0; i < 20; i++) emit chart->zoomRequested(1.25, chart->t1());
  CHECK_NEAR(chart->t1() - chart->t0(), 7 * 86400, 1e-6);
  // The span is there again next time.
  button(page, QStringLiteral("6 hours"))->click();
  const GraphsPage again(&r.catalog, &r.prefs, QStringLiteral("test"), &keeper);
  auto* other = again.findChildren<GraphChart*>().front();
  CHECK_NEAR(other->t1() - other->t0(), 6 * 3600, 1e-6);
  HistoryKeeper(&r.catalog, folder).setKeeping(false);
}

namespace {

std::vector<lhw::LogColumn> columns(const QString& unit, double scale, double offset) {
  return {{"cpu:load", "Processor · Load [%]", "Processor · Load", "%", 1, 0, 1},
          {"k10temp/temp1", "AMD CPU · \"Tctl\", die [" + unit.toStdString() + "]", "AMD CPU · \"Tctl\", die",
           unit.toStdString(), scale, offset, 1},
          {"fan", "Fan 1 [RPM]", "Fan 1", "RPM", 1, 0, 0}};
}

// A recording of `rows` readings, one every five seconds, with a marker.
QString record(const test::FakeRoot& r, lhw::LogFormat format, double start, int rows, bool fahrenheit = false) {
  lhw::LogOptions o;
  o.directory = r.root() + "/logs";
  o.format = format;
  lhw::SensorLog log(o, fahrenheit ? columns(QStringLiteral("°F"), 1.8, 32) : columns(QStringLiteral("°C"), 1, 0));
  CHECK(log.start(start));
  for (int i = 0; i < rows; i++) {
    CHECK(log.sample(start + i * 5, {double(i % 100), 40 + i * 0.1, i % 2 ? 900.0 : qQNaN()}));
    if (i == 10) log.marker(start + i * 5 + 1, "game, \"started\"");
  }
  log.stop(start + rows * 5);
  return q(log.path());
}

}  // namespace

TEST(recording_read_back) {
  const test::FakeRoot r;
  for (const auto format : {lhw::LogFormat::Csv, lhw::LogFormat::JsonLines}) {
    const QString file = record(r, format, kNoon, 100, format == lhw::LogFormat::Csv);
    QString error;
    const auto rec = readRecording({file}, &error);
    CHECK_EQ(error.toStdString(), std::string());
    CHECK(rec.has_value());
    CHECK_EQ(rec->channels.size(), size_t(3));
    const Channel& temp = rec->channels[1];
    CHECK_EQ(temp.group.toStdString(), std::string("AMD CPU"));
    CHECK_EQ(temp.name.toStdString(), std::string("\"Tctl\", die"));
    // In °C whatever it was recorded in: shown in the unit chosen now.
    CHECK_EQ(temp.unit.toStdString(), std::string("temp"));
    CHECK_EQ(rec->rows.size(), size_t(100));
    CHECK_NEAR(rec->rows.at(1, 50).mean, 45, 0.06);
    CHECK_NEAR(rec->rows.at(0, 50).mean, 50, 1e-3);
    CHECK(!rec->rows.at(2, 50).valid());
    CHECK_NEAR(rec->rows.at(2, 51).mean, 900, 1e-3);
    CHECK_EQ(rec->channels[2].name.toStdString(), std::string("Fan 1"));
    CHECK_NEAR(rec->rows.step(), 5, 1e-6);
    CHECK_NEAR(rec->start, kNoon, 1e-3);
    CHECK_NEAR(rec->end, kNoon + 99 * 5, 1e-3);
    CHECK_EQ(rec->marks.size(), size_t(1));
    CHECK_EQ(rec->marks[0].text.toStdString(), std::string("game, \"started\""));
    CHECK_NEAR(rec->marks[0].time, kNoon + 51, 1e-3);
  }
}

TEST(recording_of_several_days) {
  const test::FakeRoot r;
  // Given in no order; the second one has a column less and one more.
  const QString monday = record(r, lhw::LogFormat::Csv, kNoon, 20);
  lhw::LogOptions o;
  o.directory = r.root() + "/logs";
  auto cols = columns(QStringLiteral("°C"), 1, 0);
  cols[2] = {"disk", "Disk · Composite [°C]", "Disk · Composite", "°C", 1, 0, 1};
  cols.push_back(cols[2]);  // two of the same name
  lhw::SensorLog log(o, cols);
  CHECK(log.start(kNoon + 86400));
  CHECK(log.sample(kNoon + 86400, {1, 2, 3, 4}));
  log.stop(kNoon + 86401);
  QString error;
  // Renamed since: what counts is when they begin.
  const QString first = q(r.root() + "/z.csv"), second = q(r.root() + "/a.csv");
  CHECK(QFile::rename(monday, first) && QFile::rename(q(log.path()), second));
  const auto rec = readRecording({second, first}, &error);
  CHECK(rec.has_value());
  CHECK_EQ(rec->channels.size(), size_t(5));
  CHECK_EQ(rec->rows.size(), size_t(21));
  CHECK_NEAR(rec->rows.at(0, 20).mean, 1, 1e-3);
  CHECK(!rec->rows.at(2, 20).valid());
  CHECK_NEAR(rec->rows.at(3, 20).mean, 3, 1e-3);
  CHECK_NEAR(rec->rows.at(4, 20).mean, 4, 1e-3);
  CHECK_EQ(rec->channels[4].name.toStdString(), std::string("Composite (2)"));
  CHECK_NEAR(rec->rows.step(), 5, 1e-6);
}

TEST(recording_that_is_none) {
  const test::FakeRoot r;
  r.put("/a.csv", "name,value\nx,1");
  r.put("/b.txt", "");
  r.put("/c.jsonl", "{\"hello\":1}");
  r.put("/d.csv", "time,event,\"Processor · Load [%]\"\n2026-12-26T12:00:00.000+01:00,start,");
  r.put("/e.csv", "time\n2026-12-26T12:00:00.000+01:00");
  for (const char* name : {"/a.csv", "/b.txt", "/c.jsonl", "/d.csv", "/e.csv", "/none"}) {
    QString error;
    CHECK(!readRecording({q(r.root() + name)}, &error).has_value());
    CHECK(!error.isEmpty());
  }
  // Rows that make no sense are left out; the last one is still being written.
  r.put("/f.csv",
        "time,\"A · B [V]\"\nyesterday,1\n2026-12-26T12:00:00.000,1.25\n2026-12-26T12:00:01.000,x\n"
        "2026-12-26T12:00:02.000\n2026-12-26T12:00:03.000,2.5,7\n2026-12-26T12:00:04.000,3",
        false);
  QString error;
  auto rec = readRecording({q(r.root() + "/f.csv")}, &error);
  CHECK(rec.has_value());
  CHECK_EQ(rec->rows.size(), size_t(4));
  CHECK_NEAR(rec->rows.at(0, 0).mean, 1.25, 1e-6);
  CHECK(!rec->rows.at(0, 1).valid() && !rec->rows.at(0, 2).valid());
  CHECK_NEAR(rec->rows.at(0, 3).mean, 2.5, 1e-6);
  CHECK_EQ(rec->channels[0].decimals, 2);
  CHECK_NEAR(rec->start, double(QDateTime(QDate(2026, 12, 26), QTime(12, 0)).toSecsSinceEpoch()), 1e-3);
  // Cancelled.
  const std::atomic<bool> cancel{true};
  error.clear();
  CHECK(!readRecording({q(r.root() + "/f.csv")}, &error, &cancel).has_value());
  CHECK(error.isEmpty());
}

TEST(recording_in_the_graphs) {
  const test::FakeRoot files;
  const QString file = record(files, lhw::LogFormat::Csv, kNoon, 300);
  Readings r;
  GraphsPage page(&r.catalog, &r.prefs, QStringLiteral("test"));
  page.resize(900, 600);
  page.show();
  const auto live = page.layout();
  page.openRecording({file});
  CHECK(test::waitFor([&page] { return page.showsRecording(); }));
  // One chart for each unit, over all of it.
  std::vector<GraphChart*> charts;
  for (auto* chart : page.findChildren<GraphChart*>())
    if (chart->isVisible()) charts.push_back(chart);
  CHECK_EQ(charts.size(), size_t(3));
  CHECK_NEAR(charts[0]->t0(), kNoon, 1e-3);
  CHECK_NEAR(charts[0]->t1(), kNoon + 299 * 5, 1e-3);
  CHECK(!page.grab().isNull());
  // Never out of it, either way.
  emit charts[0]->zoomRequested(0.5, kNoon + 100);
  CHECK_NEAR(charts[0]->t1() - charts[0]->t0(), 299 * 2.5, 1e-3);
  emit charts[0]->panRequested(-100000);
  CHECK_NEAR(charts[0]->t0(), kNoon, 1e-3);
  emit charts[0]->panRequested(100000);
  CHECK_NEAR(charts[0]->t1(), kNoon + 299 * 5, 1e-3);
  emit charts[0]->zoomRequested(100, kNoon + 100);
  CHECK_NEAR(charts[0]->t0(), kNoon, 1e-3);
  emit charts[0]->panRequested(50);
  CHECK_NEAR(charts[0]->t0(), kNoon, 1e-3);
  // Live readings go on behind it, and are back when it is closed; it leaves
  // nothing in the settings.
  r.read(kNoon + 86400, 10);
  page.onSnapshot();
  page.closeRecording();
  CHECK(!page.showsRecording());
  CHECK(page.layout() == live);
  // Another one in place of the first, and one given up at once.
  page.openRecording({file});
  page.openRecording({file, file});
  CHECK(test::waitFor([&page] { return page.showsRecording(); }));
  page.openRecording({file});
  page.closeRecording();
  test::waitFor([] { return false; }, 100);
  CHECK(!page.showsRecording());
}
