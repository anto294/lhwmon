#include "Storage.h"

#include <sys/statvfs.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <sstream>
#include <tuple>

namespace lhw {

namespace {

std::string readTrim(const SysFs& fs, const std::string& path) { return trim(fs.readText(path).value_or("")); }

int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

// Mounts and active swap areas by the kernel name of their device.
struct MountIndex {
  std::vector<MountEntry> entries;
  std::map<std::string, std::vector<size_t>> byName;  // indexes into entries
  std::set<std::string> swaps;
};

std::map<std::string, std::string> udevFor(const SysFs& fs, const std::string& devNum) {
  if (devNum.empty()) return {};
  return parseUdevProperties(fs.readText("/run/udev/data/b" + devNum).value_or(""));
}

std::string prop(const std::map<std::string, std::string>& p, const std::string& key) {
  auto it = p.find(key);
  return it == p.end() ? std::string() : it->second;
}

// Text of a udev property, preferring the escaped form that keeps spaces.
std::string decodedProp(const std::map<std::string, std::string>& p, const std::string& key) {
  const std::string enc = prop(p, key + "_ENC");
  return enc.empty() ? decodeUdevEscapes(prop(p, key)) : decodeUdevEscapes(enc);
}

void fillFilesystem(const SysFs& fs, Volume& v, const MountIndex& mounts) {
  const auto u = udevFor(fs, v.devNum);
  v.fsType = prop(u, "ID_FS_TYPE");
  v.fsLabel = decodedProp(u, "ID_FS_LABEL");
  v.fsUuid = prop(u, "ID_FS_UUID");
  v.fsVersion = prop(u, "ID_FS_VERSION");
  v.partName = decodeUdevEscapes(prop(u, "ID_PART_ENTRY_NAME"));
  v.partType = prop(u, "ID_PART_ENTRY_TYPE");
  if (auto it = mounts.byName.find(v.name); it != mounts.byName.end()) {
    for (size_t i : it->second) {
      const MountEntry& m = mounts.entries[i];
      if (std::find(v.mountpoints.begin(), v.mountpoints.end(), m.mountpoint) == v.mountpoints.end())
        v.mountpoints.push_back(m.mountpoint);
      if (m.mountpoint == "/" || v.mountpoints.size() == 1) v.readOnly = m.readOnly;
    }
    std::sort(v.mountpoints.begin(), v.mountpoints.end(), [](const std::string& a, const std::string& b) {
      return a.size() != b.size() ? a.size() < b.size() : a < b;
    });
  }
  v.swapActive = mounts.swaps.count(v.name) > 0;
}

// Devices stacked on `base` (LUKS, LVM, RAID), a few levels deep at most.
void readHolders(const SysFs& fs, const std::string& holdersDir, Volume& base, const MountIndex& mounts, int depth) {
  if (depth > 3) return;
  for (const auto& h : fs.list(holdersDir)) {
    const std::string b = "/sys/block/" + h;
    Volume v;
    v.name = h;
    v.devNum = readTrim(fs, b + "/dev");
    v.size = static_cast<uint64_t>(fs.readInt(b + "/size").value_or(0)) * 512;
    if (startsWith(h, "dm-")) {
      v.mapper = readTrim(fs, b + "/dm/name");
      const std::string uuid = readTrim(fs, b + "/dm/uuid");
      v.layer = startsWith(uuid, "CRYPT-") ? "crypt" : startsWith(uuid, "LVM-") ? "lvm" : "dm";
    } else if (startsWith(h, "md")) {
      v.layer = "raid";
      v.mapper = readTrim(fs, b + "/md/level");
    }
    fillFilesystem(fs, v, mounts);
    readHolders(fs, b + "/holders", v, mounts, depth + 1);
    base.children.push_back(std::move(v));
  }
}

MountIndex indexMounts(const SysFs& fs) {
  MountIndex idx;
  // device-mapper names, for /dev/mapper/<name> sources.
  std::map<std::string, std::string> mapperToDm;
  for (const auto& e : fs.list("/sys/block")) {
    if (startsWith(e, "dm-")) mapperToDm[readTrim(fs, "/sys/block/" + e + "/dm/name")] = e;
  }
  // "/dev/nvme0n1p2" or "/dev/mapper/luks-…" -> "nvme0n1p2", "dm-0".
  const auto toName = [&](const std::string& source) -> std::string {
    if (!startsWith(source, "/dev/")) return {};
    std::string rest = source.substr(5);
    if (startsWith(rest, "mapper/")) {
      auto it = mapperToDm.find(rest.substr(7));
      return it == mapperToDm.end() ? std::string() : it->second;
    }
    if (rest.find('/') != std::string::npos) return fs.linkName(source);  // /dev/disk/by-uuid/...
    return rest;
  };
  // A sandbox's mount table lists its own bind mounts (the runtime on /usr,
  // ...), not the host's: no mount points rather than wrong ones.
  if (!fs.sandboxed()) idx.entries = parseMounts(fs.readText("/proc/self/mounts", size_t{1024} * 1024).value_or(""));
  for (size_t i = 0; i < idx.entries.size(); i++) {
    const std::string n = toName(idx.entries[i].source);
    if (!n.empty()) idx.byName[n].push_back(i);
  }
  for (const auto& line : splitLines(fs.readText("/proc/swaps").value_or(""))) {
    std::istringstream in(line);
    std::string dev;
    in >> dev;
    if (const std::string n = toName(dev); !n.empty()) idx.swaps.insert(n);
  }
  return idx;
}

// Nearest ancestor directory of `path` that holds `file`.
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

// nvme0n1 -> its controller, nvme0: where its "device" link leads, or, for a
// drive that can have several, one of those of the subsystem it leads to.
std::string nvmeController(const SysFs& fs, const std::string& name) {
  const auto controller = [](const std::string& s) {
    return s.size() > 4 && startsWith(s, "nvme") && s.find_first_not_of("0123456789", 4) == std::string::npos;
  };
  const std::string device = "/sys/block/" + name + "/device";
  if (const std::string link = fs.linkName(device); controller(link)) return link;
  for (const std::string& e : fs.list(device))
    if (controller(e)) return e;
  return name.substr(0, name.find('n', 4));
}

std::string firstHwmon(const SysFs& fs, const std::string& dir) {
  for (const std::string& base : {dir, dir + "/hwmon"}) {
    for (const auto& e : fs.list(base)) {
      std::string path = base;
      path += '/';
      path += e;
      if (startsWith(e, "hwmon") && fs.exists(path + "/temp1_input")) return path;
    }
  }
  return {};
}

void collectMounted(const Volume& v, size_t drive, std::vector<MountedFs>& out) {
  if (!v.mountpoints.empty()) {
    MountedFs m;
    m.drive = drive;
    m.volume = v.name;
    m.fsType = v.fsType;
    m.label = v.fsLabel;
    m.mountpoints = v.mountpoints;
    m.size = v.size;
    out.push_back(std::move(m));
  }
  for (const auto& c : v.children) collectMounted(c, drive, out);
}

}  // namespace

std::map<std::string, std::string> parseUdevProperties(const std::string& text) {
  std::map<std::string, std::string> out;
  for (const auto& line : splitLines(text)) {
    if (!startsWith(line, "E:")) continue;
    const auto eq = line.find('=');
    if (eq == std::string::npos || eq < 3) continue;
    out[line.substr(2, eq - 2)] = line.substr(eq + 1);
  }
  return out;
}

std::string decodeUdevEscapes(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '\\' && i + 3 < s.size() && s[i + 1] == 'x' && hexDigit(s[i + 2]) >= 0 && hexDigit(s[i + 3]) >= 0) {
      out += static_cast<char>(static_cast<unsigned>(hexDigit(s[i + 2])) * 16U +
                               static_cast<unsigned>(hexDigit(s[i + 3])));
      i += 3;
    } else {
      out += s[i];
    }
  }
  return out;
}

std::vector<MountEntry> parseMounts(const std::string& text) {
  const auto unescape = [](const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); i++) {
      if (s[i] == '\\' && i + 3 < s.size() &&
          std::all_of(s.begin() + static_cast<long>(i) + 1, s.begin() + static_cast<long>(i) + 4,
                      [](char c) { return c >= '0' && c <= '7'; })) {
        out += static_cast<char>((s[i + 1] - '0') * 64 + (s[i + 2] - '0') * 8 + (s[i + 3] - '0'));
        i += 3;
      } else {
        out += s[i];
      }
    }
    return out;
  };
  std::vector<MountEntry> out;
  for (const auto& line : splitLines(text)) {
    std::istringstream in(line);
    MountEntry m;
    if (!(in >> m.source >> m.mountpoint >> m.fsType >> m.options)) continue;
    m.source = unescape(m.source);
    m.mountpoint = unescape(m.mountpoint);
    m.readOnly = m.options == "ro" || startsWith(m.options, "ro,");
    out.push_back(std::move(m));
  }
  return out;
}

std::vector<Drive> readDrives(const SysFs& fs) {
  const MountIndex mounts = indexMounts(fs);
  std::vector<Drive> out;
  for (const std::string& name : fs.list("/sys/block")) {
    if (isVirtualBlockDevice(fs, name) || isHiddenBlockDevice(fs, name)) continue;
    const std::string b = "/sys/block/" + name;
    Drive d;
    d.name = name;
    d.devNum = readTrim(fs, b + "/dev");
    d.size = static_cast<uint64_t>(fs.readInt(b + "/size").value_or(0)) * 512;
    if (d.size == 0 && !startsWith(name, "sr")) continue;  // empty card reader slot
    const auto u = udevFor(fs, d.devNum);
    d.transport = diskTransport(fs, name);
    d.model = readTrim(fs, b + "/device/model");
    if (d.model.empty()) d.model = readTrim(fs, b + "/device/name");  // MMC
    if (d.model.empty()) d.model = decodedProp(u, "ID_MODEL");
    d.vendor = readTrim(fs, b + "/device/vendor");
    // The SCSI layer's placeholder for every SATA drive; the number of who made
    // a virtual one ("0x1af4").
    if (d.vendor == "ATA" || startsWith(d.vendor, "0x")) d.vendor.clear();
    if (d.transport == "USB" && !prop(u, "ID_VENDOR").empty()) d.vendor = decodedProp(u, "ID_VENDOR");
    d.serial = prop(u, "ID_SERIAL_SHORT");
    d.firmware = prop(u, "ID_REVISION");
    d.wwid = readTrim(fs, b + "/wwid");
    if (d.wwid.empty()) d.wwid = prop(u, "ID_WWN");
    d.removable = fs.readInt(b + "/removable").value_or(0) == 1;
    d.rotational = fs.readInt(b + "/queue/rotational").value_or(0) == 1;
    d.readOnly = fs.readInt(b + "/ro").value_or(0) == 1;
    d.rpm = static_cast<int>(std::strtol(prop(u, "ID_ATA_ROTATION_RATE_RPM").c_str(), nullptr, 10));
    d.logicalBlock = static_cast<int>(fs.readInt(b + "/queue/logical_block_size").value_or(0));
    d.physicalBlock = static_cast<int>(fs.readInt(b + "/queue/physical_block_size").value_or(0));
    const std::string sched = readTrim(fs, b + "/queue/scheduler");
    if (const auto l = sched.find('['), r = sched.find(']'); l != std::string::npos && r > l)
      d.scheduler = sched.substr(l + 1, r - l - 1);
    else
      d.scheduler = sched;
    d.partTable = prop(u, "ID_PART_TABLE_TYPE");
    d.partTableUuid = prop(u, "ID_PART_TABLE_UUID");

    const std::string target = fs.linkTarget(b);
    if (d.transport == "NVMe") {
      d.controller = nvmeController(fs, name);
      const std::string c = "/sys/class/nvme/" + d.controller;
      if (d.serial.empty()) d.serial = readTrim(fs, c + "/serial");
      if (d.firmware.empty()) d.firmware = readTrim(fs, c + "/firmware_rev");
      if (d.model.empty()) d.model = readTrim(fs, c + "/model");
      const std::string pciDev = fs.linkTarget(c + "/device");
      if (readPciAddress(fs, pciDev, d.pci)) {
        d.linkNow = readPcieLink(fs, pciDev, false);
        d.linkMax = readPcieLink(fs, pciDev, true);
      }
      d.hwmonPath = firstHwmon(fs, c);
      if (d.hwmonPath.empty()) d.hwmonPath = firstHwmon(fs, pciDev);
    } else {
      d.hwmonPath = firstHwmon(fs, b + "/device");  // drivetemp
    }
    if (d.transport == "SATA") {
      // .../ata3/host2/... : the link's negotiated speed is in ata3/link3.
      const auto pos = target.find("/ata");
      const auto end = target.find('/', pos + 1);
      const std::string ataDir = target.substr(0, end);
      for (const auto& l : fs.list(ataDir)) {
        if (!startsWith(l, "link")) continue;
        std::string path = ataDir;
        path += '/';
        path += l;
        path += "/ata_link/";
        path += l;
        path += "/sata_spd";
        const std::string spd = readTrim(fs, path);
        if (!spd.empty() && spd != "<unknown>") {
          d.sataSpeed = spd;
          break;
        }
      }
    }
    if (d.transport == "USB") {
      const std::string usb = ancestorWith(fs, target, "idVendor");
      if (!usb.empty()) d.usbSpeedMbps = static_cast<int>(std::lround(parseDouble(readTrim(fs, usb + "/speed"))));
    }

    for (const auto& e : fs.list(b)) {
      std::string p = b;
      p += '/';
      p += e;
      if (!startsWith(e, name) || !fs.exists(p + "/partition")) continue;
      Volume v;
      v.name = e;
      v.devNum = readTrim(fs, p + "/dev");
      v.number = static_cast<int>(fs.readInt(p + "/partition").value_or(0));
      v.start = static_cast<uint64_t>(fs.readInt(p + "/start").value_or(0)) * 512;
      v.size = static_cast<uint64_t>(fs.readInt(p + "/size").value_or(0)) * 512;
      fillFilesystem(fs, v, mounts);
      readHolders(fs, p + "/holders", v, mounts, 1);
      d.volumes.push_back(std::move(v));
    }
    std::sort(d.volumes.begin(), d.volumes.end(),
              [](const Volume& a, const Volume& b2) { return a.number < b2.number; });
    if (d.volumes.empty()) {
      // A file system straight on the disk (or LUKS / LVM on the whole disk).
      Volume v;
      v.name = name;
      v.devNum = d.devNum;
      v.size = d.size;
      fillFilesystem(fs, v, mounts);
      v.partName.clear();
      v.partType.clear();
      readHolders(fs, b + "/holders", v, mounts, 1);
      if (!v.fsType.empty() || !v.mountpoints.empty() || !v.children.empty()) d.volumes.push_back(std::move(v));
    }
    out.push_back(std::move(d));
  }
  return out;
}

namespace {

bool sameVolumes(const std::vector<Volume>& a, const std::vector<Volume>& b) {
  const auto facts = [](const Volume& v) {
    return std::tie(v.name, v.devNum, v.number, v.start, v.size, v.partName, v.partType, v.mapper, v.layer, v.fsType,
                    v.fsLabel, v.fsUuid, v.fsVersion, v.mountpoints, v.readOnly, v.swapActive);
  };
  return std::equal(a.begin(), a.end(), b.begin(), b.end(), [&facts](const Volume& x, const Volume& y) {
    return facts(x) == facts(y) && sameVolumes(x.children, y.children);
  });
}

}  // namespace

bool sameDrives(const std::vector<Drive>& a, const std::vector<Drive>& b) {
  const auto what = [](const Drive& d) {
    return std::tie(d.name, d.devNum, d.model, d.vendor, d.serial, d.firmware, d.wwid, d.transport, d.size, d.removable,
                    d.rotational, d.readOnly, d.rpm);
  };
  const auto how = [](const Drive& d) {
    return std::tie(d.logicalBlock, d.physicalBlock, d.scheduler, d.partTable, d.partTableUuid, d.controller,
                    d.pci.slot, d.sataSpeed, d.usbSpeedMbps, d.hwmonPath);
  };
  return std::equal(a.begin(), a.end(), b.begin(), b.end(), [&](const Drive& x, const Drive& y) {
    return what(x) == what(y) && how(x) == how(y) && sameVolumes(x.volumes, y.volumes);
  });
}

std::string driveIdentity(const Drive& d) {
  std::string id = d.name;
  for (const std::string& part : {d.model, d.serial, d.wwid, std::to_string(d.size)}) id += '\n' + part;
  return id;
}

std::vector<MountedFs> mountedFilesystems(const std::vector<Drive>& drives) {
  std::vector<MountedFs> out;
  for (size_t i = 0; i < drives.size(); i++) {
    const size_t earlier = out.size();
    for (const auto& v : drives[i].volumes) collectMounted(v, i, out);
    for (size_t m = earlier; m < out.size(); m++)
      out[m].repeated = std::any_of(out.begin(), out.begin() + static_cast<long>(earlier), [&](const MountedFs& o) {
        return o.volume == out[m].volume && o.mountpoints == out[m].mountpoints;
      });
  }
  return out;
}

double FsUsage::usedFraction() const {
  const double u = static_cast<double>(used());
  const double denom = u + static_cast<double>(available);
  return denom > 0 ? u / denom : 0;
}

std::set<std::string> mountPoints(const SysFs& fs) {
  std::set<std::string> out;
  if (fs.sandboxed()) return out;
  for (MountEntry& m : parseMounts(fs.readText("/proc/self/mounts", size_t{1024} * 1024).value_or("")))
    out.insert(std::move(m.mountpoint));
  return out;
}

std::optional<FsUsage> readFsUsage(const SysFs& fs, const std::string& mountpoint) {
  struct statvfs st{};
  if (::statvfs(fs.resolve(mountpoint).c_str(), &st) != 0 || st.f_blocks == 0) return std::nullopt;
  const uint64_t unit = st.f_frsize ? st.f_frsize : st.f_bsize;
  FsUsage u;
  u.total = static_cast<uint64_t>(st.f_blocks) * unit;
  u.free = static_cast<uint64_t>(st.f_bfree) * unit;
  u.available = static_cast<uint64_t>(st.f_bavail) * unit;
  return u;
}

std::optional<BlockStat> parseBlockStat(const std::string& text) {
  std::istringstream in(text);
  std::vector<uint64_t> f;
  for (uint64_t v; in >> v;) f.push_back(v);
  if (f.size() < 11) return std::nullopt;
  BlockStat s;
  s.readIos = f[0];
  s.readSectors = f[2];
  s.writeIos = f[4];
  s.writeSectors = f[6];
  s.inFlight = f[8];
  s.ioTicksMs = f[9];
  if (f.size() >= 14) s.discardSectors = f[13];
  return s;
}

DriveActivity DriveActivityMeter::update(const BlockStat& stat, double nowSeconds) {
  DriveActivity a;
  if (prev_ && nowSeconds > prevTime_) {
    const BlockStat& p = *prev_;
    const double dt = nowSeconds - prevTime_;
    const auto delta = [&](uint64_t before, uint64_t after) {
      return after >= before ? static_cast<double>(after - before) : kNaN;
    };
    a.readBps = delta(p.readSectors, stat.readSectors) * 512 / dt;
    a.writeBps = delta(p.writeSectors, stat.writeSectors) * 512 / dt;
    a.readIops = delta(p.readIos, stat.readIos) / dt;
    a.writeIops = delta(p.writeIos, stat.writeIos) / dt;
    // Not std::min or fmin: a counter that went back (NaN) stays unknown, not 100 %.
    const double busy = delta(p.ioTicksMs, stat.ioTicksMs) / (dt * 1000) * 100;
    a.busy = busy > 100 ? 100 : busy;
  }
  prev_ = stat;
  prevTime_ = nowSeconds;
  return a;
}

double readDriveTemperature(const SysFs& fs, const Drive& drive) {
  if (drive.hwmonPath.empty()) return kNaN;
  auto v = fs.readInt(drive.hwmonPath + "/temp1_input");
  return v ? static_cast<double>(*v) / 1000.0 : kNaN;
}

}  // namespace lhw
