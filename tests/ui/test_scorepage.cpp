#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QHelpEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolTip>
#include <QTreeWidget>
#include <algorithm>

#include "ScoreChart.h"
#include "ScorePage.h"
#include "ScoreStore.h"
#include "UiTestSupport.h"

namespace {

// A computer worth `points` in everything.
lhw::ScoreRun runOf(const std::string& processor, double points) {
  lhw::ScoreRun run;
  run.month = "2026-12";
  run.computer.processor = processor;
  run.computer.cores = 6;
  run.computer.threads = 12;
  run.software.version = "0.12.0";
  run.software.package = "source";
  run.conditions.used = run.conditions.present = 12;
  run.conditions.counterMhz = 3700;
  const auto rounds = [](double best, bool higher) {
    std::vector<double> v;
    for (int r = 0; r < lhw::kScoreRounds; r++)
      v.push_back(lhw::scoreRounded(higher ? best / (1 + r * 0.002) : best * (1 + r * 0.002)));
    return v;
  };
  run.rounds[lhw::kScoreClock] = rounds(4600, true);
  for (const lhw::ScoreMeasure& m : lhw::scoreMeasures())
    run.rounds[m.id] =
        rounds(m.higherIsBetter ? m.thousand * points / 1000 : m.thousand * 1000 / points, m.higherIsBetter);
  return run;
}
QByteArray fileOf(const std::string& processor, double points) {
  return QByteArray::fromStdString(lhw::writeScore(runOf(processor, points)));
}

// A run that lasts a moment, of all the rounds the rules ask for.
lhw::ScoreConfig quick() {
  lhw::ScoreConfig c;
  c.seconds = 0.0002;
  c.bandwidth = 4 << 20;
  c.longestWalk = 64 << 10;
  c.processors = lhw::scoreProcessors();
  if (c.processors.size() > 2) c.processors.resize(2);
  return c;
}

QString scoresFolder() { return QDir(app::resultsFolder()).filePath(QStringLiteral("scores")); }
void noScores() { QDir(scoresFolder()).removeRecursively(); }

QPushButton* button(const QWidget& page, const QString& text) {
  for (auto* b : page.findChildren<QPushButton*>())
    if (b->text() == text && b->isEnabled()) return b;
  return nullptr;
}
bool says(const QWidget& page, const QString& text) {
  const auto labels = page.findChildren<QLabel*>();
  return std::any_of(labels.begin(), labels.end(), [&text](const QLabel* l) { return l->text().contains(text); });
}

}  // namespace

TEST(score_store_keeps_the_files_as_they_are) {
  const QTemporaryDir dir;
  const QString folder = dir.filePath(QStringLiteral("scores"));
  const QByteArray mine = fileOf("AMD Ryzen 5 5600X 6-Core Processor", 1000), other = fileOf("Cortex-A76", 300);
  {
    ScoreStore store(folder);
    CHECK(store.all().empty());
    CHECK_EQ(store.add(mine, true), 0);
    CHECK_EQ(store.add(other, false), 1);
    CHECK_EQ(store.find(other), 1);
    CHECK_EQ(store.find(other + "\n"), -1);
    CHECK(store.rename(0, QStringLiteral("  before\tthe new\nmemory ")));
    QString error;
    CHECK_EQ(store.add("something else", false, &error), -1);
    CHECK(!error.isEmpty());
  }
  // Something that is no score, and one of a scale to come: left alone.
  QFile strange(folder + QStringLiteral("/added-20261201-120000-000.json"));
  CHECK(strange.open(QIODevice::WriteOnly));
  strange.write(QByteArray(other).replace("\"scale\": \"0.1\"", "\"scale\": \"9.9\""));
  strange.close();
  ScoreStore store(folder);
  CHECK_EQ(store.all().size(), size_t{2});
  CHECK(store.all()[0].mine && !store.all()[1].mine);
  CHECK(store.all()[0].text == mine && store.all()[1].text == other);
  CHECK_EQ(store.all()[0].name.toStdString(), std::string("before the new memory"));
  CHECK(std::abs(store.all()[0].when.secsTo(QDateTime::currentDateTime())) < 60);
  CHECK_NEAR(store.all()[0].reading.points.total, 1000, 1);
  CHECK(store.remove(0));
  CHECK_EQ(store.all().size(), size_t{1});
  CHECK(!store.remove(7) && !store.rename(-1, {}));
  CHECK_EQ(ScoreStore(folder).all().size(), size_t{1});
  CHECK(strange.exists());
}

TEST(score_page_takes_a_score_and_keeps_it) {
  noScores();
  const SystemProfile profile = SystemProfile::read(lhw::SysFs(), {}, {});
  int result = -1;
  {
    ScorePage page(profile, lhw::SysFs(), [] { return QString(); });
    QObject::connect(&page, &ScorePage::finished, &page, [&result](int r) { result = r; });
    CHECK(page.resultsText().isEmpty() && page.file().isEmpty());
    CHECK(button(page, QStringLiteral("Measure")) != nullptr);
    page.setConfig(quick());
    page.measure();
    CHECK(page.running());
    CHECK(button(page, QStringLiteral("Stop")) != nullptr);
    CHECK(test::waitFor([&result] { return result >= 0; }, 60000));
    CHECK_EQ(result, 0);
    CHECK_EQ(page.problem().toStdString(), std::string());
    CHECK(!page.running());
    CHECK(page.resultsText().contains(QStringLiteral("Compiling")));
    // What is on show is what the file says, and it can be read again.
    const QByteArray text = page.file();
    const auto read = lhw::readScore(text.toStdString(), nullptr);
    CHECK(read);
    CHECK_EQ(read->run.software.version, std::string(LHWMON_VERSION));
    CHECK_EQ(read->run.conditions.used, static_cast<int>(quick().processors.size()));
    CHECK(!read->run.computer.processor.empty());
    CHECK_EQ(read->run.rounds.at("one.pack").size(), size_t{24});
    auto* list = page.findChild<QTreeWidget*>(QStringLiteral("ScoreList"));
    CHECK_EQ(list->topLevelItemCount(), 1);
    CHECK_EQ(list->topLevelItem(0)->text(0).toStdString(), std::string("This computer"));
  }
  // There again at the next start.
  const ScorePage again(profile, lhw::SysFs(), nullptr);
  CHECK(!again.file().isEmpty());
  noScores();
}

TEST(score_page_stops_and_refuses) {
  noScores();
  const SystemProfile profile;
  int result = -1;
  QString busy = QStringLiteral("A benchmark is running.");
  ScorePage page(profile, lhw::SysFs(), [&busy] { return busy; });
  QObject::connect(&page, &ScorePage::finished, &page, [&result](int r) { result = r; });
  page.setConfig(quick());
  page.measure();
  CHECK_EQ(result, 2);
  CHECK(!page.running() && page.problem().startsWith(busy));
  // In the middle of it: nothing is kept.
  busy.clear();
  lhw::ScoreConfig slow = quick();
  slow.seconds = 0.05;
  page.setConfig(slow);
  result = -1;
  page.measure();
  CHECK(page.running());
  button(page, QStringLiteral("Stop"))->click();
  CHECK_EQ(result, 2);
  CHECK(!page.running() && page.file().isEmpty() && page.problem().isEmpty());
  CHECK(QDir(scoresFolder()).entryList({QStringLiteral("*.json")}).isEmpty());

  // The files of another computer are no computer to measure.
  const test::FakeRoot root;
  ScorePage elsewhere(profile, lhw::SysFs(root.root()), nullptr);
  elsewhere.measure();
  CHECK(!elsewhere.running() && !elsewhere.problem().isEmpty());
}

TEST(score_page_compares) {
  noScores();
  {
    ScoreStore store;
    store.add(fileOf("AMD Ryzen 5 5600X 6-Core Processor", 1000), true);
    store.add(fileOf("AMD Ryzen 9 9950X 16-Core Processor", 2500), false);
    store.add(fileOf("Intel(R) Core(TM) i5-8250U CPU @ 1.60GHz", 500), false);
    store.add(fileOf("AMD Ryzen 5 5600X 6-Core Processor", 1100), true);
  }
  const SystemProfile profile;
  ScorePage page(profile, lhw::SysFs(), nullptr);
  // The newest of this computer is on show, among all by their points.
  CHECK(page.resultsText().contains(QStringLiteral("1,100")) || page.resultsText().contains(QStringLiteral("1100")));
  auto* list = page.findChild<QTreeWidget*>(QStringLiteral("ScoreList"));
  QStringList names;
  for (int i = 0; i < list->topLevelItemCount(); i++) names << list->topLevelItem(i)->text(0);
  CHECK_EQ(names.join(QLatin1Char('|')).toStdString(),
           std::string("Ryzen 9 9950X|This computer|This computer|Intel Core i5-8250U"));

  // Side by side, at first, the two of this computer: the older on the left.
  auto* comparison = page.findChild<QTreeWidget*>(QStringLiteral("ScoreComparison"));
  CHECK_EQ(comparison->topLevelItemCount(), 4);
  CHECK_EQ(comparison->topLevelItem(0)->text(3).toStdString(), std::string("+10.0 %"));

  // On the report, against another.
  auto* box = page.findChild<QComboBox*>(QStringLiteral("ScoreCompare"));
  CHECK_EQ(box->count(), 4);  // nothing, and the three that are not on show
  for (int i = 1; i < box->count(); i++)
    if (box->itemText(i).contains(QStringLiteral("8250U"))) box->setCurrentIndex(i);
  CHECK(says(page, QStringLiteral("2.2×")));
  // Somebody else's, opened from the list, is told by its own name.
  list->setCurrentItem(list->topLevelItem(0));
  button(page, QStringLiteral("Open"))->click();
  CHECK(says(page, QStringLiteral("AMD Ryzen 9 9950X 16-Core Processor")));
  CHECK(says(page, QStringLiteral("Not official")));
  CHECK(says(page, QStringLiteral("Without a seal")));
  noScores();
}

// Shown first, then written as it is.
TEST(score_page_saves_the_file) {
  noScores();
  const QByteArray text = fileOf("AMD Ryzen 5 5600X 6-Core Processor", 1000);
  ScoreStore().add(text, true);
  const SystemProfile profile;
  ScorePage page(profile, lhw::SysFs(), nullptr);
  // One alone is not compared with itself.
  CHECK(page.findChild<QTreeWidget*>(QStringLiteral("ScoreComparison"))->topLevelItem(0)->text(3).isEmpty());

  const QTemporaryDir dir;
  const QString path = dir.filePath(QStringLiteral("mine.json"));
  QString shown, suggested;
  QTimer look;
  look.setInterval(20);
  QObject::connect(&look, &QTimer::timeout, &page, [&] {
    QWidget* top = QApplication::activeModalWidget();
    if (auto* files = qobject_cast<QFileDialog*>(top)) {
      // As if typed: what the dialog knows of the folder does not matter then.
      auto* name = files->findChild<QLineEdit*>(QStringLiteral("fileNameEdit"));
      if (!name || !suggested.isEmpty()) return files->reject();
      suggested = name->text();
      name->setText(path);
      QMetaObject::invokeMethod(files, "accept");
    } else if (auto* dialog = qobject_cast<QDialog*>(top)) {
      shown = dialog->findChild<QPlainTextEdit*>()->toPlainText();
      dialog->accept();
    }
  });
  look.start();
  button(page, QStringLiteral("Save the file…"))->click();
  look.stop();
  CHECK_EQ(shown.toStdString(), text.toStdString());
  CHECK(suggested.endsWith(QStringLiteral("lhwmon-score-ryzen-5-5600x.json")));
  QFile saved(path);
  CHECK(saved.open(QIODevice::ReadOnly));
  CHECK(saved.readAll() == text);
  noScores();
}

TEST(score_page_tells_nothing_of_whose_it_is) {
  const test::FakeRoot root;
  root.put("/run/udev/data/+dmi:id",
           "E:MEMORY_DEVICE_0_SIZE=17179869184\nE:MEMORY_DEVICE_0_TYPE=DDR4\nE:MEMORY_DEVICE_0_SPEED_MTS=3600\n"
           "E:MEMORY_DEVICE_0_CONFIGURED_SPEED_MTS=3200\nE:MEMORY_DEVICE_0_SERIAL_NUMBER=SECRET1\n"
           "E:MEMORY_DEVICE_2_SIZE=17179869184\nE:MEMORY_DEVICE_2_TYPE=DDR4\nE:MEMORY_DEVICE_2_SPEED_MTS=3600\n"
           "E:MEMORY_DEVICE_2_CONFIGURED_SPEED_MTS=3200\nE:MEMORY_DEVICE_2_SERIAL_NUMBER=SECRET2");
  SystemProfile p;
  p.cpu.model = "AMD Ryzen 5 5600X 6-Core Processor";
  p.cpu.cores = 6;
  p.cpu.threads = 12;
  p.os.prettyName = "Arch Linux";
  p.kernel.release = "7.3.11-antonio-custom+";
  p.kernel.hostname = "antonios-pc";
  p.dmi.sysVendor = "System manufacturer";
  p.dmi.productName = "System Product Name";
  p.dmi.boardVendor = "ASUSTeK COMPUTER INC.";
  p.dmi.boardName = "ROG STRIX B550-F GAMING";
  p.dmi.chassisType = 3;
  p.memTotal = uint64_t{31} << 30;
  const lhw::ScoreRun desk = ScorePage::describe(p, lhw::SysFs(root.root()));
  CHECK_EQ(desk.computer.memory, "32 GB DDR4-3200, 2 modules");
  CHECK_EQ(desk.computer.model, "ASUSTeK COMPUTER INC. ROG STRIX B550-F GAMING");
  CHECK_EQ(desk.software.kernel, "7.3.11");
  CHECK_EQ(desk.month.size(), size_t{7});
  lhw::ScoreRun whole = runOf("x", 1000);
  whole.computer = desk.computer;
  whole.software = desk.software;
  const std::string text = lhw::writeScore(whole);
  for (const char* secret : {"antonio", "SECRET", "custom"}) CHECK(text.find(secret) == std::string::npos);

  // A laptop is known by its name; without a word of the modules, what the
  // kernel counts, rounded to what is sold.
  const test::FakeRoot bare;
  p.dmi.sysVendor = "LENOVO";
  p.dmi.productName = "21HMCTO1WW";
  p.dmi.productVersion = "ThinkPad X1 Carbon Gen 11";
  p.dmi.chassisType = 10;
  p.memTotal = 16313388ULL * 1024;
  const lhw::ScoreRun laptop = ScorePage::describe(p, lhw::SysFs(bare.root()));
  CHECK_EQ(laptop.computer.model, "LENOVO 21HMCTO1WW ThinkPad X1 Carbon Gen 11");
  CHECK_EQ(laptop.computer.memory, "16 GB");
}

TEST(score_chart_tells_its_bars) {
  ScoreChart chart;
  chart.resize(600, chart.sizeHint().height());
  QList<ScoreChart::Row> rows;
  rows << ScoreChart::Row{QStringLiteral("One"),
                          {{1000, 0, QStringLiteral("first"), 0}, {500, 0, QStringLiteral("second"), 1}}}
       << ScoreChart::Row{QStringLiteral("Two"), {{7000, 900, QStringLiteral("third"), 2}}};
  const int empty = chart.sizeHint().height();
  chart.setRows(rows);
  CHECK(chart.sizeHint().height() > empty + 40);
  CHECK(chart.accessibleDescription().contains(QStringLiteral("second")));
  chart.resize(chart.sizeHint());
  CHECK(!chart.grab().isNull());
  // Every bar can be asked, from its whole row.
  QStringList told;
  for (int y = 0; y < chart.height(); y += 3) {
    QHelpEvent ask(QEvent::ToolTip, QPoint(5, y), chart.mapToGlobal(QPoint(5, y)));
    QApplication::sendEvent(&chart, &ask);
    if (const QString tip = QToolTip::text(); !tip.isEmpty() && !told.contains(tip)) told << tip;
  }
  CHECK_EQ(told.join(QLatin1Char('|')).toStdString(), std::string("first|second|third"));
  QToolTip::hideText();
  // Nothing at all is drawn as well as anything.
  chart.setRows({});
  chart.setRows({{QStringLiteral("One"), {{0, 0, {}, 0}}}});
  CHECK(!chart.grab().isNull());
}
