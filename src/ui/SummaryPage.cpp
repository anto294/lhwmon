#include "SummaryPage.h"

#include <QGridLayout>
#include <QLabel>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "BoardPage.h"
#include "Format.h"
#include "Sampler.h"
#include "Theme.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }

// Joins the non-placeholder parts with spaces ("ASUSTeK" + "ROG STRIX B550-F").
QString joinReal(std::initializer_list<std::string> parts) {
  QStringList out;
  for (const auto& p : parts) {
    if (!lhw::isPlaceholder(p)) out << q(p);
  }
  return out.join(' ');
}

void addRow(InfoSection& s, const QString& field, const QString& value) {
  if (!value.trimmed().isEmpty()) s.rows.push_back({field, value});
}

// SMBIOS chassis names come from lhwcore in English; listed here so lupdate
// extracts them and tr() can translate them at runtime.
[[maybe_unused]] const char* const kChassisNames[] = {
    QT_TRANSLATE_NOOP("SummaryPage", "Desktop"),      QT_TRANSLATE_NOOP("SummaryPage", "Low Profile Desktop"),
    QT_TRANSLATE_NOOP("SummaryPage", "Mini Tower"),   QT_TRANSLATE_NOOP("SummaryPage", "Tower"),
    QT_TRANSLATE_NOOP("SummaryPage", "Portable"),     QT_TRANSLATE_NOOP("SummaryPage", "Laptop"),
    QT_TRANSLATE_NOOP("SummaryPage", "Notebook"),     QT_TRANSLATE_NOOP("SummaryPage", "All in One"),
    QT_TRANSLATE_NOOP("SummaryPage", "Sub Notebook"), QT_TRANSLATE_NOOP("SummaryPage", "Rack Mount Chassis"),
    QT_TRANSLATE_NOOP("SummaryPage", "Tablet"),       QT_TRANSLATE_NOOP("SummaryPage", "Convertible"),
    QT_TRANSLATE_NOOP("SummaryPage", "Detachable"),   QT_TRANSLATE_NOOP("SummaryPage", "Mini PC"),
    QT_TRANSLATE_NOOP("SummaryPage", "Embedded PC"),  QT_TRANSLATE_NOOP("SummaryPage", "Other"),
};

}  // namespace

QList<InfoSection> SummaryPage::sections(const SystemProfile& p) {
  QList<InfoSection> out;
  const auto tr = [](const char* s) { return SummaryPage::tr(s); };

  InfoSection comp{tr("Computer"), QStringLiteral("os"), {}};
  addRow(comp, tr("Operating system"), q(p.os.prettyName));
  if (!p.kernel.release.empty())
    addRow(comp, tr("Kernel"), QStringLiteral("Linux %1 (%2)").arg(q(p.kernel.release), p.arch));
  addRow(comp, tr("Host name"), q(p.kernel.hostname));
  QString desk = p.desktop;
  if (!p.session.isEmpty()) desk += desk.isEmpty() ? p.session : QStringLiteral(" (%1)").arg(p.session);
  addRow(comp, tr("Desktop"), desk);
  QString system = joinReal({p.dmi.sysVendor, p.dmi.productName, p.dmi.productVersion});
  if (system.isEmpty()) system = q(p.cpu.machine);  // ARM boards have no DMI
  addRow(comp, tr("System"), system);
  addRow(comp, tr("Chassis"), BoardPage::chassisName(p.dmi.chassisType));
  out << comp;

  InfoSection board{tr("Motherboard"), QStringLiteral("board"), {}};
  addRow(board, tr("Model"), joinReal({p.dmi.boardVendor, p.dmi.boardName}));
  if (!lhw::isPlaceholder(p.dmi.boardVersion)) addRow(board, tr("Revision"), q(p.dmi.boardVersion));
  addRow(board, tr("BIOS"), joinReal({p.dmi.biosVendor, p.dmi.biosVersion}));
  addRow(board, tr("BIOS date"), q(p.dmi.biosDate));
  QString memory = p.memTotal ? fmt::bytes(p.memTotal) : QString();
  if (!p.modules.empty() && !memory.isEmpty()) {
    // "62.7 GiB · 4 × 16 GB DDR4" when the modules match, else just the count.
    constexpr uint64_t kGB = 1024ull * 1024 * 1024;
    const auto& first = p.modules.front();
    bool same = true;
    for (const auto& m : p.modules) same = same && m.sizeBytes == first.sizeBytes && m.type == first.type;
    if (same && first.sizeBytes >= kGB)
      memory += QStringLiteral(" · %1 × %2 GB %3")
                    .arg(p.modules.size())
                    .arg(first.sizeBytes / kGB)
                    .arg(QString::fromStdString(first.type));
    else
      memory += QStringLiteral(" · ") + tr("%1 modules").arg(p.modules.size());
  }
  addRow(board, tr("Memory"), memory);
  out << board;

  InfoSection cpu{tr("Processor"), QStringLiteral("cpu"), {}};
  addRow(cpu, tr("Model"), q(p.cpu.model));
  addRow(cpu, tr("Vendor"), q(lhw::cpuVendorName(p.cpu.vendor)));
  if (p.cpu.threads > 0) {
    QString topo = tr("%1 cores, %2 threads").arg(p.cpu.cores).arg(p.cpu.threads);
    if (p.cpu.packages > 1) topo = tr("%1 sockets, ").arg(p.cpu.packages) + topo;
    addRow(cpu, tr("Topology"), topo);
  }
  if (p.cpu.maxMhz > 0) {
    QString clk = fmt::mhz(p.cpu.maxMhz);
    if (p.cpu.minMhz > 0) clk = tr("%1 – %2").arg(fmt::mhz(p.cpu.minMhz), clk);
    addRow(cpu, tr("Clock range"), clk);
  }
  QStringList caches;
  for (const auto& c : p.cpu.caches) {
    const QString name = c.type == "Data"          ? QStringLiteral("L%1d").arg(c.level)
                         : c.type == "Instruction" ? QStringLiteral("L%1i").arg(c.level)
                                                   : QStringLiteral("L%1").arg(c.level);
    caches << (c.instances > 1 ? QStringLiteral("%1 %2 × %3").arg(name).arg(c.instances).arg(fmt::bytes(c.sizeBytes, 0))
                               : QStringLiteral("%1 %2").arg(name, fmt::bytes(c.sizeBytes, 0)));
  }
  addRow(cpu, tr("Cache"), caches.join(QStringLiteral(" · ")));
  if (!p.cpu.scalingDriver.empty())
    addRow(cpu, tr("Frequency driver"), QStringLiteral("%1 (%2)").arg(q(p.cpu.scalingDriver), q(p.cpu.governor)));
  out << cpu;

  InfoSection gfx{tr("Graphics"), QStringLiteral("gpu"), {}};
  for (const auto& g : p.gpus) {
    QString v = q(g.name);
    if (g.vramBytes) v += QStringLiteral(" · %1").arg(fmt::bytes(g.vramBytes, 0));
    if (!g.pci.driver.empty()) v += QStringLiteral(" · %1").arg(q(g.pci.driver));
    addRow(gfx, q(g.card), v);
    if (!g.boardName.empty()) addRow(gfx, tr("Board"), q(g.boardName));
  }
  if (gfx.rows.isEmpty()) addRow(gfx, tr("Adapter"), tr("No PCI graphics adapter found"));
  out << gfx;

  InfoSection st{tr("Storage"), QStringLiteral("disk"), {}};
  for (const auto& d : p.drives) {
    QString v = d.model.empty() ? tr("Unknown model") : q(d.model);
    v += QStringLiteral(" · %1").arg(fmt::bytesDecimal(d.size));
    if (!d.transport.empty()) v += QStringLiteral(" · %1").arg(q(d.transport));
    if (d.rotational) v += QStringLiteral(" · %1").arg(tr("HDD"));
    addRow(st, q(d.name), v);
  }
  if (st.rows.isEmpty()) addRow(st, tr("Drives"), tr("None found"));
  out << st;

  // A section with nothing readable (VMs, containers, locked-down firmware)
  // still says so instead of showing an empty card.
  for (InfoSection& sec : out) {
    if (sec.rows.isEmpty()) sec.rows.push_back({tr("Details"), tr("Not available on this system")});
  }
  return out;
}

InfoSection SummaryPage::networkSection(const SystemProfile& p, const std::vector<NetSample>* live) {
  InfoSection net{tr("Network"), QStringLiteral("network"), {}};
  for (const auto& n : p.nics) {
    int speed = n.speedMbps;
    bool up = n.state == "up";
    if (live != nullptr) {
      const auto now = std::find_if(live->begin(), live->end(), [&n](const NetSample& s) { return s.name == n.name; });
      if (now == live->end()) continue;
      up = now->link.up();
      speed = up ? now->link.speedMbps : 0;
    }
    QString v = n.wireless ? tr("Wi-Fi") : tr("Ethernet");
    if (speed > 0)
      v += QStringLiteral(" · %1").arg(speed >= 1000
                                           ? tr("%1 Gbit/s").arg(fmt::number(speed / 1000.0, speed % 1000 ? 1 : 0))
                                           : tr("%1 Mbit/s").arg(speed));
    v += QStringLiteral(" · %1").arg(up ? tr("connected") : tr("not connected"));
    if (!n.driver.empty()) v += QStringLiteral(" · %1").arg(q(n.driver));
    addRow(net, q(n.name), v);
  }
  if (net.rows.isEmpty()) addRow(net, tr("Interfaces"), tr("None found"));
  return net;
}

SummaryPage::SummaryPage(const SystemProfile& profile, const std::vector<lhw::Chip>& chips, QWidget* parent)
    : QWidget(parent), profile_(profile) {
  const auto& c = theme::colors();
  cpuTempIndex_ = cpuTemperatureIndex(chips);

  auto* v = new QVBoxLayout(this);
  v->setContentsMargins(0, 0, 0, 0);
  v->setSpacing(16);

  auto* tiles = new QGridLayout;
  tiles->setSpacing(14);

  cpuCard_ = new StatCard(QStringLiteral("cpu"), c.accent, tr("CPU load"));
  cpuChart_ = new LiveChart;
  cpuChart_->setRange(0, 100);
  cpuChart_->setShowScale(false);
  cpuChart_->setFixedHeight(64);
  cpuChart_->addSeries(&cpuLoad_, c.accent);
  cpuCard_->body()->addWidget(cpuChart_);

  tempCard_ = new StatCard(QStringLiteral("thermometer"), c.warn, tr("CPU temperature"));
  tempChart_ = new LiveChart;
  tempChart_->setAutoRange(4);
  tempChart_->setShowScale(false);
  tempChart_->setFixedHeight(64);
  tempChart_->addSeries(&cpuTemp_, c.warn);
  tempCard_->body()->addWidget(tempChart_);
  if (!cpuTempIndex_) tempCard_->setDetail(tr("No CPU temperature sensor found"));

  memCard_ = new StatCard(QStringLiteral("memory"), c.violet, tr("Memory"));
  memChart_ = new LiveChart;
  memChart_->setRange(0, 100);
  memChart_->setShowScale(false);
  memChart_->setFixedHeight(46);
  memChart_->addSeries(&memUsed_, c.violet);
  memMeter_ = new Meter;
  memCard_->body()->addWidget(memChart_);
  memCard_->body()->addWidget(memMeter_);

  sysCard_ = new StatCard(QStringLiteral("clock"), c.blue, tr("Uptime"));
  loadLabel_ = new QLabel;
  loadLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  loadMeter_ = new Meter;
  sysCard_->body()->addStretch(1);
  sysCard_->body()->addWidget(loadLabel_);
  sysCard_->body()->addWidget(loadMeter_);

  tiles->addWidget(cpuCard_, 0, 0);
  tiles->addWidget(tempCard_, 0, 1);
  tiles->addWidget(memCard_, 0, 2);
  tiles->addWidget(sysCard_, 0, 3);
  for (int i = 0; i < 4; i++) tiles->setColumnStretch(i, 1);
  v->addLayout(tiles);

  cards_ = buildCards();
  v->addWidget(cards_);
  v->addStretch(1);
}

namespace {

QString textOf(const InfoSection& s) {
  QString out;
  for (const auto& row : s.rows) out += row.field + QLatin1Char('\t') + row.value + QLatin1Char('\n');
  return out;
}

}  // namespace

QWidget* SummaryPage::buildCards() {
  auto* cards = new QWidget;
  auto* grid = new QGridLayout(cards);
  grid->setContentsMargins(0, 0, 0, 0);
  grid->setSpacing(14);
  const QList<InfoSection> secs = sections(profile_);
  for (int i = 0; i < secs.size(); i++) grid->addWidget(new InfoCard(secs[i]), i / 2, i % 2);
  const InfoSection network = networkSection(profile_, nullptr);
  networkCard_ = new InfoCard(network);
  networkShown_ = textOf(network);
  grid->addWidget(networkCard_, static_cast<int>(secs.size()) / 2, static_cast<int>(secs.size()) % 2);
  grid->setColumnStretch(0, 1);
  grid->setColumnStretch(1, 1);
  return cards;
}

void SummaryPage::showNetwork(const InfoSection& network) {
  auto* card = new InfoCard(network);
  delete cards_->layout()->replaceWidget(networkCard_, card);
  delete networkCard_;
  networkCard_ = card;
  networkCard_->show();
  networkShown_ = textOf(network);
}

void SummaryPage::devicesChanged(const std::vector<lhw::Chip>& chips) {
  const auto cpuTemp = cpuTemperatureIndex(chips);
  if (cpuTemp && !cpuTempIndex_) tempCard_->setDetail({});
  cpuTempIndex_ = cpuTemp;
  auto* cards = buildCards();
  delete layout()->replaceWidget(cards_, cards);
  delete cards_;
  cards_ = cards;
  cards_->show();
}

void SummaryPage::onSnapshot(const Snapshot& s) {
  const auto& c = theme::colors();
  cpuLoad_.push(s.cpuTotal);
  if (std::isfinite(s.cpuTotal)) {
    cpuCard_->setValue(fmt::number(s.cpuTotal, 0), QStringLiteral("%"));
    cpuCard_->setValueColor(theme::loadColor(s.cpuTotal));
  }
  double maxMhz = 0;
  for (double m : s.cpuMhz) maxMhz = std::max(maxMhz, m);
  // "AMD Ryzen 5 5600X" from "AMD Ryzen 5 5600X 6-Core Processor": the first four words fit the tile.
  const QString model = QString::fromStdString(profile_.cpu.model).section(' ', 0, 3);
  if (maxMhz > 0 && !model.isEmpty())
    cpuCard_->setDetail(tr("%1 · peak core %2").arg(model, fmt::mhz(maxMhz)));
  else
    cpuCard_->setDetail(maxMhz > 0 ? tr("Peak core %1").arg(fmt::mhz(maxMhz)) : model);

  if (cpuTempIndex_ && *cpuTempIndex_ < s.sensors.size()) {
    const double t = s.sensors[*cpuTempIndex_];
    cpuTemp_.push(t);
    if (std::isfinite(t)) {
      tempCard_->setValue(fmt::temperatureNumber(t, 1), fmt::temperatureSymbol());
      tempCard_->setValueColor(theme::temperatureColor(t));
      tempCard_->setDetail(
          tr("Min %1 · Max %2").arg(fmt::temperatureNumber(cpuTemp_.min(), 1), fmt::temperature(cpuTemp_.max(), 1)));
    } else {
      tempCard_->setValue(QStringLiteral("—"));  // not the last one it gave
      tempCard_->setValueColor(theme::colors().faint);
    }
  }

  if (s.mem) {
    const double pct = 100.0 * static_cast<double>(s.mem->used()) / static_cast<double>(s.mem->total);
    memUsed_.push(pct);
    memCard_->setValue(fmt::number(static_cast<double>(s.mem->used()) / (1024.0 * 1024 * 1024), 1),
                       QStringLiteral("GiB"));
    QString detail = tr("of %1 · %2% used").arg(fmt::bytes(s.mem->total), fmt::number(pct, 0));
    if (s.mem->swapTotal) detail += tr(" · swap %1").arg(fmt::bytes(s.mem->swapUsed()));
    memCard_->setDetail(detail);
    memMeter_->setValue(pct / 100.0, c.violet);
  }

  sysCard_->setValue(fmt::duration(s.uptime));
  QString sys = QString::fromStdString(profile_.os.prettyName);
  if (!profile_.kernel.release.empty()) sys += QStringLiteral(" · ") + QString::fromStdString(profile_.kernel.release);
  sysCard_->setDetail(sys);
  if (s.load) {
    const int threads = std::max(1, profile_.cpu.threads);
    loadLabel_->setText(
        tr("Load %1 / %2 / %3")
            .arg(fmt::number(s.load->one, 2), fmt::number(s.load->five, 2), fmt::number(s.load->fifteen, 2)));
    const double frac = s.load->one / threads;
    loadMeter_->setValue(frac, theme::loadColor(frac * 100));
  }
  // Started at login, lhwmon is there before the network is.
  if (const InfoSection network = networkSection(profile_, &s.nets); textOf(network) != networkShown_)
    showNetwork(network);
  cpuChart_->update();
  tempChart_->update();
  memChart_->update();
}
