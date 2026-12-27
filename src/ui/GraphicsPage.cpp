#include "GraphicsPage.h"

#include <QCoreApplication>
#include <QGridLayout>
#include <QHash>
#include <QLabel>
#include <QVBoxLayout>
#include <cmath>

#include "Format.h"
#include "Icons.h"
#include "Sampler.h"
#include "Theme.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }
bool has(double v) { return std::isfinite(v); }

void addRow(InfoSection& s, const QString& field, const QString& value) {
  if (!value.trimmed().isEmpty()) s.rows.push_back({field, value});
}

QLabel* noteLabel(const QString& text, const QColor& color) {
  auto* l = new QLabel(text);
  l->setWordWrap(true);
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

// "1.2 GiB" -> {"1.2", "GiB"}, for StatCard's value + unit.
QPair<QString, QString> splitUnit(const QString& s) {
  const qsizetype sp = s.lastIndexOf(QLatin1Char(' '));
  return sp < 0 ? qMakePair(s, QString()) : qMakePair(s.left(sp), s.mid(sp + 1));
}

QString celsius(double c) { return fmt::temperature(c, 0); }

const char* throttleLabel(const std::string& key) {
  static const QHash<QString, const char*> l = {
      {QStringLiteral("idle"), QT_TRANSLATE_NOOP("GraphicsPage", "idle")},
      {QStringLiteral("application clocks"), QT_TRANSLATE_NOOP("GraphicsPage", "clocks set by an application")},
      {QStringLiteral("power cap"), QT_TRANSLATE_NOOP("GraphicsPage", "power limit")},
      {QStringLiteral("hardware slowdown"), QT_TRANSLATE_NOOP("GraphicsPage", "hardware slowdown")},
      {QStringLiteral("sync boost"), QT_TRANSLATE_NOOP("GraphicsPage", "synchronised with another GPU")},
      {QStringLiteral("thermal"), QT_TRANSLATE_NOOP("GraphicsPage", "temperature")},
      {QStringLiteral("hardware thermal"), QT_TRANSLATE_NOOP("GraphicsPage", "temperature (hardware)")},
      {QStringLiteral("power brake"), QT_TRANSLATE_NOOP("GraphicsPage", "power brake signal")},
      {QStringLiteral("display clocks"), QT_TRANSLATE_NOOP("GraphicsPage", "display clock")},
  };
  return l.value(q(key), nullptr);
}

QString monitorName(const lhw::Monitor& m) {
  if (!m.edid.name.empty()) return q(m.edid.name);
  const QString vendor = m.edid.vendor.empty() ? q(m.edid.vendorId) : q(m.edid.vendor);
  return QStringLiteral("%1 %2").arg(vendor).arg(m.edid.productCode, 4, 16, QLatin1Char('0')).toUpper();
}

QString modeText(int w, int h, double hz) {
  return GraphicsPage::tr("%1 × %2 at %3 Hz")
      .arg(w)
      .arg(h)
      .arg(fmt::number(hz, std::fabs(hz - std::round(hz)) < 0.05 ? 0 : 2));
}

}  // namespace

// Live widgets of one GPU.
struct GraphicsPage::GpuView {
  size_t index = 0;
  lhw::Series load{300}, memLoad{300}, temp{90};
  ResponsiveGrid* tiles = nullptr;
  StatCard* loadCard = nullptr;
  StatCard* tempCard = nullptr;
  StatCard* powerCard = nullptr;
  Meter* powerMeter = nullptr;
  StatCard* vramCard = nullptr;
  Meter* vramMeter = nullptr;
  StatCard* clockCard = nullptr;
  StatCard* fanCard = nullptr;
  SectionCard* history = nullptr;
  bool memLoadSeen = false;      // its line is in the history
  LiveInfoCard* live = nullptr;  // Details tab
  SectionCard* asleep = nullptr;
};

GraphicsPage::GraphicsPage(const SystemProfile& profile, QWidget* parent) : TabbedPage(parent), profile_(profile) {
  for (size_t i = 0; i < profile_.gpus.size(); i++) {
    views_.push_back(std::make_unique<GpuView>());
    views_.back()->index = i;
  }
  addTab(QStringLiteral("overview"), tr("Overview"), buildOverview());
  detailsTab_ = addTab(QStringLiteral("details"), tr("Details"), buildDetails());
  monitorsTab_ = addTab(QStringLiteral("monitors"), tr("Monitors"), buildMonitors());
  setExpert(false);
}

GraphicsPage::~GraphicsPage() = default;

void GraphicsPage::setExpert(bool expert) {
  setTabVisible(detailsTab_, expert);
  setTabVisible(monitorsTab_, expert);
}

QString GraphicsPage::gpuTitle(const lhw::GpuInfo& gpu) { return q(gpu.name); }

QString GraphicsPage::linkText(const lhw::PcieLink& link) { return fmt::pcieLink(link); }

QString GraphicsPage::nvmlProblem(lhw::Nvml::Status status) {
  using S = lhw::Nvml::Status;
  switch (status) {
    case S::Ready:
    case S::NotTried:
      return {};
    case S::VersionMismatch:
      return tr(
          "The NVIDIA driver was updated, but the previous version is still running. Restart the computer "
          "to see live readings.");
    case S::NoLibrary:
      return tr(
          "Live readings of NVIDIA cards need the NVIDIA management library (libnvidia-ml), part of the "
          "NVIDIA utilities package of your distribution.");
    case S::NoDriver:
      return tr("The NVIDIA kernel driver is not loaded, so the card cannot report live readings.");
    case S::NoPermission:
      return tr("The NVIDIA management library refused access to the card.");
    case S::Failed:
      break;
  }
  return tr("The NVIDIA management library could not start.");
}

QWidget* GraphicsPage::buildOverview() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);

  if (profile_.gpus.empty()) {
    auto* card = new SectionCard(QStringLiteral("gpu"), tr("Graphics"));
    card->body()->addWidget(noteLabel(tr("No graphics card found on the PCI bus."), c.muted));
    v->addWidget(card);
  }

  constexpr int kChart = 60;

  for (auto& view : views_) {
    GpuView& g = *view;
    const lhw::GpuInfo& info = profile_.gpus[g.index];
    const lhw::GpuDetails& d = profile_.gpuDetails[g.index];

    // Banner.
    auto* banner = new Card;
    banner->setHue(c.accent);
    auto* bh = new QHBoxLayout(banner);
    bh->setContentsMargins(20, 16, 20, 16);
    bh->setSpacing(16);
    bh->addWidget(iconBadge(QStringLiteral("gpu"), c.accent, 48), 0, Qt::AlignVCenter);
    auto* names = new QVBoxLayout;
    names->setSpacing(2);
    auto* title = new QLabel(gpuTitle(info));
    title->setStyleSheet(QStringLiteral("color: %1; font-weight: 700; font-size: 16pt;").arg(c.text.name()));
    title->setTextInteractionFlags(Qt::TextSelectableByMouse);
    title->setWordWrap(true);
    names->addWidget(title);
    QStringList sub;
    if (!info.boardName.empty()) sub << q(info.boardName);
    if (d.vramTotal > 0) sub << tr("%1 video memory").arg(fmt::bytes(d.vramTotal, 0));
    if (!d.driver.empty())
      sub << (d.driverVersion.empty() ? tr("driver %1").arg(q(d.driver))
                                      : tr("driver %1 %2").arg(q(d.driver), q(d.driverVersion)));
    auto* subtitle = new QLabel(sub.join(QStringLiteral("  ·  ")));
    subtitle->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
    subtitle->setWordWrap(true);
    names->addWidget(subtitle);
    bh->addLayout(names, 1);
    v->addWidget(banner);

    if (d.driver == "nvidia") {
      if (const QString problem = nvmlProblem(profile_.nvmlStatus); !problem.isEmpty()) {
        auto* card = new SectionCard(QStringLiteral("pulse"), tr("Live readings unavailable"));
        card->body()->addWidget(noteLabel(problem, c.warn));
        v->addWidget(card);
      }
    }

    g.asleep = new SectionCard(QStringLiteral("moon"), tr("Asleep"));
    g.asleep->body()->addWidget(
        noteLabel(tr("Nothing uses this card, so the system has powered it off to save energy. lhwmon does not wake it "
                     "up for its readings: they come back as soon as a program uses it."),
                  c.muted));
    g.asleep->hide();
    v->addWidget(g.asleep);

    g.tiles = new ResponsiveGrid(190, 3);
    g.loadCard = new StatCard(QStringLiteral("gauge"), c.accent, tr("Load"));
    auto* lc = new LiveChart;
    lc->addLoad(&g.load);
    lc->setRange(0, 100);
    g.loadCard->setChart(lc, kChart);
    g.tempCard = new StatCard(QStringLiteral("thermometer"), c.heat, tr("Temperature"));
    auto* tc = new LiveChart;
    tc->addTemperature(&g.temp);
    tc->setAutoRange(5);
    g.tempCard->setChart(tc, kChart);
    g.powerCard = new StatCard(QStringLiteral("bolt"), c.pink, tr("Power"));
    g.powerMeter = new Meter;
    g.powerCard->body()->addStretch(1);
    g.powerCard->body()->addWidget(g.powerMeter);
    g.vramCard = new StatCard(QStringLiteral("memory"), c.violet, tr("Video memory"));
    g.vramMeter = new Meter;
    g.vramCard->body()->addStretch(1);
    g.vramCard->body()->addWidget(g.vramMeter);
    g.clockCard = new StatCard(QStringLiteral("clock"), c.blue, tr("Core clock"));
    g.fanCard = new StatCard(QStringLiteral("fan"), c.sky, tr("Fan"));
    for (StatCard* t : {g.loadCard, g.tempCard, g.powerCard, g.vramCard, g.clockCard, g.fanCard}) {
      t->setValue(QStringLiteral("—"));
      g.tiles->addWidget(t);
    }
    v->addWidget(g.tiles);

    g.history = new SectionCard(QStringLiteral("pulse"), tr("History"));
    auto* hist = new LiveChart;
    hist->setRange(0, 100);
    hist->setUnit(QStringLiteral("%"));
    hist->setFixedHeight(150);
    hist->addSeries(&g.load, c.accent);
    hist->addSeries(&g.memLoad, c.violet);
    g.history->body()->addWidget(hist);
    v->addWidget(g.history);
  }

  monitorsCard_ = buildMonitorsCard();
  v->addWidget(monitorsCard_);
  v->addStretch(1);
  return page;
}

void GraphicsPage::monitorsChanged() {
  auto* card = buildMonitorsCard();
  delete monitorsCard_->parentWidget()->layout()->replaceWidget(monitorsCard_, card);
  delete monitorsCard_;
  monitorsCard_ = card;
  monitorsCard_->show();
  replaceTab(monitorsTab_, buildMonitors());
}

QWidget* GraphicsPage::buildMonitorsCard() const {
  const auto& c = theme::colors();
  auto* mons = new SectionCard(QStringLiteral("gpu"), tr("Monitors"));
  if (profile_.monitors.empty()) {
    mons->body()->addWidget(
        noteLabel(tr("No connected monitor describes itself. Some drivers do not expose the monitors' data (EDID) "
                     "to applications."),
                  c.muted));
  } else {
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(18);
    grid->setVerticalSpacing(10);
    grid->setColumnStretch(1, 1);
    int row = 0;
    for (const auto& m : profile_.monitors) {
      auto* name = new QLabel(monitorName(m));
      name->setTextFormat(Qt::PlainText);
      name->setStyleSheet(QStringLiteral("color: %1; font-weight: 600;").arg(c.text.name()));
      name->setTextInteractionFlags(Qt::TextSelectableByMouse);
      QStringList what;
      if (m.edid.diagonalInches > 0) what << QStringLiteral("%1″").arg(fmt::number(m.edid.diagonalInches, 1));
      if (m.edid.width > 0) what << modeText(m.edid.width, m.edid.height, m.edid.refresh);
      auto* desc = new QLabel(what.join(QStringLiteral("  ·  ")));
      desc->setStyleSheet(QStringLiteral("color: %1;").arg(c.text.name()));
      auto* conn = new QLabel(m.enabled ? q(m.connector) : tr("%1, off").arg(q(m.connector)));
      conn->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
      conn->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
      grid->addWidget(name, row, 0);
      grid->addWidget(desc, row, 1);
      grid->addWidget(conn, row, 2);
      row++;
    }
    mons->body()->addLayout(grid);
  }
  return mons;
}

QWidget* GraphicsPage::buildDetails() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  for (auto& view : views_) {
    GpuView& g = *view;
    const lhw::GpuInfo& info = profile_.gpus[g.index];
    const lhw::GpuDetails& d = profile_.gpuDetails[g.index];
    if (views_.size() > 1) {
      auto* heading = new QLabel(gpuTitle(info));
      heading->setStyleSheet(QStringLiteral("color: %1; font-weight: 700; font-size: 13pt;").arg(c.text.name()));
      v->addWidget(heading);
    }
    auto* grid = new ResponsiveGrid(380, 2);

    InfoSection id{tr("Identification"), QStringLiteral("gpu"), {}};
    addRow(id, tr("Name"), q(info.name));
    addRow(id, tr("Board"), q(info.boardName));
    addRow(id, tr("Vendor"), q(info.vendorName));
    addRow(id, tr("PCI ID"),
           QStringLiteral("%1:%2  (%3:%4)")
               .arg(info.pci.vendor, 4, 16, QLatin1Char('0'))
               .arg(info.pci.device, 4, 16, QLatin1Char('0'))
               .arg(info.pci.subVendor, 4, 16, QLatin1Char('0'))
               .arg(info.pci.subDevice, 4, 16, QLatin1Char('0')));
    addRow(id, tr("PCI address"), q(info.pci.slot));
    addRow(id, tr("Firmware screens"), d.bootVga ? tr("Shown on this card") : tr("On another card"));
    grid->addWidget(new InfoCard(id));

    InfoSection drv{tr("Driver and firmware"), QStringLiteral("chip"), {}};
    addRow(drv, tr("Driver"), q(d.driver));
    addRow(drv, tr("Driver version"), q(d.driverVersion));
    addRow(drv, tr("Video BIOS"), q(d.vbios));
    if (d.driver == "nvidia") {
      const QString problem = nvmlProblem(profile_.nvmlStatus);
      addRow(drv, tr("Management library"), problem.isEmpty() ? tr("NVML, working") : problem);
    }
    if (drv.rows.isEmpty()) addRow(drv, tr("Driver"), tr("None"));
    grid->addWidget(new InfoCard(drv));

    InfoSection caps{tr("Capabilities"), QStringLiteral("gauge"), {}};
    if (d.vramTotal > 0) {
      QString vram = fmt::bytes(d.vramTotal, 0);
      if (!d.vramVendor.empty()) vram += QStringLiteral(" · ") + tr("chips by %1").arg(q(d.vramVendor));
      addRow(caps, tr("Video memory"), vram);
    }
    if (d.maxCoreMhz > 0) addRow(caps, tr("Maximum core clock"), fmt::mhz(d.maxCoreMhz));
    if (d.maxMemMhz > 0) addRow(caps, tr("Maximum memory clock"), fmt::mhz(d.maxMemMhz));
    addRow(caps, tr("PCIe link, maximum"), linkText(d.linkMax));
    if (caps.rows.isEmpty()) addRow(caps, tr("Details"), tr("The driver does not report them."));
    grid->addWidget(new InfoCard(caps));

    g.live = new LiveInfoCard(QStringLiteral("pulse"), tr("Right now"));
    grid->addWidget(g.live);
    v->addWidget(grid);
  }
  if (views_.empty()) v->addWidget(noteLabel(tr("No graphics card found on the PCI bus."), c.muted));
  v->addWidget(noteLabel(tr("Graphics cards slow their PCIe link down when idle to save power: a link below the "
                            "maximum at rest is normal."),
                         c.faint));
  v->addStretch(1);
  return page;
}

QWidget* GraphicsPage::buildMonitors() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  if (profile_.monitors.empty()) {
    v->addWidget(noteLabel(tr("No connected monitor describes itself."), c.muted));
  } else {
    auto* grid = new ResponsiveGrid(380, 2);
    for (const auto& m : profile_.monitors) {
      const lhw::EdidInfo& e = m.edid;
      InfoSection s{monitorName(m), QStringLiteral("gpu"), {}};
      addRow(s, tr("Manufacturer"),
             e.vendor.empty() ? q(e.vendorId) : QStringLiteral("%1 (%2)").arg(q(e.vendor), q(e.vendorId)));
      addRow(s, tr("Product code"), QStringLiteral("%1").arg(e.productCode, 4, 16, QLatin1Char('0')).toUpper());
      if (e.modelYear)
        addRow(s, tr("Model year"), QString::number(e.year));
      else if (e.week > 0)
        addRow(s, tr("Manufactured"), tr("week %1 of %2").arg(e.week).arg(e.year));
      else
        addRow(s, tr("Manufactured"), QString::number(e.year));
      if (e.widthMm > 0 && e.heightMm > 0)
        addRow(s, tr("Size"),
               tr("%1 × %2 cm, %3″ diagonal")
                   .arg(fmt::number(e.widthMm / 10.0, 1), fmt::number(e.heightMm / 10.0, 1),
                        fmt::number(e.diagonalInches, 1)));
      if (e.width > 0) addRow(s, tr("Native mode"), modeText(e.width, e.height, e.refresh));
      if (e.maxRefresh > 0) {
        QString range = QStringLiteral("%1–%2 Hz").arg(e.minRefresh).arg(e.maxRefresh);
        if (e.freesync) range += QStringLiteral(" · ") + tr("variable refresh (FreeSync)");
        addRow(s, tr("Refresh range"), range);
      }
      QStringList input;
      input << (e.digital ? tr("Digital") : tr("Analogue"));
      if (!e.interface.empty()) input << q(e.interface);
      if (e.bitDepth > 0) input << tr("%1-bit colour").arg(e.bitDepth);
      addRow(s, tr("Input"), input.join(QStringLiteral(" · ")));
      addRow(s, tr("HDR"), e.hdr ? tr("Supported") : tr("Not declared"));
      if (e.gamma > 0) addRow(s, tr("Gamma"), fmt::number(e.gamma, 2));
      addRow(s, tr("Connector"), QStringLiteral("%1 · %2").arg(q(m.card), q(m.connector)));
      addRow(s, tr("In use"), m.enabled ? tr("Yes") : tr("No, connected but turned off"));
      addRow(s, tr("EDID version"), QStringLiteral("%1.%2").arg(e.versionMajor).arg(e.versionMinor));
      grid->addWidget(new InfoCard(s));
    }
    v->addWidget(grid);
    v->addWidget(noteLabel(tr("What each monitor reports about itself (EDID). The mode the desktop uses is set in "
                              "the display settings."),
                           c.faint));
  }
  v->addStretch(1);
  return page;
}

void GraphicsPage::onSnapshot(const Snapshot& s) {
  const auto& c = theme::colors();
  for (auto& view : views_) {
    GpuView& g = *view;
    if (g.index >= s.gpus.size()) continue;
    const lhw::GpuSample& x = s.gpus[g.index];
    const lhw::GpuDetails& d = profile_.gpuDetails[g.index];
    g.asleep->setVisible(x.asleep);
    g.load.push(has(x.load) ? x.load : qQNaN());
    g.memLoad.push(has(x.memLoad) ? x.memLoad : qQNaN());
    g.temp.push(has(x.temp) ? x.temp : qQNaN());

    g.tiles->setItemVisible(g.loadCard, has(x.load));
    if (has(x.load)) {
      g.loadCard->setValue(fmt::number(x.load, 0), QStringLiteral("%"));
      g.loadCard->setDetail(has(x.memLoad)  ? tr("Memory controller %1 %").arg(fmt::number(x.memLoad, 0))
                            : x.ownPrograms ? tr("Of your programs; of all with administrator access")
                                            : QString());
    }

    g.tiles->setItemVisible(g.tempCard, has(x.temp));
    if (has(x.temp)) {
      g.tempCard->setValue(fmt::temperatureNumber(x.temp, 0), fmt::temperatureSymbol());
      g.tempCard->setValueColor(theme::temperatureInk(x.temp));
      QStringList more;
      if (has(x.hotspot)) more << tr("hotspot %1").arg(celsius(x.hotspot));
      if (has(x.memTemp)) more << tr("memory %1").arg(celsius(x.memTemp));
      g.tempCard->setDetail(more.join(QStringLiteral(" · ")));
    }

    g.tiles->setItemVisible(g.powerCard, has(x.power));
    if (has(x.power)) {
      g.powerCard->setValue(fmt::number(x.power, x.power < 10 ? 1 : 0), QStringLiteral("W"));
      if (d.chipPower) g.powerCard->setDetail(tr("The whole chip, processor included"));
      if (has(x.powerLimit) && x.powerLimit > 0) {
        if (!d.chipPower) g.powerCard->setDetail(tr("Limit %1 W").arg(fmt::number(x.powerLimit, 0)));
        g.powerMeter->setValue(x.power / x.powerLimit, c.pink);
      }
      g.powerMeter->setVisible(has(x.powerLimit) && x.powerLimit > 0);
    }

    const uint64_t total = x.vramTotal > 0 ? x.vramTotal : d.vramTotal;
    g.tiles->setItemVisible(g.vramCard, x.vramUsed > 0 && total > 0);
    if (x.vramUsed > 0 && total > 0) {
      const auto used = splitUnit(fmt::bytes(x.vramUsed));
      g.vramCard->setValue(used.first, used.second);
      g.vramCard->setDetail(tr("of %1").arg(fmt::bytes(total, 0)));
      g.vramMeter->setValue(static_cast<double>(x.vramUsed) / static_cast<double>(total), c.violet);
    }

    g.tiles->setItemVisible(g.clockCard, has(x.coreMhz));
    if (has(x.coreMhz)) {
      const auto clock = splitUnit(fmt::mhz(x.coreMhz));
      g.clockCard->setValue(clock.first, clock.second);
      g.clockCard->setDetail(has(x.memMhz) ? tr("Memory %1").arg(fmt::mhz(x.memMhz)) : QString());
    }

    const bool fan = has(x.fanPercent) || has(x.fanRpm);
    g.tiles->setItemVisible(g.fanCard, fan);
    if (fan) {
      if (has(x.fanPercent))
        g.fanCard->setValue(fmt::number(x.fanPercent, 0), QStringLiteral("%"));
      else
        g.fanCard->setValue(fmt::number(x.fanRpm, 0), QStringLiteral("RPM"));
      QString detail;
      if (has(x.fanPercent) && has(x.fanRpm)) detail = tr("%1 RPM").arg(fmt::number(x.fanRpm, 0));
      if ((has(x.fanPercent) ? x.fanPercent : x.fanRpm) < 0.5) detail = tr("Stopped: the card is cool enough");
      g.fanCard->setDetail(detail);
    }
    g.tiles->setVisible(has(x.load) || has(x.temp) || has(x.power) || (x.vramUsed > 0 && total > 0) || has(x.coreMhz) ||
                        fan);
    g.history->setVisible(has(x.load));
    if (has(x.memLoad) && !g.memLoadSeen) {
      // Only then is there more than one line to tell apart.
      g.memLoadSeen = true;
      g.history->setNote(legendText({{tr("graphics"), c.accent}, {tr("memory controller"), c.violet}}));
    }

    // Details: what changes.
    if (!g.live) continue;
    g.live->clearMarks();
    if (x.asleep) g.live->setRow(QStringLiteral("power"), tr("Power state"), tr("Asleep, to save energy"));
    if (x.link.known()) {
      QString link = linkText(x.link);
      if (d.linkMax.known() && (x.link.gts < d.linkMax.gts || x.link.width < d.linkMax.width))
        link += QStringLiteral("  ") + tr("(slowed down)");
      g.live->setRow(QStringLiteral("link"), tr("PCIe link"), link);
    }
    if (x.pstate >= 0)
      g.live->setRow(QStringLiteral("pstate"), tr("Performance state"), tr("P%1 (P0 is the fastest)").arg(x.pstate));
    if (x.hasThrottle) {
      QStringList why;
      for (const auto& r : lhw::throttleReasons(x.throttle)) {
        const char* label = throttleLabel(r);
        why << (label ? tr(label) : q(r));
      }
      g.live->setRow(QStringLiteral("throttle"), tr("Clocks held back by"),
                     why.isEmpty() ? tr("nothing: full speed available") : why.join(QStringLiteral(", ")));
    }
    if (has(x.powerLimit))
      g.live->setRow(QStringLiteral("limit"), tr("Power limit"), tr("%1 W").arg(fmt::number(x.powerLimit, 0)));
    if (has(x.hotspot)) g.live->setRow(QStringLiteral("hotspot"), tr("Hotspot"), celsius(x.hotspot));
    if (has(x.memTemp)) g.live->setRow(QStringLiteral("memtemp"), tr("Memory temperature"), celsius(x.memTemp));
    if (has(x.encoder))
      g.live->setRow(QStringLiteral("enc"), tr("Video encoder"), tr("%1 %").arg(fmt::number(x.encoder, 0)));
    if (has(x.decoder))
      g.live->setRow(QStringLiteral("dec"), tr("Video decoder"), tr("%1 %").arg(fmt::number(x.decoder, 0)));
    if (has(x.video))
      g.live->setRow(QStringLiteral("vid"), tr("Video engine"), tr("%1 %").arg(fmt::number(x.video, 0)));
    if (has(x.memLoad))
      g.live->setRow(QStringLiteral("memload"), tr("Memory controller"), tr("%1 %").arg(fmt::number(x.memLoad, 0)));
    if (g.live->isEmpty())
      g.live->setRow(QStringLiteral("none"), tr("Details"), tr("The driver does not report them."));
    g.live->hideUnmarked();
  }
}
