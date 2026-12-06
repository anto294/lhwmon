#include "Devices.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace lhw {

namespace {

uint16_t readId(const SysFs& fs, const std::string& path) {
  auto v = fs.readInt(path);
  return (v && *v >= 0 && *v <= 0xffff) ? static_cast<uint16_t>(*v) : 0;
}

bool isDigits(const std::string& s) {
  if (s.empty()) return false;
  for (char c : s) {
    if (!std::isdigit(static_cast<unsigned char>(c))) return false;
  }
  return true;
}

}  // namespace

bool readPciAddress(const SysFs& fs, const std::string& devicePath, PciAddress& out) {
  if (devicePath.empty() || !fs.exists(devicePath + "/vendor") || !fs.exists(devicePath + "/device")) return false;
  out.vendor = readId(fs, devicePath + "/vendor");
  out.device = readId(fs, devicePath + "/device");
  out.subVendor = readId(fs, devicePath + "/subsystem_vendor");
  out.subDevice = readId(fs, devicePath + "/subsystem_device");
  const auto slash = devicePath.rfind('/');
  out.slot = slash == std::string::npos ? devicePath : devicePath.substr(slash + 1);
  out.driver = fs.linkName(devicePath + "/driver");
  return out.vendor != 0;
}

int pcieGeneration(double gts) {
  if (gts <= 0) return 0;
  static const double kRates[] = {2.5, 5, 8, 16, 32, 64, 128};
  for (int i = 0; i < 7; i++) {
    if (std::fabs(gts - kRates[i]) < kRates[i] * 0.1) return i + 1;
  }
  return 0;
}

double parseLinkSpeed(const std::string& text) {
  char* end = nullptr;
  const double v = std::strtod(text.c_str(), &end);
  return end != text.c_str() && v > 0 ? v : 0;
}

PcieLink readPcieLink(const SysFs& fs, const std::string& devicePath, bool maximum) {
  const std::string prefix = devicePath + (maximum ? "/max_link_" : "/current_link_");
  PcieLink l;
  l.gts = parseLinkSpeed(trim(fs.readText(prefix + "speed").value_or("")));
  l.width = static_cast<int>(fs.readInt(prefix + "width").value_or(0));
  return l;
}

std::string shortVendor(uint16_t v) {
  switch (v) {
    case 0x1002:
    case 0x1022:
      return "AMD";
    case 0x10de:
      return "NVIDIA";
    case 0x8086:
      return "Intel";
    case 0x1af4:
      return "Virtio";
    case 0x15ad:
      return "VMware";
    case 0x1234:
      return "QEMU";
    case 0x80ee:
      return "VirtualBox";
    case 0x5143:
      return "Qualcomm";
    case 0x14e4:
      return "Broadcom";
    case 0x1a03:
      return "ASPEED";
    case 0x102b:
      return "Matrox";
    default:
      return {};
  }
}

std::vector<GpuInfo> readGpus(const SysFs& fs, const IdDatabase& ids) {
  std::vector<GpuInfo> out;
  for (const std::string& e : fs.list("/sys/class/drm")) {
    // Only the cards themselves: "card1", not "card1-DP-1" or "renderD128".
    if (!startsWith(e, "card") || !isDigits(e.substr(4))) continue;
    const std::string dev = fs.linkTarget("/sys/class/drm/" + e + "/device");
    GpuInfo g;
    g.card = e;
    if (!readPciAddress(fs, dev, g.pci)) continue;  // non-PCI (simpledrm, ARM SoC): skipped for now
    g.vendorName = ids.vendor(g.pci.vendor);
    const std::string devName = ids.device(g.pci.vendor, g.pci.device);
    g.name = devName.empty() ? std::string() : marketingName(devName);
    if (g.name.empty()) {
      char buf[32];
      std::snprintf(buf, sizeof buf, "%04x:%04x", g.pci.vendor, g.pci.device);
      g.name = std::string("GPU ") + buf;
    }
    const std::string sv = shortVendor(g.pci.vendor);
    if (!sv.empty() && g.name.find(sv) == std::string::npos) g.name = sv + " " + g.name;
    g.boardName = ids.subsystem(g.pci.vendor, g.pci.device, g.pci.subVendor, g.pci.subDevice);
    if (auto v = fs.readInt(dev + "/mem_info_vram_total"); v && *v > 0) g.vramBytes = static_cast<uint64_t>(*v);
    out.push_back(std::move(g));
  }
  return out;
}

bool isVirtualBlockDevice(const std::string& name) {
  for (const char* p : {"loop", "ram", "zram", "dm-", "md", "nbd"}) {
    if (startsWith(name, p)) return true;
  }
  return false;
}

std::string diskTransport(const SysFs& fs, const std::string& name) {
  const std::string target = fs.linkTarget("/sys/block/" + name);
  if (startsWith(name, "nvme")) return "NVMe";
  if (startsWith(name, "mmcblk")) return "MMC";
  if (startsWith(name, "vd") || target.find("/virtio") != std::string::npos) return "Virtual";
  if (target.find("/usb") != std::string::npos) return "USB";
  if (target.find("/ata") != std::string::npos) return "SATA";
  if (startsWith(name, "sr")) return "Optical";
  return {};
}

std::vector<DiskInfo> readDisks(const SysFs& fs) {
  std::vector<DiskInfo> out;
  for (const std::string& name : fs.list("/sys/block")) {
    if (isVirtualBlockDevice(name)) continue;
    const std::string b = "/sys/block/" + name;
    DiskInfo d;
    d.name = name;
    d.sizeBytes = static_cast<uint64_t>(fs.readInt(b + "/size").value_or(0)) * 512;  // always 512-byte units
    if (d.sizeBytes == 0 && !startsWith(name, "sr")) continue;                       // empty card reader slot
    d.model = trim(fs.readText(b + "/device/model").value_or(""));
    if (d.model.empty()) d.model = trim(fs.readText(b + "/device/name").value_or(""));  // MMC
    d.removable = fs.readInt(b + "/removable").value_or(0) == 1;
    d.rotational = fs.readInt(b + "/queue/rotational").value_or(0) == 1;
    d.transport = diskTransport(fs, name);
    out.push_back(std::move(d));
  }
  return out;
}

std::vector<NetInterface> readNetInterfaces(const SysFs& fs) {
  std::vector<NetInterface> out;
  for (const std::string& name : fs.list("/sys/class/net")) {
    const std::string n = "/sys/class/net/" + name;
    if (!fs.exists(n + "/device")) continue;  // virtual: lo, bridges, veth, tun, docker0, ...
    NetInterface i;
    i.name = name;
    i.mac = trim(fs.readText(n + "/address").value_or(""));
    i.state = trim(fs.readText(n + "/operstate").value_or(""));
    i.wireless = fs.exists(n + "/wireless") || fs.exists(n + "/phy80211");
    // Reading speed on a down link fails with EINVAL; -1 also means unknown.
    if (auto s = fs.readInt(n + "/speed"); s && *s > 0) i.speedMbps = static_cast<int>(*s);
    i.driver = fs.linkName(n + "/device/driver");
    out.push_back(std::move(i));
  }
  return out;
}

}  // namespace lhw
