#include "ProcessorPage.h"

#include <QEvent>
#include <QGridLayout>
#include <QHelpEvent>
#include <QLabel>
#include <QPaintEvent>
#include <QPainter>
#include <QToolTip>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <iterator>
#include <map>

#include "Format.h"
#include "ProgramsCard.h"
#include "Sampler.h"
#include "Theme.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }

void addRow(InfoSection& s, const QString& field, const QString& value) {
  if (!value.trimmed().isEmpty()) s.rows.push_back({field, value});
}

QString joined(const std::vector<std::string>& items, const QString& sep = QStringLiteral(", ")) {
  QStringList out;
  for (const auto& i : items) out << q(i);
  return out.join(sep);
}

// "balance_performance" -> "balance performance".
QString pretty(const std::string& token) { return q(token).replace('_', ' '); }

double finiteOr(const QVector<double>& v, int i, double fallback = qQNaN()) {
  return i >= 0 && i < v.size() && std::isfinite(v[i]) ? v[i] : fallback;
}

// Tile geometry of the core grid.
constexpr int kTileMinW = 210, kTileGap = 10, kPad = 12, kHeadH = 20, kRowH = 19, kClockBarH = 4;

}  // namespace

// ---- CoreGrid ---------------------------------------------------------------------

CoreGrid::CoreGrid(std::vector<lhw::LogicalCpu> cpus, QWidget* parent)
    : QWidget(parent), slide_(this, 380, motion::kReading, [this] {
        // The bars alone, not the names and numbers of every core.
        QRegion bars;
        for (size_t i = 0; i < cores_.size(); i++) {
          const QRectF tile = tileRect(static_cast<int>(i), width());
          for (int row = 0; row < static_cast<int>(cores_[i].threads.size()); row++)
            bars += loadBar(tile, row).toAlignedRect();
          bars += clockBar(tile).toAlignedRect();
        }
        update(bars);
      }) {
  setCpus(std::move(cpus));
  QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Preferred);
  sp.setHeightForWidth(true);
  setSizePolicy(sp);
}

void CoreGrid::setCpus(std::vector<lhw::LogicalCpu> cpus) {
  cpus_ = std::move(cpus);
  cores_ = lhw::groupCores(cpus_);
  for (const auto& c : cores_) maxThreads_ = std::max(maxThreads_, static_cast<int>(c.threads.size()));
  for (const auto& c : cpus_) maxMhz_ = std::max(maxMhz_, c.maxMhz);
  load_.clear();
  mhz_.clear();
  loadBefore_.clear();
  mhzBefore_.clear();
  updateGeometry();
}

void CoreGrid::setValues(const QVector<double>& load, const QVector<double>& mhz) {
  QVector<double> loadNow = load, mhzNow = mhz;
  for (int i = 0; i < loadNow.size(); i++) loadNow[i] = shown(loadBefore_, load_, i);
  for (int i = 0; i < mhzNow.size(); i++) mhzNow[i] = shown(mhzBefore_, mhz_, i);
  loadBefore_ = loadNow;
  mhzBefore_ = mhzNow;
  load_ = load;
  mhz_ = mhz;
  // Without cpuinfo_max_freq (VMs) scale the clock bars to the highest clock seen.
  for (double m : mhz_) {
    if (std::isfinite(m)) maxMhz_ = std::max(maxMhz_, m);
  }
  if (motion::allowed(this)) slide_.start();
  update();
}

double CoreGrid::shown(const QVector<double>& before, const QVector<double>& now, int i) const {
  const double to = finiteOr(now, i), from = finiteOr(before, i);
  return std::isfinite(to) && std::isfinite(from) ? from + (to - from) * slide_.at() : to;
}

double CoreGrid::coreMhz(const QVector<double>& mhz, size_t core) const {
  double most = qQNaN();
  for (const size_t t : cores_[core].threads) most = std::fmax(most, finiteOr(mhz, static_cast<int>(t)));
  return most;
}

QRectF CoreGrid::loadBar(const QRectF& tile, int row) const {
  const QRectF inner = tile.adjusted(kPad, kPad, -kPad, -kPad);
  return {inner.left() + 58, inner.top() + kHeadH + 8 + row * kRowH + kRowH / 2.0 - 3,
          std::max<qreal>(10, inner.width() - 58 - 46), 6};
}

QRectF CoreGrid::clockBar(const QRectF& tile) const {
  const QRectF inner = tile.adjusted(kPad, kPad, -kPad, -kPad);
  return {inner.left(), inner.bottom() - kClockBarH, inner.width(), kClockBarH};
}

int CoreGrid::columnsFor(int width) const {
  const int n = std::max<int>(1, static_cast<int>(cores_.size()));
  const int fit = std::clamp((width + kTileGap) / (kTileMinW + kTileGap), 1, n);
  // Same number of rows, but spread evenly: 6 cores in 4 columns -> 3 + 3.
  const int rows = (n + fit - 1) / fit;
  return (n + rows - 1) / rows;
}

int CoreGrid::tileHeight() const { return kPad + kHeadH + 8 + maxThreads_ * kRowH + 6 + kClockBarH + kPad; }

int CoreGrid::heightForWidth(int width) const {
  if (cores_.empty()) return 0;
  const int cols = columnsFor(width);
  const int rows = (static_cast<int>(cores_.size()) + cols - 1) / cols;
  return rows * tileHeight() + (rows - 1) * kTileGap;
}

QRectF CoreGrid::tileRect(int i, int width) const {
  const int cols = columnsFor(width);
  const qreal w = (width - (cols - 1) * kTileGap) / static_cast<qreal>(cols);
  const int row = i / cols, col = i % cols;
  return {col * (w + kTileGap), static_cast<qreal>(row * (tileHeight() + kTileGap)), w,
          static_cast<qreal>(tileHeight())};
}

QString CoreGrid::coreLabel(int i) const {
  return physicalCoreName(cores_[static_cast<size_t>(i)], cores_.back().package != cores_.front().package);
}

void CoreGrid::paintEvent(QPaintEvent* e) {
  const auto& c = theme::colors();
  const QRegion& dirty = e->region();
  const auto stops = theme::loadStops(0, 100);
  const auto clocks = theme::duotone(c.blue);
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  const QFont base = font();
  QFont bold = base;
  bold.setWeight(QFont::DemiBold);
  QFont small = base;
  small.setPointSizeF(base.pointSizeF() * 0.88);

  for (int i = 0; i < static_cast<int>(cores_.size()); i++) {
    const lhw::PhysicalCore& pc = cores_[static_cast<size_t>(i)];
    const QRectF tile = tileRect(i, width());
    if (!dirty.intersects(tile.toAlignedRect())) continue;
    const QRectF r = tile.adjusted(0.5, 0.5, -0.5, -0.5);
    QColor border = c.border;
    if (pc.preferred) {
      border = c.warn;
      if (!theme::highContrast()) border.setAlpha(110);
    }
    p.setPen(QPen(border, 1));
    p.setBrush(c.surface);
    p.drawRoundedRect(r, 10, 10);

    const QRectF inner = tile.adjusted(kPad, kPad, -kPad, -kPad);
    int row = 0;
    for (const size_t t : pc.threads) {
      const double load = shown(loadBefore_, load_, static_cast<int>(t));
      paintBar(p, loadBar(tile, row++), std::isfinite(load) ? std::clamp(load / 100, 0.0, 1.0) : 0, stops,
               theme::loadColor(load));
    }
    // Clock relative to the highest clock any core can reach.
    const double before = coreMhz(mhzBefore_, static_cast<size_t>(i)), now = coreMhz(mhz_, static_cast<size_t>(i));
    const double clock = std::isfinite(before) && std::isfinite(now) ? before + (now - before) * slide_.at() : now;
    paintBar(p, clockBar(tile), std::isfinite(clock) && maxMhz_ > 0 ? std::clamp(clock / maxMhz_, 0.0, 1.0) : 0, clocks,
             c.blue);

    // Header: "Core N", star, core type, clock on the right.
    const QRectF head(inner.left(), inner.top(), inner.width(), kHeadH);
    const qreal top = head.bottom() + 8, height = static_cast<qreal>(pc.threads.size()) * kRowH;
    // Between two readings only the bars move: no need of the texts then.
    const QRectF names(inner.left(), top, 56, height), numbers(inner.right() - 44, top, 44, height);
    const QRectF texts[] = {head, names, numbers};
    if (std::none_of(std::begin(texts), std::end(texts),
                     [&dirty](const QRectF& t) { return dirty.intersects(t.toAlignedRect()); }))
      continue;
    p.setFont(bold);
    p.setPen(c.text);
    const QString label = coreLabel(i);
    p.drawText(head, Qt::AlignLeft | Qt::AlignVCenter, label);
    qreal x = head.left() + QFontMetricsF(bold).horizontalAdvance(label) + 6;
    if (pc.preferred) {
      p.setPen(c.warn);
      p.drawText(QRectF(x, head.top(), 16, kHeadH), Qt::AlignCenter, QStringLiteral("★"));
      x += 18;
    }
    if (!pc.coreType.empty()) {
      p.setFont(small);
      const qreal badgeWidth = QFontMetricsF(small).horizontalAdvance(q(pc.coreType)) + 10;
      const QRectF badge(x, head.top() + 2, badgeWidth, kHeadH - 4);
      QColor bg = pc.coreType == "P" ? c.blue : c.violet;
      p.setPen(Qt::NoPen);
      p.setBrush(QColor(bg.red(), bg.green(), bg.blue(), 40));
      p.drawRoundedRect(badge, 4, 4);
      p.setPen(bg);
      p.drawText(badge, Qt::AlignCenter, q(pc.coreType));
    }
    p.setFont(bold);
    p.setPen(c.text);
    p.drawText(head, Qt::AlignRight | Qt::AlignVCenter, fmt::mhz(now));

    // One row per thread: "CPU n", load bar, percentage.
    p.setFont(small);
    qreal y = top;
    for (size_t t : pc.threads) {
      const double load = finiteOr(load_, static_cast<int>(t));
      const QRectF line(inner.left(), y, inner.width(), kRowH);
      p.setPen(c.muted);
      p.drawText(QRectF(line.left(), line.top(), 56, kRowH), Qt::AlignLeft | Qt::AlignVCenter,
                 tr("CPU %1").arg(cpus_[t].index));
      p.setPen(std::isfinite(load) ? c.text : c.faint);
      p.drawText(QRectF(line.right() - 44, line.top(), 44, kRowH), Qt::AlignRight | Qt::AlignVCenter,
                 std::isfinite(load) ? QStringLiteral("%1%").arg(fmt::number(load, 0)) : QStringLiteral("—"));
      y += kRowH;
    }
  }
  p.setFont(base);
}

bool CoreGrid::event(QEvent* e) {
  if (e->type() != QEvent::ToolTip) return QWidget::event(e);
  auto* he = static_cast<QHelpEvent*>(e);
  for (int i = 0; i < static_cast<int>(cores_.size()); i++) {
    if (!tileRect(i, width()).contains(he->pos())) continue;
    const lhw::PhysicalCore& pc = cores_[static_cast<size_t>(i)];
    QStringList threads;
    int rank = -1;
    double max = 0;
    for (size_t t : pc.threads) {
      threads << QString::number(cpus_[t].index);
      rank = std::max(rank, cpus_[t].perfRank);
      max = std::max(max, cpus_[t].maxMhz);
    }
    QString tip = QStringLiteral("<b>%1</b><br>%2").arg(coreLabel(i), tr("Logical CPUs: %1").arg(threads.join(", ")));
    if (max > 0) tip += QStringLiteral("<br>") + tr("Maximum clock: %1").arg(fmt::mhz(max));
    if (rank >= 0) tip += QStringLiteral("<br>") + tr("Performance ranking: %1").arg(rank);
    if (pc.preferred)
      tip += QStringLiteral("<br>") + tr("Preferred core: the scheduler favours it for single-thread work");
    if (pc.coreType == "P") tip += QStringLiteral("<br>") + tr("Performance core");
    if (pc.coreType == "E") tip += QStringLiteral("<br>") + tr("Efficiency core");
    if (pc.coreType == "LP") tip += QStringLiteral("<br>") + tr("Low-power efficiency core");
    QToolTip::showText(he->globalPos(), tip, this);
    return true;
  }
  QToolTip::hideText();
  e->ignore();
  return true;
}

// ---- ProcessorPage ------------------------------------------------------------------

QList<InfoSection> ProcessorPage::sections(const SystemProfile& p) {
  const auto tr = [](const char* s) { return ProcessorPage::tr(s); };
  const lhw::CpuInfo& cpu = p.cpu;
  const lhw::CpuPower& pw = p.cpuPower;
  QList<InfoSection> out;

  InfoSection id{tr("Identification"), QStringLiteral("cpu"), {}};
  addRow(id, tr("Model"), q(cpu.model));
  addRow(id, tr("Vendor"), q(lhw::cpuVendorName(cpu.vendor)));
  QString arch = p.arch;
  if (const int level = lhw::x86Level(cpu.flags); level > 0) arch += QStringLiteral(" · x86-64-v%1").arg(level);
  addRow(id, tr("Architecture"), arch);
  if (cpu.family >= 0 && cpu.modelNumber >= 0) {
    const auto hex = [](int v) { return QString::number(v, 16).toUpper() + QLatin1Char('h'); };
    addRow(id, tr("Signature"),
           tr("Family %1, model %2, stepping %3").arg(cpu.family).arg(cpu.modelNumber).arg(std::max(0, cpu.stepping)) +
               QStringLiteral("  (%1 / %2 / %3)")
                   .arg(hex(cpu.family), hex(cpu.modelNumber), hex(std::max(0, cpu.stepping))));
  }
  addRow(id, tr("Microcode"), q(cpu.microcode));
  if (cpu.threads > 0) {
    QString topo = fmt::coresAndThreads(cpu.cores, cpu.threads);
    if (cpu.packages > 1) topo = tr("%1 sockets, ").arg(cpu.packages) + topo;
    addRow(id, tr("Topology"), topo);
  }
  int pCores = 0, eCores = 0, lowPower = 0;
  for (const auto& c : lhw::groupCores(p.cpus)) {
    pCores += c.coreType == "P";
    eCores += c.coreType == "E";
    lowPower += c.coreType == "LP";
  }
  if (pCores + eCores + lowPower > 0) {
    QString types = tr("%1 performance + %2 efficiency").arg(pCores).arg(eCores);
    if (lowPower > 0) types = tr("%1 + %2 low-power").arg(types).arg(lowPower);
    addRow(id, tr("Core types"), types);
  }
  if (!pw.smtControl.empty()) {
    QString smt;
    if (pw.smtControl == "on")
      smt = tr("Enabled");
    else if (pw.smtControl == "off")
      smt = tr("Disabled");
    else if (pw.smtControl == "forceoff")
      smt = tr("Disabled (forced at boot)");
    else if (pw.smtControl == "notsupported")
      smt = tr("Not supported");
    else
      smt = q(pw.smtControl);
    addRow(id, tr("Multithreading (SMT)"), smt);
  }
  out << id;

  InfoSection clk{tr("Clocks & power"), QStringLiteral("gauge"), {}};
  if (pw.hwMaxMhz > 0)
    addRow(clk, tr("Hardware range"),
           pw.hwMinMhz > 0 ? tr("%1 – %2").arg(fmt::mhz(pw.hwMinMhz), fmt::mhz(pw.hwMaxMhz)) : fmt::mhz(pw.hwMaxMhz));
  if (pw.baseMhz > 0) addRow(clk, tr("Base clock"), fmt::mhz(pw.baseMhz));
  if (pw.scalingMaxMhz > 0 &&
      (std::fabs(pw.scalingMaxMhz - pw.hwMaxMhz) > 1 || std::fabs(pw.scalingMinMhz - pw.hwMinMhz) > 1))
    addRow(clk, tr("Policy limits"), tr("%1 – %2").arg(fmt::mhz(pw.scalingMinMhz), fmt::mhz(pw.scalingMaxMhz)));
  if (!pw.driver.empty()) {
    QString drv = q(pw.driver);
    if (!pw.driverMode.empty()) drv += QStringLiteral(" (%1)").arg(tr("%1 mode").arg(q(pw.driverMode)));
    addRow(clk, tr("Frequency driver"), drv);
  }
  if (!pw.governor.empty()) {
    QString gov = q(pw.governor);
    if (pw.governors.size() > 1) gov += QStringLiteral("  ·  ") + tr("available: %1").arg(joined(pw.governors));
    addRow(clk, tr("Governor"), gov);
  }
  if (!pw.epp.empty()) {
    QString epp = pretty(pw.epp);
    if (pw.epps.size() > 1) {
      QStringList all;
      for (const auto& e : pw.epps) all << pretty(e);
      epp += QStringLiteral("  ·  ") + tr("available: %1").arg(all.join(QStringLiteral(", ")));
    }
    addRow(clk, tr("Energy preference"), epp);
  }
  if (pw.boost) addRow(clk, tr("Boost"), *pw.boost ? tr("Enabled") : tr("Disabled"));
  if (!pw.idleDriver.empty()) {
    QString idle = q(pw.idleDriver);
    if (!pw.idleGovernor.empty()) idle += QStringLiteral(" · ") + tr("%1 governor").arg(q(pw.idleGovernor));
    addRow(clk, tr("Idle driver"), idle);
  }
  addRow(clk, tr("Idle states"), joined(pw.idleStates, QStringLiteral(" · ")));
  out << clk;

  InfoSection cache{tr("Caches"), QStringLiteral("layers"), {}};
  uint64_t total = 0;
  for (const auto& c : cpu.caches) {
    const QString name = c.type == "Data"          ? tr("L%1 data").arg(c.level)
                         : c.type == "Instruction" ? tr("L%1 instruction").arg(c.level)
                                                   : tr("L%1").arg(c.level);
    QString v = c.instances > 1 ? QStringLiteral("%1 × %2").arg(c.instances).arg(fmt::bytes(c.sizeBytes, 0))
                                : fmt::bytes(c.sizeBytes, 0);
    if (c.ways > 0) v += QStringLiteral(" · ") + tr("%1-way").arg(c.ways);
    if (c.lineSize > 0) v += QStringLiteral(" · ") + tr("%1-byte line").arg(c.lineSize);
    addRow(cache, name, v);
    total += c.sizeBytes * static_cast<uint64_t>(std::max(1, c.instances));
  }
  if (total > 0) addRow(cache, tr("Total"), fmt::bytes(total));
  out << cache;

  for (InfoSection& sec : out) {
    if (sec.rows.isEmpty()) sec.rows.push_back({tr("Details"), tr("Not available on this system")});
  }
  return out;
}

void ProcessorPage::chipsAdded(const std::vector<lhw::Chip>& chips) {
  const auto cpuTemp = cpuTemperatureIndex(chips);
  if (cpuTemp && !cpuTempIndex_) tempCard_->setDetail({});
  cpuTempIndex_ = cpuTemp;
}

void ProcessorPage::processorChanged() {
  cores_->setCpus(profile_.cpus);
  cores_->setVisible(!profile_.cpus.empty());
  replaceTab(detailsTab_, buildDetails());
}

ProcessorPage::ProcessorPage(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, QWidget* parent)
    : TabbedPage(parent), profile_(profile) {
  const auto& c = theme::colors();
  cpuTempIndex_ = cpuTemperatureIndex(chips);

  auto* overview = new QWidget;
  auto* v = new QVBoxLayout(overview);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);

  // Live tiles.
  auto* tiles = new ResponsiveGrid(170, 5);
  constexpr int kChart = 64;
  loadCard_ = new StatCard(QStringLiteral("pulse"), c.accent, tr("Utilisation"));
  loadChart_ = new LiveChart;
  loadChart_->addLoad(&load_);
  loadChart_->setRange(0, 100);
  loadCard_->setChart(loadChart_, kChart);

  clockCard_ = new StatCard(QStringLiteral("gauge"), c.blue, tr("Average clock"));
  clockChart_ = new LiveChart;
  clockChart_->addSeries(&clock_, c.blue);
  clockChart_->setAutoRange(200);
  clockCard_->setChart(clockChart_, kChart);

  tempCard_ = new StatCard(QStringLiteral("thermometer"), c.heat, tr("Temperature"));
  tempChart_ = new LiveChart;
  tempChart_->addTemperature(&temp_);
  tempChart_->setAutoRange(4);
  tempCard_->setChart(tempChart_, kChart);
  if (!cpuTempIndex_) tempCard_->setDetail(tr("No CPU temperature sensor found"));

  powerCard_ = new StatCard(QStringLiteral("bolt"), c.pink, tr("Package power"));
  powerChart_ = new LiveChart;
  powerChart_->addSeries(&power_, c.pink);
  powerChart_->setAutoRange(5);
  powerCard_->setChart(powerChart_, kChart);
  powerCard_->setDetail(tr("Not reported by this processor"));

  auto* topoCard = new StatCard(QStringLiteral("chip"), c.violet, tr("Topology"));
  const lhw::CpuInfo& cpu = profile_.cpu;
  topoCard->setValue(cpu.cores > 0 ? QString::number(cpu.cores) : QStringLiteral("—"),
                     cpu.cores > 0 ? tr("core(s)", nullptr, cpu.cores) : QString());
  QStringList topo;
  if (cpu.threads > 0) topo << tr("%n thread(s)", nullptr, cpu.threads);
  if (cpu.packages > 1) topo << tr("%1 sockets").arg(cpu.packages);
  if (const int level = lhw::x86Level(cpu.flags); level > 0) topo << QStringLiteral("x86-64-v%1").arg(level);
  topoCard->setDetail(topo.join(QStringLiteral(" · ")));
  QString model = q(cpu.model);
  auto* modelLabel = new QLabel(model);
  modelLabel->setWordWrap(true);
  modelLabel->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(c.text.name()));
  topoCard->body()->addStretch(1);
  topoCard->body()->addWidget(modelLabel);

  for (QWidget* t :
       {static_cast<QWidget*>(loadCard_), static_cast<QWidget*>(clockCard_), static_cast<QWidget*>(tempCard_),
        static_cast<QWidget*>(powerCard_), static_cast<QWidget*>(topoCard)})
    tiles->addWidget(t);
  v->addWidget(tiles);

  programs_ = new ProgramsCard(ProgramsCard::Of::Processor);
  v->addWidget(programs_);

  // Per-core grid.
  auto* coresCard = new SectionCard(QStringLiteral("cpu"), tr("Cores"));
  cores_ = new CoreGrid(profile_.cpus);
  bool anyPreferred = false;
  for (const auto& pc : lhw::groupCores(profile_.cpus)) anyPreferred = anyPreferred || pc.preferred;
  QString note = tr("load per thread · core clock");
  if (anyPreferred)
    note += QStringLiteral(" · <span style=\"color:%1\">★</span> %2").arg(c.warn.name(), tr("preferred core"));
  coresCard->setNote(note);
  if (profile_.cpus.empty()) {
    auto* none = new QLabel(tr("Not available on this system"));
    none->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
    coresCard->body()->addWidget(none);
  }
  coresCard->body()->addWidget(cores_);
  cores_->setVisible(!profile_.cpus.empty());
  v->addWidget(coresCard);
  addTab(QStringLiteral("overview"), tr("Overview"), overview);

  detailsTab_ = addTab(QStringLiteral("details"), tr("Details"), buildDetails());
  securityTab_ = addTab(QStringLiteral("security"), tr("Security"), buildVulnerabilityCard());
}

QWidget* ProcessorPage::buildDetails() {
  auto* details = new QWidget;
  auto* grid = new QGridLayout(details);
  grid->setContentsMargins(0, 0, 0, 0);
  grid->setSpacing(14);
  const QList<InfoSection> secs = sections(profile_);
  grid->addWidget(new InfoCard(secs[0]), 0, 0);
  grid->addWidget(new InfoCard(secs[1]), 0, 1);
  grid->addWidget(new InfoCard(secs[2]), 1, 0);
  grid->addWidget(buildIsaCard(), 1, 1);
  grid->setColumnStretch(0, 1);
  grid->setColumnStretch(1, 1);
  return details;
}

void ProcessorPage::setExpert(bool expert) {
  setTabVisible(detailsTab_, expert);
  setTabVisible(securityTab_, expert);
}

QWidget* ProcessorPage::buildIsaCard() {
  const auto& c = theme::colors();
  auto* card = new SectionCard(QStringLiteral("layers"), tr("Instruction sets"));
  const auto isa = lhw::instructionSets(profile_.cpu.flags);
  if (isa.empty()) {
    auto* none = new QLabel(tr("Not available on this system"));
    none->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
    card->body()->addWidget(none);
    return card;
  }
  int supported = 0;
  QList<BadgeFlow::Badge> badges;
  for (const auto& f : isa) {
    supported += f.supported;
    badges.push_back({q(f.name), f.supported,
                      f.supported ? tr("%1: supported").arg(q(f.name)) : tr("%1: not supported").arg(q(f.name))});
  }
  card->setNote(tr("%1 of %2 supported").arg(supported).arg(isa.size()));
  auto* flow = new BadgeFlow;
  flow->setBadges(badges);
  card->body()->addWidget(flow);
  auto* legend = new QLabel(tr("Highlighted extensions are supported by this processor; dimmed ones are not."));
  legend->setWordWrap(true);
  legend->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
  card->body()->addWidget(legend);
  card->body()->addStretch(1);
  return card;
}

QWidget* ProcessorPage::buildVulnerabilityCard() {
  const auto& c = theme::colors();
  auto* card = new SectionCard(QStringLiteral("shield"), tr("Security"));
  const auto& vulns = profile_.vulnerabilities;
  if (vulns.empty()) {
    auto* none = new QLabel(tr("The kernel does not report CPU vulnerabilities on this system."));
    none->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
    card->body()->addWidget(none);
    return card;
  }

  std::map<lhw::VulnState, int> count;
  for (const auto& vu : vulns) count[vu.state]++;
  const auto colorOf = [&c](lhw::VulnState s) {
    switch (s) {
      case lhw::VulnState::NotAffected:
        return c.ok;
      case lhw::VulnState::Mitigated:
        return c.blue;
      case lhw::VulnState::Vulnerable:
        return c.danger;
      case lhw::VulnState::Unknown:
        break;
    }
    return c.warn;
  };
  const auto nameOf = [](lhw::VulnState s) {
    switch (s) {
      case lhw::VulnState::NotAffected:
        return tr("Not affected");
      case lhw::VulnState::Mitigated:
        return tr("Mitigated");
      case lhw::VulnState::Vulnerable:
        return tr("Vulnerable");
      case lhw::VulnState::Unknown:
        break;
    }
    return tr("Unknown");
  };

  QStringList parts;
  for (lhw::VulnState s :
       {lhw::VulnState::Vulnerable, lhw::VulnState::Unknown, lhw::VulnState::Mitigated, lhw::VulnState::NotAffected}) {
    const int n = count[s];
    if (n == 0) continue;
    QString text;
    switch (s) {
      case lhw::VulnState::Vulnerable:
        text = tr("%n vulnerable", nullptr, n);
        break;
      case lhw::VulnState::Unknown:
        text = tr("%n unknown", nullptr, n);
        break;
      case lhw::VulnState::Mitigated:
        text = tr("%n mitigated", nullptr, n);
        break;
      case lhw::VulnState::NotAffected:
        text = tr("%n not affected", nullptr, n);
        break;
    }
    parts << QStringLiteral("<span style=\"color:%1\">%2</span>").arg(colorOf(s).name(), text.toHtmlEscaped());
  }
  card->setNote(parts.join(QStringLiteral(" · ")));

  auto* grid = new QGridLayout;
  grid->setHorizontalSpacing(28);
  grid->setVerticalSpacing(10);
  grid->setColumnStretch(0, 1);
  grid->setColumnStretch(1, 1);
  const int perColumn = (static_cast<int>(vulns.size()) + 1) / 2;
  for (int i = 0; i < static_cast<int>(vulns.size()); i++) {
    const lhw::Vulnerability& vu = vulns[static_cast<size_t>(i)];
    auto* entry = new QWidget;
    auto* ev = new QVBoxLayout(entry);
    ev->setContentsMargins(0, 0, 0, 0);
    ev->setSpacing(2);
    auto* top = new QHBoxLayout;
    top->setSpacing(8);
    const QColor col = colorOf(vu.state);
    auto* title = new QLabel(
        QStringLiteral("<span style=\"color:%1\">●</span>&nbsp;&nbsp;%2").arg(col.name(), q(vu.title).toHtmlEscaped()));
    title->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
    title->setWordWrap(true);
    auto* state = new QLabel(nameOf(vu.state));
    state->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(col.name()));
    top->addWidget(title, 1);
    top->addWidget(state);
    ev->addLayout(top);
    if (vu.state != lhw::VulnState::NotAffected) {
      QString detail = q(vu.status);
      if (detail.startsWith(QStringLiteral("Mitigation: "))) detail = detail.mid(12);
      auto* d = new QLabel(detail);
      d->setWordWrap(true);
      d->setTextInteractionFlags(Qt::TextSelectableByMouse);
      d->setStyleSheet(QStringLiteral("color: %1; padding-left: 18px;").arg(c.faint.name()));
      ev->addWidget(d);
    }
    entry->setToolTip(QStringLiteral("%1\n%2").arg(q(vu.id), q(vu.status)));
    grid->addWidget(entry, i % perColumn, i / perColumn, Qt::AlignTop);
  }
  card->body()->addLayout(grid);
  auto* src = new QLabel(tr("As reported by the running kernel (/sys/devices/system/cpu/vulnerabilities)."));
  src->setStyleSheet(QStringLiteral("color: %1;").arg(c.faint.name()));
  card->body()->addWidget(src);
  return card;
}

void ProcessorPage::onSnapshot(const Snapshot& s) {
  programs_->onSnapshot(s);
  load_.push(s.cpuTotal);
  if (std::isfinite(s.cpuTotal)) {
    loadCard_->setValue(fmt::number(s.cpuTotal, 0), QStringLiteral("%"));
  }
  int busiest = -1;
  for (int i = 0; i < s.cpuCores.size(); i++) {
    if (std::isfinite(s.cpuCores[i]) && (busiest < 0 || s.cpuCores[i] > s.cpuCores[busiest])) busiest = i;
  }
  if (busiest >= 0) {
    const int cpuIndex =
        busiest < static_cast<int>(profile_.cpus.size()) ? profile_.cpus[static_cast<size_t>(busiest)].index : busiest;
    loadCard_->setDetail(tr("Busiest thread: CPU %1 at %2%").arg(cpuIndex).arg(fmt::number(s.cpuCores[busiest], 0)));
  }

  double sum = 0, peak = 0;
  int n = 0;
  for (double m : s.cpuMhz) {
    if (!std::isfinite(m) || m <= 0) continue;
    sum += m;
    peak = std::max(peak, m);
    n++;
  }
  const double avg = n > 0 ? sum / n : qQNaN();
  clock_.push(avg);
  if (n > 0) {
    clockCard_->setValue(avg >= 1000 ? fmt::number(avg / 1000.0, 2) : fmt::number(avg, 0),
                         avg >= 1000 ? QStringLiteral("GHz") : QStringLiteral("MHz"));
    QString detail = tr("Peak %1").arg(fmt::mhz(peak));
    if (profile_.cpuPower.baseMhz > 0)
      detail += QStringLiteral(" · ") + tr("base %1").arg(fmt::mhz(profile_.cpuPower.baseMhz));
    clockCard_->setDetail(detail);
  }

  if (cpuTempIndex_ && *cpuTempIndex_ < s.sensors.size()) {
    const double t = s.sensors[*cpuTempIndex_];
    temp_.push(t);
    if (std::isfinite(t)) {
      tempCard_->setValue(fmt::temperatureNumber(t, 1), fmt::temperatureSymbol());
      tempCard_->setValueColor(theme::temperatureInk(t));
      tempCard_->setDetail(
          tr("Min %1 · Max %2").arg(fmt::temperatureNumber(temp_.min(), 1), fmt::temperature(temp_.max(), 1)));
    } else {
      tempCard_->setValue(QStringLiteral("—"));  // not the last one it gave
      tempCard_->setValueColor(theme::colors().faint);
    }
  }

  power_.push(s.cpuPowerW);
  if (std::isfinite(s.cpuPowerW)) {
    powerCard_->setValue(fmt::number(s.cpuPowerW, 1), QStringLiteral("W"));
    powerCard_->setDetail(tr("Min %1 · Max %2 W").arg(fmt::number(power_.min(), 1), fmt::number(power_.max(), 1)));
  } else {
    powerCard_->setValue(QStringLiteral("—"));
    if (s.cpuPowerLocked) powerCard_->setDetail(tr("Needs administrator access"));
  }

  cores_->setValues(s.cpuCores, s.cpuMhz);
  loadChart_->update();
  clockChart_->update();
  tempChart_->update();
  powerChart_->update();
}
