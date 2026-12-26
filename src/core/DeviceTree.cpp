#include "DeviceTree.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <tuple>

namespace lhw {

namespace {

// sysfs prints many ids as bare hex ("e0", "145f", "0000000000007fc0").
uint64_t parseHex(const std::string& text, bool* ok = nullptr) {
  const std::string t = trim(text);
  char* end = nullptr;
  const uint64_t v = std::strtoull(t.c_str(), &end, 16);
  if (ok) *ok = !t.empty() && end != t.c_str() && *end == '\0';
  return v;
}

uint64_t readHex(const SysFs& fs, const std::string& path, bool* ok = nullptr) {
  auto t = fs.readText(path);
  if (!t) {
    if (ok) *ok = false;
    return 0;
  }
  return parseHex(*t, ok);
}

int readDecimal(const SysFs& fs, const std::string& path, int fallback) {
  auto v = fs.readInt(path);
  return v ? static_cast<int>(*v) : fallback;
}

// Leading decimal digits ("500mA" -> 500); 0 when there are none.
int toInt(const std::string& text) {
  const long v = std::strtol(text.c_str(), nullptr, 10);
  return v > 0 && v < 1000000000 ? static_cast<int>(v) : 0;
}

std::string baseName(const std::string& path) {
  const auto slash = path.rfind('/');
  return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string parentDirName(const std::string& path) {
  const auto slash = path.rfind('/');
  return slash == std::string::npos || slash == 0 ? std::string() : baseName(path.substr(0, slash));
}

// Depth-first over a parent -> children map, roots in the given order.
template <typename T>
std::vector<T> treeOrder(std::vector<T> items, const std::function<bool(const T&, const T&)>& before) {
  std::map<std::string, std::vector<size_t>> children;
  std::set<std::string> ids;
  for (const T& it : items) ids.insert(it.key());
  std::vector<size_t> roots;
  for (size_t i = 0; i < items.size(); i++) {
    if (items[i].parentKey().empty() || ids.count(items[i].parentKey()) == 0)
      roots.push_back(i);
    else
      children[items[i].parentKey()].push_back(i);
  }
  auto sortIdx = [&](std::vector<size_t>& v) {
    std::sort(v.begin(), v.end(), [&](size_t a, size_t b) { return before(items[a], items[b]); });
  };
  sortIdx(roots);
  for (auto& kv : children) sortIdx(kv.second);
  std::vector<T> out;
  out.reserve(items.size());
  std::function<void(size_t, int)> visit = [&](size_t i, int depth) {
    items[i].setDepth(depth);
    out.push_back(items[i]);
    auto it = children.find(items[i].key());
    if (it == children.end()) return;
    for (size_t c : it->second) visit(c, depth + 1);
  };
  for (size_t r : roots) visit(r, 0);
  return out;
}

struct PciNode {
  PciDevice d;
  const std::string& key() const { return d.addr.slot; }
  const std::string& parentKey() const { return d.parent; }
  void setDepth(int depth) { d.depth = depth; }
};

struct UsbNode {
  UsbDevice d;
  const std::string& key() const { return d.id; }
  const std::string& parentKey() const { return d.parent; }
  void setDepth(int depth) { d.depth = depth; }
};

std::string bcdVersion(uint64_t bcd) {
  const auto major = static_cast<unsigned>((bcd >> 8U) & 0xffU);
  const auto minor = static_cast<unsigned>(bcd & 0xffU);
  char buf[16];
  std::snprintf(buf, sizeof buf, "%x.%02x", major, minor);
  return buf;
}

}  // namespace

// --- PCI -------------------------------------------------------------------

std::vector<PciBar> parsePciResources(const std::string& text) {
  constexpr uint64_t kIo = 0x100, kPrefetch = 0x2000;
  std::vector<PciBar> bars;
  int index = 0;
  for (const std::string& line : splitLines(text)) {
    if (index >= 6) break;
    const int bar = index++;
    char* p = nullptr;
    const uint64_t start = std::strtoull(line.c_str(), &p, 16);
    const uint64_t end = std::strtoull(p, &p, 16);
    const uint64_t flags = std::strtoull(p, &p, 16);
    if (end == 0 || end < start) continue;
    PciBar b;
    b.index = bar;
    b.size = end - start + 1;
    b.io = (flags & kIo) != 0;
    b.prefetchable = (flags & kPrefetch) != 0;
    bars.push_back(b);
  }
  return bars;
}

uint64_t resizableBarMax(uint64_t bitmap) {
  if (bitmap == 0) return 0;
  unsigned top = 63;
  while (top > 0 && (bitmap & (uint64_t{1} << top)) == 0) top--;
  if (top > 43) return 0;  // beyond 2^43 MB: not a real size
  return (uint64_t{1} << top) * 1024U * 1024U;
}

std::vector<PciDevice> readPciDevices(const SysFs& fs, const IdDatabase& pciIds) {
  const std::string base = "/sys/bus/pci/devices/";
  std::vector<PciNode> nodes;
  for (const std::string& slot : fs.list(base)) {
    const std::string path = base + slot;
    PciDevice d;
    if (!readPciAddress(fs, path, d.addr)) continue;
    d.addr.slot = slot;
    d.classCode = static_cast<uint32_t>(fs.readInt(path + "/class").value_or(0));
    d.revision = readDecimal(fs, path + "/revision", -1);
    d.parent = parentDirName(fs.linkTarget(path));
    d.linkNow = readPcieLink(fs, path, false);
    d.linkMax = readPcieLink(fs, path, true);
    d.powerState = trim(fs.readText(path + "/power_state").value_or(""));
    const std::string group = fs.linkName(path + "/iommu_group");
    if (!group.empty()) d.iommuGroup = toInt(group);
    d.numaNode = readDecimal(fs, path + "/numa_node", -1);
    d.irq = readDecimal(fs, path + "/irq", 0);
    d.bootVga = fs.readInt(path + "/boot_vga").value_or(0) == 1;
    static const std::pair<const char*, const char*> kAspm[] = {
        {"l0s_aspm", "L0s"}, {"l1_aspm", "L1"}, {"l1_1_aspm", "L1.1"}, {"l1_2_aspm", "L1.2"}};
    for (const auto& [file, name] : kAspm) {
      if (fs.readInt(path + "/link/" + file).value_or(0) == 1) d.aspm.emplace_back(name);
    }
    d.bars = parsePciResources(fs.readText(path + "/resource").value_or(""));
    for (PciBar& b : d.bars) {
      bool ok = false;
      const uint64_t bitmap = readHex(fs, path + "/resource" + std::to_string(b.index) + "_resize", &ok);
      if (ok) b.maxResizable = resizableBarMax(bitmap);
    }
    d.vendorName = pciIds.vendor(d.addr.vendor);
    d.deviceName = pciIds.device(d.addr.vendor, d.addr.device);
    if (d.addr.subVendor != 0)
      d.subsystemName = pciIds.subsystem(d.addr.vendor, d.addr.device, d.addr.subVendor, d.addr.subDevice);
    nodes.push_back({std::move(d)});
  }
  // A parent that is a host bridge directory ("pci0000:00") is not a device.
  std::set<std::string> slots;
  for (const PciNode& n : nodes) slots.insert(n.d.addr.slot);
  for (PciNode& n : nodes) {
    if (slots.count(n.d.parent) == 0) n.d.parent.clear();
  }
  auto ordered = treeOrder<PciNode>(
      std::move(nodes), [](const PciNode& a, const PciNode& b) { return naturalLess(a.d.addr.slot, b.d.addr.slot); });
  std::vector<PciDevice> out;
  out.reserve(ordered.size());
  for (PciNode& n : ordered) out.push_back(std::move(n.d));
  return out;
}

bool samePciDevices(const std::vector<PciDevice>& a, const std::vector<PciDevice>& b) {
  const auto facts = [](const PciDevice& d) {
    return std::tie(d.addr.slot, d.addr.vendor, d.addr.device, d.addr.subVendor, d.addr.subDevice, d.addr.driver,
                    d.classCode, d.revision, d.parent);
  };
  return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                    [&facts](const PciDevice& x, const PciDevice& y) { return facts(x) == facts(y); });
}

PciLiveState readPciLiveState(const SysFs& fs, const std::string& slot) {
  const std::string path = "/sys/bus/pci/devices/" + slot;
  PciLiveState s;
  s.powerState = trim(fs.readText(path + "/power_state").value_or(""));
  // The link speed sits in the device's own registers: asking wakes it up.
  const std::string status = trim(fs.readText(path + "/power/runtime_status").value_or(""));
  if (status != "suspended" && status != "suspending") s.linkNow = readPcieLink(fs, path, false);
  return s;
}

// --- USB -------------------------------------------------------------------

uint8_t UsbDevice::mainClass() const {
  if (cls != 0x00 && cls != 0xef && cls != 0xff) return cls;
  for (const UsbInterface& i : interfaces) {
    if (i.cls != 0xff && i.cls != 0xfe && i.cls != 0x00) return i.cls;
  }
  return cls != 0x00 || !interfaces.empty() ? 0xff : 0x00;
}

bool UsbDevice::slowerThanCapable() const {
  if (rootHub || fastHalf || speedMbps <= 0 || speedMbps > 480) return false;
  return superSpeed || parseDouble(version) >= 3.0;
}

std::vector<std::string> UsbDevice::drivers() const {
  std::vector<std::string> out;
  for (const UsbInterface& i : interfaces) {
    if (!i.driver.empty() && std::find(out.begin(), out.end(), i.driver) == out.end()) out.push_back(i.driver);
  }
  return out;
}

int parseMilliamps(const std::string& text) { return toInt(trim(text)); }

bool canSuperSpeed(const std::vector<uint8_t>& bos) {
  constexpr uint8_t kCapability = 0x10, kSuperSpeed = 0x03, kFiveGbit = 0x08;
  // A 5-byte header, then the capabilities, each with its length first.
  for (size_t at = 5; at + 5 <= bos.size() && bos[at] >= 3; at += bos[at])
    if (bos[at + 1] == kCapability && bos[at + 2] == kSuperSpeed) return (bos[at + 4] & kFiveGbit) != 0;
  return false;
}

std::vector<UsbDevice> readUsbDevices(const SysFs& fs, const IdDatabase& usbIds) {
  const std::string base = "/sys/bus/usb/devices/";
  const std::vector<std::string> entries = fs.list(base);
  std::vector<UsbNode> nodes;
  for (const std::string& id : entries) {
    if (id.find(':') != std::string::npos) continue;  // an interface
    const std::string path = base + id;
    bool ok = false;
    UsbDevice d;
    d.vendor = static_cast<uint16_t>(readHex(fs, path + "/idVendor", &ok));
    if (!ok) continue;
    d.id = id;
    d.product = static_cast<uint16_t>(readHex(fs, path + "/idProduct"));
    d.rootHub = startsWith(id, "usb");
    if (d.rootHub) {
      d.controller = parentDirName(fs.linkTarget(path));
    } else {
      const auto dot = id.rfind('.');
      const auto dash = id.find('-');
      if (dot != std::string::npos) {
        d.parent = id.substr(0, dot);
        d.port = toInt(id.substr(dot + 1));
      } else if (dash != std::string::npos) {
        d.parent = "usb" + id.substr(0, dash);
        d.port = toInt(id.substr(dash + 1));
      }
    }
    d.bus = readDecimal(fs, path + "/busnum", 0);
    d.address = readDecimal(fs, path + "/devnum", 0);
    d.manufacturer = trim(fs.readText(path + "/manufacturer").value_or(""));
    d.productName = trim(fs.readText(path + "/product").value_or(""));
    d.serial = trim(fs.readText(path + "/serial").value_or(""));
    d.vendorDb = usbIds.vendor(d.vendor);
    d.productDb = usbIds.device(d.vendor, d.product);
    d.cls = static_cast<uint8_t>(readHex(fs, path + "/bDeviceClass"));
    d.subClass = static_cast<uint8_t>(readHex(fs, path + "/bDeviceSubClass"));
    d.protocol = static_cast<uint8_t>(readHex(fs, path + "/bDeviceProtocol"));
    d.speedMbps = parseDouble(trim(fs.readText(path + "/speed").value_or("0")));
    d.version = trim(fs.readText(path + "/version").value_or(""));
    if (fs.exists(path + "/bcdDevice")) d.deviceVersion = bcdVersion(readHex(fs, path + "/bcdDevice"));
    d.lanes = std::max(1, std::max(readDecimal(fs, path + "/rx_lanes", 1), readDecimal(fs, path + "/tx_lanes", 1)));
    d.superSpeed = canSuperSpeed(fs.readBytes(path + "/bos_descriptors").value_or(std::vector<uint8_t>{}));
    d.maxPowerMa = parseMilliamps(fs.readText(path + "/bMaxPower").value_or(""));
    const uint64_t attrs = readHex(fs, path + "/bmAttributes");
    d.selfPowered = (attrs & 0x40U) != 0;
    d.remoteWakeup = (attrs & 0x20U) != 0;
    d.removable = trim(fs.readText(path + "/removable").value_or(""));
    d.ports = readDecimal(fs, path + "/maxchild", 0);
    d.runtimeStatus = trim(fs.readText(path + "/power/runtime_status").value_or(""));
    d.autosuspend = trim(fs.readText(path + "/power/control").value_or("")) == "auto";
    // Root hub usb3 has interface 3-0:1.0.
    const std::string prefix = d.rootHub ? id.substr(3) + "-0:" : id + ":";
    for (const std::string& name : entries) {
      if (!startsWith(name, prefix)) continue;
      const std::string ip = base + name;
      UsbInterface i;
      i.number = static_cast<int>(readHex(fs, ip + "/bInterfaceNumber"));
      i.cls = static_cast<uint8_t>(readHex(fs, ip + "/bInterfaceClass"));
      i.subClass = static_cast<uint8_t>(readHex(fs, ip + "/bInterfaceSubClass"));
      i.protocol = static_cast<uint8_t>(readHex(fs, ip + "/bInterfaceProtocol"));
      i.driver = fs.linkName(ip + "/driver");
      const auto nets = fs.list(ip + "/net");
      if (!nets.empty()) {
        i.netInterface = nets.front();
        const std::string np = ip + "/net/" + i.netInterface;
        i.wireless = fs.exists(np + "/wireless") || fs.exists(np + "/phy80211");
      }
      d.interfaces.push_back(i);
    }
    std::sort(d.interfaces.begin(), d.interfaces.end(),
              [](const UsbInterface& a, const UsbInterface& b) { return a.number < b.number; });
    nodes.push_back({std::move(d)});
  }
  // A USB 3 hub is two devices, one for each kind of speed: the slow one is
  // as it should be when the other is there.
  for (UsbNode& n : nodes)
    n.d.fastHalf =
        n.d.isHub() && n.d.speedMbps <= 480 && std::any_of(nodes.begin(), nodes.end(), [&n](const UsbNode& o) {
          return !o.d.rootHub && o.d.isHub() && o.d.speedMbps > 480 && o.d.vendor == n.d.vendor;
        });
  auto ordered = treeOrder<UsbNode>(std::move(nodes), [](const UsbNode& a, const UsbNode& b) {
    if (a.d.rootHub != b.d.rootHub) return a.d.rootHub;
    if (a.d.rootHub) return a.d.bus < b.d.bus;
    return a.d.port < b.d.port;
  });
  std::vector<UsbDevice> out;
  out.reserve(ordered.size());
  for (UsbNode& n : ordered) out.push_back(std::move(n.d));
  return out;
}

}  // namespace lhw
