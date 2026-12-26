#include "NetworkPage.h"

#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <utility>

#include "Format.h"
#include "Sampler.h"
#include "Theme.h"

namespace {

QString q(const std::string& s) { return QString::fromStdString(s); }
bool has(double v) { return std::isfinite(v); }

void addRow(InfoSection& s, const QString& field, const QString& value) {
  if (!value.trimmed().isEmpty()) s.rows.push_back({field, value});
}

QLabel* label(const QString& text, const QColor& color, bool wrap = true) {
  auto* l = new QLabel(text);
  l->setTextFormat(Qt::PlainText);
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

QColor signalColor(double dbm) {
  const auto& c = theme::colors();
  if (!has(dbm)) return c.muted;
  if (dbm >= -67) return c.ok;
  if (dbm >= -75) return c.warn;
  return c.danger;
}

QString speedList(const std::vector<int>& speeds) {
  QStringList out;
  for (int s : speeds) out << NetworkPage::linkSpeed(s);
  return out.join(QStringLiteral(", "));
}

QString portName(int port) {
  switch (port) {
    case 0:
      return NetworkPage::tr("Copper (RJ45)");
    case 3:
      return NetworkPage::tr("Fibre");
    case 5:
      return NetworkPage::tr("Direct-attach cable");
    case 1:
      return QStringLiteral("AUI");
    case 2:
      return QStringLiteral("MII");
    case 4:
      return QStringLiteral("BNC");
    default:
      return {};
  }
}

QString scopeName(const std::string& scope) {
  if (scope == "global") return NetworkPage::tr("public");
  if (scope == "private") return NetworkPage::tr("local network");
  if (scope == "link") return NetworkPage::tr("this link only");
  if (scope == "loopback") return NetworkPage::tr("this computer");
  return q(scope);
}

QString addressText(const lhw::NetAddress& a) { return QStringLiteral("%1/%2").arg(q(a.address)).arg(a.prefix); }

QString count(uint64_t v) { return QLocale().toString(static_cast<qulonglong>(v)); }

}  // namespace

// Live widgets of one interface.
struct NetworkPage::View {
  size_t index = 0;
  std::string name;
  int ifindex = 0;
  lhw::Series rx{120}, tx{120};
  // Overview (physical interfaces only).
  SectionCard* card = nullptr;
  QLabel* sub = nullptr;
  QWidget* live = nullptr;
  QLabel* downValue = nullptr;
  QLabel* upValue = nullptr;
  QLabel* signalCaption = nullptr;
  QLabel* signalValue = nullptr;
  QLabel* rateCaption = nullptr;
  QLabel* rateValue = nullptr;
  LiveChart* chart = nullptr;
  QLabel* addrLine = nullptr;
  QLabel* idle = nullptr;
  // Expert tabs.
  LiveInfoCard* addresses = nullptr;
  LiveInfoCard* link = nullptr;
  LiveInfoCard* totals = nullptr;
};

NetworkPage::NetworkPage(const SystemProfile& profile, QWidget* parent) : TabbedPage(parent), profile_(profile) {
  views_ = makeViews();
  overviewTab_ = addTab(QStringLiteral("overview"), tr("Overview"), buildOverview());
  addressesTab_ = addTab(QStringLiteral("addresses"), tr("Addresses"), buildAddresses());
  adaptersTab_ = addTab(QStringLiteral("adapters"), tr("Adapters"), buildAdapters());
  setExpert(false);
}

NetworkPage::~NetworkPage() = default;

std::vector<std::unique_ptr<NetworkPage::View>> NetworkPage::makeViews() const {
  std::vector<std::unique_ptr<View>> views;
  for (size_t i = 0; i < profile_.networks.size(); i++) {
    auto view = std::make_unique<View>();
    view->index = i;
    view->name = profile_.networks[i].name;
    view->ifindex = profile_.networks[i].ifindex;
    for (const auto& before : views_) {
      if (before->name != view->name || before->ifindex != view->ifindex) continue;
      view->rx = before->rx;
      view->tx = before->tx;
    }
    views.push_back(std::move(view));
  }
  return views;
}

void NetworkPage::interfacesChanged() {
  // The charts on the page draw what is in the views: the ones of before must
  // last until the page has new charts.
  const auto before = std::exchange(views_, makeViews());
  replaceTab(overviewTab_, buildOverview());
  replaceTab(addressesTab_, buildAddresses());
  replaceTab(adaptersTab_, buildAdapters());
}

void NetworkPage::setExpert(bool expert) {
  setTabVisible(addressesTab_, expert);
  setTabVisible(adaptersTab_, expert);
}

QString NetworkPage::adapterTitle(const lhw::NetInterface& n) {
  QString name = q(n.deviceName).simplified();
  if (!name.isEmpty()) return name;
  if (n.physical) return n.wireless ? tr("Wi-Fi adapter") : tr("Network adapter");
  return q(n.name);
}

QString NetworkPage::kindName(const std::string& k) {
  if (k == "ethernet") return tr("Ethernet");
  if (k == "wifi") return tr("Wi-Fi");
  if (k == "wwan") return tr("Mobile broadband");
  if (k == "bridge") return tr("Bridge");
  if (k == "bond") return tr("Bonded link");
  if (k == "vlan") return QStringLiteral("VLAN");
  if (k == "tun") return tr("VPN tunnel");
  if (k == "wireguard") return QStringLiteral("WireGuard");
  if (k == "ppp") return QStringLiteral("PPP");
  if (k == "veth") return tr("Container link");
  return tr("Virtual");
}

QString NetworkPage::bitRate(double bytesPerSecond) {
  if (!has(bytesPerSecond)) return QStringLiteral("—");
  const double bits = bytesPerSecond * 8;
  const auto scaled = [](double v, const QString& unit) {
    return QStringLiteral("%1 %2").arg(fmt::number(v, v < 100 ? 1 : 0), unit);
  };
  if (bits < 1000) return QStringLiteral("%1 bit/s").arg(fmt::number(bits, 0));
  if (bits < 1e6) return scaled(bits / 1e3, QStringLiteral("kbit/s"));
  if (bits < 1e9) return scaled(bits / 1e6, QStringLiteral("Mbit/s"));
  return scaled(bits / 1e9, QStringLiteral("Gbit/s"));
}

QString NetworkPage::linkSpeed(int mbps) {
  if (mbps <= 0) return {};
  if (mbps >= 1000) return QStringLiteral("%1 Gbit/s").arg(fmt::number(mbps / 1000.0, mbps % 1000 != 0 ? 1 : 0));
  return QStringLiteral("%1 Mbit/s").arg(mbps);
}

QString NetworkPage::signalWord(double dbm) {
  if (!has(dbm)) return {};
  if (dbm >= -55) return tr("Excellent");
  if (dbm >= -67) return tr("Good");
  if (dbm >= -75) return tr("Fair");
  return tr("Weak");
}

QString NetworkPage::wifiStandard(int generation, bool sixGHz) {
  switch (generation) {
    case 8:
      return QStringLiteral("Wi-Fi 8 (802.11bn)");
    case 7:
      return QStringLiteral("Wi-Fi 7 (802.11be)");
    case 6:
      return sixGHz ? QStringLiteral("Wi-Fi 6E (802.11ax)") : QStringLiteral("Wi-Fi 6 (802.11ax)");
    case 5:
      return QStringLiteral("Wi-Fi 5 (802.11ac)");
    case 4:
      return QStringLiteral("Wi-Fi 4 (802.11n)");
    default:
      return tr("802.11a/b/g (legacy)");
  }
}

QString NetworkPage::wifiRateText(const lhw::WifiRate& r, bool sixGHz) {
  if (!has(r.mbps)) return {};
  QStringList bits;
  bits << wifiStandard(r.generation, sixGHz);
  if (r.nss > 0) bits << (r.nss == 1 ? tr("1 stream") : tr("%1 streams").arg(r.nss));
  if (r.mcs >= 0) bits << QStringLiteral("MCS %1").arg(r.mcs);
  bits << QStringLiteral("%1 MHz").arg(r.widthMHz);
  if (r.shortGi) bits << tr("short guard interval");
  return QStringLiteral("%1 Mbit/s · %2")
      .arg(fmt::number(r.mbps, r.mbps < 100 ? 1 : 0), bits.join(QStringLiteral(", ")));
}

QWidget* NetworkPage::buildOverview() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);

  connection_ = new LiveInfoCard(QStringLiteral("globe"), tr("Connection"));
  connection_->setRow(QStringLiteral("internet"), tr("Internet"), tr("Looking…"));
  v->addWidget(connection_);

  int shown = 0;
  for (auto& view : views_) {
    View& g = *view;
    const lhw::NetInterface& n = profile_.networks[g.index];
    if (!n.physical) continue;
    shown++;
    g.card = new SectionCard(n.wireless ? QStringLiteral("wifi") : QStringLiteral("network"), adapterTitle(n));
    g.sub = label({}, c.muted);
    g.sub->setTextFormat(Qt::PlainText);
    g.card->body()->addWidget(g.sub);

    g.live = new QWidget;
    auto* lv = new QVBoxLayout(g.live);
    lv->setContentsMargins(0, 0, 0, 0);
    lv->setSpacing(8);
    auto* stats = new QGridLayout;
    stats->setHorizontalSpacing(24);
    stats->setVerticalSpacing(2);
    const auto stat = [&](int col, const QString& caption, const QColor& color, QLabel** value) {
      auto* cap = label(caption, c.muted, false);
      auto* val = new QLabel(QStringLiteral("—"));
      val->setStyleSheet(QStringLiteral("color: %1; font-weight: 700; font-size: 15pt;").arg(color.name()));
      stats->addWidget(cap, 0, col);
      stats->addWidget(val, 1, col);
      *value = val;
      return cap;
    };
    stat(0, tr("Download"), c.accent, &g.downValue);
    stat(1, tr("Upload"), c.pink, &g.upValue);
    g.signalCaption = stat(2, tr("Signal"), c.text, &g.signalValue);
    g.rateCaption = stat(3, n.wireless ? tr("Link rate") : tr("Link"), c.text, &g.rateValue);
    g.signalValue->setTextFormat(Qt::RichText);
    g.signalCaption->setVisible(n.wireless);
    g.signalValue->setVisible(n.wireless);
    stats->setColumnStretch(4, 1);
    lv->addLayout(stats);

    g.chart = new LiveChart;
    g.chart->setAutoTop(1);
    g.chart->setUnit(QStringLiteral("Mbit/s"));
    g.chart->setFixedHeight(90);
    g.chart->addSeries(&g.rx, c.accent);
    g.chart->addSeries(&g.tx, c.pink);
    lv->addWidget(g.chart);

    g.addrLine = label({}, c.text);
    g.addrLine->setTextFormat(Qt::RichText);
    g.addrLine->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lv->addWidget(g.addrLine);
    g.card->body()->addWidget(g.live);

    g.idle = label({}, c.faint);
    g.card->body()->addWidget(g.idle);
    g.card->setNote(QStringLiteral("<span style='color:%1'>■</span> %2 &nbsp; <span style='color:%3'>■</span> %4")
                        .arg(c.accent.name(), tr("download"), c.pink.name(), tr("upload")));
    v->addWidget(g.card);
  }
  if (shown == 0) {
    auto* card = new SectionCard(QStringLiteral("network"), tr("Network"));
    card->body()->addWidget(label(tr("No network adapters found."), c.muted));
    v->addWidget(card);
  }
  v->addStretch(1);
  return page;
}

QWidget* NetworkPage::buildAddresses() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  auto* grid = new ResponsiveGrid(380, 2);
  for (auto& view : views_) {
    const lhw::NetInterface& n = profile_.networks[view->index];
    const QString title = QStringLiteral("%1 · %2").arg(q(n.name), kindName(n.kind));
    view->addresses = new LiveInfoCard(n.wireless ? QStringLiteral("wifi") : QStringLiteral("network"), title);
    grid->addWidget(view->addresses);
  }
  v->addWidget(grid);
  if (views_.empty()) v->addWidget(label(tr("No network interfaces found."), c.muted));
  v->addWidget(
      label(tr("Virtual interfaces are made by software: VPNs, containers, virtual machines and bridges."), c.faint));
  v->addStretch(1);
  return page;
}

QWidget* NetworkPage::buildAdapters() {
  const auto& c = theme::colors();
  QVBoxLayout* v = nullptr;
  QWidget* page = tabPage(&v);
  int shown = 0;
  for (auto& view : views_) {
    View& g = *view;
    const lhw::NetInterface& n = profile_.networks[g.index];
    if (!n.physical) continue;
    shown++;
    auto* heading = new QLabel(adapterTitle(n));
    heading->setTextFormat(Qt::PlainText);
    heading->setStyleSheet(QStringLiteral("color: %1; font-weight: 700; font-size: 13pt;").arg(c.text.name()));
    v->addWidget(heading);
    auto* grid = new ResponsiveGrid(380, 2);

    InfoSection id{tr("Hardware"), QStringLiteral("chip"), {}};
    addRow(id, tr("Device"), q(n.deviceName));
    addRow(id, tr("Type"), kindName(n.kind));
    addRow(id, tr("Interface"), q(n.name));
    addRow(id, tr("MAC address"), q(n.mac));
    QString driver = q(n.driver);
    if (!n.driverVersion.empty() && !driver.isEmpty()) driver += QStringLiteral(" · ") + q(n.driverVersion);
    addRow(id, tr("Driver"), driver);
    addRow(id, tr("Firmware"), q(n.firmware));
    if (n.bus == "PCI") {
      addRow(id, tr("Bus"),
             QStringLiteral("PCI %1 · %2:%3")
                 .arg(q(n.pci.slot))
                 .arg(n.pci.vendor, 4, 16, QLatin1Char('0'))
                 .arg(n.pci.device, 4, 16, QLatin1Char('0')));
      QString link = fmt::pcieLink(n.linkNow);
      if (n.linkNow.known() && n.linkMax.known() &&
          (n.linkNow.gts < n.linkMax.gts || n.linkNow.width < n.linkMax.width))
        link += QStringLiteral("  ") + tr("(the adapter can do %1: the slot is slower)").arg(fmt::pcieLink(n.linkMax));
      addRow(id, tr("PCIe link"), link);
    } else if (n.bus == "USB") {
      addRow(id, tr("Bus"),
             QStringLiteral("USB · %1:%2")
                 .arg(n.usbVendor, 4, 16, QLatin1Char('0'))
                 .arg(n.usbProduct, 4, 16, QLatin1Char('0')));
      QString port = fmt::usbSpeed(n.usbSpeedMbps);
      if (n.usbSpeedMbps == 480 && n.wireless)
        port += QStringLiteral("  ") + tr("(a USB 2.0 port caps Wi-Fi at about 300 Mbit/s)");
      addRow(id, tr("USB port"), port);
    } else {
      addRow(id, tr("Bus"), q(n.bus));
    }
    grid->addWidget(new InfoCard(id));

    g.link = new LiveInfoCard(n.wireless ? QStringLiteral("wifi") : QStringLiteral("network"),
                              n.wireless ? tr("Wi-Fi link") : tr("Link"));
    grid->addWidget(g.link);
    g.totals = new LiveInfoCard(QStringLiteral("pulse"), tr("Since the computer started"));
    grid->addWidget(g.totals);
    v->addWidget(grid);
  }
  if (shown == 0) v->addWidget(label(tr("No network adapters found."), c.muted));
  v->addStretch(1);
  return page;
}

void NetworkPage::updateOverview(View& g, const NetSample& x, const Snapshot& s) {
  const lhw::NetInterface& n = profile_.networks[g.index];
  const bool up = x.link.up() && (!n.wireless || !x.wifi || x.wifi->connected);

  QStringList sub;
  sub << kindName(n.kind);
  if (n.wireless && x.wifi && x.wifi->connected) {
    if (!x.wifi->ssid.empty()) sub << QStringLiteral("“%1”").arg(q(x.wifi->ssid));
    QStringList channels;
    for (const auto& radio : x.wifi->channels) {
      const int ch = lhw::wifiChannel(radio.freqMHz);
      channels << (ch > 0 ? tr("%1, channel %2").arg(q(lhw::wifiBand(radio.freqMHz))).arg(ch)
                          : QStringLiteral("%1 MHz").arg(radio.freqMHz));
    }
    if (!channels.isEmpty()) sub << channels.join(QStringLiteral(" + "));
  } else if (!n.wireless && up && x.link.speedMbps > 0) {
    sub << (x.link.duplex == "half" ? tr("%1, half duplex").arg(linkSpeed(x.link.speedMbps))
                                    : linkSpeed(x.link.speedMbps));
  }
  if (!up) sub << tr("not connected");
  sub << q(n.name);
  g.sub->setText(sub.join(QStringLiteral("  ·  ")));

  g.live->setVisible(up);
  g.idle->setVisible(!up);
  g.rx.push(has(x.rate.rxBps) ? x.rate.rxBps * 8 / 1e6 : qQNaN());
  g.tx.push(has(x.rate.txBps) ? x.rate.txBps * 8 / 1e6 : qQNaN());
  if (!up) {
    if (n.wireless)
      g.idle->setText(tr("Not connected to a wireless network."));
    else if (x.link.operstate == "down" && !x.link.carrier)
      g.idle->setText(tr("No cable plugged in, or the other end is off."));
    else
      g.idle->setText(tr("Not connected."));
    return;
  }
  g.downValue->setText(bitRate(x.rate.rxBps));
  g.upValue->setText(bitRate(x.rate.txBps));
  g.chart->update();

  if (n.wireless) {
    const double dbm = x.wifi ? x.wifi->signalDbm : qQNaN();
    g.signalValue->setText(has(dbm) ? QStringLiteral("%1  <span style='font-size:10pt; font-weight:400'>%2 dBm</span>")
                                          .arg(signalWord(dbm), fmt::number(dbm, 0))
                                    : QStringLiteral("—"));
    g.signalValue->setStyleSheet(
        QStringLiteral("color: %1; font-weight: 700; font-size: 15pt;").arg(signalColor(dbm).name()));
    const double mbps = x.wifi ? x.wifi->tx.mbps : qQNaN();
    g.rateValue->setText(has(mbps) ? QStringLiteral("%1 Mbit/s").arg(fmt::number(mbps, mbps < 100 ? 1 : 0))
                                   : QStringLiteral("—"));
  } else {
    g.rateValue->setText(x.link.speedMbps > 0 ? linkSpeed(x.link.speedMbps) : QStringLiteral("—"));
  }

  // Addresses: the IPv4 one, how many public IPv6 ones, and the gateway if
  // the internet goes through here.
  QStringList bits;
  for (const auto& a : x.addresses) {
    if (!a.v6) bits << QStringLiteral("IPv4 <b>%1</b>").arg(addressText(a));
  }
  const auto v6 = std::count_if(x.addresses.begin(), x.addresses.end(),
                                [](const lhw::NetAddress& a) { return a.v6 && a.scope == "global"; });
  if (v6 == 1) {
    for (const auto& a : x.addresses) {
      if (a.v6 && a.scope == "global") bits << QStringLiteral("IPv6 <b>%1</b>").arg(q(a.address));
    }
  } else if (v6 > 1) {
    bits << tr("%1 public IPv6 addresses").arg(v6);
  }
  for (const auto& r : s.routes) {
    if (r.iface != n.name || r.v6) continue;
    bits << (r.gateway.empty() ? tr("internet goes through here") : tr("gateway %1").arg(q(r.gateway)));
    break;
  }
  if (bits.isEmpty()) bits << tr("No address yet");
  g.addrLine->setText(bits.join(QStringLiteral(" &nbsp;·&nbsp; ")));
}

void NetworkPage::updateDetails(View& g, const NetSample& x) {
  const lhw::NetInterface& n = profile_.networks[g.index];

  if (LiveInfoCard* a = g.addresses) {
    a->clearMarks();
    QString state = x.link.up() ? tr("Up") : tr("Down");
    if (!n.physical && x.link.operstate == "unknown") state = tr("Up");
    a->setRow(QStringLiteral("state"), tr("State"), state);
    a->setRow(QStringLiteral("mac"), tr("MAC address"), q(n.mac));
    if (x.link.mtu > 0) a->setRow(QStringLiteral("mtu"), tr("MTU"), tr("%1 bytes").arg(x.link.mtu));
    int i = 0;
    for (const auto& addr : x.addresses) {
      a->setRow(QStringLiteral("a%1").arg(i++), addr.v6 ? QStringLiteral("IPv6") : QStringLiteral("IPv4"),
                QStringLiteral("%1  (%2)").arg(addressText(addr), scopeName(addr.scope)));
    }
    if (x.addresses.empty()) a->setRow(QStringLiteral("none"), tr("Addresses"), tr("none"));
    a->hideUnmarked();
  }

  if (LiveInfoCard* l = g.link) {
    l->clearMarks();
    if (n.wireless) {
      const lhw::WifiLink* w = x.wifi && x.wifi->connected ? &*x.wifi : nullptr;
      if (!w) {
        l->setRow(QStringLiteral("state"), tr("State"), tr("Not connected"));
        if (x.wifi && has(x.wifi->txPowerDbm))
          l->setRow(QStringLiteral("txp"), tr("Transmit power"),
                    QStringLiteral("%1 dBm").arg(fmt::number(x.wifi->txPowerDbm, 0)));
      } else {
        const bool six = std::any_of(w->channels.begin(), w->channels.end(), [](const lhw::WifiChannelUse& radio) {
          return lhw::wifiBand(radio.freqMHz) == "6 GHz";
        });
        l->setRow(QStringLiteral("ssid"), tr("Network"), q(w->ssid));
        l->setRow(QStringLiteral("bssid"), tr("Access point"), q(w->bssid),
                  tr("The radio's own address: with several access points (mesh, repeaters) it tells which one "
                     "you are on."));
        // Wi-Fi 7 can use several at once, each on its own band.
        const bool several = w->channels.size() > 1;
        for (size_t i = 0; i < w->channels.size(); i++) {
          const lhw::WifiChannelUse& radio = w->channels[i];
          const int ch = lhw::wifiChannel(radio.freqMHz);
          QString band = QStringLiteral("%1 · %2 MHz").arg(q(lhw::wifiBand(radio.freqMHz))).arg(radio.freqMHz);
          if (ch > 0) band = tr("%1, channel %2").arg(band).arg(ch);
          l->setRow(QStringLiteral("band%1").arg(i), several ? tr("Band %1").arg(i + 1) : tr("Band"), band);
          if (radio.widthMHz > 0)
            l->setRow(QStringLiteral("width%1").arg(i),
                      several ? tr("Channel width %1").arg(i + 1) : tr("Channel width"),
                      QStringLiteral("%1 MHz").arg(radio.widthMHz));
        }
        if (has(w->signalDbm)) {
          QString sig = QStringLiteral("%1 · %2 dBm").arg(signalWord(w->signalDbm), fmt::number(w->signalDbm, 0));
          if (has(w->signalAvgDbm))
            sig += QStringLiteral(" ") + tr("(average %1 dBm)").arg(fmt::number(w->signalAvgDbm, 0));
          l->setRow(QStringLiteral("signal"), tr("Signal"), sig,
                    tr("Closer to zero is better: above -55 dBm is excellent, below -75 dBm the connection slows "
                       "down and drops."));
        }
        if (has(w->beaconSignalDbm))
          l->setRow(QStringLiteral("beacon"), tr("Access point beacon"),
                    QStringLiteral("%1 dBm").arg(fmt::number(w->beaconSignalDbm, 0)));
        l->setRow(QStringLiteral("tx"), tr("Send rate"), wifiRateText(w->tx, six));
        l->setRow(QStringLiteral("rx"), tr("Receive rate"), wifiRateText(w->rx, six));
        if (has(w->txPowerDbm))
          l->setRow(QStringLiteral("txp"), tr("Transmit power"),
                    QStringLiteral("%1 dBm").arg(fmt::number(w->txPowerDbm, 0)));
        if (w->connectedSeconds > 0)
          l->setRow(QStringLiteral("since"), tr("Connected for"), fmt::duration(w->connectedSeconds));
        if (w->txRetries > 0 || w->txFailed > 0)
          l->setRow(QStringLiteral("retries"), tr("Resent / lost frames"),
                    QStringLiteral("%1 / %2").arg(count(w->txRetries), count(w->txFailed)),
                    tr("Frames the radio had to send again, and those it gave up on. Many of them mean "
                       "interference or a weak signal."));
      }
    } else {
      l->setRow(QStringLiteral("state"), tr("State"),
                x.link.up() ? tr("Connected") : (x.link.carrier ? tr("Not connected") : tr("No cable")));
      if (x.link.up() && x.link.speedMbps > 0) {
        QString speed = linkSpeed(x.link.speedMbps);
        if (!x.link.duplex.empty())
          speed += QStringLiteral(", ") + (x.link.duplex == "full" ? tr("full duplex") : tr("half duplex"));
        l->setRow(QStringLiteral("speed"), tr("Speed"), speed);
      }
      if (x.modes) {
        const lhw::LinkModes& m = *x.modes;
        const int best = m.supported.empty() ? 0 : m.supported.back();
        l->setRow(QStringLiteral("supported"), tr("The adapter supports"), speedList(m.supported));
        if (m.advertised != m.supported)
          l->setRow(QStringLiteral("advertised"), tr("Offered to the other end"), speedList(m.advertised));
        if (!m.partner.empty()) {
          l->setRow(QStringLiteral("partner"), tr("The other end supports"), speedList(m.partner),
                    tr("What the router or switch said it can do when the link was set up."));
        }
        if (x.link.up() && best > 0 && x.link.speedMbps > 0 && x.link.speedMbps < best) {
          const bool partnerSlower = !m.partner.empty() && m.partner.back() <= x.link.speedMbps;
          l->setRow(QStringLiteral("why"), tr("Note"),
                    partnerSlower
                        ? tr("Linked below the adapter's %1: the router or switch is the limit.").arg(linkSpeed(best))
                        : tr("Linked below the adapter's %1: check the cable (Cat 5e or better) and the other end.")
                              .arg(linkSpeed(best)));
        }
        l->setRow(QStringLiteral("autoneg"), tr("Auto-negotiation"), m.autoneg ? tr("On") : tr("Off"));
        l->setRow(QStringLiteral("port"), tr("Connector"), portName(m.port));
      }
      l->setRow(QStringLiteral("changes"), tr("Link changes"), count(x.link.carrierChanges),
                tr("How many times the link went up or down since the computer started. A number that keeps "
                   "growing points to a bad cable or port."));
    }
    if (x.link.mtu > 0) l->setRow(QStringLiteral("mtu"), tr("MTU"), tr("%1 bytes").arg(x.link.mtu));
    l->hideUnmarked();
  }

  if (LiveInfoCard* t = g.totals) {
    t->clearMarks();
    if (x.total) {
      const lhw::NetCounters& c = *x.total;
      t->setRow(QStringLiteral("rx"), tr("Received"), fmt::bytesDecimal(c.rxBytes, 1));
      t->setRow(QStringLiteral("tx"), tr("Sent"), fmt::bytesDecimal(c.txBytes, 1));
      t->setRow(QStringLiteral("packets"), tr("Packets"),
                tr("%1 in · %2 out").arg(count(c.rxPackets), count(c.txPackets)));
      t->setRow(QStringLiteral("errors"), tr("Errors"), tr("%1 in · %2 out").arg(count(c.rxErrors), count(c.txErrors)),
                tr("Damaged frames. A few are normal over Wi-Fi; on a cable they point to a bad cable or port."));
      t->setRow(QStringLiteral("dropped"), tr("Dropped"),
                tr("%1 in · %2 out").arg(count(c.rxDropped), count(c.txDropped)),
                tr("Packets the system threw away, mostly ones no program was waiting for. Usually harmless."));
      if (has(x.rate.rxBps))
        t->setRow(QStringLiteral("now"), tr("Now"),
                  tr("%1 down · %2 up").arg(bitRate(x.rate.rxBps), bitRate(x.rate.txBps)));
    } else {
      t->setRow(QStringLiteral("none"), tr("Traffic"), tr("Not available"));
    }
    t->hideUnmarked();
  }
}

void NetworkPage::onSnapshot(const Snapshot& s) {
  // How the machine reaches the internet: the default route with the lowest metric.
  connection_->clearMarks();
  const lhw::Route* v4 = nullptr;
  const lhw::Route* v6 = nullptr;
  for (const auto& r : s.routes) {
    if (!r.v6 && !v4) v4 = &r;
    if (r.v6 && !v6) v6 = &r;
  }
  const auto through = [&](const lhw::Route& r) {
    QString via = q(r.iface);
    for (const auto& n : profile_.networks) {
      if (n.name == r.iface) {
        via = QStringLiteral("%1 (%2)").arg(kindName(n.kind), q(n.name));
        break;
      }
    }
    return r.gateway.empty() ? tr("through %1").arg(via) : tr("through %1, gateway %2").arg(via, q(r.gateway));
  };
  if (v4 || v6) {
    connection_->setRow(QStringLiteral("internet"), tr("Internet"), through(v4 ? *v4 : *v6));
    if (v4 && v6) connection_->setRow(QStringLiteral("v6"), QStringLiteral("IPv6"), through(*v6));
    if (v4 && !v6)
      connection_->setRow(QStringLiteral("v6"), QStringLiteral("IPv6"), tr("not available on this network"));
  } else {
    connection_->setRow(QStringLiteral("internet"), tr("Internet"), tr("No route out: this computer is offline."));
  }
  if (!s.dns.empty()) {
    QStringList dns;
    for (const auto& d : s.dns) dns << q(d);
    connection_->setRow(QStringLiteral("dns"), tr("DNS servers"), dns.join(QStringLiteral(", ")),
                        tr("They turn names like example.com into addresses."));
  }
  if (!s.tunnels.empty()) {
    QStringList t;
    for (const auto& name : s.tunnels) t << q(name);
    connection_->setRow(QStringLiteral("vpn"), tr("VPN"), tr("active: %1").arg(t.join(QStringLiteral(", "))));
  }
  connection_->hideUnmarked();

  for (auto& view : views_) {
    View& g = *view;
    if (g.index >= s.nets.size()) continue;
    const NetSample& x = s.nets[g.index];
    if (g.card) updateOverview(g, x, s);
    updateDetails(g, x);
  }
}
