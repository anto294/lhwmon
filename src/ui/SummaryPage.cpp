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
  addRow(board, tr("BIOS date"), BoardPage::firmwareDate(p.dmi.biosDate));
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
      memory += QStringLiteral(" · ") + SummaryPage::tr("%n module(s)", nullptr, static_cast<int>(p.modules.size()));
  }
  addRow(board, tr("Memory"), memory);
  out << board;

  InfoSection cpu{tr("Processor"), QStringLiteral("cpu"), {}};
  addRow(cpu, tr("Model"), q(p.cpu.model));
  addRow(cpu, tr("Vendor"), q(lhw::cpuVendorName(p.cpu.vendor)));
  if (p.cpu.threads > 0) {
    QString topo = fmt::coresAndThreads(p.cpu.cores, p.cpu.threads);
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

  constexpr int kChart = 72;
  tiles_ = new ResponsiveGrid(165, 4);

  cpuCard_ = new StatCard(QStringLiteral("cpu"), c.accent, tr("CPU load"));
  cpuChart_ = new LiveChart;
  cpuChart_->setRange(0, 100);
  cpuChart_->addLoad(&cpuLoad_);
  cpuCard_->setChart(cpuChart_, kChart);

  tempCard_ = new StatCard(QStringLiteral("thermometer"), c.heat, tr("CPU temperature"));
  tempChart_ = new LiveChart;
  tempChart_->setAutoRange(4);
  tempChart_->addTemperature(&cpuTemp_);
  tempCard_->setChart(tempChart_, kChart);
  if (!cpuTempIndex_) tempCard_->setDetail(tr("No CPU temperature sensor found"));

  memCard_ = new StatCard(QStringLiteral("memory"), c.violet, tr("Memory"));
  memChart_ = new LiveChart;
  memChart_->setRange(0, 100);
  memChart_->addSeries(&memUsed_, c.violet);
  memMeter_ = new Meter;
  memCard_->body()->addWidget(memMeter_);
  memCard_->setChart(memChart_, kChart - 14);  // the meter's height

  sysCard_ = new StatCard(QStringLiteral("clock"), c.blue, tr("Uptime"));
  loadLabel_ = new QLabel;
  loadLabel_->setStyleSheet(QStringLiteral("color: %1;").arg(c.muted.name()));
  loadMeter_ = new Meter;
  sysCard_->body()->addStretch(1);
  sysCard_->body()->addWidget(loadLabel_);
  sysCard_->body()->addWidget(loadMeter_);

  gpuLoadCard_ = new StatCard(QStringLiteral("gpu"), c.accent, tr("GPU load"));
  gpuLoadChart_ = new LiveChart;
  gpuLoadChart_->setRange(0, 100);
  gpuLoadCard_->setChart(gpuLoadChart_, kChart);
  gpuTempCard_ = new StatCard(QStringLiteral("thermometer"), c.heat, tr("GPU temperature"));
  gpuTempChart_ = new LiveChart;
  gpuTempChart_->setAutoRange(4);
  gpuTempCard_->setChart(gpuTempChart_, kChart);
  for (size_t i = 0; i < profile_.gpus.size(); i++) {
    gpus_.push_back(std::make_unique<GpuHistory>());
    gpuOrder_.push_back(i);
  }
  std::stable_sort(gpuOrder_.begin(), gpuOrder_.end(),
                   [&p = profile_](size_t a, size_t b) { return p.gpus[a].vramBytes > p.gpus[b].vramBytes; });

  for (StatCard* tile : {cpuCard_, tempCard_, memCard_, gpuLoadCard_, gpuTempCard_, sysCard_}) tiles_->addWidget(tile);
  tiles_->setItemVisible(gpuLoadCard_, false);  // until a card tells it
  tiles_->setItemVisible(gpuTempCard_, false);
  v->addWidget(tiles_);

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

QString SummaryPage::shortGpuName(const QString& name) {
  QString out = name.section(QStringLiteral(" / "), 0, 0);  // one chip, several names
  for (const char* maker : {"NVIDIA ", "AMD ", "Intel "})
    if (out.startsWith(QLatin1String(maker), Qt::CaseInsensitive) && out.count(QLatin1Char(' ')) > 1)
      out.remove(0, static_cast<int>(qstrlen(maker)));
  return out.remove(QStringLiteral(" Lite Hash Rate")).trimmed();
}

void SummaryPage::showGpu(const Snapshot& s) {
  int pick = -1;
  for (const size_t i : gpuOrder_) {
    if (i >= s.gpus.size()) continue;
    const lhw::GpuSample& x = s.gpus[i];
    gpus_[i]->load.push(x.asleep ? qQNaN() : x.load);
    gpus_[i]->temp.push(x.asleep ? qQNaN() : x.temp);
    if (pick < 0 && !x.asleep && (std::isfinite(x.load) || std::isfinite(x.temp))) pick = static_cast<int>(i);
  }
  if (pick < 0) pick = gpuShown_;  // asleep, all of them: still about the last one
  if (pick < 0 || pick >= static_cast<int>(s.gpus.size())) return;
  const GpuHistory& history = *gpus_[static_cast<size_t>(pick)];
  if (pick != gpuShown_) {
    gpuShown_ = pick;
    gpuLoadChart_->clear();
    gpuLoadChart_->addLoad(&history.load);
    gpuTempChart_->clear();
    gpuTempChart_->addTemperature(&history.temp);
  }
  tiles_->setItemVisible(gpuLoadCard_, history.load.hasStats());
  tiles_->setItemVisible(gpuTempCard_, history.temp.hasStats());

  const lhw::GpuSample& x = s.gpus[static_cast<size_t>(pick)];
  QStringList about{shortGpuName(q(profile_.gpus[static_cast<size_t>(pick)].name))};
  if (x.asleep)
    about << tr("asleep, to save energy");
  else if (x.ownPrograms)
    about << tr("of your programs alone");
  else if (const uint64_t total = x.vramTotal > 0 ? x.vramTotal : profile_.gpus[static_cast<size_t>(pick)].vramBytes;
           x.vramUsed > 0 && total > 0)
    about << tr("%1 of %2").arg(fmt::bytes(x.vramUsed), fmt::bytes(total, 0));
  about.removeAll(QString());
  gpuLoadCard_->setValue(std::isfinite(x.load) ? fmt::number(x.load, 0) : QStringLiteral("—"),
                         std::isfinite(x.load) ? QStringLiteral("%") : QString());
  gpuLoadCard_->setDetail(about.join(QStringLiteral(" · ")));
  const bool warm = std::isfinite(x.temp);
  gpuTempCard_->setValue(warm ? fmt::temperatureNumber(x.temp, 0) : QStringLiteral("—"),
                         warm ? fmt::temperatureSymbol() : QString());
  gpuTempCard_->setValueColor(warm ? theme::temperatureInk(x.temp) : theme::colors().faint);
  if (history.temp.hasStats())
    gpuTempCard_->setDetail(
        tr("Min %1 · Max %2")
            .arg(fmt::temperatureNumber(history.temp.min(), 0), fmt::temperature(history.temp.max(), 0)));
  gpuLoadChart_->update();
  gpuTempChart_->update();
}

void SummaryPage::onSnapshot(const Snapshot& s) {
  const auto& c = theme::colors();
  cpuLoad_.push(s.cpuTotal);
  if (std::isfinite(s.cpuTotal)) {
    cpuCard_->setValue(fmt::number(s.cpuTotal, 0), QStringLiteral("%"));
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
      tempCard_->setValueColor(theme::temperatureInk(t));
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

  showGpu(s);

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
    loadMeter_->setLoad(frac);
  }
  // Started at login, lhwmon is there before the network is.
  if (const InfoSection network = networkSection(profile_, &s.nets); textOf(network) != networkShown_)
    showNetwork(network);
  cpuChart_->update();
  tempChart_->update();
  memChart_->update();
}
