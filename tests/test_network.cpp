#include <cmath>
#include <cstring>

#include "Network.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

// One netlink attribute (header, payload, padding to 4 bytes).
void attr(std::vector<uint8_t>& out, uint16_t type, const std::vector<uint8_t>& payload) {
  const auto len = static_cast<uint16_t>(4 + payload.size());
  const size_t at = out.size();
  out.resize(at + ((len + 3U) & ~3U), 0);
  std::memcpy(out.data() + at, &len, 2);
  std::memcpy(out.data() + at + 2, &type, 2);
  if (!payload.empty()) std::memcpy(out.data() + at + 4, payload.data(), payload.size());
}
std::vector<uint8_t> le32(uint32_t v) {
  std::vector<uint8_t> b(4);
  std::memcpy(b.data(), &v, 4);
  return b;
}

}  // namespace

TEST(net_interfaces) {
  test::FakeRoot r;
  const std::string pci = "/sys/devices/pci0000:00/0000:00:02.1/0000:07:00.0";
  r.put(pci + "/vendor", "0x8086");
  r.put(pci + "/device", "0x15f3");
  r.put(pci + "/current_link_speed", "5.0 GT/s PCIe");
  r.put(pci + "/current_link_width", "1");
  r.put(pci + "/max_link_speed", "5.0 GT/s PCIe");
  r.put(pci + "/max_link_width", "1");
  r.mkdir("/sys/bus/pci/drivers/igc");
  r.mkdir("/sys/bus/pci");
  r.link(pci + "/driver", "/sys/bus/pci/drivers/igc");
  r.link(pci + "/subsystem", "/sys/bus/pci");
  r.put(pci + "/net/enp7s0/address", "f0:2f:74:1d:94:3f");
  r.put(pci + "/net/enp7s0/operstate", "up");
  r.put(pci + "/net/enp7s0/speed", "2500");
  r.put(pci + "/net/enp7s0/ifindex", "2");
  r.put(pci + "/net/enp7s0/type", "1");
  r.put(pci + "/net/enp7s0/mtu", "1500");
  r.link(pci + "/net/enp7s0/device", pci);
  r.link("/sys/class/net/enp7s0", pci + "/net/enp7s0");

  const std::string usb = "/sys/devices/pci0000:00/0000:00:08.1/0000:0a:00.3/usb3/3-1/3-1.3";
  r.put(usb + "/idVendor", "3625");
  r.put(usb + "/idProduct", "010b");
  r.put(usb + "/manufacturer", "Realtek");
  r.put(usb + "/product", "802.11ax WLAN Adapter");
  r.put(usb + "/speed", "480");
  const std::string intf = usb + "/3-1.3:1.2";
  r.mkdir("/sys/bus/usb");
  r.link(intf + "/subsystem", "/sys/bus/usb");
  r.put(intf + "/net/wlan0/operstate", "down");
  r.put(intf + "/net/wlan0/speed", "-1");
  r.put(intf + "/net/wlan0/type", "1");
  r.mkdir(intf + "/net/wlan0/wireless");
  r.mkdir("/sys/devices/virtual/ieee80211/phy3");
  r.link(intf + "/net/wlan0/phy80211", "/sys/devices/virtual/ieee80211/phy3");
  r.link(intf + "/net/wlan0/device", intf);
  r.link("/sys/class/net/wlan0", intf + "/net/wlan0");

  r.put("/sys/class/net/lo/type", "772");
  r.put("/sys/class/net/docker0/type", "1");
  r.mkdir("/sys/class/net/docker0/bridge");
  r.put("/sys/class/net/tun0/type", "65534");
  r.put("/sys/class/net/tun0/tun_flags", "0x1001");
  r.put("/sys/class/net/wg0/type", "65534");
  r.put("/sys/class/net/wg0/uevent", "DEVTYPE=wireguard\nINTERFACE=wg0\nIFINDEX=9");

  const SysFs fs(r.root());
  auto nics = readNetInterfaces(fs);
  CHECK_EQ(nics.size(), size_t(2));
  CHECK_EQ(nics[0].name, std::string("enp7s0"));
  CHECK_EQ(nics[0].kind, std::string("ethernet"));
  CHECK_EQ(nics[0].bus, std::string("PCI"));
  CHECK_EQ(nics[0].driver, std::string("igc"));
  CHECK_EQ(nics[0].pci.device, uint16_t(0x15f3));
  CHECK_EQ(nics[0].linkNow.width, 1);
  CHECK_EQ(nics[0].speedMbps, 2500);
  CHECK_EQ(nics[0].ifindex, 2);
  CHECK_EQ(nics[1].kind, std::string("wifi"));
  CHECK_EQ(nics[1].bus, std::string("USB"));
  CHECK_EQ(nics[1].usbProduct, uint16_t(0x010b));
  CHECK_EQ(nics[1].usbProductName, std::string("802.11ax WLAN Adapter"));
  CHECK_EQ(nics[1].usbSpeedMbps, 480);
  CHECK_EQ(nics[1].phy, std::string("phy3"));
  CHECK_EQ(nics[1].speedMbps, -1);

  auto all = readNetInterfaces(fs, true);
  CHECK_EQ(all.size(), size_t(5));  // physical first, then the virtual ones; never lo
  CHECK_EQ(all[2].name, std::string("docker0"));
  CHECK_EQ(all[2].kind, std::string("bridge"));
  CHECK(!all[2].physical);
  CHECK_EQ(all[3].kind, std::string("tun"));
  CHECK_EQ(all[4].kind, std::string("wireguard"));
  CHECK(activeTunnels(fs).empty());
  r.put("/sys/class/net/wg0/flags", "0x1091");
  r.put("/sys/class/net/tun0/flags", "0x1090");
  r.put("/sys/class/net/docker0/flags", "0x1003");
  CHECK_EQ(activeTunnels(fs).size(), size_t(1));
  CHECK_EQ(activeTunnels(fs).front(), std::string("wg0"));

  r.put(pci + "/net/enp7s0/carrier", "1");
  r.put(pci + "/net/enp7s0/duplex", "full");
  r.put(pci + "/net/enp7s0/carrier_changes", "12");
  const auto st = readLinkState(fs, "enp7s0");
  CHECK(st.up());
  CHECK_EQ(st.duplex, std::string("full"));
  CHECK_EQ(st.carrierChanges, uint64_t(12));
  CHECK(!readLinkState(fs, "wlan0").up());

  CHECK(!readNetCounters(fs, "enp7s0"));
  r.put(pci + "/net/enp7s0/statistics/rx_bytes", "1000000");
  r.put(pci + "/net/enp7s0/statistics/tx_bytes", "2000");
  r.put(pci + "/net/enp7s0/statistics/rx_dropped", "7");
  auto c = readNetCounters(fs, "enp7s0");
  CHECK(c.has_value());
  CHECK_EQ(c->rxDropped, uint64_t(7));
  NetRateMeter meter;
  CHECK(std::isnan(meter.update(*c, 10.0).rxBps));
  c->rxBytes += 500000;
  c->txBytes += 1000;
  auto rate = meter.update(*c, 10.5);
  CHECK_NEAR(rate.rxBps, 1000000.0, 1e-6);
  CHECK_NEAR(rate.txBps, 2000.0, 1e-6);
  c->rxBytes = 0;  // counters reset (driver reloaded): no bogus spike
  CHECK(std::isnan(meter.update(*c, 11.0).rxBps));
}

TEST(net_same_interfaces) {
  test::FakeRoot r;
  r.put("/sys/class/net/enp1s0/ifindex", "2");
  r.put("/sys/class/net/enp1s0/operstate", "down");
  r.mkdir("/sys/class/net/enp1s0/device");
  const SysFs fs(r.root());
  const auto before = readNetInterfaces(fs, true);
  CHECK_EQ(before.size(), size_t(1));
  // Read live, on every page: no reason to build them again.
  r.put("/sys/class/net/enp1s0/operstate", "up");
  r.put("/sys/class/net/enp1s0/speed", "1000");
  r.put("/sys/class/net/enp1s0/mtu", "9000");
  CHECK(sameInterfaces(before, readNetInterfaces(fs, true)));
  // Out and in again.
  r.put("/sys/class/net/enp1s0/ifindex", "5");
  CHECK(!sameInterfaces(before, readNetInterfaces(fs, true)));
  r.put("/sys/class/net/enp1s0/ifindex", "2");
  CHECK(sameInterfaces(before, readNetInterfaces(fs, true)));
  r.put("/sys/class/net/wg0/ifindex", "6");
  CHECK(!sameInterfaces(before, readNetInterfaces(fs, true)));
}

TEST(net_addresses_routes_dns) {
  CHECK_EQ(prefixLength({255, 255, 255, 0}), 24);
  CHECK_EQ(prefixLength({255, 255, 240, 0}), 20);
  CHECK_EQ(prefixLength({255, 0, 255, 0}), -1);
  CHECK_EQ(addressScope({192, 168, 1, 2}), std::string("private"));
  CHECK_EQ(addressScope({172, 20, 0, 1}), std::string("private"));
  CHECK_EQ(addressScope({172, 32, 0, 1}), std::string("global"));
  CHECK_EQ(addressScope({169, 254, 3, 4}), std::string("link"));
  CHECK_EQ(addressScope({8, 8, 8, 8}), std::string("global"));
  CHECK_EQ(addressScope({0xfe, 0x80, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8}), std::string("link"));
  CHECK_EQ(addressScope({0xfd, 0x12, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8}), std::string("private"));
  CHECK_EQ(addressScope({0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}), std::string("global"));
  CHECK_EQ(addressScope({0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}), std::string("loopback"));

  const auto v4 = parseDefaultRoutes4(
      "Iface\tDestination\tGateway \tFlags\tRefCnt\tUse\tMetric\tMask\t\tMTU\tWindow\tIRTT\n"
      "wlan0\t00000000\t0102A8C0\t0003\t0\t0\t600\t00000000\t0\t0\t0\n"
      "enp7s0\t00000000\t010AA8C0\t0003\t0\t0\t100\t00000000\t0\t0\t0\n"
      "enp7s0\t000AA8C0\t00000000\t0001\t0\t0\t100\t00FFFFFF\t0\t0\t0\n"
      "wg0\t00000000\t00000000\t0001\t0\t0\t50\t00000000\t0\t0\t0\n"
      "*\t00000000\t00000000\t0201\t0\t0\t20\t00000000\t0\t0\t0\n");  // "unreachable default"
  CHECK_EQ(v4.size(), size_t(3));
  CHECK_EQ(v4[0].iface, std::string("wg0"));  // lowest metric first
  CHECK(v4[0].gateway.empty());
  CHECK_EQ(v4[1].gateway, std::string("192.168.10.1"));
  CHECK_EQ(v4[2].gateway, std::string("192.168.2.1"));

  const auto v6 = parseDefaultRoutes6(
      "fe800000000000000000000000000000 40 00000000000000000000000000000000 00 "
      "00000000000000000000000000000000 00000100 00000001 00000000 00000001   enp7s0\n"
      "00000000000000000000000000000000 00 00000000000000000000000000000000 00 "
      "fe80000000000000021122fffe334455 00000400 00000001 00000000 00450003   enp7s0\n"
      "00000000000000000000000000000000 00 00000000000000000000000000000000 00 "
      "00000000000000000000000000000000 ffffffff 00000001 00000000 00200200       lo\n");
  CHECK_EQ(v6.size(), size_t(1));
  CHECK_EQ(v6[0].gateway, std::string("fe80::211:22ff:fe33:4455"));
  CHECK_EQ(v6[0].metric, 1024);
  CHECK(v6[0].v6);

  test::FakeRoot r;
  r.put("/etc/resolv.conf", "# stub\nnameserver 127.0.0.53\noptions edns0 trust-ad\nsearch home\n");
  r.put("/run/systemd/resolve/resolv.conf",
        "nameserver 192.168.10.1\nnameserver 2001:db8::53\nnameserver 192.168.10.1\n");
  const auto dns = readDnsServers(SysFs(r.root()));
  CHECK_EQ(dns.size(), size_t(2));
  CHECK_EQ(dns[0], std::string("192.168.10.1"));
  CHECK_EQ(dns[1], std::string("2001:db8::53"));
  r.put("/etc/resolv.conf", "nameserver 1.1.1.1\n");
  CHECK_EQ(readDnsServers(SysFs(r.root())).front(), std::string("1.1.1.1"));
}

TEST(net_link_modes) {
  // 10/100/1000 full + 2500baseT (bit 47) + 10baseT half (bit 0).
  std::vector<uint32_t> words = {(1U << 0) | (1U << 1) | (1U << 3) | (1U << 5) | (1U << 6) | (1U << 7), 1U << (47 - 32),
                                 0};
  const auto speeds = linkModeSpeeds(words);
  CHECK_EQ(speeds.size(), size_t(4));
  CHECK_EQ(speeds.front(), 10);
  CHECK_EQ(speeds.back(), 2500);
  CHECK(linkModeSpeeds({}).empty());
  CHECK_EQ(linkModeSpeeds({0, 0, 0, 0x02000000}).front(), 1600000);  // bit 121
  CHECK_EQ(linkModeSpeeds({0, 0, 0, 0x10000000}).front(), 1600000);  // bit 124
  CHECK_EQ(linkModeSpeeds({0, 0, 0, 0x00000020}).front(), 10);       // bit 101
}

// Wi-Fi 7 over several links: the kernel has the channels and the powers
// inside NL80211_ATTR_MLO_LINKS, each link under its number plus one, and
// none next to the name of the network.
TEST(net_wifi_over_several_links) {
  std::vector<uint8_t> links, iface;
  const auto radio = [](uint8_t id, uint32_t mhz, uint32_t width, uint32_t mbm) {
    std::vector<uint8_t> l;
    attr(l, 313, {id});
    attr(l, 6, {2, 0, 0, 0, 0, id});
    attr(l, 38, le32(mhz));
    attr(l, 159, le32(width));
    attr(l, 98, le32(mbm));
    return l;
  };
  attr(links, 0x8000 | 1, radio(0, 6115, 13, 1800));  // nested attributes carry a flag
  attr(links, 0x8000 | 2, radio(1, 5180, 5, 2300));
  attr(iface, 3, le32(12));
  attr(iface, 52, {'H', 'o', 'm', 'e'});
  attr(iface, 0x8000 | 312, links);
  WifiLink link;
  applyInterfaceAttributes(link, parseNlAttributes(iface.data(), iface.size()));
  CHECK_EQ(link.channels.size(), size_t(2));
  CHECK_EQ(link.channels[0].freqMHz, 5180);
  CHECK_EQ(link.channels[0].widthMHz, 160);
  CHECK_EQ(link.channels[1].freqMHz, 6115);
  CHECK_EQ(link.channels[1].widthMHz, 320);
  CHECK_NEAR(link.txPowerDbm, 23.0, 1e-9);
}

TEST(net_wifi) {
  CHECK_EQ(wifiChannel(2412), 1);
  CHECK_EQ(wifiChannel(2484), 14);
  CHECK_EQ(wifiChannel(5180), 36);
  CHECK_EQ(wifiChannel(5745), 149);
  CHECK_EQ(wifiChannel(5955), 1);
  CHECK_EQ(wifiChannel(6115), 33);
  CHECK_EQ(wifiChannel(60480), 2);
  CHECK_EQ(wifiBand(2437), std::string("2.4 GHz"));
  CHECK_EQ(wifiBand(5500), std::string("5 GHz"));
  CHECK_EQ(wifiBand(6135), std::string("6 GHz"));
  CHECK_EQ(signalQuality(-95), 0);
  CHECK_EQ(signalQuality(-60), 50);
  CHECK_EQ(signalQuality(-20), 100);

  // NL80211_CMD_NEW_INTERFACE reply: SSID, frequency, 80 MHz, 20 dBm.
  std::vector<uint8_t> iface;
  attr(iface, 3, le32(12));
  attr(iface, 52, {'H', 'o', 'm', 'e'});
  attr(iface, 38, le32(5500));
  attr(iface, 159, le32(3));
  attr(iface, 98, le32(2000));
  WifiLink link;
  applyInterfaceAttributes(link, parseNlAttributes(iface.data(), iface.size()));
  CHECK(link.connected);
  CHECK_EQ(link.ssid, std::string("Home"));
  CHECK_EQ(link.channels.size(), size_t(1));
  CHECK_EQ(link.channels[0].freqMHz, 5500);
  CHECK_EQ(link.channels[0].widthMHz, 80);
  CHECK_NEAR(link.txPowerDbm, 20.0, 1e-9);

  // Station info: signal -52 dBm, Wi-Fi 6 2x2 MCS 11 80 MHz at 1201 Mbit/s
  // out, 802.11ac MCS 9 in, legacy 16-bit rate fallback checked separately.
  std::vector<uint8_t> tx, rx, sta;
  attr(tx, 5, le32(12010));
  attr(tx, 13, {11});
  attr(tx, 14, {2});
  attr(tx, 8, {});
  attr(rx, 5, le32(8667));
  attr(rx, 6, {9});
  attr(rx, 7, {2});
  attr(rx, 8, {});
  attr(rx, 4, {});
  attr(sta, 7, {static_cast<uint8_t>(-52)});
  attr(sta, 13, {static_cast<uint8_t>(-54)});
  attr(sta, 16, le32(3600));
  attr(sta, 11, le32(42));
  attr(sta, 8, tx);
  attr(sta, 14, rx);
  applyStationInfo(link, parseNlAttributes(sta.data(), sta.size()));
  CHECK_NEAR(link.signalDbm, -52.0, 1e-9);
  CHECK_NEAR(link.signalAvgDbm, -54.0, 1e-9);
  CHECK(std::isnan(link.beaconSignalDbm));
  CHECK_EQ(link.connectedSeconds, uint32_t(3600));
  CHECK_EQ(link.txRetries, uint32_t(42));
  CHECK_NEAR(link.tx.mbps, 1201.0, 1e-9);
  CHECK_EQ(link.tx.generation, 6);
  CHECK_EQ(link.tx.mcs, 11);
  CHECK_EQ(link.tx.nss, 2);
  CHECK_EQ(link.tx.widthMHz, 80);
  CHECK_EQ(link.rx.generation, 5);
  CHECK(link.rx.shortGi);

  std::vector<uint8_t> ht;
  const uint16_t legacy = 1300;  // 130.0 Mbit/s in the 16-bit field
  attr(ht, 1, {static_cast<uint8_t>(legacy & 0xff), static_cast<uint8_t>(legacy >> 8)});
  attr(ht, 2, {15});  // HT MCS 15 = 2 streams, MCS 7
  attr(ht, 3, {});
  const WifiRate h = parseRateInfo(parseNlAttributes(ht.data(), ht.size()));
  CHECK_NEAR(h.mbps, 130.0, 1e-9);
  CHECK_EQ(h.generation, 4);
  CHECK_EQ(h.mcs, 7);
  CHECK_EQ(h.nss, 2);
  CHECK_EQ(h.widthMHz, 40);

  // Wi-Fi 8: its own MCS, the streams of Wi-Fi 7.
  std::vector<uint8_t> uhr;
  attr(uhr, 5, le32(28823));
  attr(uhr, 30, {20});
  attr(uhr, 20, {2});
  attr(uhr, 18, {});
  const WifiRate u = parseRateInfo(parseNlAttributes(uhr.data(), uhr.size()));
  CHECK_EQ(u.generation, 8);
  CHECK_EQ(u.mcs, 20);
  CHECK_EQ(u.nss, 2);
  CHECK_EQ(u.widthMHz, 320);

  // Truncated attribute: parsing stops instead of reading past the end.
  std::vector<uint8_t> bad = {8, 0, 7, 0, 1};
  CHECK(parseNlAttributes(bad.data(), bad.size()).empty());

  const std::string wireless =
      "Inter-| sta-|   Quality        |   Discarded packets               | Missed | WE\n"
      " face | tus | link level noise |  nwid  crypt   frag  retry   misc | beacon | 22\n"
      "wlan0: 0000   54.  -56.  -256        0      0      0      0      0        0\n"
      "wlan1: 0000   40.  200.  0        0      0      0      0      0        0\n";
  CHECK_NEAR(*parseProcWireless(wireless, "wlan0"), -56.0, 1e-9);
  CHECK_NEAR(*parseProcWireless(wireless, "wlan1"), -56.0, 1e-9);
  CHECK(!parseProcWireless(wireless, "wlan2"));
}
