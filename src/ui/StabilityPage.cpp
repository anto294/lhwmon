#include "StabilityPage.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QSet>
#include <QSettings>
#include <QSpinBox>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <thread>

#include "Channels.h"
#include "Format.h"
#include "GpuStress.h"
#include "Icons.h"
#include "Sampler.h"
#include "Theme.h"

namespace {

constexpr int kGpuLoad = 4;  // index of the GPU checkbox in loads_

// The tests on offer. Kinds: Cpu, Fpu, Cache, Memory, SmallFft, LargeFft,
// Matrix.
struct PresetSpec {
  const char* id;
  std::array<bool, lhw::kStressKinds> kinds;
  bool gpu;
  bool variable;  // load switched on and off
  bool cores;     // core by core
};
constexpr int kCustom = 0;
const PresetSpec kPresets[] = {
    {"custom", {}, false, false, false},
    {"heat", {{false, true, false, false, true, false, false}}, false, false, false},
    {"large", {{false, false, false, false, false, true, false}}, false, false, false},
    {"blend", {{true, false, false, true, true, true, false}}, false, false, false},
    {"power", {{false, false, false, false, false, false, true}}, false, false, false},
    {"cores", {{false, true, false, false, true, false, false}}, false, false, true},
    {"variable", {{false, false, false, false, false, false, true}}, false, true, false},
    {"memory", {{false, false, true, true, false, false, false}}, false, false, false},
    {"gpu", {}, true, false, false},
    {"system", {{false, false, false, false, false, false, true}}, true, false, false},
};
constexpr int kPresetCount = static_cast<int>(std::size(kPresets));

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
  t->setSelectionMode(QAbstractItemView::NoSelection);
  t->setFocusPolicy(Qt::NoFocus);
  auto* h = t->header();
  h->setStretchLastSection(false);
  h->setSectionResizeMode(0, QHeaderView::Stretch);
  for (int i = 1; i < headers.size(); i++) h->setSectionResizeMode(i, QHeaderView::ResizeToContents);
  return t;
}

// "4:07", "1:02:30".
QString clockText(double seconds) {
  const auto s = static_cast<qint64>(std::max(0.0, seconds));
  if (s >= 3600)
    return QStringLiteral("%1:%2:%3")
        .arg(s / 3600)
        .arg((s / 60) % 60, 2, 10, QLatin1Char('0'))
        .arg(s % 60, 2, 10, QLatin1Char('0'));
  return QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QLatin1Char('0'));
}

QString hex(uint64_t v) { return QStringLiteral("0x%1").arg(v, 16, 16, QLatin1Char('0')); }

double average(const QVector<double>& values) {
  double sum = 0;
  int n = 0;
  for (double v : values) {
    if (std::isfinite(v) && v > 0) {
      sum += v;
      n++;
    }
  }
  return n > 0 ? sum / n : qQNaN();
}

// The L2 (or, failing that, L1d) cache of one core, in bytes; 0 unknown.
uint64_t coreCache(const lhw::CpuInfo& cpu) {
  for (int level : {2, 1}) {
    for (const auto& c : cpu.caches) {
      if (c.level == level && c.type != "Instruction") return c.sizeBytes;
    }
  }
  return 0;
}

}  // namespace

StabilityPage::StabilityPage(ChannelCatalog* catalog, const SystemProfile& profile, lhw::SysFs fs, QWidget* parent)
    : TabbedPage(parent), catalog_(catalog), profile_(profile), fs_(std::move(fs)), gpu_(new GpuStress(this)) {
  for (size_t i = 0; i < profile_.gpuDetails.size(); i++) {
    if (gpuIndex_ < 0 || profile_.gpuDetails[i].bootVga) gpuIndex_ = static_cast<int>(i);
    if (profile_.gpuDetails[i].bootVga) break;
  }
  hasThrottleCounters_ = lhw::readThrottleCount(fs_).has_value();
  // Core by core: the first logical CPU of every physical core.
  QSet<QString> seen;
  for (const auto& cpu : profile_.cpus) {
    const QString key = QStringLiteral("%1:%2:%3").arg(cpu.package).arg(cpu.die).arg(cpu.core);
    if (seen.contains(key)) continue;
    seen.insert(key);
    coreCpus_.push_back(cpu.index);
    QString name = tr("Core %1").arg(coreCpus_.size());
    if (!cpu.coreType.empty()) name += QStringLiteral(" (%1)").arg(QString::fromStdString(cpu.coreType));
    coreLabels_ << name;
  }
  addTab(QStringLiteral("test"), tr("Test"), buildTest());
  addTab(QStringLiteral("results"), tr("Results"), buildResults());
  connect(gpu_, &GpuStress::failed, this, [this](const QString& reason) {
    gpuRunning_ = false;
    logEvent(tr("Graphics card test stopped: %1").arg(reason), theme::colors().warn);
    if (running_ && !engine_.running()) stop(End::Failed, reason);
  });
  timer_ = new QTimer(this);
  timer_->setInterval(500);
  connect(timer_, &QTimer::timeout, this, &StabilityPage::tick);
  applyPreset();
  showVerdict();
}

QStringList StabilityPage::presetIds() {
  QStringList ids;
  for (const PresetSpec& p : kPresets) ids << QString::fromLatin1(p.id);
  return ids;
}

bool StabilityPage::setPreset(const QString& id) {
  const int i = presetBox_->findData(id);
  if (i < 0) return false;
  presetBox_->setCurrentIndex(i);
  applyPreset();
  return true;
}

QString StabilityPage::presetName(int index) const {
  switch (index) {
    case 0:
      return tr("Custom: the parts you choose");
    case 1:
      return tr("Processor: most heat");
    case 2:
      return tr("Processor and memory: large data");
    case 3:
      return tr("Processor and memory: mixed");
    case 4:
      return tr("Processor: most power (linear algebra)");
    case 5:
      return tr("Core by core");
    case 6:
      return tr("Variable load");
    case 7:
      return tr("Memory and caches");
    case 8:
      return tr("Graphics card");
    case 9:
      return tr("Whole system: processor and graphics card");
    default:
      break;
  }
  return {};
}

QString StabilityPage::presetDescription(int index) const {
  switch (index) {
    case 0:
      return tr("Integer and floating-point work, caches, memory and graphics card, as ticked below.");
    case 1:
      return tr(
          "Small Fourier transforms that stay inside each core's caches, in turn with fused multiply-add: the "
          "most heat per core. Finds a core voltage or clock that does not hold.");
    case 2:
      return tr(
          "Large Fourier transforms that do not fit in the caches: the cores, the memory controller and the "
          "memory work together. Finds unstable memory, memory-controller or fabric settings.");
    case 3:
      return tr(
          "Small and large transforms, integer work and memory checks in turn: a bit of everything, for a "
          "long run after the targeted tests.");
    case 4:
      return tr(
          "Dense matrix multiplication close to the processor's peak speed: the highest power draw and heat. "
          "Tests the power delivery, the power limits and the cooling.");
    case 5:
      return tr(
          "A single thread on one core at a time, then the next: a core alone runs at its highest boost "
          "clock, where per-core settings (curve offsets, undervolt) fail. The Results tab shows each core.");
    case 6:
      return tr(
          "Full linear-algebra load switched on and off in steps from 0.1 to 2 seconds: sudden changes of "
          "current that test the power delivery and the voltage regulation.");
    case 7:
      return tr(
          "Writes and checks most of the free memory and every core's caches with changing patterns. Finds "
          "faulty memory and unstable timings.");
    case 8:
      return tr(
          "A heavy shader drawn off-screen with OpenGL, every frame checked: the graphics card's clock, "
          "memory and cooling.");
    case 9:
      return tr(
          "Linear algebra on the processor and the graphics card at full load at once: the highest total "
          "power draw. Tests the power supply and the case cooling.");
    default:
      break;
  }
  return {};
}

QString StabilityPage::coreName(int cpu) const {
  for (size_t i = 0; i < coreCpus_.size(); i++) {
    if (coreCpus_[i] == cpu) return coreLabels_.value(static_cast<int>(i));
  }
  return tr("CPU %1").arg(cpu);
}

void StabilityPage::applyPreset() {
  const int p = std::max(0, presetBox_->currentIndex());
  const bool cores = kPresets[p].cores;
  QString info = presetDescription(p);
  if (cores && !coreCpus_.empty()) {
    const int each = expert_ ? coreSeconds_->value() : 60;
    info +=
        QLatin1Char(' ') + tr("%n core(s), %1 each: one round takes %2.", nullptr, static_cast<int>(coreCpus_.size()))
                               .arg(clockText(each), clockText(each * static_cast<double>(coreCpus_.size())));
  }
  presetInfo_->setText(info);
  customLoads_->setVisible(p == kCustom);
  coreSecondsLabel_->setVisible(cores);
  coreSeconds_->setVisible(cores);
  updateControls();
}

std::array<bool, lhw::kStressKinds> StabilityPage::chosenKinds(bool* gpu) const {
  const int p = std::max(0, presetBox_->currentIndex());
  if (p != kCustom) {
    *gpu = kPresets[p].gpu;
    return kPresets[p].kinds;
  }
  std::array<bool, lhw::kStressKinds> kinds{};
  for (int k = 0; k < kGpuLoad; k++) kinds[static_cast<size_t>(k)] = loads_[k]->isChecked();
  *gpu = loads_[kGpuLoad]->isChecked();
  return kinds;
}

void StabilityPage::updateCores() {
  coresCard_->setVisible(runCores_);
  if (!runCores_) return;
  const auto& c = theme::colors();
  coresTree_->clear();
  for (const lhw::CoreRun& r : engine_.coreRuns()) {
    auto* item = new QTreeWidgetItem(coresTree_);
    item->setText(0, coreName(r.cpu));
    item->setText(1, QString::number(r.cpu));
    item->setText(2, r.seconds > 0 ? clockText(r.seconds) : tr("not yet"));
    item->setForeground(2, r.seconds > 0 ? c.text : c.faint);
    item->setText(3, r.errors > 0    ? QLocale().toString(static_cast<qulonglong>(r.errors))
                     : r.seconds > 0 ? tr("none")
                                     : QStringLiteral("—"));
    item->setForeground(3, r.errors > 0 ? c.danger : r.seconds > 0 ? c.ok : c.faint);
    if (r.cpu == engine_.currentCpu() && running_) {
      QFont f = item->font(0);
      f.setBold(true);
      for (int col = 0; col < 4; col++) item->setFont(col, f);
    }
  }
}

StabilityPage::~StabilityPage() {
  engine_.stop();
  gpu_->stop();
}

QWidget* StabilityPage::buildTest() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  QSettings st;

  auto* card = new SectionCard(QStringLiteral("flame"), tr("Stability test"));
  auto* intro = label(tr("Runs the chosen parts at full load and checks every result: a machine that is unstable "
                         "(overclock, undervolt, faulty memory, overheating) makes errors. Fans speed up and "
                         "temperatures rise; save your work first."),
                      c.muted);
  card->body()->addWidget(intro);

  auto* presetRow = new QHBoxLayout;
  presetRow->setSpacing(10);
  presetRow->addWidget(label(tr("Test"), c.muted, false));
  presetBox_ = new QComboBox;
  for (int i = 0; i < kPresetCount; i++) {
    presetBox_->addItem(presetName(i), QString::fromLatin1(kPresets[i].id));
    presetBox_->setItemData(i, presetDescription(i), Qt::ToolTipRole);
  }
  presetBox_->setCurrentIndex(
      std::max(0, presetBox_->findData(st.value(QStringLiteral("stability/preset"), QStringLiteral("custom")))));
  connect(presetBox_, &QComboBox::currentIndexChanged, this, [this] {
    saveSettings();
    applyPreset();
  });
  presetRow->addWidget(presetBox_);
  presetRow->addStretch(1);
  card->body()->addLayout(presetRow);
  presetInfo_ = label({}, c.muted);
  card->body()->addWidget(presetInfo_);

  customLoads_ = new QWidget;
  auto* choices = new QHBoxLayout(customLoads_);
  choices->setContentsMargins(0, 0, 0, 0);
  choices->setSpacing(18);
  const QStringList names = {tr("Processor"), tr("Floating point"), tr("Cache"), tr("Memory"), tr("Graphics card")};
  const QStringList tips = {
      tr("Integer arithmetic on every thread"),
      tr("Floating-point arithmetic (with AVX2 and FMA where the processor has them): the load that heats a core "
         "the most"),
      tr("A working set the size of each core's L2 cache, written and read back"),
      tr("Writes and reads back a large share of the free memory"),
      tr("Draws a heavy shader off-screen with OpenGL, and checks the picture"),
  };
  const QList<bool> defaults = {true, true, true, true, false};
  const QStringList keys = {QStringLiteral("cpu"), QStringLiteral("fpu"), QStringLiteral("cache"),
                            QStringLiteral("memory"), QStringLiteral("gpu")};
  for (int i = 0; i < names.size(); i++) {
    auto* box = new QCheckBox(names[i]);
    box->setToolTip(tips[i]);
    box->setChecked(st.value(QStringLiteral("stability/") + keys[i], defaults[i]).toBool());
    connect(box, &QCheckBox::toggled, this, [this] {
      saveSettings();
      updateControls();
    });
    loads_.append(box);
    choices->addWidget(box);
  }
  choices->addStretch(1);
  card->body()->addWidget(customLoads_);

  auto* row = new QHBoxLayout;
  row->setSpacing(10);
  row->addWidget(label(tr("Duration"), c.muted, false));
  durationBox_ = new QComboBox;
  durationBox_->addItem(tr("Until stopped"), 0);
  for (int m : {5, 15, 30, 60, 120})
    durationBox_->addItem(m < 60 ? tr("%n minute(s)", nullptr, m) : tr("%n hour(s)", nullptr, m / 60), m * 60);
  durationBox_->setCurrentIndex(
      std::max(0, durationBox_->findData(st.value(QStringLiteral("stability/duration"), 900))));
  connect(durationBox_, &QComboBox::currentIndexChanged, this, [this] { saveSettings(); });
  row->addWidget(durationBox_);
  row->addStretch(1);
  startStop_ = new QPushButton;
  startStop_->setObjectName(QStringLiteral("Primary"));
  startStop_->setCursor(Qt::PointingHandCursor);
  startStop_->setMinimumWidth(120);
  connect(startStop_, &QPushButton::clicked, this, [this] {
    if (running_)
      stop(End::User);
    else
      start();
  });
  row->addWidget(startStop_);
  card->body()->addLayout(row);

  // Expert: threads, memory share, temperature limit, stop on error.
  settings_ = new QWidget;
  auto* g = new QGridLayout(settings_);
  g->setContentsMargins(0, 4, 0, 0);
  g->setHorizontalSpacing(10);
  g->setVerticalSpacing(8);
  const int cpus = std::max(1, static_cast<int>(std::thread::hardware_concurrency()));
  threads_ = new QSpinBox;
  threads_->setRange(1, cpus);
  threads_->setValue(std::clamp(st.value(QStringLiteral("stability/threads"), cpus).toInt(), 1, cpus));
  threads_->setToolTip(tr("Threads for the processor, cache and memory loads (this machine has %n).", nullptr, cpus));
  memoryPct_ = new QSpinBox;
  memoryPct_->setRange(10, 90);
  memoryPct_->setSuffix(QStringLiteral(" %"));
  memoryPct_->setValue(std::clamp(st.value(QStringLiteral("stability/memoryPct"), 60).toInt(), 10, 90));
  memoryPct_->setToolTip(
      tr("Share of the memory free when the test starts. More finds more faults; too much "
         "makes the system swap."));
  limit_ = new QSpinBox;
  limit_->setRange(60, 110);
  limit_->setSuffix(QStringLiteral(" °C"));
  limit_->setValue(std::clamp(st.value(QStringLiteral("stability/limit"), 95).toInt(), 60, 110));
  limit_->setToolTip(tr("The test stops by itself when the processor or the graphics card gets this hot."));
  stopOnError_ = new QCheckBox(tr("Stop at the first error"));
  stopOnError_->setChecked(st.value(QStringLiteral("stability/stopOnError"), true).toBool());
  g->addWidget(label(tr("Threads"), c.muted, false), 0, 0);
  g->addWidget(threads_, 0, 1);
  g->addWidget(label(tr("Memory to test"), c.muted, false), 0, 2);
  g->addWidget(memoryPct_, 0, 3);
  g->addWidget(label(tr("Stop above"), c.muted, false), 0, 4);
  g->addWidget(limit_, 0, 5);
  g->addWidget(stopOnError_, 0, 6);
  isaBox_ = new QComboBox;
  const lhw::StressIsa best = lhw::resolveIsa(lhw::StressIsa::Auto);
  const QString bestName = QString::fromLatin1(lhw::stressIsaName(best));
  isaBox_->addItem(bestName.isEmpty() ? tr("Automatic") : tr("Automatic (%1)").arg(bestName),
                   static_cast<int>(lhw::StressIsa::Auto));
  for (lhw::StressIsa isa : {lhw::StressIsa::Avx512, lhw::StressIsa::Avx2, lhw::StressIsa::Sse2}) {
    if (lhw::stressIsaAvailable(isa) && !bestName.isEmpty())
      isaBox_->addItem(QString::fromLatin1(lhw::stressIsaName(isa)), static_cast<int>(isa));
  }
  isaBox_->setCurrentIndex(std::max(0, isaBox_->findData(st.value(QStringLiteral("stability/isa"), 0).toInt())));
  isaBox_->setToolTip(
      tr("Vector instructions for the transforms and the linear algebra. Wider ones draw more power: a setting "
         "that holds with one may fail with another, so overclockers test each."));
  connect(isaBox_, &QComboBox::currentIndexChanged, this, [this] { saveSettings(); });
  coreSeconds_ = new QSpinBox;
  coreSeconds_->setRange(10, 1800);
  coreSeconds_->setSingleStep(30);
  coreSeconds_->setSuffix(QStringLiteral(" s"));
  coreSeconds_->setValue(std::clamp(st.value(QStringLiteral("stability/coreSeconds"), 60).toInt(), 10, 1800));
  coreSeconds_->setToolTip(tr("How long each core is tested before the next one."));
  connect(coreSeconds_, &QSpinBox::valueChanged, this, [this] {
    saveSettings();
    applyPreset();
  });
  coreSecondsLabel_ = label(tr("Time per core"), c.muted, false);
  g->addWidget(label(tr("Instructions"), c.muted, false), 1, 0);
  g->addWidget(isaBox_, 1, 1, 1, 3);
  g->addWidget(coreSecondsLabel_, 1, 4);
  g->addWidget(coreSeconds_, 1, 5);
  g->setColumnStretch(7, 1);
  for (QSpinBox* s : {threads_, memoryPct_, limit_})
    connect(s, &QSpinBox::valueChanged, this, [this] { saveSettings(); });
  connect(stopOnError_, &QCheckBox::toggled, this, [this] { saveSettings(); });
  card->body()->addWidget(settings_);

  auto* statusRow = new QHBoxLayout;
  status_ = new QLabel;
  status_->setObjectName(QStringLiteral("StatValue"));
  status_->setStyleSheet(QStringLiteral("font-size: 17px; font-weight: 600;"));
  detail_ = label({}, c.muted);
  statusRow->addWidget(status_);
  statusRow->addWidget(detail_, 1);
  card->body()->addLayout(statusRow);
  v->addWidget(card);

  // Live charts: processor in teal, graphics card in violet.
  auto* grid = new ResponsiveGrid(320, 2);
  struct ChartSpec {
    QString icon, title;
    lhw::Series* cpu;
    lhw::Series* gpu;
    int kind;  // 0 temperature, 1 clock, 2 power, 3 load
  };
  const QList<ChartSpec> specs = {
      {QStringLiteral("thermometer"), tr("Temperature"), &cpuTemp_, &gpuTemp_, 0},
      {QStringLiteral("gauge"), tr("Clock"), &cpuClock_, &gpuClock_, 1},
      {QStringLiteral("bolt"), tr("Power"), &cpuPower_, &gpuPower_, 2},
      {QStringLiteral("pulse"), tr("Load"), &cpuLoad_, &gpuLoad_, 3},
  };
  const QString legend = QStringLiteral("<span style='color:%1'>■</span> %2 &nbsp; <span style='color:%3'>■</span> %4")
                             .arg(c.accent.name(), tr("processor"), c.violet.name(), tr("graphics card"));
  for (const ChartSpec& spec : specs) {
    auto* chartCard = new SectionCard(spec.icon, spec.title);
    chartCard->setNote(gpuIndex_ >= 0 ? legend : QString());
    auto* chart = new LiveChart;
    chart->setFixedHeight(150);
    chart->addSeries(spec.cpu, c.accent);
    if (gpuIndex_ >= 0) chart->addSeries(spec.gpu, c.violet);
    switch (spec.kind) {
      case 0:
        chart->setAutoRange(10);
        break;
      case 1:
        chart->setAutoTop(1000);
        chart->setUnit(QStringLiteral("MHz"));
        break;
      case 2:
        chart->setAutoTop(20);
        chart->setUnit(QStringLiteral("W"));
        break;
      default:
        chart->setRange(0, 100);
        chart->setUnit(QStringLiteral("%"));
        break;
    }
    chartCard->body()->addWidget(chart);
    charts_.append(chart);
    grid->addWidget(chartCard);
  }
  v->addWidget(grid);

  // Expert: rounds and errors of each load.
  auto* countersCard = new SectionCard(QStringLiteral("check"), tr("Checks"));
  counters_ = makeTree({tr("Load"), tr("Checked rounds"), tr("Errors")});
  counters_->setMinimumHeight(150);
  countersCard->body()->addWidget(counters_);
  countersCard_ = countersCard;
  v->addWidget(countersCard);
  v->addStretch(1);
  return page;
}

QWidget* StabilityPage::buildResults() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);

  auto* card = new SectionCard(QStringLiteral("check"), tr("Verdict"));
  verdict_ = new QLabel;
  verdict_->setStyleSheet(QStringLiteral("font-size: 17px; font-weight: 600;"));
  verdict_->setWordWrap(true);
  verdictDetail_ = label({}, c.muted);
  verdictDetail_->setTextFormat(Qt::RichText);
  card->body()->addWidget(verdict_);
  card->body()->addWidget(verdictDetail_);
  v->addWidget(card);

  auto* eventsCard = new SectionCard(QStringLiteral("clock"), tr("Events"));
  events_ = makeTree({tr("Time"), tr("Event")});
  events_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  events_->header()->setSectionResizeMode(1, QHeaderView::Stretch);
  events_->setMinimumHeight(160);
  eventsCard->body()->addWidget(events_);
  v->addWidget(eventsCard);

  auto* coresCard = new SectionCard(QStringLiteral("cpu"), tr("Core by core"));
  coresTree_ = makeTree({tr("Core"), tr("Logical CPU"), tr("Tested for"), tr("Errors")});
  coresTree_->setMinimumHeight(std::max(160, 30 * static_cast<int>(coreCpus_.size()) + 40));
  coresCard->body()->addWidget(coresTree_);
  coresCard_ = coresCard;
  coresCard_->hide();
  v->addWidget(coresCard);

  auto* peaksCard = new SectionCard(QStringLiteral("chart"), tr("Peaks during the test"));
  peaksTree_ = makeTree({tr("Sensor"), tr("Minimum"), tr("Average"), tr("Maximum")});
  peaksTree_->setRootIsDecorated(true);
  peaksTree_->setMinimumHeight(320);
  peaksCard->body()->addWidget(peaksTree_);
  v->addWidget(peaksCard);
  v->addStretch(1);
  return page;
}

void StabilityPage::setExpert(bool expert) {
  expert_ = expert;
  settings_->setVisible(expert);
  countersCard_->setVisible(expert);
  applyPreset();
  updatePeaks();
}

QString StabilityPage::kindName(lhw::StressKind kind) const {
  switch (kind) {
    case lhw::StressKind::Cpu:
      return tr("Processor");
    case lhw::StressKind::Fpu:
      return tr("Floating point");
    case lhw::StressKind::Cache:
      return tr("Cache");
    case lhw::StressKind::Memory:
      return tr("Memory");
    case lhw::StressKind::SmallFft:
      return tr("Small transforms");
    case lhw::StressKind::LargeFft:
      return tr("Large transforms");
    case lhw::StressKind::Matrix:
      return tr("Linear algebra");
  }
  return {};
}

QString StabilityPage::errorText(const lhw::StressError& e) const {
  QString where = e.cpu >= 0 ? tr("%1, %2").arg(kindName(e.kind), coreName(e.cpu))
                             : tr("%1, thread %2").arg(kindName(e.kind)).arg(e.thread + 1);
  switch (e.what) {
    case lhw::StressError::What::RoundTrip:
      return e.kind == lhw::StressKind::Matrix
                 ? tr("%1: a matrix product missed its checksum (off by %2)").arg(where).arg(e.deviation, 0, 'g', 3)
                 : tr("%1: a transform run back did not give its input again (off by %2)")
                       .arg(where)
                       .arg(e.deviation, 0, 'g', 3);
    case lhw::StressError::What::Unrepeatable:
      return tr("%1: the same calculation, run twice, gave two different results").arg(where);
    case lhw::StressError::What::Differs:
      return tr("%1: a calculation gave a different result than at the start (expected %2, got %3)")
          .arg(where, hex(e.expected), hex(e.read));
    case lhw::StressError::What::Pattern:
      return tr("%1: %n word(s) read back wrong; the first at byte %2 (expected %3, read %4)", nullptr,
                static_cast<int>(std::min<uint64_t>(e.words, 1000000000)))
          .arg(where)
          .arg(e.byteOffset)
          .arg(hex(e.expected), hex(e.read));
  }
  return where;
}

void StabilityPage::startTest(double seconds) {
  durationOverride_ = std::max(1.0, seconds);
  start();
}

void StabilityPage::start() {
  if (running_) return;
  lhw::StressConfig config;
  bool wantGpu = false;
  config.kinds = chosenKinds(&wantGpu);
  const bool any = std::any_of(config.kinds.begin(), config.kinds.end(), [](bool on) { return on; });
  if (!any && !wantGpu) {
    emit finished(2);
    return;
  }
  const PresetSpec& preset = kPresets[std::max(0, presetBox_->currentIndex())];
  config.threads = expert_ ? threads_->value() : 0;
  config.isa = expert_ ? static_cast<lhw::StressIsa>(isaBox_->currentData().toInt()) : lhw::StressIsa::Auto;
  config.variableLoad = preset.variable;
  if (preset.cores) {
    config.cores = coreCpus_;
    config.coreSeconds = expert_ ? coreSeconds_->value() : 60;
  }
  runKinds_ = config.kinds;
  runGpu_ = wantGpu;
  runCores_ = preset.cores && !coreCpus_.empty();
  lastCpu_ = -1;
  if (config.kinds[static_cast<size_t>(lhw::StressKind::Memory)]) {
    const int pct = expert_ ? memoryPct_->value() : 60;
    config.memoryBytes = lastMemAvailable_ / 100 * static_cast<uint64_t>(pct);
  }
  if (const uint64_t l2 = coreCache(profile_.cpu)) config.cacheBytes = l2 * 3 / 4;

  clock_.invalidate();
  events_->clear();
  errorsLogged_ = 0;
  gpuErrorsLogged_ = 0;
  gpuThrottleSeen_ = gpuThrottleLast_ = 0;
  peakCpuTemp_ = peakGpuTemp_ = qQNaN();
  cpuTempLost_ = 0;
  throttle_.reset();
  peaks_.assign(catalog_->channels().size(), lhw::Series(2));
  end_ = End::None;
  endDetail_.clear();
  gpuTested_ = false;

  std::string error;
  if (any && !engine_.start(config, &error)) {
    logEvent(tr("The test could not start: %1")
                 .arg(error == "not enough memory" ? tr("not enough free memory") : QString::fromStdString(error)),
             theme::colors().danger);
    if (!wantGpu) {
      end_ = End::Failed;
      showVerdict();
      emit finished(2);
      return;
    }
  }
  if (wantGpu) {
    QString reason;
    gpuRunning_ = gpu_->start(&reason);
    gpuTested_ = gpuRunning_;
    if (!gpuRunning_) logEvent(tr("Graphics card test unavailable: %1").arg(reason), theme::colors().warn);
  }
  if (!engine_.running() && !gpuRunning_) {
    end_ = End::Failed;
    showVerdict();
    emit finished(2);
    return;
  }

  running_ = true;
  durationSec_ = durationOverride_ >= 0 ? durationOverride_ : durationBox_->currentData().toDouble();
  durationOverride_ = -1;
  clock_.start();
  QStringList parts;
  if (presetBox_->currentIndex() != kCustom)
    parts << presetBox_->currentText();
  else {
    for (int k = 0; k < loads_.size(); k++) {
      if (loads_[k]->isChecked() && (k != kGpuLoad || gpuRunning_)) parts << loads_[k]->text();
    }
  }
  QString what = parts.join(QStringLiteral(", "));
  if (engine_.running() && !runCores_) what += QStringLiteral(" · ") + tr("%n thread(s)", nullptr, engine_.threads());
  const bool vectorLoad = runKinds_[static_cast<size_t>(lhw::StressKind::SmallFft)] ||
                          runKinds_[static_cast<size_t>(lhw::StressKind::LargeFft)] ||
                          runKinds_[static_cast<size_t>(lhw::StressKind::Matrix)];
  if (engine_.running() && vectorLoad && *lhw::stressIsaName(engine_.isa()) != '\0')
    what += QStringLiteral(" · ") + QString::fromLatin1(lhw::stressIsaName(engine_.isa()));
  if (engine_.memoryBytes() > 0)
    what += QStringLiteral(" · ") + tr("%1 of memory").arg(fmt::bytes(engine_.memoryBytes()));
  logEvent(tr("Started: %1").arg(what), theme::colors().text);
  if (engine_.running() && catalog_->cpuTemperature() < 0)
    logEvent(tr("No processor temperature here: the test cannot stop by itself when the processor gets hot. "
                "Keep an eye on it."),
             theme::colors().warn);
  if (gpuRunning_) {
    // The renderer is known once the thread has made its context current.
    QTimer::singleShot(1500, this, [this] {
      if (gpuRunning_ && !gpu_->renderer().isEmpty())
        logEvent(tr("Graphics card under test: %1").arg(gpu_->renderer()), theme::colors().text);
    });
  }
  timer_->start();
  updateControls();
  updateCores();
  tick();
}

void StabilityPage::stop(End why, const QString& detail) {
  if (!running_) return;
  running_ = false;
  timer_->stop();
  engine_.stop();
  gpu_->stop();
  gpuRunning_ = false;
  // Once the workers are done: their last round counts too.
  refreshCounters();
  const lhw::StressCounters counts = engine_.counters();
  end_ = why;
  endDetail_ = detail;
  if (end_ == End::User && counts.totalErrors() + gpu_->errors() > 0) end_ = End::Errors;
  if (end_ == End::User && durationSec_ > 0 && elapsed() >= durationSec_) end_ = End::Finished;
  switch (end_) {
    case End::Finished:
      logEvent(tr("Finished after %1").arg(clockText(elapsed())), theme::colors().ok);
      break;
    case End::Temperature:
      logEvent(tr("Stopped for safety: %1").arg(detail), theme::colors().danger);
      break;
    case End::Errors:
      logEvent(tr("Stopped after an error"), theme::colors().danger);
      break;
    default:
      logEvent(tr("Stopped after %1").arg(clockText(elapsed())), theme::colors().text);
      break;
  }
  updateControls();
  updatePeaks();
  updateCores();
  showVerdict();
  setCurrent(1);
  const uint64_t errors = counts.totalErrors() + gpu_->errors();
  emit finished(end_ == End::Temperature ? 3 : end_ == End::Failed ? 2 : errors > 0 ? 1 : 0);
}

double StabilityPage::elapsed() const { return clock_.isValid() ? static_cast<double>(clock_.elapsed()) / 1000.0 : 0; }

void StabilityPage::logEvent(const QString& text, const QColor& color) {
  auto* item = new QTreeWidgetItem(events_);
  item->setText(0, clockText(elapsed()));
  item->setText(1, text);
  item->setToolTip(1, text);
  item->setForeground(1, color);
  events_->scrollToItem(item);
}

void StabilityPage::refreshCounters() {
  const lhw::StressCounters n = engine_.counters();
  // New errors, in words people can act on.
  const auto errors = engine_.errors();
  for (; errorsLogged_ < errors.size(); errorsLogged_++)
    logEvent(errorText(errors[errorsLogged_]), theme::colors().danger);
  if (gpu_->errors() > gpuErrorsLogged_) {
    logEvent(tr("Graphics card: the picture came out different from the first frame (%n time(s))", nullptr,
                static_cast<int>(gpu_->errors())),
             theme::colors().danger);
    gpuErrorsLogged_ = gpu_->errors();
  }

  counters_->clear();
  for (int k = 0; k < lhw::kStressKinds; k++) {
    if (!runKinds_[static_cast<size_t>(k)]) continue;
    auto* item = new QTreeWidgetItem(counters_);
    item->setText(0, kindName(static_cast<lhw::StressKind>(k)));
    item->setText(1, QLocale().toString(static_cast<qulonglong>(n.rounds[static_cast<size_t>(k)])));
    const uint64_t e = n.errors[static_cast<size_t>(k)];
    item->setText(2, QLocale().toString(static_cast<qulonglong>(e)));
    item->setForeground(2, e > 0 ? theme::colors().danger : theme::colors().ok);
  }
  if (runGpu_) {
    auto* item = new QTreeWidgetItem(counters_);
    item->setText(0, tr("Graphics card (frames)"));
    item->setText(1, QLocale().toString(static_cast<qulonglong>(gpu_->frames())));
    item->setText(2, QLocale().toString(static_cast<qulonglong>(gpu_->errors())));
    item->setForeground(2, gpu_->errors() > 0 ? theme::colors().danger : theme::colors().ok);
  }
}

void StabilityPage::tick() {
  if (!running_) return;
  refreshCounters();
  const lhw::StressCounters n = engine_.counters();
  const uint64_t errorCount = n.totalErrors() + gpu_->errors();
  const double t = elapsed();
  status_->setText(durationSec_ > 0 ? tr("Running · %1 of %2").arg(clockText(t), clockText(durationSec_))
                                    : tr("Running · %1").arg(clockText(t)));
  QStringList detail;
  if (runCores_) {
    const int cpu = engine_.currentCpu();
    if (cpu >= 0 && cpu != lastCpu_) {
      logEvent(tr("Now testing %1 (logical CPU %2)").arg(coreName(cpu)).arg(cpu), theme::colors().muted);
      lastCpu_ = cpu;
    }
    if (cpu >= 0) detail << coreName(cpu);
    updateCores();
  }
  detail << (errorCount == 0 ? tr("no errors so far") : tr("%n error(s)", nullptr, static_cast<int>(errorCount)));
  if (throttle_.throttled()) detail << tr("throttling");
  detail_->setText(detail.join(QStringLiteral(" · ")));
  status_->setStyleSheet(QStringLiteral("font-size: 17px; font-weight: 600; color: %1;")
                             .arg((errorCount > 0 ? theme::colors().danger : theme::colors().accent).name()));

  if (errorCount > 0 && stopOnError_->isChecked()) {
    stop(End::Errors);
    return;
  }
  if (durationSec_ > 0 && t >= durationSec_) stop(End::Finished);
}

void StabilityPage::onSnapshot(const Snapshot& s) {
  if (s.mem) lastMemAvailable_ = s.mem->available;
  const auto& values = catalog_->values();
  const int cpuTempIndex = catalog_->cpuTemperature();
  const double cpuTemp = cpuTempIndex >= 0 ? values[static_cast<size_t>(cpuTempIndex)] : qQNaN();
  const double cpuMhz = average(s.cpuMhz);
  const lhw::GpuSample* g = gpuIndex_ >= 0 && static_cast<size_t>(gpuIndex_) < s.gpus.size()
                                ? &s.gpus[static_cast<size_t>(gpuIndex_)]
                                : nullptr;
  const double nan = qQNaN();
  cpuTemp_.push(std::isfinite(cpuTemp) ? fmt::temperatureValue(cpuTemp) : nan);
  gpuTemp_.push(g && std::isfinite(g->temp) ? fmt::temperatureValue(g->temp) : nan);
  cpuClock_.push(cpuMhz);
  gpuClock_.push(g ? g->coreMhz : nan);
  cpuPower_.push(s.cpuPowerW);
  gpuPower_.push(g ? g->power : nan);
  cpuLoad_.push(s.cpuTotal);
  gpuLoad_.push(g ? g->load : nan);
  charts_[0]->setUnit(fmt::temperatureSymbol());
  for (LiveChart* chart : charts_) chart->update();

  if (!running_) return;
  for (size_t i = 0; i < peaks_.size() && i < values.size(); i++) peaks_[i].push(values[i]);
  if (std::isfinite(cpuTemp)) peakCpuTemp_ = std::isfinite(peakCpuTemp_) ? std::max(peakCpuTemp_, cpuTemp) : cpuTemp;
  if (gpuRunning_ && g && std::isfinite(g->temp))
    peakGpuTemp_ = std::isfinite(peakGpuTemp_) ? std::max(peakGpuTemp_, g->temp) : g->temp;

  // Throttling: the processor's clock and counters, the GPU's reasons.
  lhw::LoadSample load;
  load.t = elapsed();
  // Core by core and variable load change the average clock on purpose:
  // only the throttle counters say anything there.
  const bool steady = !runCores_ && !kPresets[std::max(0, presetBox_->currentIndex())].variable;
  load.cpuMhz = steady && std::isfinite(cpuMhz) ? cpuMhz : 0;
  load.cpuTemp = cpuTemp;
  if (hasThrottleCounters_) load.throttleCount = lhw::readThrottleCount(fs_);
  if (engine_.running()) {
    for (const auto& e : throttle_.push(load)) {
      const QString at = std::isfinite(e.temp) ? tr(" at %1").arg(fmt::temperature(e.temp)) : QString();
      switch (e.kind) {
        case lhw::ThrottleEvent::Kind::Counter:
          logEvent(
              tr("The processor throttled itself to cool down (%n time(s))", nullptr, static_cast<int>(e.count)) + at,
              theme::colors().warn);
          break;
        case lhw::ThrottleEvent::Kind::ClockDrop:
          logEvent(tr("Processor clock fell from %1 to %2 (−%3 %)")
                           .arg(fmt::mhz(e.fromMhz), fmt::mhz(e.toMhz))
                           .arg(qRound(100.0 * (1.0 - e.toMhz / e.fromMhz))) +
                       at,
                   theme::colors().warn);
          break;
        case lhw::ThrottleEvent::Kind::Recovered:
          logEvent(tr("Processor clock back to %1").arg(fmt::mhz(e.toMhz)), theme::colors().muted);
          break;
      }
    }
  }
  if (g && g->hasThrottle && gpuRunning_) {
    if (const uint64_t fresh = lhw::newGpuThrottle(gpuThrottleLast_, g->throttle); fresh != 0) {
      QStringList reasons;
      if ((fresh & lhw::kGpuPowerCap) != 0) reasons << tr("power limit");
      if ((fresh & lhw::kGpuHwSlowdown) != 0) reasons << tr("hardware slowdown");
      if ((fresh & lhw::kGpuThermal) != 0) reasons << tr("temperature");
      if ((fresh & lhw::kGpuHwThermal) != 0) reasons << tr("hardware temperature limit");
      if ((fresh & lhw::kGpuPowerBrake) != 0) reasons << tr("power brake");
      logEvent(tr("Graphics card clock limited: %1").arg(reasons.join(QStringLiteral(", "))), theme::colors().warn);
      gpuThrottleSeen_ |= fresh;
    }
    gpuThrottleLast_ = g->throttle;
  }

  // Safety stop. A processor temperature that was there and is gone (the
  // driver failed, the sensor hung) leaves the load unguarded: stop.
  if (engine_.running() && cpuTempIndex >= 0) {
    cpuTempLost_ = std::isfinite(cpuTemp) ? 0 : cpuTempLost_ + 1;
    if (cpuTempLost_ >= 5) {
      stop(End::Temperature, tr("the processor temperature could no longer be read"));
      return;
    }
  }
  const double limit = limit_->value();
  // A correction the user gave the sensor can only make it stop earlier.
  const int rawIndex = catalog_->cpuSensor();
  double guardTemp = cpuTemp;
  if (rawIndex >= 0 && rawIndex < s.rawSensors.size() && !(s.rawSensors[rawIndex] <= guardTemp))
    guardTemp = std::isfinite(s.rawSensors[rawIndex]) ? s.rawSensors[rawIndex] : guardTemp;
  if (std::isfinite(guardTemp) && guardTemp >= limit) {
    stop(End::Temperature, tr("the processor reached %1").arg(fmt::temperature(guardTemp)));
    return;
  }
  if (gpuRunning_ && g && std::isfinite(g->temp) && g->temp >= limit) {
    stop(End::Temperature, tr("the graphics card reached %1").arg(fmt::temperature(g->temp)));
    return;
  }
  if (current() == 1) updatePeaks();
}

void StabilityPage::updatePeaks() {
  peaksTree_->clear();
  const auto& chs = catalog_->channels();
  if (peaks_.size() != chs.size()) return;
  // Basic: the figures a stability test is about; Expert: every sensor.
  QStringList keyIds = {QStringLiteral("cpu:clock"), QStringLiteral("cpu:power"), QStringLiteral("cpu:load")};
  if (const int t = catalog_->cpuTemperature(); t >= 0) keyIds.prepend(chs[static_cast<size_t>(t)].id);
  if (gpuIndex_ >= 0 && gpuTested_) {
    const QString base =
        QStringLiteral("gpu:%1:").arg(QString::fromStdString(profile_.gpus[static_cast<size_t>(gpuIndex_)].pci.slot));
    for (const char* f : {"temp", "hotspot", "power", "clock", "load", "fan"}) keyIds << base + QLatin1String(f);
  }
  QHash<QString, QTreeWidgetItem*> groups;
  for (size_t i = 0; i < chs.size(); i++) {
    const Channel& ch = chs[i];
    const lhw::Series& p = peaks_[i];
    if (!p.hasStats() || ch.hidden) continue;
    const bool key = keyIds.contains(ch.id) || ch.unit == QLatin1String("RPM");
    if (!expert_ && !key) continue;
    QTreeWidgetItem*& group = groups[ch.group];
    if (!group) {
      group = new QTreeWidgetItem(peaksTree_);
      group->setText(0, ch.group);
      group->setFirstColumnSpanned(true);
      QFont f = group->font(0);
      f.setBold(true);
      group->setFont(0, f);
      group->setExpanded(true);
    }
    auto* item = new QTreeWidgetItem(group);
    item->setText(0, ch.name);
    item->setText(1, channelValueText(ch, p.min()));
    item->setText(2, channelValueText(ch, p.average()));
    item->setText(3, channelValueText(ch, p.max()));
    for (int col = 1; col <= 3; col++) item->setTextAlignment(col, Qt::AlignRight | Qt::AlignVCenter);
  }
  for (auto* group : groups) group->setExpanded(true);
}

void StabilityPage::showVerdict() {
  const auto& c = theme::colors();
  const lhw::StressCounters n = engine_.counters();
  const uint64_t errors = n.totalErrors() + gpu_->errors();
  QString title;
  QColor color = c.text;
  switch (end_) {
    case End::None:
      title = tr("No test run yet");
      color = c.muted;
      break;
    case End::Failed:
      title = tr("The test could not run");
      color = c.warn;
      break;
    case End::Temperature:
      title = tr("Stopped for safety: %1").arg(endDetail_);
      color = c.danger;
      break;
    default:
      if (errors > 0) {
        title = tr("Unstable: %n error(s) in %1", nullptr, static_cast<int>(errors)).arg(clockText(elapsed()));
        color = c.danger;
      } else if (end_ == End::Finished) {
        title = tr("Passed: no errors in %1").arg(clockText(elapsed()));
        color = c.ok;
      } else {
        title = tr("No errors in %1 (stopped before the end)").arg(clockText(elapsed()));
        color = c.accent;
      }
      break;
  }
  verdict_->setText(title);
  verdict_->setStyleSheet(QStringLiteral("font-size: 17px; font-weight: 600; color: %1;").arg(color.name()));
  if (end_ == End::None) {
    verdictDetail_->setText(
        tr("Start a test on the Test tab: the verdict, what happened and the highest "
           "temperatures, clocks and power appear here."));
    status_->setText(tr("Ready"));
    status_->setStyleSheet(QStringLiteral("font-size: 17px; font-weight: 600;"));
    detail_->clear();
    return;
  }
  if (end_ == End::Failed) {
    verdictDetail_->setText(tr("See the events below."));
    status_->setText(title);
    status_->setStyleSheet(QStringLiteral("font-size: 17px; font-weight: 600; color: %1;").arg(color.name()));
    detail_->clear();
    return;
  }
  QStringList lines;
  if (std::isfinite(peakCpuTemp_)) lines << tr("Hottest processor: %1").arg(fmt::temperature(peakCpuTemp_));
  if (std::isfinite(peakGpuTemp_)) lines << tr("Hottest graphics card: %1").arg(fmt::temperature(peakGpuTemp_));
  if (throttle_.drops() > 0)
    lines << tr("Throttling: the processor clock fell from %1 to %2 (%n time(s))", nullptr, throttle_.drops())
                 .arg(fmt::mhz(throttle_.highestMhz()), fmt::mhz(throttle_.lowestMhz()));
  if (throttle_.counterEvents() > 0)
    lines << tr("The processor throttled itself to cool down %n time(s)", nullptr,
                static_cast<int>(throttle_.counterEvents()));
  if ((gpuThrottleSeen_ & lhw::kGpuHeatReasons) != 0)
    lines << tr("The graphics card slowed down because of its temperature");
  else if ((gpuThrottleSeen_ & (lhw::kGpuPowerCap | lhw::kGpuPowerBrake)) != 0)
    lines << tr("The graphics card held its power limit (normal under full load)");
  if (throttle_.drops() == 0 && throttle_.counterEvents() == 0 && (gpuThrottleSeen_ & lhw::kGpuHeatReasons) == 0)
    lines << tr("No throttling");
  if (runCores_) {
    QStringList failing;
    int tested = 0;
    for (const lhw::CoreRun& r : engine_.coreRuns()) {
      if (r.seconds > 0) tested++;
      if (r.errors > 0) failing << coreName(r.cpu);
    }
    lines << (failing.isEmpty() ? tr("%n core(s) tested, none with errors", nullptr, tested)
                                : tr("Cores with errors: %1").arg(failing.join(QStringLiteral(", "))));
  }
  if (errors > 0)
    lines << tr(
        "Errors under load mean the machine is not stable: check overclock and undervolt settings, memory "
        "timings and cooling.");
  verdictDetail_->setText(lines.join(QStringLiteral("<br>")));
  status_->setText(title);
  status_->setStyleSheet(QStringLiteral("font-size: 17px; font-weight: 600; color: %1;").arg(color.name()));
  detail_->setText(tr("Details on the Results tab."));
}

void StabilityPage::updateControls() {
  bool any = presetBox_->currentIndex() != kCustom;
  for (QCheckBox* b : loads_) any = any || b->isChecked();
  startStop_->setText(running_ ? tr("Stop") : tr("Start"));
  startStop_->setEnabled(running_ || any);
  startStop_->setIcon(running_ ? QIcon()
                               : icons::icon(QStringLiteral("flame"), theme::colors().window, theme::colors().window));
  for (QCheckBox* b : loads_) b->setEnabled(!running_);
  presetBox_->setEnabled(!running_);
  isaBox_->setEnabled(!running_);
  coreSeconds_->setEnabled(!running_);
  durationBox_->setEnabled(!running_);
  for (QWidget* w : {static_cast<QWidget*>(threads_), static_cast<QWidget*>(memoryPct_)}) w->setEnabled(!running_);
}

void StabilityPage::saveSettings() const {
  QSettings st;
  const QStringList keys = {QStringLiteral("cpu"), QStringLiteral("fpu"), QStringLiteral("cache"),
                            QStringLiteral("memory"), QStringLiteral("gpu")};
  for (int i = 0; i < loads_.size(); i++) st.setValue(QStringLiteral("stability/") + keys[i], loads_[i]->isChecked());
  st.setValue(QStringLiteral("stability/duration"), durationBox_->currentData());
  st.setValue(QStringLiteral("stability/threads"), threads_->value());
  st.setValue(QStringLiteral("stability/memoryPct"), memoryPct_->value());
  st.setValue(QStringLiteral("stability/limit"), limit_->value());
  st.setValue(QStringLiteral("stability/stopOnError"), stopOnError_->isChecked());
  st.setValue(QStringLiteral("stability/preset"), presetBox_->currentData());
  st.setValue(QStringLiteral("stability/isa"), isaBox_->currentData());
  st.setValue(QStringLiteral("stability/coreSeconds"), coreSeconds_->value());
}
