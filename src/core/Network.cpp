#include "Network.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <linux/ethtool.h>
#include <linux/genetlink.h>
#include <linux/netlink.h>
#include <linux/sockios.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <tuple>

namespace lhw {

namespace {

std::string readTrim(const SysFs& fs, const std::string& path) { return trim(fs.readText(path).value_or("")); }

uint64_t readU64(const SysFs& fs, const std::string& path) {
  const std::string t = readTrim(fs, path);
  return t.empty() ? 0 : std::strtoull(t.c_str(), nullptr, 10);
}

std::string ancestorWith(const SysFs& fs, std::string path, const std::string& file) {
  while (path.size() > 1) {
    std::string candidate = path;
    candidate += '/';
    candidate += file;
    if (fs.exists(candidate)) return path;
    const auto slash = path.rfind('/');
    if (slash == std::string::npos || slash == 0) break;
    path.resize(slash);
  }
  return {};
}

uint16_t hexId(const std::string& s) {
  const unsigned long v = std::strtoul(s.c_str(), nullptr, 16);
  return v <= 0xffff ? static_cast<uint16_t>(v) : 0;
}

std::string ueventValue(const std::string& uevent, const std::string& key) {
  for (const std::string& line : splitLines(uevent)) {
    if (startsWith(line, key + "=")) return line.substr(key.size() + 1);
  }
  return {};
}

std::string formatAddress(bool v6, const void* bytes) {
  std::array<char, INET6_ADDRSTRLEN> buf{};
  if (!inet_ntop(v6 ? AF_INET6 : AF_INET, bytes, buf.data(), buf.size())) return {};
  return buf.data();
}

std::vector<uint8_t> hexBytes(const std::string& hex) {
  std::vector<uint8_t> out;
  if (hex.size() % 2 != 0) return out;
  for (size_t i = 0; i < hex.size(); i += 2) out.push_back(static_cast<uint8_t>(hexId(hex.substr(i, 2))));
  return out;
}

// Socket for the ethtool ioctls (any family works; inet is always there).
class IoctlSocket {
 public:
  IoctlSocket() : fd_(::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0)) {}
  ~IoctlSocket() {
    if (fd_ >= 0) ::close(fd_);
  }
  IoctlSocket(const IoctlSocket&) = delete;
  IoctlSocket& operator=(const IoctlSocket&) = delete;
  bool ethtool(const std::string& ifname, void* data) const {
    if (fd_ < 0 || ifname.empty() || ifname.size() >= IFNAMSIZ) return false;
    ifreq ifr{};
    std::memcpy(ifr.ifr_name, ifname.c_str(), ifname.size());
    ifr.ifr_data = static_cast<char*>(data);
    return ::ioctl(fd_, SIOCETHTOOL, &ifr) == 0;
  }

 private:
  int fd_;
};

// Ethtool link mode bit -> speed in Mbit/s and whether it is full duplex,
// for every "<speed>base<medium>" mode (the ABI never renumbers them).
struct LinkModeSpeed {
  int bit, mbps;
  bool full;
};
constexpr LinkModeSpeed kLinkModes[] = {
    {0, 10, false},       {1, 10, true},        {2, 100, false},     {3, 100, true},       {4, 1000, false},
    {5, 1000, true},      {12, 10000, true},    {15, 2500, true},    {17, 1000, true},     {18, 10000, true},
    {19, 10000, true},    {20, 10000, true},    {21, 20000, true},   {22, 20000, true},    {23, 40000, true},
    {24, 40000, true},    {25, 40000, true},    {26, 40000, true},   {27, 56000, true},    {28, 56000, true},
    {29, 56000, true},    {30, 56000, true},    {31, 25000, true},   {32, 25000, true},    {33, 25000, true},
    {34, 50000, true},    {35, 50000, true},    {36, 100000, true},  {37, 100000, true},   {38, 100000, true},
    {39, 100000, true},   {40, 50000, true},    {41, 1000, true},    {42, 10000, true},    {43, 10000, true},
    {44, 10000, true},    {45, 10000, true},    {46, 10000, true},   {47, 2500, true},     {48, 5000, true},
    {52, 50000, true},    {53, 50000, true},    {54, 50000, true},   {55, 50000, true},    {56, 50000, true},
    {57, 100000, true},   {58, 100000, true},   {59, 100000, true},  {60, 100000, true},   {61, 100000, true},
    {62, 200000, true},   {63, 200000, true},   {64, 200000, true},  {65, 200000, true},   {66, 200000, true},
    {67, 100, true},      {68, 1000, true},     {69, 400000, true},  {70, 400000, true},   {71, 400000, true},
    {72, 400000, true},   {73, 400000, true},   {75, 100000, true},  {76, 100000, true},   {77, 100000, true},
    {78, 100000, true},   {79, 100000, true},   {80, 200000, true},  {81, 200000, true},   {82, 200000, true},
    {83, 200000, true},   {84, 200000, true},   {85, 400000, true},  {86, 400000, true},   {87, 400000, true},
    {88, 400000, true},   {89, 400000, true},   {90, 100, false},    {91, 100, true},      {92, 10, true},
    {93, 800000, true},   {94, 800000, true},   {95, 800000, true},  {96, 800000, true},   {97, 800000, true},
    {98, 800000, true},   {99, 10, true},       {100, 10, false},    {101, 10, false},     {102, 10, true},
    {103, 200000, true},  {104, 200000, true},  {105, 200000, true}, {106, 200000, true},  {107, 200000, true},
    {108, 200000, true},  {109, 400000, true},  {110, 400000, true}, {111, 400000, true},  {112, 400000, true},
    {113, 400000, true},  {114, 400000, true},  {115, 800000, true}, {116, 800000, true},  {117, 800000, true},
    {118, 800000, true},  {119, 800000, true},  {120, 800000, true}, {121, 1600000, true}, {122, 1600000, true},
    {123, 1600000, true}, {124, 1600000, true},
};

// nl80211 numbers (include/uapi/linux/nl80211.h; stable ABI).
enum : uint16_t {
  kCmdGetInterface = 5,
  kCmdGetStation = 17,
  kAttrIfindex = 3,
  kAttrMac = 6,
  kAttrStaInfo = 21,
  kAttrWiphyFreq = 38,
  kAttrSsid = 52,
  kAttrTxPowerLevel = 98,
  kAttrChannelWidth = 159,
  kAttrMloLinks = 312,
  kStaInactiveTime = 1,
  kStaSignal = 7,
  kStaTxBitrate = 8,
  kStaTxRetries = 11,
  kStaTxFailed = 12,
  kStaSignalAvg = 13,
  kStaRxBitrate = 14,
  kStaConnectedTime = 16,
  kStaBeaconSignalAvg = 30,
  kRateBitrate = 1,
  kRateMcs = 2,
  kRate40 = 3,
  kRateShortGi = 4,
  kRateBitrate32 = 5,
  kRateVhtMcs = 6,
  kRateVhtNss = 7,
  kRate80 = 8,
  kRate80p80 = 9,
  kRate160 = 10,
  kRateHeMcs = 13,
  kRateHeNss = 14,
  kRate320 = 18,
  kRateEhtMcs = 19,
  kRateEhtNss = 20,
  kRateUhrMcs = 30,
};

uint32_t u32(const NlAttributes& a, uint16_t type, uint32_t fallback = 0) {
  auto it = a.find(type);
  if (it == a.end() || it->second.size() < 4) return fallback;
  uint32_t v = 0;
  std::memcpy(&v, it->second.data(), 4);  // netlink attributes are in host order
  return v;
}
int u8(const NlAttributes& a, uint16_t type, int fallback = -1) {
  auto it = a.find(type);
  return it == a.end() || it->second.empty() ? fallback : it->second[0];
}
double dbm8(const NlAttributes& a, uint16_t type) {
  auto it = a.find(type);
  return it == a.end() || it->second.empty() ? kNaN : static_cast<double>(static_cast<int8_t>(it->second[0]));
}
bool flag(const NlAttributes& a, uint16_t type) { return a.count(type) != 0; }

int widthFromEnum(uint32_t w) {
  switch (w) {
    case 0:
    case 1:
      return 20;
    case 2:
      return 40;
    case 3:
      return 80;
    case 4:
    case 5:
      return 160;
    case 6:
      return 5;
    case 7:
      return 10;
    case 13:
      return 320;
    default:
      return 0;
  }
}

void putAttr(std::vector<uint8_t>& msg, uint16_t type, const void* data, size_t len) {
  const auto attrLen = static_cast<uint16_t>(NLA_HDRLEN + len);
  const size_t at = msg.size();
  msg.resize(at + NLA_ALIGN(attrLen), 0);
  std::memcpy(msg.data() + at, &attrLen, 2);
  std::memcpy(msg.data() + at + 2, &type, 2);
  std::memcpy(msg.data() + at + NLA_HDRLEN, data, len);
}

}  // namespace

// --- Interfaces ------------------------------------------------------------

std::vector<NetInterface> readNetInterfaces(const SysFs& fs, bool includeVirtual) {
  std::vector<NetInterface> physical, virt;
  for (const std::string& name : fs.list("/sys/class/net")) {
    const std::string n = "/sys/class/net/" + name;
    const int type = static_cast<int>(fs.readInt(n + "/type").value_or(1));
    if (name == "lo" || type == 772) continue;  // loopback
    NetInterface i;
    i.name = name;
    i.physical = fs.exists(n + "/device");
    if (!i.physical && !includeVirtual) continue;
    i.mac = readTrim(fs, n + "/address");
    i.state = readTrim(fs, n + "/operstate");
    i.ifindex = static_cast<int>(fs.readInt(n + "/ifindex").value_or(0));
    i.mtu = static_cast<int>(fs.readInt(n + "/mtu").value_or(0));
    i.wireless = fs.exists(n + "/wireless") || fs.exists(n + "/phy80211");
    // Reading speed on a down link fails with EINVAL; -1 also means unknown.
    if (auto s = fs.readInt(n + "/speed"); s && *s > 0) i.speedMbps = static_cast<int>(*s);
    const std::string devtype = ueventValue(fs.readText(n + "/uevent").value_or(""), "DEVTYPE");
    if (i.wireless) {
      i.kind = "wifi";
      i.phy = fs.linkName(n + "/phy80211");
    } else if (devtype == "wwan" || type == 519) {
      i.kind = "wwan";
    } else if (!i.physical) {
      if (fs.exists(n + "/bridge"))
        i.kind = "bridge";
      else if (fs.exists(n + "/bonding"))
        i.kind = "bond";
      else if (fs.exists(n + "/tun_flags"))
        i.kind = "tun";
      else if (devtype == "wireguard")
        i.kind = "wireguard";
      else if (devtype == "vlan")
        i.kind = "vlan";
      else if (type == 512)
        i.kind = "ppp";
      else if (startsWith(name, "veth"))
        i.kind = "veth";
      else
        i.kind = "virtual";
    }

    if (i.physical) {
      const std::string dev = fs.linkTarget(n + "/device");
      i.driver = fs.linkName(n + "/device/driver");
      const std::string bus = fs.linkName(n + "/device/subsystem");
      if (bus == "pci") {
        i.bus = "PCI";
        if (readPciAddress(fs, dev, i.pci)) {
          i.linkNow = readPcieLink(fs, dev, false);
          i.linkMax = readPcieLink(fs, dev, true);
        }
      } else if (bus == "usb") {
        i.bus = "USB";
        const std::string usb = ancestorWith(fs, dev, "idVendor");
        if (!usb.empty()) {
          i.usbVendor = hexId(readTrim(fs, usb + "/idVendor"));
          i.usbProduct = hexId(readTrim(fs, usb + "/idProduct"));
          i.usbManufacturer = readTrim(fs, usb + "/manufacturer");
          i.usbProductName = readTrim(fs, usb + "/product");
          i.usbSpeedMbps = static_cast<int>(std::lround(parseDouble(readTrim(fs, usb + "/speed"))));
        }
      } else if (bus == "sdio") {
        i.bus = "SDIO";
      } else {
        i.bus = bus;
      }
    }
    (i.physical ? physical : virt).push_back(std::move(i));
  }
  physical.insert(physical.end(), std::make_move_iterator(virt.begin()), std::make_move_iterator(virt.end()));
  return physical;
}

bool sameInterfaces(const std::vector<NetInterface>& a, const std::vector<NetInterface>& b) {
  const auto facts = [](const NetInterface& i) {
    return std::tie(i.name, i.mac, i.kind, i.physical, i.wireless, i.driver, i.ifindex, i.bus, i.pci.slot, i.usbVendor,
                    i.usbProduct, i.usbManufacturer, i.usbProductName, i.usbSpeedMbps, i.phy);
  };
  return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                    [&facts](const NetInterface& x, const NetInterface& y) { return facts(x) == facts(y); });
}

NetLinkState readLinkState(const SysFs& fs, const std::string& name) {
  const std::string n = "/sys/class/net/" + name;
  NetLinkState s;
  s.operstate = readTrim(fs, n + "/operstate");
  s.carrier = fs.readInt(n + "/carrier").value_or(0) == 1;
  if (auto v = fs.readInt(n + "/speed"); v && *v > 0 && *v < 10000000) s.speedMbps = static_cast<int>(*v);
  s.duplex = readTrim(fs, n + "/duplex");
  if (s.duplex == "unknown") s.duplex.clear();
  s.mtu = static_cast<int>(fs.readInt(n + "/mtu").value_or(0));
  s.carrierChanges = readU64(fs, n + "/carrier_changes");
  return s;
}

std::vector<std::string> activeTunnels(const SysFs& fs) {
  std::vector<std::string> out;
  for (const std::string& name : fs.list("/sys/class/net")) {
    const std::string n = "/sys/class/net/" + name;
    const bool tunnel = fs.exists(n + "/tun_flags") || fs.readInt(n + "/type").value_or(0) == 512 ||
                        ueventValue(fs.readText(n + "/uevent").value_or(""), "DEVTYPE") == "wireguard";
    const auto flags = static_cast<uint64_t>(fs.readInt(n + "/flags").value_or(0));
    if (tunnel && (flags & 1U) != 0) out.push_back(name);  // IFF_UP
  }
  return out;
}

std::optional<NetCounters> readNetCounters(const SysFs& fs, const std::string& name) {
  const std::string st = "/sys/class/net/" + name + "/statistics/";
  if (!fs.exists(st + "rx_bytes")) return std::nullopt;
  NetCounters c;
  c.rxBytes = readU64(fs, st + "rx_bytes");
  c.txBytes = readU64(fs, st + "tx_bytes");
  c.rxPackets = readU64(fs, st + "rx_packets");
  c.txPackets = readU64(fs, st + "tx_packets");
  c.rxErrors = readU64(fs, st + "rx_errors");
  c.txErrors = readU64(fs, st + "tx_errors");
  c.rxDropped = readU64(fs, st + "rx_dropped");
  c.txDropped = readU64(fs, st + "tx_dropped");
  return c;
}

NetRates NetRateMeter::update(const NetCounters& c, double now) {
  NetRates r;
  if (prev_ && now > prevTime_) {
    const double dt = now - prevTime_;
    if (c.rxBytes >= prev_->rxBytes) r.rxBps = static_cast<double>(c.rxBytes - prev_->rxBytes) / dt;
    if (c.txBytes >= prev_->txBytes) r.txBps = static_cast<double>(c.txBytes - prev_->txBytes) / dt;
  }
  prev_ = c;
  prevTime_ = now;
  return r;
}

// --- Addresses, routes, DNS --------------------------------------------------

int prefixLength(const std::vector<uint8_t>& mask) {
  int bits = 0;
  bool ended = false;
  for (uint8_t b : mask) {
    for (int i = 7; i >= 0; i--) {
      const bool set = ((static_cast<unsigned>(b) >> static_cast<unsigned>(i)) & 1U) != 0;
      if (set && ended) return -1;
      if (set)
        bits++;
      else
        ended = true;
    }
  }
  return bits;
}

std::string addressScope(const std::vector<uint8_t>& a) {
  if (a.size() == 4) {
    if (a[0] == 127) return "loopback";
    if (a[0] == 169 && a[1] == 254) return "link";
    if (a[0] == 10 || (a[0] == 172 && (a[1] & 0xf0U) == 16) || (a[0] == 192 && a[1] == 168) ||
        (a[0] == 100 && (a[1] & 0xc0U) == 64))
      return "private";
    return "global";
  }
  if (a.size() == 16) {
    if (std::all_of(a.begin(), a.begin() + 15, [](uint8_t b) { return b == 0; }) && a[15] == 1) return "loopback";
    if (a[0] == 0xfe && (a[1] & 0xc0U) == 0x80) return "link";
    if ((a[0] & 0xfeU) == 0xfc) return "private";
    return "global";
  }
  return {};
}

std::map<std::string, std::vector<NetAddress>> readAddresses() {
  std::map<std::string, std::vector<NetAddress>> out;
  ifaddrs* list = nullptr;
  if (::getifaddrs(&list) != 0) return out;
  for (ifaddrs* i = list; i; i = i->ifa_next) {
    if (!i->ifa_addr || !i->ifa_name) continue;
    const int family = i->ifa_addr->sa_family;
    if (family != AF_INET && family != AF_INET6) continue;
    NetAddress a;
    a.v6 = family == AF_INET6;
    const void* raw = nullptr;
    const void* mask = nullptr;
    size_t len = 0;
    if (a.v6) {
      raw = &reinterpret_cast<const sockaddr_in6*>(i->ifa_addr)->sin6_addr;
      if (i->ifa_netmask) mask = &reinterpret_cast<const sockaddr_in6*>(i->ifa_netmask)->sin6_addr;
      len = 16;
    } else {
      raw = &reinterpret_cast<const sockaddr_in*>(i->ifa_addr)->sin_addr;
      if (i->ifa_netmask) mask = &reinterpret_cast<const sockaddr_in*>(i->ifa_netmask)->sin_addr;
      len = 4;
    }
    a.address = formatAddress(a.v6, raw);
    const auto* bytes = static_cast<const uint8_t*>(raw);
    a.scope = addressScope(std::vector<uint8_t>(bytes, bytes + len));
    if (mask) {
      const auto* m = static_cast<const uint8_t*>(mask);
      a.prefix = std::max(0, prefixLength(std::vector<uint8_t>(m, m + len)));
    }
    if (!a.address.empty()) out[i->ifa_name].push_back(std::move(a));
  }
  ::freeifaddrs(list);
  return out;
}

std::vector<Route> parseDefaultRoutes4(const std::string& text) {
  std::vector<Route> out;
  bool header = true;
  for (const std::string& line : splitLines(text)) {
    if (header) {
      header = false;
      continue;
    }
    std::istringstream in(line);
    std::string iface, dest, gw, flags, refcnt, use, metric, mask;
    if (!(in >> iface >> dest >> gw >> flags >> refcnt >> use >> metric >> mask)) continue;
    const unsigned long f = std::strtoul(flags.c_str(), nullptr, 16);
    // Up, and not a reject route ("unreachable default", which some VPNs leave as a safety net).
    if ((f & 0x1U) == 0 || (f & 0x200U) != 0) continue;
    if (std::strtoul(dest.c_str(), nullptr, 16) != 0 || std::strtoul(mask.c_str(), nullptr, 16) != 0) continue;
    Route r;
    r.iface = iface;
    // The kernel prints the address as a host-order number: its bytes in
    // memory are the address in network order.
    const auto g = static_cast<uint32_t>(std::strtoul(gw.c_str(), nullptr, 16));
    if (g != 0) r.gateway = formatAddress(false, &g);
    r.metric = static_cast<int>(std::strtol(metric.c_str(), nullptr, 10));
    out.push_back(std::move(r));
  }
  std::stable_sort(out.begin(), out.end(), [](const Route& a, const Route& b) { return a.metric < b.metric; });
  return out;
}

std::vector<Route> parseDefaultRoutes6(const std::string& text) {
  std::vector<Route> out;
  for (const std::string& line : splitLines(text)) {
    std::istringstream in(line);
    std::string dest, destLen, src, srcLen, next, metric, refcnt, use, flags, iface;
    if (!(in >> dest >> destLen >> src >> srcLen >> next >> metric >> refcnt >> use >> flags >> iface)) continue;
    const unsigned long f = std::strtoul(flags.c_str(), nullptr, 16);
    // Up, not a reject route (the kernel keeps "unreachable" defaults on lo).
    if ((f & 0x1U) == 0 || (f & 0x200U) != 0 || iface == "lo") continue;
    if (destLen != "00" || dest.find_first_not_of('0') != std::string::npos) continue;
    Route r;
    r.v6 = true;
    r.iface = iface;
    const std::vector<uint8_t> hop = hexBytes(next);
    if (hop.size() == 16 && std::any_of(hop.begin(), hop.end(), [](uint8_t b) { return b != 0; }))
      r.gateway = formatAddress(true, hop.data());
    r.metric = static_cast<int>(std::strtoul(metric.c_str(), nullptr, 16));
    out.push_back(std::move(r));
  }
  std::stable_sort(out.begin(), out.end(), [](const Route& a, const Route& b) { return a.metric < b.metric; });
  return out;
}

std::vector<Route> readDefaultRoutes(const SysFs& fs) {
  std::vector<Route> out = parseDefaultRoutes4(fs.readText("/proc/net/route").value_or(""));
  for (Route& r : parseDefaultRoutes6(fs.readText("/proc/net/ipv6_route", size_t{1024} * 1024).value_or("")))
    out.push_back(std::move(r));
  return out;
}

std::vector<std::string> parseResolvConf(const std::string& text) {
  std::vector<std::string> out;
  for (const std::string& line : splitLines(text)) {
    std::istringstream in(line);
    std::string key, value;
    if (!(in >> key >> value) || key != "nameserver") continue;
    if (std::find(out.begin(), out.end(), value) == out.end()) out.push_back(value);
  }
  return out;
}

std::vector<std::string> readDnsServers(const SysFs& fs) {
  std::vector<std::string> servers = parseResolvConf(fs.readText("/etc/resolv.conf").value_or(""));
  const bool stub = !servers.empty() && std::all_of(servers.begin(), servers.end(), [](const std::string& s) {
    return s == "127.0.0.53" || s == "127.0.0.54";
  });
  if (stub) {
    std::vector<std::string> upstream = parseResolvConf(fs.readText("/run/systemd/resolve/resolv.conf").value_or(""));
    if (!upstream.empty()) return upstream;
  }
  return servers;
}

// --- ethtool -------------------------------------------------------------------

std::optional<DriverInfo> readDriverInfo(const std::string& ifname) {
  IoctlSocket sock;
  ethtool_drvinfo info{};
  info.cmd = ETHTOOL_GDRVINFO;
  if (!sock.ethtool(ifname, &info)) return std::nullopt;
  const auto str = [](const char* s, size_t n) { return trim(std::string(s, strnlen(s, n))); };
  DriverInfo d;
  d.driver = str(info.driver, sizeof info.driver);
  d.version = str(info.version, sizeof info.version);
  d.firmware = str(info.fw_version, sizeof info.fw_version);
  d.busInfo = str(info.bus_info, sizeof info.bus_info);
  if (d.firmware == "N/A") d.firmware.clear();
  if (d.busInfo == "N/A") d.busInfo.clear();
  return d;
}

std::vector<int> linkModeSpeeds(const std::vector<uint32_t>& words) {
  std::vector<int> out;
  for (const auto& m : kLinkModes) {
    const auto word = static_cast<size_t>(m.bit / 32);
    if (!m.full || word >= words.size() || ((words[word] >> static_cast<unsigned>(m.bit % 32)) & 1U) == 0) continue;
    out.push_back(m.mbps);
  }
  // Half-duplex-only speeds (old 10/100 hubs) count too.
  for (const auto& m : kLinkModes) {
    const auto word = static_cast<size_t>(m.bit / 32);
    if (m.full || word >= words.size() || ((words[word] >> static_cast<unsigned>(m.bit % 32)) & 1U) == 0) continue;
    out.push_back(m.mbps);
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

std::optional<LinkModes> readLinkModes(const std::string& ifname) {
  IoctlSocket sock;
  // The header, then three bitmaps of up to 127 words (the most the field
  // allows). Kept as plain words: the struct ends in a flexible array.
  constexpr size_t kHeaderWords = sizeof(ethtool_link_settings) / 4;
  std::array<uint32_t, kHeaderWords + size_t{3} * 127> buf{};
  ethtool_link_settings s{};
  s.cmd = ETHTOOL_GLINKSETTINGS;
  std::memcpy(buf.data(), &s, sizeof s);
  // Handshake: asked with 0 words, the kernel answers with minus the count it uses.
  if (!sock.ethtool(ifname, buf.data())) return std::nullopt;
  std::memcpy(&s, buf.data(), sizeof s);
  if (s.link_mode_masks_nwords >= 0) return std::nullopt;
  const int n = -s.link_mode_masks_nwords;
  buf.fill(0);
  s = {};
  s.cmd = ETHTOOL_GLINKSETTINGS;
  s.link_mode_masks_nwords = static_cast<int8_t>(n);
  std::memcpy(buf.data(), &s, sizeof s);
  if (!sock.ethtool(ifname, buf.data())) return std::nullopt;
  std::memcpy(&s, buf.data(), sizeof s);
  if (s.link_mode_masks_nwords != n) return std::nullopt;
  const auto words = [&](int which) {
    const auto from = buf.begin() + static_cast<ptrdiff_t>(kHeaderWords) + static_cast<ptrdiff_t>(which) * n;
    return std::vector<uint32_t>(from, from + n);
  };
  LinkModes m;
  m.supported = linkModeSpeeds(words(0));
  m.advertised = linkModeSpeeds(words(1));
  m.partner = linkModeSpeeds(words(2));
  m.autoneg = s.autoneg == AUTONEG_ENABLE;
  m.port = s.port == PORT_OTHER || s.port == PORT_NONE ? -1 : s.port;
  return m;
}

// --- Wi-Fi -------------------------------------------------------------------

int wifiChannel(int f) {
  if (f == 2484) return 14;
  if (f > 2400 && f < 2484) return (f - 2407) / 5;
  if (f >= 4910 && f <= 4980) return (f - 4000) / 5;
  if (f == 5935) return 2;
  if (f > 5000 && f < 5950) return (f - 5000) / 5;
  if (f > 5950 && f <= 7125) return (f - 5950) / 5;
  if (f >= 58320 && f <= 70200) return (f - 56160) / 2160;
  return 0;
}

std::string wifiBand(int f) {
  if (f > 2400 && f < 2500) return "2.4 GHz";
  if (f >= 4900 && f < 5925) return "5 GHz";
  if (f >= 5925 && f <= 7125) return "6 GHz";
  if (f >= 57000 && f <= 71000) return "60 GHz";
  return {};
}

int signalQuality(double dbm) {
  if (!std::isfinite(dbm)) return 0;
  return static_cast<int>(std::lround(std::clamp((dbm + 90.0) / 60.0, 0.0, 1.0) * 100.0));
}

NlAttributes parseNlAttributes(const uint8_t* data, size_t len) {
  NlAttributes out;
  size_t at = 0;
  while (at + NLA_HDRLEN <= len) {
    uint16_t alen = 0, type = 0;
    std::memcpy(&alen, data + at, 2);
    std::memcpy(&type, data + at + 2, 2);
    if (alen < NLA_HDRLEN || at + alen > len) break;
    out[static_cast<uint16_t>(type & NLA_TYPE_MASK)].assign(data + at + NLA_HDRLEN, data + at + alen);
    at += NLA_ALIGN(alen);
  }
  return out;
}

WifiRate parseRateInfo(const NlAttributes& a) {
  WifiRate r;
  if (const uint32_t b32 = u32(a, kRateBitrate32); b32 > 0) {
    r.mbps = b32 / 10.0;
  } else if (auto it = a.find(kRateBitrate); it != a.end() && it->second.size() >= 2) {
    uint16_t b = 0;
    std::memcpy(&b, it->second.data(), 2);
    if (b > 0) r.mbps = b / 10.0;
  }
  if (u8(a, kRateUhrMcs) >= 0) {
    r.generation = 8;
    r.mcs = u8(a, kRateUhrMcs);
    r.nss = u8(a, kRateEhtNss, 0);  // it has no number of its own
  } else if (u8(a, kRateEhtMcs) >= 0) {
    r.generation = 7;
    r.mcs = u8(a, kRateEhtMcs);
    r.nss = u8(a, kRateEhtNss, 0);
  } else if (u8(a, kRateHeMcs) >= 0) {
    r.generation = 6;
    r.mcs = u8(a, kRateHeMcs);
    r.nss = u8(a, kRateHeNss, 0);
  } else if (u8(a, kRateVhtMcs) >= 0) {
    r.generation = 5;
    r.mcs = u8(a, kRateVhtMcs);
    r.nss = u8(a, kRateVhtNss, 0);
  } else if (u8(a, kRateMcs) >= 0) {
    r.generation = 4;
    r.mcs = u8(a, kRateMcs) % 8;
    r.nss = u8(a, kRateMcs) / 8 + 1;
  }
  if (flag(a, kRate320))
    r.widthMHz = 320;
  else if (flag(a, kRate160) || flag(a, kRate80p80))
    r.widthMHz = 160;
  else if (flag(a, kRate80))
    r.widthMHz = 80;
  else if (flag(a, kRate40))
    r.widthMHz = 40;
  r.shortGi = flag(a, kRateShortGi);
  return r;
}

void applyInterfaceAttributes(WifiLink& link, const NlAttributes& a) {
  if (auto it = a.find(kAttrSsid); it != a.end() && !it->second.empty()) {
    link.ssid.assign(it->second.begin(), it->second.end());
    link.connected = true;
  }
  const auto radio = [&link](const NlAttributes& r) {
    WifiChannelUse c;
    c.freqMHz = static_cast<int>(u32(r, kAttrWiphyFreq));
    if (r.count(kAttrChannelWidth)) c.widthMHz = widthFromEnum(u32(r, kAttrChannelWidth));
    if (c.freqMHz > 0) link.channels.push_back(c);
    if (r.count(kAttrTxPowerLevel) == 0) return;
    const double dbm = static_cast<int32_t>(u32(r, kAttrTxPowerLevel)) / 100.0;  // mBm
    link.txPowerDbm = std::isfinite(link.txPowerDbm) ? std::max(link.txPowerDbm, dbm) : dbm;
  };
  // A connection over several links has its channels in there, and none of
  // its own: also when only one is in use.
  if (const auto it = a.find(kAttrMloLinks); it != a.end()) {
    for (const auto& [number, l] : parseNlAttributes(it->second.data(), it->second.size()))
      radio(parseNlAttributes(l.data(), l.size()));
    std::sort(link.channels.begin(), link.channels.end(),
              [](const WifiChannelUse& x, const WifiChannelUse& y) { return x.freqMHz < y.freqMHz; });
  } else {
    radio(a);
  }
}

void applyStationInfo(WifiLink& link, const NlAttributes& s) {
  link.connected = true;
  link.signalDbm = dbm8(s, kStaSignal);
  link.signalAvgDbm = dbm8(s, kStaSignalAvg);
  link.beaconSignalDbm = dbm8(s, kStaBeaconSignalAvg);
  link.connectedSeconds = u32(s, kStaConnectedTime);
  link.inactiveMs = u32(s, kStaInactiveTime);
  link.txRetries = u32(s, kStaTxRetries);
  link.txFailed = u32(s, kStaTxFailed);
  if (auto it = s.find(kStaTxBitrate); it != s.end())
    link.tx = parseRateInfo(parseNlAttributes(it->second.data(), it->second.size()));
  if (auto it = s.find(kStaRxBitrate); it != s.end())
    link.rx = parseRateInfo(parseNlAttributes(it->second.data(), it->second.size()));
}

std::optional<double> parseProcWireless(const std::string& text, const std::string& iface) {
  for (const std::string& line : splitLines(text)) {
    const auto colon = line.find(':');
    if (colon == std::string::npos || trim(line.substr(0, colon)) != iface) continue;
    std::istringstream in(line.substr(colon + 1));
    std::string status, quality, level;
    if (!(in >> status >> quality >> level)) return std::nullopt;
    const char* end = nullptr;
    double v = parseDouble(level.c_str(), &end);
    if (end == level.c_str()) return std::nullopt;
    if (v > 0) v -= 256;  // some drivers print the unsigned byte
    return v;
  }
  return std::nullopt;
}

Nl80211::Nl80211() {
  fd_ = ::socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, NETLINK_GENERIC);
  if (fd_ < 0) return;
  timeval tv{0, 300000};  // never let a stuck reply stall the sampler
  ::setsockopt(fd_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  sockaddr_nl local{};
  local.nl_family = AF_NETLINK;
  if (::bind(fd_, reinterpret_cast<sockaddr*>(&local), sizeof local) != 0) {
    ::close(fd_);
    fd_ = -1;
    return;
  }
  // Ask the generic netlink controller for nl80211's family id.
  const uint16_t saved = family_;
  family_ = GENL_ID_CTRL;
  uint16_t id = 0;
  request(CTRL_CMD_GETFAMILY, -1, false, [&](const NlAttributes& a) {
    auto it = a.find(CTRL_ATTR_FAMILY_ID);
    if (it != a.end() && it->second.size() >= 2) std::memcpy(&id, it->second.data(), 2);
  });
  family_ = id ? id : saved;
}

Nl80211::~Nl80211() {
  if (fd_ >= 0) ::close(fd_);
}

bool Nl80211::request(uint8_t cmd, int ifindex, bool dump, const std::function<void(const NlAttributes&)>& onMessage) {
  if (fd_ < 0 || family_ == 0) return false;
  std::vector<uint8_t> msg(NLMSG_HDRLEN + GENL_HDRLEN, 0);
  if (ifindex >= 0) {
    const auto idx = static_cast<uint32_t>(ifindex);
    putAttr(msg, kAttrIfindex, &idx, 4);
  } else {
    static const char kName[] = "nl80211";
    putAttr(msg, CTRL_ATTR_FAMILY_NAME, kName, sizeof kName);
  }
  nlmsghdr h{};
  h.nlmsg_len = static_cast<uint32_t>(msg.size());
  h.nlmsg_type = family_;
  h.nlmsg_flags = static_cast<uint16_t>(NLM_F_REQUEST | (dump ? NLM_F_DUMP : 0));
  h.nlmsg_seq = ++seq_;
  std::memcpy(msg.data(), &h, sizeof h);
  genlmsghdr g{};
  g.cmd = cmd;
  g.version = 1;
  std::memcpy(msg.data() + NLMSG_HDRLEN, &g, sizeof g);
  sockaddr_nl kernel{};
  kernel.nl_family = AF_NETLINK;
  if (::sendto(fd_, msg.data(), msg.size(), 0, reinterpret_cast<sockaddr*>(&kernel), sizeof kernel) < 0) return false;

  std::vector<uint8_t> buf(size_t{32} * 1024);
  for (int round = 0; round < 64; round++) {
    const ssize_t got = ::recv(fd_, buf.data(), buf.size(), 0);
    if (got <= 0) return false;
    auto left = static_cast<size_t>(got);
    size_t at = 0;
    while (left >= NLMSG_HDRLEN) {
      nlmsghdr r{};
      std::memcpy(&r, buf.data() + at, sizeof r);
      if (r.nlmsg_len < NLMSG_HDRLEN || r.nlmsg_len > left) break;
      if (r.nlmsg_seq == seq_) {
        if (r.nlmsg_type == NLMSG_DONE) return true;
        if (r.nlmsg_type == NLMSG_ERROR) {
          int err = 0;
          if (r.nlmsg_len >= NLMSG_HDRLEN + sizeof(int)) std::memcpy(&err, buf.data() + at + NLMSG_HDRLEN, sizeof err);
          return err == 0;
        }
        const size_t payload = NLMSG_HDRLEN + GENL_HDRLEN;
        if (r.nlmsg_len >= payload) onMessage(parseNlAttributes(buf.data() + at + payload, r.nlmsg_len - payload));
        if (!dump) return true;
      }
      const size_t step = NLMSG_ALIGN(r.nlmsg_len);
      if (step >= left) break;
      at += step;
      left -= step;
    }
  }
  return false;
}

std::optional<WifiLink> Nl80211::query(int ifindex) {
  if (!available() || ifindex <= 0) return std::nullopt;
  WifiLink link;
  bool any = false;
  request(kCmdGetInterface, ifindex, false, [&](const NlAttributes& a) {
    applyInterfaceAttributes(link, a);
    any = true;
  });
  if (!any) return std::nullopt;
  bool station = false;
  request(kCmdGetStation, ifindex, true, [&](const NlAttributes& a) {
    if (station) return;  // in station mode there is one: the access point
    auto it = a.find(kAttrStaInfo);
    if (it == a.end()) return;
    applyStationInfo(link, parseNlAttributes(it->second.data(), it->second.size()));
    if (auto mac = a.find(kAttrMac); mac != a.end() && mac->second.size() == 6) {
      char text[18];
      std::snprintf(text, sizeof text, "%02x:%02x:%02x:%02x:%02x:%02x", mac->second[0], mac->second[1], mac->second[2],
                    mac->second[3], mac->second[4], mac->second[5]);
      link.bssid = text;
    }
    station = true;
  });
  if (!station && link.ssid.empty()) link.connected = false;
  return link;
}

}  // namespace lhw
