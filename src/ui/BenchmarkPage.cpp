#include "BenchmarkPage.h"

#include <unistd.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSaveFile>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <thread>

#include "AppControl.h"
#include "Format.h"
#include "ProcStats.h"
#include "Theme.h"

namespace {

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
  for (int i = 1; i < headers.size(); i++) h->setSectionResizeMode(i, QHeaderView::ResizeToContents);
  return t;
}

const QList<lhw::BenchGroup> kGroups = {lhw::BenchGroup::Memory, lhw::BenchGroup::Cache, lhw::BenchGroup::Processor,
                                        lhw::BenchGroup::Crypto, lhw::BenchGroup::Compression};

QString groupKey(lhw::BenchGroup g) {
  switch (g) {
    case lhw::BenchGroup::Memory:
      return QStringLiteral("memory");
    case lhw::BenchGroup::Cache:
      return QStringLiteral("cache");
    case lhw::BenchGroup::Processor:
      return QStringLiteral("cpu");
    case lhw::BenchGroup::Crypto:
      return QStringLiteral("crypto");
    case lhw::BenchGroup::Compression:
      return QStringLiteral("compress");
  }
  return {};
}

// "+12.5 %", coloured: better green, worse red, within 2 % plain.
void setChange(QTreeWidgetItem* item, int column, const lhw::BenchSpec& spec, double before, double now) {
  const auto& c = theme::colors();
  if (!(before > 0) || !(now > 0)) {
    item->setText(column, QStringLiteral("—"));
    item->setForeground(column, c.faint);
    return;
  }
  const double change = lhw::benchChange(spec, before, now);
  item->setText(column,
                (change >= 0 ? QStringLiteral("+") : QString()) + fmt::number(change, 1) + QStringLiteral(" %"));
  item->setForeground(column, std::abs(change) < 2 ? c.muted : change > 0 ? c.ok : c.danger);
  item->setToolTip(column, BenchmarkPage::valueText(spec, before));
}

// Above this share of the processor, other programs slow the tests down
// enough to mislead a comparison.
constexpr double kOthersLimit = 5;

double ownCpuSeconds() {
  timespec t{};
  ::clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
  return static_cast<double>(t.tv_sec) + static_cast<double>(t.tv_nsec) / 1e9;
}

}  // namespace

BenchmarkPage::BenchmarkPage(const SystemProfile& profile, lhw::SysFs fs, QWidget* parent)
    : TabbedPage(parent), profile_(profile), fs_(std::move(fs)) {
  loadRuns();
  addTab(QStringLiteral("run"), tr("Run"), buildRun());
  addTab(QStringLiteral("saved"), tr("Saved"), buildSaved());
  timer_ = new QTimer(this);
  timer_->setInterval(200);
  connect(timer_, &QTimer::timeout, this, &BenchmarkPage::tick);
  // The newest saved run is on show until a new one is made.
  if (!runs_.empty()) {
    current_ = static_cast<int>(runs_.size()) - 1;
    for (const auto& [id, value] : runs_.back().values) {
      lhw::BenchResult r;
      r.id = id;
      r.value = value;
      results_.push_back(r);
    }
    resultThreads_ = runs_.back().threads;
  }
  fillCompareBoxes();
  refreshSaved();
  showResults();
  updateControls();
}

BenchmarkPage::~BenchmarkPage() { runner_.cancel(); }

QString BenchmarkPage::testName(const QString& id) {
  static const QHash<QString, const char*> names = {
      {QStringLiteral("memory.read"), QT_TR_NOOP("Memory read")},
      {QStringLiteral("memory.write"), QT_TR_NOOP("Memory write")},
      {QStringLiteral("memory.copy"), QT_TR_NOOP("Memory copy")},
      {QStringLiteral("memory.latency"), QT_TR_NOOP("Memory latency")},
      {QStringLiteral("cache.l1.read"), QT_TR_NOOP("L1 cache read")},
      {QStringLiteral("cache.l2.read"), QT_TR_NOOP("L2 cache read")},
      {QStringLiteral("cache.l3.read"), QT_TR_NOOP("L3 cache read")},
      {QStringLiteral("cache.l1.latency"), QT_TR_NOOP("L1 cache latency")},
      {QStringLiteral("cache.l2.latency"), QT_TR_NOOP("L2 cache latency")},
      {QStringLiteral("cache.l3.latency"), QT_TR_NOOP("L3 cache latency")},
      {QStringLiteral("cpu.integer.single"), QT_TR_NOOP("Integer, one thread")},
      {QStringLiteral("cpu.integer.multi"), QT_TR_NOOP("Integer, all threads")},
      {QStringLiteral("cpu.fma.single"), QT_TR_NOOP("Floating point, one thread")},
      {QStringLiteral("cpu.fma.multi"), QT_TR_NOOP("Floating point, all threads")},
      {QStringLiteral("crypto.aes256"), QT_TR_NOOP("AES-256 encryption")},
      {QStringLiteral("crypto.sha3-256"), QT_TR_NOOP("SHA3-256 hashing")},
      {QStringLiteral("compress.pack"), QT_TR_NOOP("Compression")},
      {QStringLiteral("compress.unpack"), QT_TR_NOOP("Decompression")},
  };
  const auto it = names.constFind(id);
  return it == names.constEnd() ? id : tr(it.value());
}

QString BenchmarkPage::groupName(lhw::BenchGroup group) {
  switch (group) {
    case lhw::BenchGroup::Memory:
      return tr("Memory");
    case lhw::BenchGroup::Cache:
      return tr("Caches");
    case lhw::BenchGroup::Processor:
      return tr("Processor");
    case lhw::BenchGroup::Crypto:
      return tr("Cryptography");
    case lhw::BenchGroup::Compression:
      return tr("Compression");
  }
  return {};
}

QString BenchmarkPage::valueText(const lhw::BenchSpec& spec, double value) {
  if (!(value > 0)) return QStringLiteral("—");
  // Three significant digits, at least none after the point for big ones.
  const int decimals = value >= 100 ? 0 : value >= 10 ? 1 : 2;
  return fmt::number(value, decimals) + QLatin1Char(' ') + QString::fromLatin1(spec.unit);
}

QString BenchmarkPage::detailText(const lhw::BenchSpec& spec, const lhw::BenchResult& r, int threads) {
  QStringList parts;
  if (r.workingSet > 0) {
    const QString size = fmt::bytes(r.workingSet, 0);
    parts << (r.perThread ? tr("%1 per thread").arg(size) : size);
  }
  if (r.ratio > 0) parts << tr("ratio %1 : 1").arg(fmt::number(r.ratio, 2));
  if (QLatin1String(spec.id) == QLatin1String("crypto.aes256"))
    parts << (r.engine.empty() ? tr("no AES instructions: plain code") : QString::fromStdString(r.engine));
  if (spec.allThreads && threads > 0) parts << tr("%n thread(s)", nullptr, threads);
  return parts.join(QStringLiteral(" · "));
}

QWidget* BenchmarkPage::buildRun() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  QSettings st;

  auto* card = new SectionCard(QStringLiteral("stopwatch"), tr("Benchmarks"));
  card->body()->addWidget(
      label(tr("Measures how fast the memory, the caches and the processor are. Each run is saved, so you can "
               "compare it after changing settings, memory timings or cooling. Close other programs first: "
               "they slow the results down."),
            c.muted));

  // Expert: which groups, threads, time per test.
  settings_ = new QWidget;
  auto* g = new QGridLayout(settings_);
  g->setContentsMargins(0, 4, 0, 0);
  g->setHorizontalSpacing(10);
  g->setVerticalSpacing(8);
  auto* choices = new QHBoxLayout;
  choices->setSpacing(18);
  for (lhw::BenchGroup group : kGroups) {
    auto* box = new QCheckBox(groupName(group));
    box->setChecked(st.value(QStringLiteral("benchmark/") + groupKey(group), true).toBool());
    connect(box, &QCheckBox::toggled, this, [this, group](bool on) {
      QSettings().setValue(QStringLiteral("benchmark/") + groupKey(group), on);
      updateControls();
    });
    groups_.append(box);
    choices->addWidget(box);
  }
  choices->addStretch(1);
  g->addLayout(choices, 0, 0, 1, 6);
  const int cpus = std::max(1, static_cast<int>(std::thread::hardware_concurrency()));
  threads_ = new QSpinBox;
  threads_->setRange(1, cpus);
  threads_->setValue(std::clamp(st.value(QStringLiteral("benchmark/threads"), cpus).toInt(), 1, cpus));
  threads_->setToolTip(tr("Threads for the tests that use all of them (this machine has %n).", nullptr, cpus));
  seconds_ = new QDoubleSpinBox;
  seconds_->setRange(0.2, 30);
  seconds_->setDecimals(1);
  seconds_->setSingleStep(0.5);
  seconds_->setSuffix(QStringLiteral(" s"));
  seconds_->setValue(std::clamp(st.value(QStringLiteral("benchmark/seconds"), 1.0).toDouble(), 0.2, 30.0));
  seconds_->setToolTip(tr("How long each test measures: longer is steadier."));
  connect(threads_, &QSpinBox::valueChanged, this,
          [](int n) { QSettings().setValue(QStringLiteral("benchmark/threads"), n); });
  connect(seconds_, &QDoubleSpinBox::valueChanged, this,
          [](double s) { QSettings().setValue(QStringLiteral("benchmark/seconds"), s); });
  g->addWidget(label(tr("Threads"), c.muted, false), 1, 0);
  g->addWidget(threads_, 1, 1);
  g->addWidget(label(tr("Time per test"), c.muted, false), 1, 2);
  g->addWidget(seconds_, 1, 3);
  g->setColumnStretch(5, 1);
  card->body()->addWidget(settings_);

  auto* row = new QHBoxLayout;
  row->setSpacing(10);
  row->addWidget(label(tr("Compare with"), c.muted, false));
  compareBox_ = new QComboBox;
  compareBox_->setMinimumWidth(260);
  connect(compareBox_, &QComboBox::currentIndexChanged, this, [this] { showResults(); });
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
      start(false);
  });
  row->addWidget(startStop_);
  card->body()->addLayout(row);

  progress_ = new QProgressBar;
  progress_->setTextVisible(false);
  progress_->setFixedHeight(6);
  card->body()->addWidget(progress_);
  status_ = label({}, c.muted);
  card->body()->addWidget(status_);
  v->addWidget(card);

  auto* resultsCard = new SectionCard(QStringLiteral("chart"), tr("Results"));
  resultsTree_ = makeTree({tr("Test"), tr("Result"), tr("Compared"), tr("Details")});
  resultsTree_->setRootIsDecorated(true);
  resultsTree_->setSelectionMode(QAbstractItemView::NoSelection);
  resultsTree_->setMinimumHeight(690);  // every test without scrolling
  resultsCard->body()->addWidget(resultsTree_);
  v->addWidget(resultsCard);
  v->addStretch(1);
  return page;
}

QWidget* BenchmarkPage::buildSaved() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);

  auto* card = new SectionCard(QStringLiteral("record"), tr("Saved runs"));
  runsTree_ = makeTree({tr("Date"), tr("Name"), tr("Processor"), tr("Threads"), tr("System")});
  runsTree_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  runsTree_->header()->setSectionResizeMode(2, QHeaderView::Stretch);
  runsTree_->setSelectionMode(QAbstractItemView::SingleSelection);
  runsTree_->setMinimumHeight(200);
  connect(runsTree_, &QTreeWidget::itemDoubleClicked, this, [this] {
    if (expert_) renameSelected();
  });
  card->body()->addWidget(runsTree_);

  // Expert: name, delete, move between machines.
  runButtons_ = new QWidget;
  auto* buttons = new QHBoxLayout(runButtons_);
  buttons->setContentsMargins(0, 0, 0, 0);
  buttons->setSpacing(8);
  auto addButton = [buttons, this](const QString& text, void (BenchmarkPage::*slot)()) {
    auto* b = new QPushButton(text);
    b->setCursor(Qt::PointingHandCursor);
    connect(b, &QPushButton::clicked, this, slot);
    buttons->addWidget(b);
    return b;
  };
  auto* rename = addButton(tr("Rename…"), &BenchmarkPage::renameSelected);
  auto* remove = addButton(tr("Delete"), &BenchmarkPage::deleteSelected);
  buttons->addStretch(1);
  addButton(tr("Import…"), &BenchmarkPage::importRuns)
      ->setToolTip(tr("Add the runs saved on another machine, to compare with this one."));
  addButton(tr("Export…"), &BenchmarkPage::exportRuns);
  auto selectionChanged = [this, rename, remove] {
    const bool any = runsTree_->currentItem() != nullptr && runsTree_->currentItem()->isSelected();
    rename->setEnabled(any);
    remove->setEnabled(any);
  };
  connect(runsTree_, &QTreeWidget::itemSelectionChanged, this, selectionChanged);
  selectionChanged();
  card->body()->addWidget(runButtons_);
  v->addWidget(card);

  auto* compareCard = new SectionCard(QStringLiteral("layers"), tr("Side by side"));
  auto* row = new QHBoxLayout;
  row->setSpacing(10);
  leftBox_ = new QComboBox;
  leftBox_->setAccessibleName(tr("Run to compare"));
  rightBox_ = new QComboBox;
  rightBox_->setAccessibleName(tr("Compare with"));
  for (QComboBox* b : {leftBox_, rightBox_}) {
    b->setMinimumWidth(240);
    connect(b, &QComboBox::currentIndexChanged, this, [this] { showComparison(); });
  }
  row->addWidget(leftBox_, 1);
  row->addWidget(label(tr("against"), c.muted, false));
  row->addWidget(rightBox_, 1);
  compareCard->body()->addLayout(row);
  comparison_ = makeTree({tr("Test"), QString(), QString(), tr("Change")});
  comparison_->setRootIsDecorated(true);
  comparison_->setSelectionMode(QAbstractItemView::NoSelection);
  comparison_->setMinimumHeight(690);
  compareCard->body()->addWidget(comparison_);
  v->addWidget(compareCard);
  v->addStretch(1);
  return page;
}

void BenchmarkPage::setExpert(bool expert) {
  expert_ = expert;
  settings_->setVisible(expert);
  runButtons_->setVisible(expert);
  resultsTree_->setColumnHidden(3, !expert);
  runsTree_->setColumnHidden(4, !expert);
  updateControls();
}

void BenchmarkPage::runAll() { start(true); }

void BenchmarkPage::start(bool all) {
  if (running_) return;
  lhw::BenchConfig config;
  // Basic mode runs everything, on every thread, a second a test.
  const bool chosen = expert_ && !all;
  for (const auto& spec : lhw::benchTests()) {
    if (!chosen || groups_[kGroups.indexOf(spec.group)]->isChecked()) config.tests.emplace_back(spec.id);
  }
  config.threads = chosen ? threads_->value() : 0;
  config.secondsPerTest = chosen ? seconds_->value() : 1.0;
  config.caches = profile_.cpu.caches;
  // A buffer far bigger than any cache, but never a big share of what is free.
  uint64_t memory = uint64_t{512} << 20;
  if (const auto mem = lhw::readMemInfo(fs_); mem && mem->available > 0)
    memory = std::clamp<uint64_t>(mem->available / 4, uint64_t{64} << 20, memory);
  config.memoryBytes = memory;
  std::string error;
  if (!runner_.start(config, &error)) {
    status_->setText(tr("Could not start: %1").arg(QString::fromStdString(error)));
    emit finished(2);
    return;
  }
  running_ = true;
  still_.emplace();
  warning_.clear();
  const auto stat = lhw::readProcStat(fs_);
  cpuBefore_ = stat ? std::optional(stat->all) : std::nullopt;
  ownBefore_ = ownCpuSeconds();
  status_->setStyleSheet(QStringLiteral("color: %1;").arg(theme::colors().muted.name()));
  results_.clear();
  current_ = -1;
  resultThreads_ = runner_.threads();
  progress_->setRange(0, static_cast<int>(config.tests.size()));
  progress_->setValue(0);
  fillCompareBoxes();
  showResults();
  updateControls();
  timer_->start();
}

void BenchmarkPage::stop() {
  if (!running_) return;
  runner_.cancel();
  timer_->stop();
  running_ = false;
  still_.reset();
  results_ = runner_.results();
  status_->setText(tr("Stopped: the results of a partial run are not saved."));
  showResults();
  updateControls();
  emit finished(2);
}

void BenchmarkPage::tick() {
  const lhw::BenchProgress p = runner_.progress();
  progress_->setValue(p.done);
  if (!p.current.empty()) {
    status_->setText(
        tr("Measuring %1 (%2 of %3)…").arg(testName(QString::fromStdString(p.current))).arg(p.done + 1).arg(p.total));
  }
  const auto now = runner_.results();
  if (now.size() != results_.size()) {
    results_ = now;
    showResults();
  }
  if (!runner_.running()) finish();
}

void BenchmarkPage::finish() {
  timer_->stop();
  running_ = false;
  still_.reset();
  results_ = runner_.results();
  bool allOk = true;
  lhw::BenchRun run;
  run.time = QDateTime::currentSecsSinceEpoch();
  run.cpu = profile_.cpu.model;
  run.system =
      profile_.os.prettyName + (profile_.kernel.release.empty() ? std::string() : ", " + profile_.kernel.release);
  run.threads = resultThreads_;
  for (const auto& r : results_) {
    if (r.ok)
      run.values[r.id] = r.value;
    else
      allOk = false;
  }
  const auto stat = cpuBefore_ ? lhw::readProcStat(fs_) : std::nullopt;
  const auto others = stat ? lhw::othersUsage(*cpuBefore_, stat->all, ownCpuSeconds() - ownBefore_,
                                              static_cast<double>(::sysconf(_SC_CLK_TCK)))
                           : std::nullopt;
  if (others && *others > kOthersLimit)
    warning_ = tr("Other programs were using %1 % of the processor meanwhile: the results may be lower than they "
                  "should. Close them and run the tests again.")
                   .arg(fmt::number(*others, 0));
  QString saveError;
  if (!run.values.empty()) {
    runs_.push_back(run);
    current_ = static_cast<int>(runs_.size()) - 1;
    if (!saveRuns(&saveError)) saveError = tr("Could not save the results: %1").arg(saveError);
  }
  const QString done = allOk ? tr("Finished: %n test(s).", nullptr, static_cast<int>(results_.size()))
                             : tr("Finished, but some tests computed wrong results: the machine is not stable.");
  QStringList text{done};
  for (const QString& more : {saveError, warning_})
    if (!more.isEmpty()) text << more;
  status_->setText(text.join(QLatin1Char(' ')));
  status_->setStyleSheet(QStringLiteral("color: %1;")
                             .arg((allOk && text.size() == 1 ? theme::colors().muted : theme::colors().warn).name()));
  fillCompareBoxes();
  refreshSaved();
  showResults();
  updateControls();
  emit finished(allOk ? 0 : 1);
}

void BenchmarkPage::updateControls() {
  startStop_->setText(running_ ? tr("Stop") : tr("Run"));
  bool any = !expert_;
  for (QCheckBox* b : groups_) any = any || b->isChecked();
  startStop_->setEnabled(running_ || any);
  settings_->setEnabled(!running_);
  compareBox_->setEnabled(!runs_.empty());
  progress_->setVisible(running_);
  if (!running_ && results_.empty() && status_->text().isEmpty())
    status_->setText(tr("A run takes about %n second(s).", nullptr,
                        static_cast<int>(std::ceil(static_cast<double>(lhw::benchTests().size()) *
                                                   (expert_ ? seconds_->value() : 1.0) * 1.3))));
}

const lhw::BenchRun* BenchmarkPage::compareRun() const {
  const int index = compareBox_->currentData().toInt();
  return index >= 0 && index < static_cast<int>(runs_.size()) ? &runs_[static_cast<size_t>(index)] : nullptr;
}

void BenchmarkPage::showResults() {
  const auto& c = theme::colors();
  resultsTree_->clear();
  const lhw::BenchRun* other = compareRun();
  if (other) {
    resultsTree_->headerItem()->setText(2, tr("Compared with %1").arg(runTitle(*other)));
  } else {
    resultsTree_->headerItem()->setText(2, tr("Compared"));
  }
  resultsTree_->setColumnHidden(2, other == nullptr);
  QFont bold = resultsTree_->font();
  bold.setBold(true);
  for (lhw::BenchGroup group : kGroups) {
    QTreeWidgetItem* parent = nullptr;
    for (const auto& r : results_) {
      const lhw::BenchSpec* spec = lhw::benchSpec(r.id);
      if (!spec || spec->group != group) continue;
      if (!parent) {
        parent = new QTreeWidgetItem(resultsTree_, {groupName(group)});
        parent->setFont(0, bold);
        parent->setFirstColumnSpanned(false);
      }
      auto* item = new QTreeWidgetItem(parent);
      item->setText(0, testName(QString::fromStdString(r.id)));
      item->setToolTip(0, spec->higherIsBetter ? tr("Higher is better") : tr("Lower is better"));
      if (r.ok) {
        item->setText(1, valueText(*spec, r.value));
      } else {
        item->setText(1, tr("Wrong result"));
        item->setForeground(1, c.danger);
        item->setToolTip(1, tr("The test checks its own calculations, and they came out wrong: the processor or "
                               "the memory is not stable at these settings."));
      }
      item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
      item->setText(3, detailText(*spec, r, resultThreads_));
      item->setForeground(3, c.muted);
      if (other) {
        const auto it = other->values.find(r.id);
        setChange(item, 2, *spec, it == other->values.end() ? 0 : it->second, r.ok ? r.value : 0);
        item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
      }
    }
    if (parent) parent->setExpanded(true);
  }
  if (!running_) sayWhyEmpty(resultsTree_, tr("No results yet: press Run."));
}

QString BenchmarkPage::runTitle(const lhw::BenchRun& run) const {
  const QString when = QLocale().toString(QDateTime::fromSecsSinceEpoch(run.time), QLocale::ShortFormat);
  return run.label.empty() ? when : QString::fromStdString(run.label) + QStringLiteral(" (") + when + QLatin1Char(')');
}

void BenchmarkPage::fillCompareBoxes() {
  // Run tab: any saved run but the one on show; the newest before it first.
  const QSignalBlocker block(compareBox_);
  compareBox_->clear();
  compareBox_->addItem(tr("Nothing"), -1);
  int pick = 0;
  for (int i = static_cast<int>(runs_.size()) - 1; i >= 0; i--) {
    if (i == current_) continue;
    QString title = runTitle(runs_[static_cast<size_t>(i)]);
    if (runs_[static_cast<size_t>(i)].cpu != profile_.cpu.model && !runs_[static_cast<size_t>(i)].cpu.empty())
      title += QStringLiteral(" — ") + QString::fromStdString(runs_[static_cast<size_t>(i)].cpu);
    compareBox_->addItem(title, i);
    if (pick == 0) pick = compareBox_->count() - 1;
  }
  compareBox_->setCurrentIndex(pick);

  // Saved tab: the older on the left, the newer on the right.
  const int left = leftBox_->currentData().isValid() ? leftBox_->currentData().toInt() : -1;
  const int right = rightBox_->currentData().isValid() ? rightBox_->currentData().toInt() : -1;
  const QSignalBlocker blockLeft(leftBox_);
  const QSignalBlocker blockRight(rightBox_);
  leftBox_->clear();
  rightBox_->clear();
  for (int i = static_cast<int>(runs_.size()) - 1; i >= 0; i--) {
    const auto& run = runs_[static_cast<size_t>(i)];
    QString title = runTitle(run);
    if (!run.cpu.empty()) title += QStringLiteral(" — ") + QString::fromStdString(run.cpu);
    leftBox_->addItem(title, i);
    rightBox_->addItem(title, i);
  }
  const int n = static_cast<int>(runs_.size());
  for (auto* box : {leftBox_, rightBox_}) box->setEnabled(n > 0);
  auto restore = [n](QComboBox* box, int wanted, int fallback) {
    const int at = wanted >= 0 && wanted < n ? box->findData(wanted) : -1;
    box->setCurrentIndex(at >= 0 ? at : std::max(0, box->findData(fallback)));
  };
  restore(leftBox_, left, n - 2);
  restore(rightBox_, right, n - 1);
  showComparison();
}

void BenchmarkPage::refreshSaved() {
  runsTree_->clear();
  for (int i = static_cast<int>(runs_.size()) - 1; i >= 0; i--) {
    const auto& run = runs_[static_cast<size_t>(i)];
    auto* item = new QTreeWidgetItem(runsTree_);
    item->setText(0, QLocale().toString(QDateTime::fromSecsSinceEpoch(run.time), QLocale::ShortFormat));
    item->setText(1, QString::fromStdString(run.label));
    item->setText(2, QString::fromStdString(run.cpu));
    item->setText(3, run.threads > 0 ? QString::number(run.threads) : QStringLiteral("—"));
    item->setText(4, QString::fromStdString(run.system));
    item->setData(0, Qt::UserRole, i);
  }
  sayWhyEmpty(runsTree_, tr("No saved runs yet: each one is saved when it ends."));
}

void BenchmarkPage::showComparison() {
  comparison_->clear();
  const int li = leftBox_->currentData().isValid() ? leftBox_->currentData().toInt() : -1;
  const int ri = rightBox_->currentData().isValid() ? rightBox_->currentData().toInt() : -1;
  const int n = static_cast<int>(runs_.size());
  if (li < 0 || ri < 0 || li >= n || ri >= n) {
    comparison_->headerItem()->setText(1, QString());
    comparison_->headerItem()->setText(2, QString());
    return;
  }
  const auto& a = runs_[static_cast<size_t>(li)];
  const auto& b = runs_[static_cast<size_t>(ri)];
  comparison_->headerItem()->setText(1, runTitle(a));
  comparison_->headerItem()->setText(2, runTitle(b));
  QFont bold = comparison_->font();
  bold.setBold(true);
  for (lhw::BenchGroup group : kGroups) {
    QTreeWidgetItem* parent = nullptr;
    for (const auto& spec : lhw::benchTests()) {
      if (spec.group != group) continue;
      const auto ia = a.values.find(spec.id);
      const auto ib = b.values.find(spec.id);
      if (ia == a.values.end() && ib == b.values.end()) continue;
      if (!parent) {
        parent = new QTreeWidgetItem(comparison_, {groupName(group)});
        parent->setFont(0, bold);
      }
      const double va = ia == a.values.end() ? 0 : ia->second;
      const double vb = ib == b.values.end() ? 0 : ib->second;
      auto* item = new QTreeWidgetItem(parent);
      item->setText(0, testName(QString::fromLatin1(spec.id)));
      item->setText(1, valueText(spec, va));
      item->setText(2, valueText(spec, vb));
      setChange(item, 3, spec, va, vb);
      for (int col : {1, 2, 3}) item->setTextAlignment(col, Qt::AlignRight | Qt::AlignVCenter);
    }
    if (parent) parent->setExpanded(true);
  }
}

QString BenchmarkPage::runsFile() const {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
      .filePath(QStringLiteral("benchmarks.txt"));
}

void BenchmarkPage::loadRuns() {
  QFile f(runsFile());
  if (!f.open(QIODevice::ReadOnly)) return;
  runs_ = lhw::parseBenchRuns(f.readAll().toStdString());
}

bool BenchmarkPage::saveRuns(QString* error) const {
  const QString file = runsFile();
  QDir().mkpath(QFileInfo(file).absolutePath());
  QSaveFile f(file);
  if (!f.open(QIODevice::WriteOnly)) {
    if (error) *error = f.errorString();
    return false;
  }
  if (f.write(QByteArray::fromStdString(lhw::serializeBenchRuns(runs_))) < 0 || !f.commit()) {
    if (error) *error = f.errorString();
    return false;
  }
  return true;
}

void BenchmarkPage::keepRuns() {
  QString error;
  if (!saveRuns(&error)) QMessageBox::warning(this, tr("Saved runs"), tr("Could not save the results: %1").arg(error));
}

void BenchmarkPage::renameSelected() {
  QTreeWidgetItem* item = runsTree_->currentItem();
  if (!item) return;
  const int i = item->data(0, Qt::UserRole).toInt();
  if (i < 0 || i >= static_cast<int>(runs_.size())) return;
  bool ok = false;
  const QString name =
      QInputDialog::getText(this, tr("Rename run"), tr("Name, e.g. what was changed before it:"), QLineEdit::Normal,
                            QString::fromStdString(runs_[static_cast<size_t>(i)].label), &ok);
  if (!ok) return;
  runs_[static_cast<size_t>(i)].label = name.simplified().toStdString();
  keepRuns();
  refreshSaved();
  fillCompareBoxes();
  showResults();
}

void BenchmarkPage::deleteSelected() {
  QTreeWidgetItem* item = runsTree_->currentItem();
  if (!item) return;
  const int i = item->data(0, Qt::UserRole).toInt();
  if (i < 0 || i >= static_cast<int>(runs_.size())) return;
  if (QMessageBox::question(this, tr("Delete run"),
                            tr("Delete the run of %1?").arg(runTitle(runs_[static_cast<size_t>(i)]))) !=
      QMessageBox::Yes)
    return;
  runs_.erase(runs_.begin() + i);
  if (current_ == i)
    current_ = -1;
  else if (current_ > i)
    current_--;
  keepRuns();
  refreshSaved();
  fillCompareBoxes();
  showResults();
}

void BenchmarkPage::importRuns() {
  const QString file = QFileDialog::getOpenFileName(this, tr("Import benchmark runs"), QDir::homePath(),
                                                    tr("Benchmark runs (*.txt);;All files (*)"));
  if (file.isEmpty()) return;
  QFile f(file);
  std::vector<lhw::BenchRun> more;
  if (f.open(QIODevice::ReadOnly)) more = lhw::parseBenchRuns(f.readAll().toStdString());
  if (more.empty()) {
    QMessageBox::warning(this, tr("Import benchmark runs"), tr("%1 holds no benchmark runs.").arg(file));
    return;
  }
  int added = 0;
  const auto same = [](const lhw::BenchRun& a, const lhw::BenchRun& b) {
    return a.time == b.time && a.cpu == b.cpu && a.values == b.values;
  };
  const std::optional<lhw::BenchRun> onShow =
      current_ >= 0 ? std::optional(runs_[static_cast<size_t>(current_)]) : std::nullopt;
  for (auto& run : more) {
    const bool known = std::any_of(runs_.begin(), runs_.end(), [&](const lhw::BenchRun& r) { return same(r, run); });
    if (known) continue;
    runs_.push_back(std::move(run));
    added++;
  }
  std::stable_sort(runs_.begin(), runs_.end(),
                   [](const lhw::BenchRun& a, const lhw::BenchRun& b) { return a.time < b.time; });
  // The one on show has another place now; it is not compared with itself.
  current_ = -1;
  for (size_t i = 0; i < runs_.size() && onShow; i++)
    if (same(runs_[i], *onShow)) current_ = static_cast<int>(i);
  keepRuns();
  refreshSaved();
  fillCompareBoxes();
  showResults();
  QMessageBox::information(this, tr("Import benchmark runs"), tr("%n run(s) added.", nullptr, added));
}

void BenchmarkPage::exportRuns() {
  const QString dir = app::startFolder(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
  const QString file = QFileDialog::getSaveFileName(this, tr("Export benchmark runs"),
                                                    QDir(dir).filePath(QStringLiteral("lhwmon-benchmarks.txt")),
                                                    tr("Benchmark runs (*.txt)"));
  if (file.isEmpty()) return;
  QSaveFile f(file);
  if (!f.open(QIODevice::WriteOnly) || f.write(QByteArray::fromStdString(lhw::serializeBenchRuns(runs_))) < 0 ||
      !f.commit()) {
    QMessageBox::warning(this, tr("Export benchmark runs"), f.errorString());
  }
}

QString BenchmarkPage::resultsText() const {
  QStringList lines;
  for (const auto& r : results_) {
    const lhw::BenchSpec* spec = lhw::benchSpec(r.id);
    if (!spec) continue;
    QString line = testName(QString::fromStdString(r.id)).leftJustified(30) + QLatin1Char(' ') +
                   (r.ok ? valueText(*spec, r.value) : tr("Wrong result")).rightJustified(16);
    const QString detail = detailText(*spec, r, resultThreads_);
    if (!detail.isEmpty()) line += QStringLiteral("   ") + detail;
    lines << line;
  }
  return lines.join(QLatin1Char('\n'));
}
