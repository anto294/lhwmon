#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "Devices.h"
#include "SysFs.h"

// Network interfaces: what they are (sysfs, ethtool), what they carry right
// now (counters, addresses, routes, DNS) and, for Wi-Fi, the link itself
// (nl80211). Everything here works without administrator rights.
namespace lhw {

struct NetInterface {
  std::string name;  // "enp7s0"
  std::string mac;
  std::string state;  // operstate at startup: "up", "down", "dormant", ...
  // "ethernet", "wifi", "wwan" (physical) or "bridge", "bond", "vlan",
  // "tun", "wireguard", "veth", "virtual".
  std::string kind = "ethernet";
  bool physical = true;  // backed by a device (has /sys/class/net/X/device)
  bool wireless = false;
  int speedMbps = -1;  // -1 when unknown/not linked
  std::string driver;
  int ifindex = 0;
  int mtu = 0;
  std::string bus;  // "PCI", "USB", "SDIO", "" for virtual ones
  PciAddress pci;   // vendor 0 when not on PCI
  PcieLink linkNow, linkMax;
  uint16_t usbVendor = 0, usbProduct = 0;
  std::string usbManufacturer, usbProductName;  // strings the USB device reports
  int usbSpeedMbps = 0;
  std::string phy;  // wireless: "phy0"
  // Filled by the caller: a name from pci.ids / the USB strings, and what
  // ethtool says (needs a real interface, not a synthetic root).
  std::string deviceName;
  std::string driverVersion, firmware;
};
// Interfaces in /sys/class/net, physical ones first. lo is never listed;
// virtual ones (bridges, VPN tunnels, containers) only with includeVirtual.
std::vector<NetInterface> readNetInterfaces(const SysFs& fs, bool includeVirtual = false);
// Whether two readings show the same interfaces. What changes while they
// run (state, speed, MTU, PCIe link) is read live and does not count.
bool sameInterfaces(const std::vector<NetInterface>& a, const std::vector<NetInterface>& b);

// What can change while running, from sysfs.
struct NetLinkState {
  std::string operstate;  // "up", "down", "dormant", "unknown", ...
  bool carrier = false;
  int speedMbps = -1;
  std::string duplex;  // "full", "half", ""
  int mtu = 0;
  uint64_t carrierChanges = 0;
  bool up() const { return operstate == "up" || (operstate == "unknown" && carrier); }
};
NetLinkState readLinkState(const SysFs& fs, const std::string& name);
// VPN-style interfaces (tun/tap, WireGuard, PPP) that are up right now;
// they come and go while the app runs, so they are listed live.
std::vector<std::string> activeTunnels(const SysFs& fs);

struct NetCounters {
  uint64_t rxBytes = 0, txBytes = 0;
  uint64_t rxPackets = 0, txPackets = 0;
  uint64_t rxErrors = 0, txErrors = 0;
  uint64_t rxDropped = 0, txDropped = 0;
};
std::optional<NetCounters> readNetCounters(const SysFs& fs, const std::string& name);

struct NetRates {
  double rxBps = kNaN, txBps = kNaN;  // bytes per second
};
// Turns successive counter readings into rates. The first reading, and a
// counter that went backwards (interface reset), give no rate.
class NetRateMeter {
 public:
  NetRates update(const NetCounters& c, double nowSeconds);

 private:
  std::optional<NetCounters> prev_;
  double prevTime_ = 0;
};

struct NetAddress {
  bool v6 = false;
  std::string address;  // "192.168.1.10", "fe80::1"
  int prefix = 0;
  // "global", "private" (RFC 1918 / unique local), "link" (link-local),
  // "loopback".
  std::string scope;
};
// Prefix length of a netmask ("255.255.255.0" -> 24); -1 when not contiguous.
int prefixLength(const std::vector<uint8_t>& mask);
std::string addressScope(const std::vector<uint8_t>& address);
// Every address of every interface, by interface name (getifaddrs).
std::map<std::string, std::vector<NetAddress>> readAddresses();

struct Route {
  std::string iface;
  std::string gateway;  // "" for an on-link default (point-to-point, VPN)
  bool v6 = false;
  int metric = 0;
};
// Default routes from /proc/net/route and /proc/net/ipv6_route, lowest metric first.
std::vector<Route> parseDefaultRoutes4(const std::string& procNetRoute);
std::vector<Route> parseDefaultRoutes6(const std::string& procIpv6Route);
std::vector<Route> readDefaultRoutes(const SysFs& fs);

// nameserver lines of a resolv.conf.
std::vector<std::string> parseResolvConf(const std::string& text);
// The DNS servers actually used: behind systemd-resolved's stub
// (127.0.0.53) those are the upstream ones it forwards to.
std::vector<std::string> readDnsServers(const SysFs& fs);

// ethtool: what the driver says about the hardware and the link. Read with
// ioctl(SIOCETHTOOL), which needs no privileges for these queries.
struct DriverInfo {
  std::string driver, version, firmware, busInfo;
};
std::optional<DriverInfo> readDriverInfo(const std::string& ifname);

struct LinkModes {
  std::vector<int> supported;   // Mbit/s the adapter can do, ascending
  std::vector<int> advertised;  // what it offers the other end
  std::vector<int> partner;     // what the other end offered (empty if unknown)
  bool autoneg = false;
  int port = -1;  // ethtool PORT_*: 0 twisted pair, 3 fibre, 5 direct attach, ...
};
// Speeds (Mbit/s, full duplex, ascending and unique) of an ethtool link
// mode bitmap, as 32-bit words.
std::vector<int> linkModeSpeeds(const std::vector<uint32_t>& words);
std::optional<LinkModes> readLinkModes(const std::string& ifname);

// --- Wi-Fi ---------------------------------------------------------------

struct WifiRate {
  double mbps = kNaN;
  int generation = 0;  // 4 (802.11n), 5 (ac), 6 (ax), 7 (be), 8 (bn); 0 legacy / unknown
  int mcs = -1;
  int nss = 0;  // spatial streams
  int widthMHz = 20;
  bool shortGi = false;
};
struct WifiChannelUse {
  int freqMHz = 0, widthMHz = 0;
};
struct WifiLink {
  bool connected = false;
  std::string ssid, bssid;
  std::vector<WifiChannelUse> channels;  // by frequency; Wi-Fi 7 can use several at once (multi-link)
  double txPowerDbm = kNaN;              // the strongest one's
  double signalDbm = kNaN, signalAvgDbm = kNaN, beaconSignalDbm = kNaN;
  WifiRate tx, rx;
  uint32_t connectedSeconds = 0, inactiveMs = 0;
  uint32_t txRetries = 0, txFailed = 0;
};
int wifiChannel(int freqMHz);  // 2412 -> 1, 5180 -> 36, 5955 -> 1 (6 GHz); 0 unknown
// "2.4 GHz", "5 GHz", "6 GHz", "60 GHz"; "" unknown.
std::string wifiBand(int freqMHz);
// Signal as a 0..100 bar: -90 dBm and below is 0, -30 and above is 100.
int signalQuality(double dbm);

// Netlink attributes of one level (type -> payload), as nl80211 sends them.
using NlAttributes = std::map<uint16_t, std::vector<uint8_t>>;
NlAttributes parseNlAttributes(const uint8_t* data, size_t len);
// Fills `link` from an NL80211_CMD_NEW_INTERFACE reply / the
// NL80211_ATTR_STA_INFO nest of an NL80211_CMD_NEW_STATION one.
void applyInterfaceAttributes(WifiLink& link, const NlAttributes& attrs);
void applyStationInfo(WifiLink& link, const NlAttributes& staInfo);
WifiRate parseRateInfo(const NlAttributes& rate);

// Signal of `iface` in /proc/net/wireless (dBm); the fallback when nl80211
// is not there.
std::optional<double> parseProcWireless(const std::string& text, const std::string& iface);

// A generic-netlink socket talking to nl80211.
class Nl80211 {
 public:
  Nl80211();
  ~Nl80211();
  Nl80211(const Nl80211&) = delete;
  Nl80211& operator=(const Nl80211&) = delete;
  bool available() const { return family_ != 0; }
  // Interface and, when associated, station data of `ifindex`.
  std::optional<WifiLink> query(int ifindex);

 private:
  bool request(uint8_t cmd, int ifindex, bool dump, const std::function<void(const NlAttributes&)>& onMessage);
  int fd_ = -1;
  uint16_t family_ = 0;
  uint32_t seq_ = 1;
};

}  // namespace lhw
