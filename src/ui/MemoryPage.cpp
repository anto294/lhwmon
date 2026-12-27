#include "MemoryPage.h"

#include <QGridLayout>
#include <QLabel>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "Format.h"
#include "ProgramsCard.h"
#include "Sampler.h"
#include "Theme.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }

constexpr uint64_t kMiB = 1024ull * 1024;
constexpr uint64_t kGB = kMiB * 1024;  // modules are labelled in binary GB
constexpr uint64_t kMinRatioData = kMiB;

// "1.2 GiB" -> {"1.2", "GiB"}, for StatCard's value + unit.
QPair<QString, QString> splitBytes(quint64 b, int decimals = 1) {
  const QString s = fmt::bytes(b, decimals);
  const qsizetype sp = s.lastIndexOf(QLatin1Char(' '));
  return sp < 0 ? qMakePair(s, QString()) : qMakePair(s.left(sp), s.mid(sp + 1));
}

// Module sizes are named in binary gigabytes the way the label says: "16 GB".
QString moduleSize(uint64_t bytes) {
  if (bytes >= kGB) return QStringLiteral("%1 GB").arg(bytes / kGB);
  return QStringLiteral("%1 MB").arg(bytes / kMiB);
}

QString timings(const lhw::MemoryTimings& t) {
  QString s = QStringLiteral("%1 MT/s").arg(t.speed);
  if (t.cl > 0) s += QStringLiteral(" · %1-%2-%3-%4").arg(t.cl).arg(t.trcd).arg(t.trp).arg(t.tras);
  if (t.voltage > 0) s += QStringLiteral(" · %1 V").arg(fmt::number(t.voltage, 2));
  return s;
}

void addRow(InfoSection& s, const QString& field, const QString& value) {
  if (!value.trimmed().isEmpty()) s.rows.push_back({field, value});
}

// /proc/meminfo fields shown in the Details tab, grouped.
struct Field {
  const char* key;
  const char* label;
};
struct Group {
  const char* icon;
  const char* title;
  std::vector<Field> fields;
};

const std::vector<Group>& groups() {
  static const std::vector<Group> g = {
      {"memory",
       QT_TRANSLATE_NOOP("MemoryPage", "Usage"),
       {{"MemTotal", QT_TRANSLATE_NOOP("MemoryPage", "Total")},
        {"MemAvailable", QT_TRANSLATE_NOOP("MemoryPage", "Available")},
        {"MemFree", QT_TRANSLATE_NOOP("MemoryPage", "Free")},
        {"Buffers", QT_TRANSLATE_NOOP("MemoryPage", "Buffers")},
        {"Cached", QT_TRANSLATE_NOOP("MemoryPage", "Page cache")},
        {"SwapCached", QT_TRANSLATE_NOOP("MemoryPage", "Swap cache")},
        {"Shmem", QT_TRANSLATE_NOOP("MemoryPage", "Shared memory (tmpfs)")}}},
      {"pulse",
       QT_TRANSLATE_NOOP("MemoryPage", "Activity"),
       {{"Active(anon)", QT_TRANSLATE_NOOP("MemoryPage", "Active, anonymous")},
        {"Inactive(anon)", QT_TRANSLATE_NOOP("MemoryPage", "Inactive, anonymous")},
        {"Active(file)", QT_TRANSLATE_NOOP("MemoryPage", "Active, files")},
        {"Inactive(file)", QT_TRANSLATE_NOOP("MemoryPage", "Inactive, files")},
        {"Unevictable", QT_TRANSLATE_NOOP("MemoryPage", "Unevictable")},
        {"Mlocked", QT_TRANSLATE_NOOP("MemoryPage", "Locked")},
        {"Dirty", QT_TRANSLATE_NOOP("MemoryPage", "Waiting to be written")},
        {"Writeback", QT_TRANSLATE_NOOP("MemoryPage", "Being written")}}},
      {"chip",
       QT_TRANSLATE_NOOP("MemoryPage", "Kernel"),
       {{"AnonPages", QT_TRANSLATE_NOOP("MemoryPage", "Anonymous pages")},
        {"Mapped", QT_TRANSLATE_NOOP("MemoryPage", "Mapped files")},
        {"SReclaimable", QT_TRANSLATE_NOOP("MemoryPage", "Slab, reclaimable")},
        {"SUnreclaim", QT_TRANSLATE_NOOP("MemoryPage", "Slab, unreclaimable")},
        {"KernelStack", QT_TRANSLATE_NOOP("MemoryPage", "Kernel stacks")},
        {"PageTables", QT_TRANSLATE_NOOP("MemoryPage", "Page tables")},
        {"VmallocUsed", QT_TRANSLATE_NOOP("MemoryPage", "Vmalloc")},
        {"Percpu", QT_TRANSLATE_NOOP("MemoryPage", "Per-CPU")}}},
      {"layers",
       QT_TRANSLATE_NOOP("MemoryPage", "Commit and huge pages"),
       {{"CommitLimit", QT_TRANSLATE_NOOP("MemoryPage", "Commit limit")},
        {"Committed_AS", QT_TRANSLATE_NOOP("MemoryPage", "Committed")},
        {"AnonHugePages", QT_TRANSLATE_NOOP("MemoryPage", "Transparent huge pages")},
        {"HugePages_Total", QT_TRANSLATE_NOOP("MemoryPage", "Huge pages")},
        {"HugePages_Free", QT_TRANSLATE_NOOP("MemoryPage", "Huge pages free")},
        {"Hugepagesize", QT_TRANSLATE_NOOP("MemoryPage", "Huge page size")},
        {"HardwareCorrupted", QT_TRANSLATE_NOOP("MemoryPage", "Hardware corrupted")}}},
  };
  return g;
}

}  // namespace

QString MemoryPage::moduleName(const lhw::MemoryModule& m) {
  return m.slot >= 0 ? tr("DIMM %1").arg(m.slot + 1) : q(m.device);
}

InfoSection MemoryPage::moduleSection(const lhw::MemoryModule& m) {
  InfoSection s{moduleName(m), QStringLiteral("memory"), {}};
  addRow(s, tr("Manufacturer"), q(m.manufacturer));
  addRow(s, tr("Part number"), q(m.partNumber));
  addRow(s, tr("Memory chips"), q(m.dramManufacturer));
  if (m.year > 0) addRow(s, tr("Manufactured"), tr("Week %1, %2").arg(m.week).arg(m.year));
  addRow(s, tr("Type"), QStringLiteral("%1 %2").arg(q(m.type), q(m.formFactor)).trimmed());
  if (m.sizeBytes > 0) addRow(s, tr("Capacity"), moduleSize(m.sizeBytes));
  if (m.ranks > 0) {
    QStringList org;
    org << (m.ranks == 1 ? tr("1 rank") : tr("%1 ranks").arg(m.ranks));
    if (m.chipWidth > 0) org << tr("x%1 chips").arg(m.chipWidth);
    if (m.dieGbit > 0) org << tr("%1 Gbit dies").arg(m.dieGbit);
    addRow(s, tr("Organisation"), org.join(QStringLiteral(" · ")));
  }
  if (m.dataWidth > 0)
    addRow(s, tr("Data width"), m.ecc ? tr("%1-bit + ECC").arg(m.dataWidth) : tr("%1-bit").arg(m.dataWidth));
  if (m.jedec.speed > 0) addRow(s, tr("JEDEC"), timings(m.jedec));
  for (size_t i = 0; i < m.xmp.size(); i++) addRow(s, tr("XMP profile %1").arg(i + 1), timings(m.xmp[i]));
  if (m.hasXmp && m.xmp.empty()) addRow(s, tr("XMP"), tr("Present"));
  if (m.hasExpo) addRow(s, tr("EXPO"), tr("Present"));
  addRow(s, tr("SPD address"), QStringLiteral("i2c %1").arg(q(m.device)));
  return s;
}

MemoryPage::MemoryPage(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, QWidget* parent)
    : TabbedPage(parent), profile_(profile) {
  findSensors(chips);
  addTab(QStringLiteral("overview"), tr("Overview"), buildOverview());
  modulesTab_ = addTab(QStringLiteral("modules"), tr("Modules"), buildModules());
  detailsTab_ = addTab(QStringLiteral("details"), tr("Details"), buildDetails());
}

void MemoryPage::chipsAdded(const std::vector<lhw::Chip>& chips) {
  findSensors(chips);
  tiles_->setItemVisible(tempCard_, !memorySensors_.empty());
}

void MemoryPage::findSensors(const std::vector<lhw::Chip>& chips) {
  memorySensors_.clear();
  moduleSensor_.clear();
  // The first temperature of each memory chip, in flat order.
  int flat = 0;
  std::vector<std::pair<std::string, int>> byDevice;
  for (const auto& chip : chips) {
    for (size_t i = 0; i < chip.sensors.size(); i++) {
      if (chip.chipClass == lhw::ChipClass::Memory && chip.sensors[i].kind == lhw::SensorKind::Temperature) {
        memorySensors_.push_back(flat + static_cast<int>(i));
        byDevice.emplace_back(chip.devicePath, flat + static_cast<int>(i));
        break;
      }
    }
    flat += static_cast<int>(chip.sensors.size());
  }
  for (const auto& m : profile_.modules) {
    int idx = -1;
    for (const auto& [dev, i] : byDevice) {
      if (!m.sensorDevice.empty() && dev == m.sensorDevice) idx = i;
    }
    moduleSensor_.push_back(idx);
  }
}

void MemoryPage::setExpert(bool expert) {
  setTabVisible(modulesTab_, expert);
  setTabVisible(detailsTab_, expert);
}

QWidget* MemoryPage::buildOverview() {
  const auto& c = theme::colors();
  auto* page = new QWidget;
  auto* v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);

  constexpr int kChart = 60;
  tiles_ = new ResponsiveGrid(190, 4);
  usedCard_ = new StatCard(QStringLiteral("memory"), c.violet, tr("In use"));
  usedChart_ = new LiveChart;
  usedChart_->addSeries(&used_, c.violet);
  usedChart_->setRange(0, 100);
  usedMeter_ = new Meter;
  usedCard_->body()->addWidget(usedMeter_);
  usedCard_->setChart(usedChart_, kChart);

  availCard_ = new StatCard(QStringLiteral("layers"), c.sky, tr("Available"));
  auto* availNote = new QLabel(tr("Free memory plus cache the system can reclaim at once."));
  availNote->setWordWrap(true);
  availNote->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
  availCard_->body()->addStretch(1);
  availCard_->body()->addWidget(availNote);

  swapCard_ = new StatCard(QStringLiteral("disk"), c.accent, tr("Swap"));
  swapMeter_ = new Meter;
  swapCard_->body()->addStretch(1);
  swapCard_->body()->addWidget(swapMeter_);

  tempCard_ = new StatCard(QStringLiteral("thermometer"), c.heat, tr("Module temperature"));
  tempChart_ = new LiveChart;
  tempChart_->addTemperature(&hottest_, 85);
  tempChart_->setAutoRange(3);
  tempCard_->setChart(tempChart_, kChart);

  for (QWidget* t : {static_cast<QWidget*>(usedCard_), static_cast<QWidget*>(availCard_),
                     static_cast<QWidget*>(swapCard_), static_cast<QWidget*>(tempCard_)})
    tiles_->addWidget(t);
  tiles_->setItemVisible(tempCard_, !memorySensors_.empty());
  v->addWidget(tiles_);

  // What fills the RAM.
  auto* comp = new SectionCard(QStringLiteral("summary"), tr("What is in memory"));
  composition_ = new SegmentBar;
  comp->body()->addWidget(composition_);
  v->addWidget(comp);

  programs_ = new ProgramsCard(ProgramsCard::Of::Memory);
  v->addWidget(programs_);

  // History.
  auto* hist = new SectionCard(QStringLiteral("pulse"), tr("History"));
  hist->setNote(legendText({{tr("memory"), c.violet}, {tr("swap"), c.accent}}));
  history_ = new LiveChart;
  history_->setRange(0, 100);
  history_->setUnit(QStringLiteral("%"));
  history_->setFixedHeight(170);
  history_->addSeries(&used_, c.violet);
  history_->addSeries(&swap_, c.accent);
  hist->body()->addWidget(history_);
  v->addWidget(hist);

  // Installed modules.
  auto* mods = new SectionCard(QStringLiteral("memory"), tr("Modules"));
  if (profile_.modules.empty()) {
    auto* none = new QLabel(
        tr("The kernel does not expose the modules' SPD on this system. Loading the ee1004 (DDR4) or spd5118 (DDR5) "
           "driver may make them visible."));
    none->setWordWrap(true);
    none->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
    mods->body()->addWidget(none);
  } else {
    uint64_t total = 0;
    for (const auto& m : profile_.modules) total += m.sizeBytes;
    mods->setNote(tr("%1 installed").arg(moduleSize(total)));
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(18);
    grid->setVerticalSpacing(10);
    grid->setColumnStretch(1, 1);
    int row = 0;
    for (size_t i = 0; i < profile_.modules.size(); i++) {
      const lhw::MemoryModule& m = profile_.modules[i];
      auto* name = new QLabel(moduleName(m));
      name->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(c.text.name()));
      name->setToolTip(tr("SPD at i2c %1").arg(q(m.device)));
      QStringList desc;
      if (m.sizeBytes > 0) desc << moduleSize(m.sizeBytes);
      desc << QStringLiteral("%1 %2").arg(q(m.type), q(m.formFactor)).trimmed();
      QString what = desc.join(QLatin1Char(' '));
      const QString maker = QStringLiteral("%1 %2").arg(q(m.manufacturer), q(m.partNumber)).trimmed();
      if (!maker.isEmpty()) what += QStringLiteral("  ·  ") + maker;
      auto* descLabel = new QLabel(what);
      descLabel->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
      descLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
      descLabel->setWordWrap(true);  // long names must not make a narrow page scroll sideways
      QStringList speed;
      if (m.jedec.speed > 0) speed << QStringLiteral("%1-%2").arg(q(m.type)).arg(m.jedec.speed);
      if (!m.xmp.empty())
        speed << tr("XMP %1").arg(m.xmp.front().speed);
      else if (m.hasXmp)
        speed << QStringLiteral("XMP");
      if (m.hasExpo) speed << QStringLiteral("EXPO");
      auto* speedLabel = new QLabel(speed.join(QStringLiteral(" · ")));
      speedLabel->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
      speedLabel->setToolTip(tr("Rated speeds stored in the module. The speed it runs at is set by the firmware."));
      auto* temp = new QLabel(moduleSensor_[i] >= 0 ? QStringLiteral("—") : QString());
      temp->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
      temp->setMinimumWidth(64);
      moduleTemps_ << temp;
      grid->addWidget(name, row, 0);
      grid->addWidget(descLabel, row, 1);
      grid->addWidget(speedLabel, row, 2);
      grid->addWidget(temp, row, 3);
      row++;
    }
    mods->body()->addLayout(grid);
  }
  v->addWidget(mods);
  v->addStretch(1);
  return page;
}

QWidget* MemoryPage::buildModules() {
  const auto& c = theme::colors();
  auto* page = new QWidget;
  auto* v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(14);
  if (profile_.modules.empty()) {
    auto* card = new SectionCard(QStringLiteral("memory"), tr("Modules"));
    auto* none = new QLabel(
        tr("No module information: the kernel does not expose the SPD EEPROMs. On most PCs loading the ee1004 "
           "(DDR4) or spd5118 (DDR5) driver makes them readable."));
    none->setWordWrap(true);
    none->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
    card->body()->addWidget(none);
    v->addWidget(card);
  } else {
    auto* grid = new ResponsiveGrid(380, 2);
    for (const auto& m : profile_.modules) grid->addWidget(new InfoCard(moduleSection(m)));
    v->addWidget(grid);
    auto* note = new QLabel(
        tr("Speeds and timings are what each module declares it supports (JEDEC) and the overclocking profiles its "
           "maker stored (XMP, EXPO). The speed the memory runs at is chosen by the firmware."));
    note->setWordWrap(true);
    note->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
    v->addWidget(note);
  }
  v->addStretch(1);
  return page;
}

QWidget* MemoryPage::buildDetails() {
  auto* page = new QWidget;
  auto* v = new QVBoxLayout(page);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(14);

  breakdownGrid_ = new ResponsiveGrid(340, 2);
  for (const Group& g : groups()) {
    auto* card = new LiveInfoCard(QString::fromLatin1(g.icon), tr(g.title));
    breakdown_ << card;
    breakdownGrid_->addWidget(card);
  }
  v->addWidget(breakdownGrid_);

  auto* lower = new ResponsiveGrid(340, 2);
  auto* swapCard = new SectionCard(QStringLiteral("disk"), tr("Swap devices"));
  swapList_ = new QWidget;
  swapGrid_ = new QGridLayout(swapList_);
  swapGrid_->setContentsMargins(0, 0, 0, 0);
  swapGrid_->setHorizontalSpacing(14);
  swapGrid_->setVerticalSpacing(6);
  swapGrid_->setColumnStretch(0, 1);
  swapCard->body()->addWidget(swapList_);
  swapCard->body()->addStretch(1);
  lower->addWidget(swapCard);
  compression_ = new LiveInfoCard(QStringLiteral("layers"), tr("Compression"));
  lower->addWidget(compression_);
  v->addWidget(lower);
  v->addStretch(1);
  return page;
}

void MemoryPage::onSnapshot(const Snapshot& s) {
  programs_->onSnapshot(s);
  const auto& c = theme::colors();
  if (s.mem) {
    const lhw::MemInfo& m = *s.mem;
    const double pct = 100.0 * static_cast<double>(m.used()) / static_cast<double>(m.total);
    used_.push(pct);
    const auto u = splitBytes(m.used());
    usedCard_->setValue(u.first, u.second);
    usedCard_->setDetail(tr("of %1 · %2%").arg(fmt::bytes(m.total), fmt::number(pct, 0)));
    usedMeter_->setValue(pct / 100.0, c.violet);

    const auto a = splitBytes(m.available);
    availCard_->setValue(a.first, a.second);
    const uint64_t cache = m.available > m.free ? m.available - m.free : 0;
    availCard_->setDetail(tr("Free %1 · cache %2").arg(fmt::bytes(m.free), fmt::bytes(cache)));

    if (m.swapTotal > 0) {
      const double sp = 100.0 * static_cast<double>(m.swapUsed()) / static_cast<double>(m.swapTotal);
      swap_.push(sp);
      const auto w = splitBytes(m.swapUsed());
      swapCard_->setValue(w.first, w.second);
      QString detail = tr("of %1 · %2%").arg(fmt::bytes(m.swapTotal), fmt::number(sp, 0));
      for (const auto& z : s.zram) {
        // A ratio over a few kilobytes says nothing.
        if (z.compressed > 0 && z.original >= kMinRatioData)
          detail += QStringLiteral(" · ") +
                    tr("compressed %1×")
                        .arg(fmt::number(static_cast<double>(z.original) / static_cast<double>(z.compressed), 1));
      }
      swapCard_->setDetail(detail);
      swapMeter_->setValue(sp / 100.0, c.accent);
    } else {
      swap_.push(qQNaN());
      swapCard_->setValue(tr("Off"));
      swapCard_->setDetail(tr("No swap configured"));
      swapMeter_->setValue(0, c.accent);
    }

    // apps + reclaimable cache + free = total.
    const double total = static_cast<double>(m.total);
    const double apps = static_cast<double>(m.used());
    const double free = std::min(static_cast<double>(m.free), total - apps);
    const double reclaim = std::max(0.0, total - apps - free);
    composition_->setSegments(
        {{tr("Applications and system"), apps, c.violet, fmt::bytes(static_cast<quint64>(apps))},
         {tr("Cache"), reclaim, c.accent, fmt::bytes(static_cast<quint64>(reclaim))},
         {tr("Free"), free, theme::highContrast() ? c.grid : c.border, fmt::bytes(static_cast<quint64>(free))}},
        total);
  }

  // Module temperatures.
  double hot = qQNaN(), cold = qQNaN();
  for (int i : memorySensors_) {
    const double t = i < s.sensors.size() ? s.sensors[i] : qQNaN();
    if (!std::isfinite(t)) continue;
    hot = std::isfinite(hot) ? std::max(hot, t) : t;
    cold = std::isfinite(cold) ? std::min(cold, t) : t;
  }
  hottest_.push(hot);
  if (std::isfinite(hot)) {
    tempCard_->setValue(fmt::temperatureNumber(hot, 1), fmt::temperatureSymbol());
    tempCard_->setValueColor(theme::temperatureInk(hot, 85));
    tempCard_->setDetail(
        memorySensors_.size() > 1
            ? tr("Hottest of %1 · coolest %2").arg(memorySensors_.size()).arg(fmt::temperature(cold, 1))
            : tr("Max %1").arg(fmt::temperature(hottest_.max(), 1)));
  } else if (!memorySensors_.empty()) {
    tempCard_->setValue(QStringLiteral("—"));  // not the last one they gave
    tempCard_->setValueColor(theme::colors().faint);
  }
  for (int i = 0; i < moduleTemps_.size(); i++) {
    const int idx = moduleSensor_[static_cast<size_t>(i)];
    if (idx < 0) continue;
    const double t = idx < s.sensors.size() ? s.sensors[idx] : qQNaN();
    moduleTemps_[i]->setText(fmt::temperature(t, 1));
    moduleTemps_[i]->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;")
                                       .arg((std::isfinite(t) ? theme::temperatureText(t, 85) : c.faint).name()));
  }

  usedChart_->update();
  tempChart_->update();
  history_->update();
  updateDetails(s);
}

void MemoryPage::updateDetails(const Snapshot& s) {
  for (size_t g = 0; g < groups().size() && static_cast<int>(g) < breakdown_.size(); g++) {
    LiveInfoCard* card = breakdown_[static_cast<int>(g)];
    card->clearMarks();
    for (const Field& f : groups()[g].fields) {
      for (const auto& [key, value] : s.memFields) {
        if (key != f.key) continue;
        const bool count = lhw::startsWith(key, "HugePages_");
        card->setRow(q(key), tr(f.label), count ? QString::number(value) : fmt::bytes(value), q(key));
      }
    }
    card->hideUnmarked();
    breakdownGrid_->setItemVisible(card, !card->isEmpty());
  }
  updateSwapDevices(s);

  compression_->clearMarks();
  for (const auto& z : s.zram) {
    QString text = q(z.algorithm);
    if (z.original >= kMinRatioData) {
      text +=
          QStringLiteral(" · ") +
          tr("%1 stored in %2 of RAM (%3×)")
              .arg(fmt::bytes(z.original), fmt::bytes(z.memUsed),
                   fmt::number(
                       static_cast<double>(z.original) / static_cast<double>(std::max<uint64_t>(1, z.compressed)), 1));
    } else if (z.original > 0) {
      text += QStringLiteral(" · ") + tr("%1 stored").arg(fmt::bytes(z.original));
    } else {
      text += QStringLiteral(" · ") + tr("empty");
    }
    text += QStringLiteral(" · ") + tr("capacity %1").arg(fmt::bytes(z.diskSize));
    compression_->setRow(QStringLiteral("zram:") + q(z.name), q(z.name), text,
                         tr("Compressed block device in RAM, usually used as swap"));
  }
  if (s.zswap) {
    QString text;
    if (s.zswap->enabled) {
      uint64_t pool = 0, stored = 0;
      for (const auto& [key, value] : s.memFields) {
        if (key == "Zswap") pool = value;
        if (key == "Zswapped") stored = value;
      }
      QStringList parts{tr("On")};
      if (!s.zswap->compressor.empty()) parts << q(s.zswap->compressor);
      parts << tr("%1 stored in %2").arg(fmt::bytes(stored), fmt::bytes(pool));
      if (s.zswap->maxPoolPercent > 0) parts << tr("up to %1% of RAM").arg(s.zswap->maxPoolPercent);
      text = parts.join(QStringLiteral(" · "));
    } else {
      text = tr("Off");
    }
    compression_->setRow(QStringLiteral("zswap"), QStringLiteral("zswap"), text,
                         tr("Compressed cache in front of the swap devices"));
  }
  if (s.zram.empty() && !s.zswap) compression_->setRow(QStringLiteral("none"), tr("Status"), tr("Not in use"));
  compression_->hideUnmarked();
}

void MemoryPage::updateSwapDevices(const Snapshot& s) {
  const auto& c = theme::colors();
  QStringList paths;
  for (const auto& d : s.swaps) paths << q(d.path);
  if (paths != swapPaths_) {
    // The set changed (swapon/swapoff): rebuild the rows.
    swapPaths_ = paths;
    while (QLayoutItem* item = swapGrid_->takeAt(0)) {
      delete item->widget();
      delete item;
    }
    swapRows_.clear();
    if (s.swaps.empty()) {
      auto* none = new QLabel(tr("No swap configured"));
      none->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
      swapGrid_->addWidget(none, 0, 0);
    }
    int row = 0;
    for (const auto& d : s.swaps) {
      auto* name = new QLabel(q(d.path));
      name->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(c.text.name()));
      const QString type = d.type == "partition" ? tr("partition") : d.type == "file" ? tr("file") : q(d.type);
      auto* info = new QLabel(tr("%1 · priority %2").arg(type).arg(d.priority));
      info->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
      auto* amount = new QLabel;
      amount->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
      amount->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
      auto* meter = new Meter;
      swapGrid_->addWidget(name, row, 0);
      swapGrid_->addWidget(amount, row, 1);
      swapGrid_->addWidget(meter, row + 1, 0, 1, 2);
      swapGrid_->addWidget(info, row + 2, 0, 1, 2);
      swapRows_.push_back({amount, meter});
      row += 3;
    }
  }
  for (int i = 0; i < swapRows_.size() && i < static_cast<int>(s.swaps.size()); i++) {
    const auto& d = s.swaps[static_cast<size_t>(i)];
    swapRows_[i].first->setText(tr("%1 of %2").arg(fmt::bytes(d.used), fmt::bytes(d.size)));
    const double frac = d.size > 0 ? static_cast<double>(d.used) / static_cast<double>(d.size) : 0;
    swapRows_[i].second->setValue(frac, c.accent);
  }
}
