#include "ScorePage.h"

#include <unistd.h>

#include <QComboBox>
#include <QDate>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <utility>

#include "AppControl.h"
#include "Format.h"
#include "Icons.h"
#include "Memory.h"
#include "Power.h"
#include "ScoreChart.h"
#include "Theme.h"

namespace {

using lhw::ScoreJob;
using lhw::ScorePart;

constexpr double kGiB = 1024.0 * 1024 * 1024;

QLabel* label(const QString& text, const QColor& color, bool wrap = true) {
  auto* l = new QLabel(text);
  l->setWordWrap(wrap);
  l->setStyleSheet(QStringLiteral("color: %1;").arg(color.name()));
  return l;
}

QWidget* tabPage(QVBoxLayout** layout) {
  auto* page = new QWidget;
  auto* v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);
  *layout = v;
  return page;
}

QTreeWidget* makeTree(const QStringList& headers) {
  auto* t = new QTreeWidget;
  t->setColumnCount(static_cast<int>(headers.size()));
  t->setHeaderLabels(headers);
  t->setUniformRowHeights(true);
  t->setRootIsDecorated(false);
  t->setFocusPolicy(Qt::NoFocus);
  auto* h = t->header();
  h->setStretchLastSection(false);
  h->setSectionResizeMode(0, QHeaderView::Stretch);
  for (int i = 1; i < headers.size(); i++) {
    h->setSectionResizeMode(i, QHeaderView::ResizeToContents);
    t->headerItem()->setTextAlignment(i, Qt::AlignRight | Qt::AlignVCenter);
  }
  return t;
}

void alignNumbers(QTreeWidgetItem* item, int from, int to) {
  for (int i = from; i <= to; i++) item->setTextAlignment(i, Qt::AlignRight | Qt::AlignVCenter);
}

QString points(double value) { return value > 0 ? fmt::number(value, 0) : QStringLiteral("—"); }

// "+12.5 %", or "3.9×" for one that is of another league.
QString changeText(double before, double now) {
  if (now >= 2 * before) return fmt::number(now / before, 1) + QStringLiteral("×");
  const double change = (now / before - 1) * 100;
  return (change >= 0 ? QStringLiteral("+") : QString()) + fmt::number(change, 1) + QStringLiteral(" %");
}
// Less than 1 % apart is no difference: a run does not repeat better than that.
QColor changeColor(double before, double now) {
  const auto& c = theme::colors();
  const double change = now / before - 1;
  return std::abs(change) < 0.01 ? c.muted : change > 0 ? c.ok : c.danger;
}

// "Ryzen 5 5600X" of "AMD Ryzen 5 5600X 6-Core Processor".
QString shortProcessor(const std::string& name) {
  static const QRegularExpression noise(QStringLiteral(
      R"(\((R|TM|r|tm)\)|\s+(\d+-Core\s+)?Processor\b.*|\s+CPU\b.*|\s+@.*|\s+w(ith|/)\s+Radeon.*|^(AMD|Intel)\s+)"));
  QString s = QString::fromStdString(name).simplified();
  s = s.remove(noise).simplified();
  return s.isEmpty() ? QString::fromStdString(name) : s;
}

// What a computer is known by: its processor, but for the ARM boards, where
// many share one ("Cortex-A76").
QString computerName(const lhw::ScoreComputer& c) {
  const bool shared = c.processor.rfind("Cortex", 0) == 0 || c.processor.rfind("Neoverse", 0) == 0;
  return shared && !c.model.empty() ? QString::fromStdString(c.model) : shortProcessor(c.processor);
}

double ticksPerSecond() { return static_cast<double>(::sysconf(_SC_CLK_TCK)); }

bool onBattery(const lhw::SysFs& fs) {
  const auto supplies = lhw::readPowerSupplies(fs);
  const auto battery = lhw::computerBattery(supplies);
  if (!battery) return false;
  bool out = false;
  for (const auto& s : supplies) {
    if (!s.isAdapter()) continue;
    if (s.online == 1) return false;
    if (s.online == 0) out = true;
  }
  return battery->discharging() || (out && !battery->charging());
}

// How the jobs of a part are gone through, in the order of the file.
const QList<ScoreJob>& coreJobs() {
  static const QList<ScoreJob> jobs = {ScoreJob::Compile,  ScoreJob::Compress, ScoreJob::Script,
                                       ScoreJob::Database, ScoreJob::Encrypt,  ScoreJob::Text,
                                       ScoreJob::Image,    ScoreJob::Path,     ScoreJob::Compute};
  return jobs;
}
QList<ScoreJob> jobsOf(ScorePart part) {
  return part == ScorePart::Memory ? QList<ScoreJob>{ScoreJob::Bandwidth, ScoreJob::Access} : coreJobs();
}
constexpr ScorePart kParts[] = {ScorePart::OneCore, ScorePart::AllCores, ScorePart::Memory};

// What to think of a score at a glance.
enum class Standing {
  Official,   // everything was in order, and it can be proved
  Unsealed,   // in order, says a build that nobody answers for
  Disturbed,  // something was not as it should be
  Distrust,   // changed, or impossible
};
Standing standingOf(const lhw::ScoreReading& r) {
  if (r.seal == lhw::ScoreSeal::Broken || !r.addsUp) return Standing::Distrust;
  if (!lhw::scoreFlaws(r.run.conditions).empty()) return Standing::Disturbed;
  return r.seal == lhw::ScoreSeal::Good ? Standing::Official : Standing::Unsealed;
}
QString standingIcon(Standing s) {
  return s == Standing::Official   ? QStringLiteral("check")
         : s == Standing::Unsealed ? QStringLiteral("info")
                                   : QStringLiteral("warning");
}
QColor standingColor(Standing s) {
  const auto& c = theme::colors();
  return s == Standing::Official    ? c.ok
         : s == Standing::Unsealed  ? c.muted
         : s == Standing::Disturbed ? c.warn
                                    : c.danger;
}

double bestOf(const lhw::ScoreRounds& rounds, const std::string& id) {
  const auto it = rounds.find(id);
  if (it == rounds.end() || it->second.empty()) return 0;
  if (id == lhw::kScoreClock) return *std::max_element(it->second.begin(), it->second.end());
  const lhw::ScoreMeasure* m = lhw::scoreMeasure(id);
  return m ? lhw::scoreBest(*m, it->second) : 0;
}

QString standingText(Standing s) {
  return s == Standing::Official   ? ScorePage::tr("Official")
         : s == Standing::Distrust ? ScorePage::tr("Not to be trusted")
                                   : ScorePage::tr("Not official");
}

}  // namespace

ScorePage::ScorePage(const SystemProfile& profile, lhw::SysFs fs, std::function<QString()> busy, QWidget* parent)
    : TabbedPage(parent), profile_(profile), fs_(std::move(fs)), busy_(std::move(busy)) {
  addTab(QStringLiteral("report"), tr("Score"), buildReport());
  addTab(QStringLiteral("compare"), tr("Compare"), buildCompare());
  addTab(QStringLiteral("measures"), tr("Measures"), buildMeasures());
  timer_ = new QTimer(this);
  timer_->setInterval(100);
  connect(timer_, &QTimer::timeout, this, &ScorePage::tick);
  // The newest of this computer is on show until another is taken.
  for (const KeptScore& s : store_.all())
    if (s.mine) shown_ = s;
  fillLists();
  showScore();
  setExpert(false);
}

ScorePage::~ScorePage() { runner_.cancel(); }

// ---- Names ------------------------------------------------------------------

QString ScorePage::partName(ScorePart part) {
  switch (part) {
    case ScorePart::OneCore:
      return tr("One core");
    case ScorePart::AllCores:
      return tr("All cores");
    case ScorePart::Memory:
      return tr("Memory");
  }
  return {};
}

QString ScorePage::jobName(ScoreJob job) {
  switch (job) {
    case ScoreJob::Compile:
      return tr("Compiling");
    case ScoreJob::Compress:
      return tr("Compression");
    case ScoreJob::Script:
      return tr("Scripts");
    case ScoreJob::Database:
      return tr("Database");
    case ScoreJob::Encrypt:
      return tr("Encryption");
    case ScoreJob::Text:
      return tr("Text");
    case ScoreJob::Image:
      return tr("Images");
    case ScoreJob::Path:
      return tr("Paths");
    case ScoreJob::Compute:
      return tr("Calculation");
    case ScoreJob::Bandwidth:
      return tr("Memory bandwidth");
    case ScoreJob::Access:
      return tr("Memory access");
  }
  return {};
}

QString ScorePage::jobText(ScoreJob job) {
  switch (job) {
    case ScoreJob::Compile:
      return tr("Reads the source of a program and writes its instructions.");
    case ScoreJob::Compress:
      return tr("Packs a text and unpacks it.");
    case ScoreJob::Script:
      return tr("Runs a small program in a language like Python.");
    case ScoreJob::Database:
      return tr("Puts rows in an index, looks them up, adds them up.");
    case ScoreJob::Encrypt:
      return tr("AES-256 and SHA3-256, as in secure connections and encrypted drives.");
    case ScoreJob::Text:
      return tr("Finds the words of a text and counts them.");
    case ScoreJob::Image:
      return tr("Softens a photograph.");
    case ScoreJob::Path:
      return tr("Looks for the cheapest way across a map, as games and navigators do.");
    case ScoreJob::Compute:
      return tr("Many multiplications at once, then a scene drawn point by point.");
    case ScoreJob::Bandwidth:
      return tr("Reads, writes and copies a large block of memory with all the cores.");
    case ScoreJob::Access:
      return tr("Goes through 16 KiB to 256 MiB in no order: the caches first, then the memory.");
  }
  return {};
}

QString ScorePage::measureName(const QString& id) {
  const QString what = id.section(QLatin1Char('.'), 1);
  if (id.startsWith(QLatin1String("access."))) {
    QString size = what;
    size.replace(QLatin1Char('K'), QStringLiteral(" KiB")).replace(QLatin1Char('M'), QStringLiteral(" MiB"));
    return size;
  }
  static const QHash<QString, const char*> names = {
      {QStringLiteral("compile"), QT_TR_NOOP("Compiling")},
      {QStringLiteral("pack"), QT_TR_NOOP("Packing")},
      {QStringLiteral("unpack"), QT_TR_NOOP("Unpacking")},
      {QStringLiteral("script.small"), QT_TR_NOOP("Few objects")},
      {QStringLiteral("script.large"), QT_TR_NOOP("Many objects")},
      {QStringLiteral("database"), QT_TR_NOOP("Rows")},
      {QStringLiteral("aes"), QT_TR_NOOP("AES-256")},
      {QStringLiteral("sha3"), QT_TR_NOOP("SHA3-256")},
      {QStringLiteral("words"), QT_TR_NOOP("Words")},
      {QStringLiteral("soften"), QT_TR_NOOP("Softening")},
      {QStringLiteral("path"), QT_TR_NOOP("Searches")},
      {QStringLiteral("wide"), QT_TR_NOOP("Vectors")},
      {QStringLiteral("trace"), QT_TR_NOOP("Scene")},
      {QStringLiteral("read"), QT_TR_NOOP("Reading")},
      {QStringLiteral("write"), QT_TR_NOOP("Writing")},
      {QStringLiteral("copy"), QT_TR_NOOP("Copying")},
  };
  const auto it = names.constFind(what);
  return it == names.constEnd() ? id : tr(it.value());
}

QString ScorePage::valueText(const lhw::ScoreMeasure& measure, double value) {
  if (!(value > 0)) return QStringLiteral("—");
  static const QHash<QString, const char*> units = {
      {QStringLiteral("run/s"), QT_TR_NOOP("runs/s")},
      {QStringLiteral("krow/s"), QT_TR_NOOP("thousand rows/s")},
      {QStringLiteral("Mpoint/s"), QT_TR_NOOP("million points/s")},
      {QStringLiteral("search/s"), QT_TR_NOOP("searches/s")},
      {QStringLiteral("picture/s"), QT_TR_NOOP("pictures/s")},
  };
  const QString unit = QString::fromLatin1(measure.unit);
  const auto it = units.constFind(unit);
  const int decimals = value >= 100 ? 0 : value >= 10 ? 1 : 2;
  return fmt::number(value, decimals) + QLatin1Char(' ') + (it == units.constEnd() ? unit : tr(it.value()));
}

QString ScorePage::flawText(lhw::ScoreFlaw flaw, const lhw::ScoreConditions& c) {
  switch (flaw) {
    case lhw::ScoreFlaw::OtherPrograms:
      return tr("Other programs were using %1 % of the processor. Close them and measure again.")
          .arg(fmt::number(c.others, c.others < 10 ? 1 : 0));
    case lhw::ScoreFlaw::MissingProcessors:
      return tr("Only %1 of %2 logical processors could be used: something keeps lhwmon to those.")
          .arg(c.used)
          .arg(c.present);
    case lhw::ScoreFlaw::Limited:
      return tr("The system let lhwmon use the processor for %1 % of the time only.").arg(fmt::number(c.granted, 0));
    case lhw::ScoreFlaw::SmallPages:
      return tr(
          "The system gave no large pages of memory, which makes it slower: they are turned off, or there was "
          "no room for them. Starting the computer again may help.");
    case lhw::ScoreFlaw::VirtualMachine:
      return tr("This is a virtual machine: its speed depends on the computer it runs on.");
    case lhw::ScoreFlaw::Battery:
      return tr("The computer was running on its battery. Plug it in and measure again.");
    case lhw::ScoreFlaw::Clocks:
      return tr("The clocks of the system do not agree: its times cannot be trusted.");
  }
  return {};
}

QString ScorePage::sealText(const lhw::ScoreReading& reading) {
  const auto& s = reading.run.software;
  switch (reading.seal) {
    case lhw::ScoreSeal::Good:
      return tr("Sealed by lhwmon %1 (%2): nothing in the file was changed.")
          .arg(QString::fromStdString(s.version), QString::fromStdString(s.package));
    case lhw::ScoreSeal::Broken:
      return tr("The seal is broken: the file was changed after it was made.");
    case lhw::ScoreSeal::None:
      return tr(
          "Without a seal: it was not taken with an official lhwmon, so nobody can tell whether the file was "
          "changed.");
  }
  return {};
}

lhw::ScoreRun ScorePage::describe(const SystemProfile& p, const lhw::SysFs& fs) {
  lhw::ScoreRun run;
  run.month = QDate::currentDate().toString(QStringLiteral("yyyy-MM")).toStdString();
  run.computer.processor = p.cpu.model.empty() ? p.cpu.machine : p.cpu.model;
  run.computer.sockets = p.cpu.packages;
  run.computer.cores = p.cpu.cores;
  run.computer.threads = p.cpu.threads;

  const lhw::InstalledMemory installed = lhw::readInstalledMemory(fs);
  if (const uint64_t bytes = installed.bytes ? installed.bytes : p.memTotal; bytes > 0) {
    // What the kernel counts is a little less than what is there: an eighth of
    // a power of two is as fine as modules come.
    const double gib = static_cast<double>(bytes) / kGiB, step = std::exp2(std::floor(std::log2(gib)) - 3);
    QString text = QStringLiteral("%1 GB").arg(QLocale::c().toString(std::ceil(gib / step) * step, 'g', 6));
    if (!installed.type.empty()) text += QLatin1Char(' ') + QString::fromStdString(installed.type);
    if (!installed.type.empty() && installed.speed > 0) text += QStringLiteral("-%1").arg(installed.speed);
    if (installed.modules > 1) text += QStringLiteral(", %1 modules").arg(installed.modules);
    run.computer.memory = text.toStdString();
  }
  // A laptop is known by its name, a desktop computer by its board.
  const auto real = [](const std::string& s) { return lhw::isPlaceholder(s) ? QString() : QString::fromStdString(s); };
  const lhw::DmiInfo& d = p.dmi;
  static const QList<int> portable = {8, 9, 10, 11, 14, 30, 31, 32};
  const QStringList names = portable.contains(d.chassisType) || real(d.boardName).isEmpty()
                                ? QStringList{real(d.sysVendor), real(d.productName), real(d.productVersion)}
                                : QStringList{real(d.boardVendor), real(d.boardName)};
  run.computer.model = names.join(QLatin1Char(' ')).simplified().toStdString();
  if (run.computer.model.empty() && run.computer.processor != p.cpu.machine) run.computer.model = p.cpu.machine;

  run.software.version = LHWMON_VERSION;
  run.software.package = "source";
  run.software.code = lhw::scoreCodeName();
  run.software.system = p.os.prettyName;
  // Without what somebody may have called their own kernel.
  static const QRegularExpression numbers(QStringLiteral(R"(^\d+(\.\d+)*)"));
  run.software.kernel = numbers.match(QString::fromStdString(p.kernel.release)).captured().toStdString();
  return run;
}

// ---- The pages ----------------------------------------------------------------

QWidget* ScorePage::buildReport() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);

  auto* card = new SectionCard(QStringLiteral("podium"), tr("Measure this computer"));
  card->setNote(tr("Experimental · scale %1").arg(QLatin1String(lhw::kScoreScale)));
  card->body()->addWidget(
      label(tr("One number for how fast this computer is, to compare it with others or with itself after a change. "
               "1,000 points are about a Ryzen 5 5600X; twice the points, twice as fast."),
            c.muted));
  card->body()->addWidget(
      label(tr("It is experimental: until many people use it, the rules may still get better, and the scale then gets "
               "another number. lhwmon sends nothing anywhere."),
            c.faint));
  auto* row = new QHBoxLayout;
  row->setSpacing(10);
  row->addWidget(label(tr("Compare with"), c.muted, false));
  compareBox_ = new QComboBox;
  compareBox_->setObjectName(QStringLiteral("ScoreCompare"));
  compareBox_->setMinimumWidth(260);
  connect(compareBox_, &QComboBox::currentIndexChanged, this, [this] { showScore(); });
  row->addWidget(compareBox_);
  row->addStretch(1);
  startStop_ = new QPushButton;
  startStop_->setObjectName(QStringLiteral("Primary"));
  startStop_->setCursor(Qt::PointingHandCursor);
  startStop_->setMinimumWidth(120);
  connect(startStop_, &QPushButton::clicked, this, [this] {
    if (running_)
      stop();
    else
      measure();
  });
  row->addWidget(startStop_);
  card->body()->addLayout(row);
  progress_ = new QProgressBar;
  progress_->setTextVisible(false);
  progress_->setFixedHeight(6);
  progress_->setRange(0, 1000);
  card->body()->addWidget(progress_);
  status_ = label({}, c.muted);
  card->body()->addWidget(status_);
  v->addWidget(card);

  // The number, and what it is worth.
  resultCard_ = new Card;
  resultCard_->setHue(c.accent);
  auto* rv = new QVBoxLayout(resultCard_);
  rv->setContentsMargins(20, 18, 20, 18);
  auto* sides = new SideBySide(560);
  auto* left = new QWidget;
  auto* lv = new QVBoxLayout(left);
  lv->setContentsMargins(0, 0, 0, 0);
  lv->setSpacing(4);
  auto* number = new QHBoxLayout;
  number->setSpacing(8);
  total_ = new QLabel(QStringLiteral("—"));
  total_->setFont(figures(total_->font(), 4.6));
  total_->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
  totalUnit_ = label(tr("points"), c.muted, false);
  // On the line the figure stands on: a layout only knows their boxes.
  totalUnit_->setContentsMargins(0, 0, 0, QFontMetrics(total_->font()).descent() - totalUnit_->fontMetrics().descent());
  number->addWidget(total_, 0, Qt::AlignBottom);
  number->addWidget(totalUnit_, 0, Qt::AlignBottom);
  number->addStretch(1);
  lv->addLayout(number);
  computer_ = new WrapLabel;
  computer_->setTextFormat(Qt::PlainText);
  computer_->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(c.text.name()));
  lv->addWidget(computer_);
  taken_ = label({}, c.muted);
  taken_->setTextFormat(Qt::RichText);
  lv->addWidget(taken_);
  lv->addStretch(1);
  sides->addWidget(left, 1);

  auto* right = new QWidget;
  auto* gv = new QVBoxLayout(right);
  gv->setContentsMargins(0, 4, 0, 0);
  gv->setSpacing(6);
  auto* heading = new QHBoxLayout;
  heading->setSpacing(8);
  verdictIcon_ = new QLabel;
  verdict_ = new QLabel;
  heading->addWidget(verdictIcon_);
  heading->addWidget(verdict_, 1);
  gv->addLayout(heading);
  reasons_ = label({}, c.muted);
  reasons_->setTextFormat(Qt::RichText);
  gv->addWidget(reasons_);
  save_ = new QPushButton(tr("Save the file…"));
  save_->setCursor(Qt::PointingHandCursor);
  save_->setToolTip(tr("To keep it, or to take it where scores are compared. You see all of it first."));
  connect(save_, &QPushButton::clicked, this, [this] {
    if (shown_) saveFile(*shown_);
  });
  gv->addWidget(save_, 0, Qt::AlignLeft);
  gv->addStretch(1);
  sides->addWidget(right, 1);
  rv->addWidget(sides);
  v->addWidget(resultCard_);

  tiles_ = new ResponsiveGrid(200, 3);
  one_ = new StatCard(QStringLiteral("cpu"), ScoreChart::barColor(0), partName(ScorePart::OneCore));
  all_ = new StatCard(QStringLiteral("layers"), ScoreChart::barColor(1), partName(ScorePart::AllCores));
  memory_ = new StatCard(QStringLiteral("memory"), ScoreChart::barColor(2), partName(ScorePart::Memory));
  for (StatCard* tile : {one_, all_, memory_}) tiles_->addWidget(tile);
  v->addWidget(tiles_);

  chartCard_ = new SectionCard(QStringLiteral("chart"), tr("Where the points come from"));
  chart_ = new ScoreChart;
  chart_->setAccessibleName(tr("Points of each job"));
  chartCard_->body()->addWidget(chart_);
  v->addWidget(chartCard_);
  v->addStretch(1);
  return page;
}

QWidget* ScorePage::buildCompare() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);

  auto* card = new SectionCard(QStringLiteral("podium"), tr("The scores kept here"));
  card->body()->addWidget(label(tr("Those of this computer, and those of others whose files you add."), c.muted));
  list_ = makeTree({tr("Computer"), tr("Taken"), tr("One core"), tr("All cores"), tr("Memory"), tr("Points")});
  list_->setObjectName(QStringLiteral("ScoreList"));
  list_->setSelectionMode(QAbstractItemView::SingleSelection);
  list_->setMinimumHeight(220);
  connect(list_, &QTreeWidget::itemSelectionChanged, this, [this] { updateControls(); });
  connect(list_, &QTreeWidget::itemDoubleClicked, this, [this] { open_->click(); });
  card->body()->addWidget(list_);
  auto* buttons = new FlowLayout(8, 8);
  const auto add = [buttons](const QString& text) {
    auto* b = new QPushButton(text);
    b->setCursor(Qt::PointingHandCursor);
    buttons->addWidget(b);
    return b;
  };
  open_ = add(tr("Open"));
  open_->setToolTip(tr("Shows it on the Score tab"));
  connect(open_, &QPushButton::clicked, this, [this] {
    if (const auto i = selected(); i && !running_) {
      shown_ = store_.all()[*i];
      problem_.clear();
      status_->clear();
      fillLists();
      showScore();
      showTab(QStringLiteral("report"));
    }
  });
  rename_ = add(tr("Rename…"));
  connect(rename_, &QPushButton::clicked, this, &ScorePage::renameSelected);
  remove_ = add(tr("Delete"));
  connect(remove_, &QPushButton::clicked, this, &ScorePage::deleteSelected);
  buttons->addSpring();
  auto* more = add(tr("Add a file…"));
  more->setToolTip(tr("The score of another computer, to compare with this one"));
  connect(more, &QPushButton::clicked, this, &ScorePage::addFile);
  saveListed_ = add(tr("Save the file…"));
  connect(saveListed_, &QPushButton::clicked, this, [this] {
    if (const auto i = selected()) saveFile(store_.all()[*i]);
  });
  card->body()->addLayout(buttons);
  v->addWidget(card);

  auto* compareCard = new SectionCard(QStringLiteral("layers"), tr("Side by side"));
  auto* row = new QHBoxLayout;
  row->setSpacing(10);
  leftBox_ = new QComboBox;
  leftBox_->setAccessibleName(tr("Score to compare"));
  rightBox_ = new QComboBox;
  rightBox_->setAccessibleName(tr("Compare with"));
  for (QComboBox* b : {leftBox_, rightBox_}) {
    b->setMinimumWidth(200);
    b->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    connect(b, &QComboBox::currentIndexChanged, this, [this] { showComparison(); });
  }
  row->addWidget(leftBox_, 1);
  row->addWidget(label(tr("against"), c.muted, false));
  row->addWidget(rightBox_, 1);
  compareCard->body()->addLayout(row);
  comparison_ = makeTree({tr("Points"), QString(), QString(), tr("Difference")});
  comparison_->setObjectName(QStringLiteral("ScoreComparison"));
  comparison_->setRootIsDecorated(true);
  comparison_->setSelectionMode(QAbstractItemView::NoSelection);
  comparison_->setMinimumHeight(700);
  compareCard->body()->addWidget(comparison_);
  v->addWidget(compareCard);
  v->addStretch(1);
  return page;
}

QWidget* ScorePage::buildMeasures() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  conditions_ = new LiveInfoCard(QStringLiteral("info"), tr("How it was taken"));
  v->addWidget(conditions_);
  auto* card = new SectionCard(QStringLiteral("stopwatch"), tr("Every measure"));
  card->body()->addWidget(
      label(tr("Each is taken %n time(s), and the best one counts: whatever disturbs a run can only "
               "slow it down. How steady it was: the middle one next to the best.",
               nullptr, lhw::kScoreRounds),
            c.muted));
  measures_ = makeTree({tr("Measure"), tr("Best"), tr("Steady"), tr("Points")});
  measures_->setObjectName(QStringLiteral("ScoreMeasures"));
  measures_->setRootIsDecorated(true);
  measures_->setSelectionMode(QAbstractItemView::NoSelection);
  measures_->setMinimumHeight(1360);
  card->body()->addWidget(measures_);
  v->addWidget(card);
  v->addStretch(1);
  return page;
}

void ScorePage::setExpert(bool expert) {
  expert_ = expert;
  rename_->setVisible(expert);
  setTabVisible(2, expert);
  updateControls();
}

// ---- Taking it ------------------------------------------------------------------

void ScorePage::measure() {
  if (running_) return;
  problem_.clear();
  if (const QString busy = busy_ ? busy_() : QString(); !busy.isEmpty())
    return end(2, busy + QLatin1Char(' ') + tr("Wait for it to end, then measure."), false);
  // The files of another computer say nothing of how fast this one is.
  if (!config_ && !fs_.root().empty())
    return end(2, tr("lhwmon is showing the files of another computer: only this one can be measured."), false);

  lhw::ScoreConfig config = config_.value_or(lhw::ScoreConfig{});
  if (config.processors.empty()) config.processors = lhw::scoreProcessors();
  if (config.fastest.empty()) config.fastest = lhw::scoreFastest(profile_.cpus, config.processors);
  constexpr uint64_t kSpare = uint64_t{256} << 20;
  const uint64_t need = lhw::scoreMemory(config.processors.size(), config) + kSpare;
  if (const auto mem = lhw::readMemInfo(fs_); !config_ && mem && mem->available < need)
    return end(2,
               tr("It needs %1 of free memory, and there is %2. Close some programs and try again.")
                   .arg(fmt::bytes(need), fmt::bytes(mem->available)),
               false);

  before_ = lhw::readProcStat(fs_);
  batteryBefore_ = onBattery(fs_);
  std::string error;
  if (!runner_.start(config, &error))
    return end(2, tr("There is no score for this kind of processor yet (%1).").arg(profile_.arch), false);
  running_ = true;
  still_.emplace();
  roundShown_ = 0;
  shown_.reset();
  status_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().muted.name()));
  status_->setText(tr("Getting ready…"));
  progress_->setValue(0);
  showScore();
  updateControls();
  timer_->start();
}

void ScorePage::stop() {
  if (!running_) return;
  runner_.cancel();
  timer_->stop();
  running_ = false;
  still_.reset();
  end(2, tr("Stopped: there is no score of a part of a run."), true);
}

void ScorePage::tick() {
  if (!runner_.running()) {
    finish();
    return;
  }
  const lhw::ScoreProgress p = runner_.progress();
  progress_->setValue(static_cast<int>(p.done * 1000));
  if (p.measure.empty()) return;
  const lhw::ScoreMeasure* m = lhw::scoreMeasure(p.measure);
  const QString what = m ? partName(m->part) + QStringLiteral(" · ") + jobName(m->job) : tr("Clock of the core");
  status_->setText(tr("Round %1 of %2 · %3").arg(std::min(p.round + 1, p.rounds)).arg(p.rounds).arg(what));
  // After each round, the points so far: they can only grow.
  if (p.round == roundShown_) return;
  roundShown_ = p.round;
  const lhw::ScoreRounds rounds = runner_.rounds();
  const auto points = lhw::scorePoints(rounds);
  showPoints(points ? &*points : nullptr, rounds);
}

void ScorePage::finish() {
  timer_->stop();
  running_ = false;
  still_.reset();
  const lhw::ScoreFindings f = runner_.findings();
  if (!f.error.empty()) return end(2, tr("It could not be taken: %1.").arg(QString::fromStdString(f.error)), false);
  if (!f.right)
    return end(1,
               tr("An answer came out wrong: the processor or the memory is not stable at these settings, and there "
                  "is no score. The stability test can tell more."),
               false);

  lhw::ScoreRun run = describe(profile_, fs_);
  run.rounds = runner_.rounds();
  lhw::ScoreConditions& k = run.conditions;
  const auto after = before_ ? lhw::readProcStat(fs_) : std::nullopt;
  const auto others =
      after ? lhw::othersUsage(before_->all, after->all, f.processorSeconds, ticksPerSecond()) : std::nullopt;
  k.others = lhw::scoreRounded(others.value_or(100));  // unknown counts against it
  k.used = f.used;
  k.present = std::max(f.used, static_cast<int>(lhw::readLogicalCpus(fs_).size()));
  k.granted = f.granted;
  k.largePages = f.largePages;
  k.virtualMachine = f.hiddenVirtualMachine || lhw::saysVirtualMachine(fs_, profile_.dmi);
  k.battery = batteryBefore_ || onBattery(fs_);
  k.clocksAgree = f.clocksAgree;
  k.counterMhz = f.counterMhz;
  const lhw::PowerSettings power = lhw::readPowerSettings(fs_);
  k.governor = power.cpu.governor;
  k.preference = power.cpu.epp;
  k.profile = power.platformProfile.selected;

  // From here on it is the file that counts: what is shown is what it says.
  const std::string text = lhw::writeScore(std::move(run), lhw::scoreSealer());
  QString error;
  const int index = store_.add(QByteArray::fromStdString(text), true, &error);
  if (index >= 0) {
    shown_ = store_.all()[static_cast<size_t>(index)];
  } else if (auto reading = lhw::readScore(text, lhw::scoreAuthority())) {
    shown_ = KeptScore{{}, true, QDateTime::currentDateTime(), {}, QByteArray::fromStdString(text), *reading};
  }
  if (!shown_) return end(2, error, false);
  end(0, index >= 0 ? QString() : tr("The score could not be kept: %1").arg(error), index >= 0);
}

void ScorePage::end(int result, const QString& text, bool good) {
  const auto& c = theme::colors();
  if (!good) problem_ = text;
  status_->setStyleSheet(QStringLiteral("color: %1;").arg((good ? c.muted : c.warn).name()));
  status_->setText(text);
  if (!shown_)  // back to the last one there is
    for (const KeptScore& s : store_.all())
      if (s.mine) shown_ = s;
  fillLists();
  showScore();
  updateControls();
  emit finished(result);
}

QString ScorePage::problem() const { return problem_; }

// ---- Showing it -------------------------------------------------------------------

const KeptScore* ScorePage::other() const {
  const QVariant file = compareBox_->currentData();
  if (!file.isValid()) return nullptr;
  for (const KeptScore& s : store_.all())
    if (s.file == file.toString()) return &s;
  return nullptr;
}

QString ScorePage::title(const KeptScore& s) const {
  if (!s.name.isEmpty()) return s.name;
  return s.mine ? tr("This computer") : computerName(s.reading.run.computer);
}

QStringList ScorePage::reasonsOf(const lhw::ScoreReading& r) {
  QStringList reasons;
  if (!r.addsUp) reasons << tr("Its figures do not add up: no computer is like that.");
  const auto flaws = lhw::scoreFlaws(r.run.conditions);
  for (const lhw::ScoreFlaw f : flaws) reasons << flawText(f, r.run.conditions);
  if (flaws.empty() && standingOf(r) != Standing::Distrust)
    reasons << tr("Nothing disturbed it, and the whole computer took part.");
  reasons << sealText(r);
  if (const int slow = lhw::scoreSlowRounds(r.run.rounds); slow > 0)
    reasons << tr(
        "%n round(s) were clearly slower, because of heat, a power limit or something else at work. They "
        "cost no points.",
        nullptr, slow);
  return reasons;
}

void ScorePage::showPoints(const lhw::ScorePoints* p, const lhw::ScoreRounds& rounds) {
  const KeptScore* o = other();
  const lhw::ScorePoints* q = o ? &o->reading.points : nullptr;
  const QString none = running_ ? QStringLiteral("…") : QStringLiteral("—");
  total_->setText(p ? points(p->total) : none);
  const auto tile = [&](StatCard* card, ScorePart part, const QString& detail) {
    const auto at = static_cast<size_t>(part);
    card->setValue(p ? points(p->parts[at]) : none);
    QStringList text;
    if (!detail.isEmpty()) text << detail;
    if (p && q) text << changeText(q->parts[at], p->parts[at]);
    card->setDetail(text.join(QStringLiteral(" · ")));
  };
  const double clock = bestOf(rounds, lhw::kScoreClock);
  tile(one_, ScorePart::OneCore, clock > 0 ? tr("%1 at work").arg(fmt::mhz(clock)) : QString());
  double times = 0;
  int n = 0;
  for (int t = 0; t < lhw::kScoreTasks; t++) {
    const std::string name = lhw::scoreTaskName(static_cast<lhw::ScoreTask>(t));
    const double one = bestOf(rounds, "one." + name), all = bestOf(rounds, "all." + name);
    if (!(one > 0) || !(all > 0)) continue;
    times += std::log(all / one);
    n++;
  }
  tile(all_, ScorePart::AllCores,
       n == lhw::kScoreTasks ? tr("%1 times one core").arg(fmt::number(std::exp(times / n), 1)) : QString());
  const double read = bestOf(rounds, "memory.read"), far = bestOf(rounds, "access.256M");
  tile(memory_, ScorePart::Memory,
       read > 0 && far > 0 ? QStringLiteral("%1 GB/s · %2 ns").arg(fmt::number(read, 0), fmt::number(far, 0))
                           : QString());

  QList<ScoreChart::Row> rows;
  const auto bar = [&](ScorePart part, ScoreJob job) {
    ScoreChart::Bar b;
    b.points = p ? lhw::scoreJobPoints(*p, part, job) : 0;
    b.other = p && q ? lhw::scoreJobPoints(*q, part, job) : 0;
    b.color = static_cast<int>(part);
    if (!p) return b;
    QStringList tip;
    tip << (part == ScorePart::Memory ? jobName(job) : jobName(job) + QStringLiteral(" · ") + partName(part)) +
               QStringLiteral(": ") + tr("%1 points").arg(points(b.points));
    tip << jobText(job);
    if (b.other > 0) tip << tr("%1 of %2: %3 points").arg(changeText(b.other, b.points), title(*o), points(b.other));
    QStringList values;
    for (const lhw::ScoreMeasure& m : lhw::scoreMeasures())
      if (m.part == part && m.job == job)
        values << measureName(QString::fromStdString(m.id)) + QStringLiteral(" ") + valueText(m, bestOf(rounds, m.id));
    tip << values.join(QStringLiteral(" · "));
    b.tip = tip.join(QLatin1Char('\n'));
    return b;
  };
  for (const ScoreJob job : coreJobs())
    rows << ScoreChart::Row{jobName(job), {bar(ScorePart::OneCore, job), bar(ScorePart::AllCores, job)}};
  for (const ScoreJob job : jobsOf(ScorePart::Memory))
    rows << ScoreChart::Row{jobName(job), {bar(ScorePart::Memory, job)}};
  chart_->setRows(rows);
  QString note = legendText({{partName(ScorePart::OneCore), ScoreChart::barColor(0)},
                             {partName(ScorePart::AllCores), ScoreChart::barColor(1)}});
  if (p && q)
    note += QStringLiteral(" &nbsp; <span style=\"color:%1\"><b>|</b></span>&nbsp;%2")
                .arg(theme::colors().text.name(), title(*o).toHtmlEscaped());
  chartCard_->setNote(note);
}

void ScorePage::showScore() {
  const KeptScore* s = shown_ ? &*shown_ : nullptr;
  resultCard_->setVisible(s || running_);
  tiles_->setVisible(s || running_);
  chartCard_->setVisible(s || running_);
  showPoints(s ? &s->reading.points : nullptr, s ? s->reading.run.rounds : lhw::ScoreRounds{});
  showMeasures();
  verdictIcon_->setVisible(s != nullptr);
  verdict_->setVisible(s != nullptr);
  reasons_->setVisible(s != nullptr);
  save_->setVisible(s != nullptr);
  if (!s) {
    computer_->setText(shortProcessor(profile_.cpu.model));
    taken_->setText(running_ ? tr("The points so far: they grow until the last round.") : QString());
    return;
  }

  const lhw::ScoreRun& run = s->reading.run;
  computer_->setText(QString::fromStdString(run.computer.processor));
  QStringList when;
  if (!s->name.isEmpty()) when << s->name.toHtmlEscaped();
  when << (s->mine ? QLocale().toString(s->when, QLocale::ShortFormat)
                   : QLocale().toString(QDate::fromString(QString::fromStdString(run.month), QStringLiteral("yyyy-MM")),
                                        QStringLiteral("MMMM yyyy")));
  if (const KeptScore* o = other())
    when << QStringLiteral("<span style=\"color:%1\">%2</span> %3")
                .arg(changeColor(o->reading.points.total, s->reading.points.total).name(),
                     changeText(o->reading.points.total, s->reading.points.total),
                     tr("next to %1").arg(title(*o).toHtmlEscaped()));
  taken_->setText(when.join(QStringLiteral(" · ")));

  const Standing standing = standingOf(s->reading);
  const QColor color = standingColor(standing);
  icons::setLabelIcon(verdictIcon_, standingIcon(standing), color, 18);
  verdict_->setText(standingText(standing));
  verdict_->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(color.name()));
  QString html;
  for (const QString& r : reasonsOf(s->reading))
    html += QStringLiteral("<p style=\"margin-top:0px; margin-bottom:6px;\">%1</p>").arg(r.toHtmlEscaped());
  reasons_->setText(html);
}

void ScorePage::showMeasures() {
  measures_->clear();
  conditions_->clearMarks();
  conditions_->setVisible(shown_.has_value());
  if (!shown_) {
    sayWhyEmpty(measures_, tr("No score yet: press Measure."));
    return;
  }
  const lhw::ScoreRun& run = shown_->reading.run;
  const lhw::ScoreConditions& k = run.conditions;
  const auto row = [this](const char* key, const QString& field, const QString& value) {
    if (!value.isEmpty()) conditions_->setRow(QLatin1String(key), field, value);
  };
  const auto text = [](const std::string& s) { return QString::fromStdString(s); };
  row("processor", tr("Processor"), text(run.computer.processor));
  row("cores", tr("Cores"), fmt::coresAndThreads(run.computer.cores, run.computer.threads));
  row("memory", tr("Memory"), text(run.computer.memory));
  row("model", tr("Computer"), text(run.computer.model));
  row("system", tr("System"),
      QStringList({text(run.software.system), text(run.software.kernel)}).join(QStringLiteral(" · ")));
  row("lhwmon", tr("lhwmon"),
      QStringList({text(run.software.version), text(run.software.package), text(run.software.code)})
          .join(QStringLiteral(" · ")));
  row("others", tr("Other programs"), tr("%1 % of the processor").arg(fmt::number(k.others, 1)));
  row("used", tr("Logical processors"), tr("%1 of %2").arg(k.used).arg(k.present));
  row("granted", tr("Given by the system"), tr("%1 % of the time").arg(fmt::number(k.granted, 1)));
  row("clock", tr("Clock of the core at work"), fmt::mhz(bestOf(run.rounds, lhw::kScoreClock)));
  row("counter", tr("Counter of the processor"), fmt::mhz(k.counterMhz));
  row("power", tr("Power saving"),
      QStringList({text(k.governor), text(k.preference), text(k.profile)})
          .filter(QRegularExpression(QStringLiteral(".")))
          .join(QStringLiteral(" · ")));
  row("rounds", tr("Slow rounds"), tr("%1 of %2").arg(lhw::scoreSlowRounds(run.rounds)).arg(lhw::kScoreRounds));
  conditions_->hideUnmarked();

  QFont bold = measures_->font();
  bold.setBold(true);
  const lhw::ScorePoints& p = shown_->reading.points;
  for (const ScorePart part : kParts) {
    auto* top = new QTreeWidgetItem(measures_, {partName(part), {}, {}, points(p.parts[static_cast<size_t>(part)])});
    top->setFont(0, bold);
    top->setFont(3, bold);
    alignNumbers(top, 1, 3);
    for (const ScoreJob job : jobsOf(part)) {
      auto* middle = new QTreeWidgetItem(top, {jobName(job), {}, {}, points(lhw::scoreJobPoints(p, part, job))});
      middle->setToolTip(0, jobText(job));
      alignNumbers(middle, 1, 3);
      QList<const lhw::ScoreMeasure*> of;
      for (const lhw::ScoreMeasure& m : lhw::scoreMeasures())
        if (m.part == part && m.job == job) of << &m;
      for (const lhw::ScoreMeasure* m : of) {
        std::vector<double> values = run.rounds.at(m->id);
        const double best = lhw::scoreBest(*m, values);
        std::sort(values.begin(), values.end());
        const double half = values[values.size() / 2];
        QTreeWidgetItem* item = middle;  // a job of one measure needs no line of its own for it
        if (of.size() > 1) {
          item = new QTreeWidgetItem(middle, {measureName(QString::fromStdString(m->id))});
          item->setText(3, points(lhw::scoreWorth(*m, best)));
          alignNumbers(item, 1, 3);
        }
        item->setText(1, valueText(*m, best));
        item->setText(2, fmt::number(100 * (m->higherIsBetter ? half / best : best / half), 0) + QStringLiteral(" %"));
        item->setForeground(2, theme::colors().muted);
      }
      middle->setExpanded(true);
    }
    top->setExpanded(true);
  }
}

void ScorePage::fillLists() {
  const auto& scores = store_.all();
  // The highest first.
  std::vector<size_t> order(scores.size());
  for (size_t i = 0; i < order.size(); i++) order[i] = i;
  std::stable_sort(order.begin(), order.end(), [&scores](size_t a, size_t b) {
    return scores[a].reading.points.total > scores[b].reading.points.total;
  });
  list_->clear();
  QFont bold = list_->font();
  bold.setBold(true);
  for (const size_t i : order) {
    const KeptScore& s = scores[i];
    const lhw::ScorePoints& p = s.reading.points;
    const Standing standing = standingOf(s.reading);
    auto* item = new QTreeWidgetItem(list_);
    item->setText(0, title(s));
    item->setIcon(0, icons::icon(standingIcon(standing), standingColor(standing)));
    item->setToolTip(0, standingText(standing));
    item->setText(1, s.mine ? QLocale().toString(s.when, QLocale::ShortFormat)
                            : QLocale().toString(QDate::fromString(QString::fromStdString(s.reading.run.month),
                                                                   QStringLiteral("yyyy-MM")),
                                                 QStringLiteral("MMM yyyy")));
    for (int part = 0; part < lhw::kScoreParts; part++)
      item->setText(2 + part, points(p.parts[static_cast<size_t>(part)]));
    item->setText(5, points(p.total));
    item->setFont(5, bold);
    alignNumbers(item, 1, 5);
    item->setData(0, Qt::UserRole, static_cast<int>(i));
    if (shown_ && s.file == shown_->file) item->setFont(0, bold);
  }
  sayWhyEmpty(list_, tr("No scores yet: press Measure on the Score tab, or add the file of another computer."));

  const auto fill = [&](QComboBox* box, bool nothing, const QString& without) {
    const QVariant was = box->currentData();
    const QSignalBlocker block(box);
    box->clear();
    if (nothing) box->addItem(tr("Nothing"));
    for (size_t i = scores.size(); i-- > 0;) {
      const KeptScore& s = scores[i];
      if (s.file == without) continue;
      const QString when = s.mine ? QLocale().toString(s.when, QLocale::ShortFormat) : QString();
      QStringList parts{title(s)};
      if (!when.isEmpty()) parts << when;
      parts << tr("%1 points").arg(points(s.reading.points.total));
      box->addItem(parts.join(QStringLiteral(" · ")), s.file);
    }
    const int at = was.isValid() ? box->findData(was) : -1;
    box->setCurrentIndex(std::max(at, 0));
    box->setEnabled(box->count() > 1);
  };
  fill(compareBox_, true, shown_ ? shown_->file : QString());
  const bool first = !leftBox_->currentData().isValid();
  fill(leftBox_, false, {});
  fill(rightBox_, false, {});
  // At first the newest of this computer on the right, and the one before it on
  // the left; without another, somebody else's.
  if (first && !scores.empty()) {
    std::vector<QString> wanted;
    for (const bool mine : {true, false})
      for (size_t i = scores.size(); i-- > 0;)
        if (scores[i].mine == mine) wanted.push_back(scores[i].file);
    const QSignalBlocker left(leftBox_), right(rightBox_);
    rightBox_->setCurrentIndex(rightBox_->findData(wanted.front()));
    leftBox_->setCurrentIndex(leftBox_->findData(wanted[wanted.size() > 1 ? 1 : 0]));
  }
  showComparison();
  updateControls();
}

void ScorePage::showComparison() {
  comparison_->clear();
  const auto find = [this](const QComboBox* box) -> const KeptScore* {
    for (const KeptScore& s : store_.all())
      if (s.file == box->currentData().toString()) return &s;
    return nullptr;
  };
  const KeptScore* a = find(leftBox_);
  const KeptScore* b = find(rightBox_);
  // Two of this computer are told apart by their date.
  const auto heading = [this](const KeptScore* s) {
    if (!s) return QString();
    return s->mine && s->name.isEmpty() ? QLocale().toString(s->when, QLocale::ShortFormat) : title(*s);
  };
  comparison_->headerItem()->setText(1, heading(a));
  comparison_->headerItem()->setText(2, heading(b));
  if (!a || !b || store_.all().size() < 2) {
    for (const int column : {1, 2}) comparison_->headerItem()->setText(column, QString());
    sayWhyEmpty(comparison_, tr("There is nothing to compare yet."));
    return;
  }
  QFont bold = comparison_->font();
  bold.setBold(true);
  const auto fill = [](QTreeWidgetItem* item, const QString& name, double left, double right) {
    item->setText(0, name);
    item->setText(1, points(left));
    item->setText(2, points(right));
    item->setText(3, changeText(left, right));
    item->setForeground(3, changeColor(left, right));
    alignNumbers(item, 1, 3);
  };
  const lhw::ScorePoints &p = a->reading.points, &q = b->reading.points;
  auto* total = new QTreeWidgetItem(comparison_);
  fill(total, tr("All of it"), p.total, q.total);
  for (int i = 0; i < 4; i++) total->setFont(i, bold);
  for (const ScorePart part : kParts) {
    const auto at = static_cast<size_t>(part);
    auto* top = new QTreeWidgetItem(comparison_);
    fill(top, partName(part), p.parts[at], q.parts[at]);
    top->setFont(0, bold);
    for (const ScoreJob job : jobsOf(part)) {
      auto* item = new QTreeWidgetItem(top);
      fill(item, jobName(job), lhw::scoreJobPoints(p, part, job), lhw::scoreJobPoints(q, part, job));
      item->setToolTip(0, jobText(job));
    }
    top->setExpanded(true);
  }
}

std::optional<size_t> ScorePage::selected() const {
  const auto items = list_->selectedItems();
  if (items.isEmpty()) return std::nullopt;
  const QVariant i = items.first()->data(0, Qt::UserRole);
  if (!i.isValid() || i.toInt() < 0 || i.toInt() >= static_cast<int>(store_.all().size())) return std::nullopt;
  return static_cast<size_t>(i.toInt());
}

void ScorePage::updateControls() {
  startStop_->setText(running_ ? tr("Stop") : tr("Measure"));
  progress_->setVisible(running_);
  compareBox_->setEnabled(!running_ && compareBox_->count() > 1);
  const bool any = selected().has_value();
  for (QPushButton* b : {open_, rename_, remove_, saveListed_}) b->setEnabled(any && !running_);
  if (!running_ && status_->text().isEmpty()) {
    status_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().muted.name()));
    status_->setText(
        tr("It takes a little more than a minute. Close the other programs first, and leave the computer alone."));
  }
}

// ---- Files --------------------------------------------------------------------------

void ScorePage::addFile() {
  const QStringList files = QFileDialog::getOpenFileNames(
      this, tr("Add scores"), app::startFolder(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)),
      tr("Scores (*.json);;All files (*)"));
  QStringList problems;
  int last = -1;
  for (const QString& name : files) {
    QFile f(name);
    QString error;
    int index = -1;
    if (!f.open(QIODevice::ReadOnly)) {
      error = f.errorString();
    } else {
      const QByteArray text = f.read(static_cast<qint64>(lhw::kLargestScoreFile) + 1);
      index = store_.find(text);
      if (index < 0) index = store_.add(text, false, &error);
    }
    if (index >= 0)
      last = index;
    else
      problems << QStringLiteral("%1: %2").arg(QFileInfo(name).fileName(), error);
  }
  if (last >= 0) {
    fillLists();
    for (int i = 0; i < list_->topLevelItemCount(); i++)
      if (list_->topLevelItem(i)->data(0, Qt::UserRole).toInt() == last) list_->setCurrentItem(list_->topLevelItem(i));
    showScore();
  }
  if (!problems.isEmpty()) QMessageBox::warning(this, tr("Add scores"), problems.join(QLatin1Char('\n')));
}

void ScorePage::saveFile(const KeptScore& score) {
  const QByteArray text = score.text;  // the list may change under the dialog
  QString name = computerName(score.reading.run.computer).toLower();
  static const QRegularExpression other(QStringLiteral("[^a-z0-9]+"));
  name.replace(other, QStringLiteral("-"));
  while (name.endsWith(QLatin1Char('-'))) name.chop(1);

  QDialog dialog(this);
  dialog.setWindowTitle(tr("Save the score"));
  auto* v = new QVBoxLayout(&dialog);
  v->setSpacing(12);
  auto* what = label(tr("This is all that the file holds. There is no name in it, no serial number, no address, and no "
                        "more of the date than the month. lhwmon sends it nowhere: take it where you like."),
                     theme::colors().muted);
  v->addWidget(what);
  auto* view = new QPlainTextEdit(QString::fromUtf8(text));
  view->setReadOnly(true);
  view->setLineWrapMode(QPlainTextEdit::NoWrap);
  view->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  view->setMinimumSize(640, 360);
  view->setAccessibleName(tr("What the file holds"));
  v->addWidget(view, 1);
  auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
  buttons->button(QDialogButtonBox::Save)->setText(tr("Save…"));
  buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
  connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  v->addWidget(buttons);
  buttons->button(QDialogButtonBox::Save)->setDefault(true);
  buttons->button(QDialogButtonBox::Save)->setFocus();
  if (dialog.exec() != QDialog::Accepted) return;

  const QString dir = app::startFolder(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
  const QString file = QFileDialog::getSaveFileName(
      this, tr("Save the score"), QDir(dir).filePath(QStringLiteral("lhwmon-score-%1.json").arg(name)),
      tr("Scores (*.json)"));
  if (file.isEmpty()) return;
  QSaveFile f(file);
  if (!f.open(QIODevice::WriteOnly) || f.write(text) != text.size() || !f.commit())
    QMessageBox::warning(this, tr("Save the score"), f.errorString());
}

void ScorePage::renameSelected() {
  const auto i = selected();
  if (!i) return;
  bool ok = false;
  const QString name = QInputDialog::getText(
      this, tr("Rename the score"), tr("Name, e.g. what was changed before it. It is not written in the file:"),
      QLineEdit::Normal, store_.all()[*i].name, &ok);
  if (!ok) return;
  QString error;
  if (!store_.rename(static_cast<int>(*i), name, &error)) QMessageBox::warning(this, tr("Rename the score"), error);
  if (shown_ && shown_->file == store_.all()[*i].file) shown_->name = store_.all()[*i].name;
  fillLists();
  showScore();
}

void ScorePage::deleteSelected() {
  const auto i = selected();
  if (!i) return;
  const KeptScore& s = store_.all()[*i];
  if (QMessageBox::question(this, tr("Delete the score"),
                            tr("Delete the score of %1 points of %2?").arg(points(s.reading.points.total), title(s))) !=
      QMessageBox::Yes)
    return;
  const QString file = s.file;
  QString error;
  if (!store_.remove(static_cast<int>(*i), &error)) QMessageBox::warning(this, tr("Delete the score"), error);
  if (shown_ && shown_->file == file) {
    shown_.reset();
    for (const KeptScore& k : store_.all())
      if (k.mine) shown_ = k;
  }
  fillLists();
  showScore();
}

QString ScorePage::resultsText() const {
  if (!shown_) return {};
  const lhw::ScoreReading& r = shown_->reading;
  const lhw::ScorePoints& p = r.points;
  QStringList lines;
  lines << tr("%1: %2 points (scale %3, experimental)")
               .arg(QString::fromStdString(r.run.computer.processor), points(p.total), QLatin1String(lhw::kScoreScale));
  const auto line = [](const QString& name, const QString& a, const QString& b = {}) {
    QString text = QStringLiteral("  ") + name.leftJustified(22) + a.rightJustified(12);
    return b.isEmpty() ? text : text + b.rightJustified(16);
  };
  lines << QString() << line({}, partName(ScorePart::OneCore), partName(ScorePart::AllCores));
  for (const ScoreJob job : coreJobs())
    lines << line(jobName(job), points(lhw::scoreJobPoints(p, ScorePart::OneCore, job)),
                  points(lhw::scoreJobPoints(p, ScorePart::AllCores, job)));
  lines << line(tr("All of it"), points(p.parts[0]), points(p.parts[1])) << QString();
  for (const ScoreJob job : jobsOf(ScorePart::Memory))
    lines << line(jobName(job), points(lhw::scoreJobPoints(p, ScorePart::Memory, job)));
  lines << line(partName(ScorePart::Memory), points(p.parts[2])) << QString();
  lines << standingText(standingOf(r)) + QStringLiteral(":");
  for (const QString& reason : reasonsOf(r)) lines << QStringLiteral("  ") + reason;
  return lines.join(QLatin1Char('\n'));
}
