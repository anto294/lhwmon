#include "DeviceWatch.h"

#include <iterator>
#include <utility>
#include <vector>

namespace lhw {

namespace {

// When a list that changed is due again, in seconds after the change. A
// little less than one, three and eight: the checks come every second or so,
// and one a moment early would be put off to the next.
constexpr double kAgain[] = {0.9, 2.9, 7.9};
// Monitors are one or two dozen files for something that seldom changes.
constexpr double kMonitorsEvery = 3;

std::string joined(const std::vector<std::string>& entries) {
  std::string out;
  for (const std::string& e : entries) {
    out += e;
    out += '\n';
  }
  return out;
}

// Each chip with the device it is: a number can become another chip's.
std::string chipState(const SysFs& fs) {
  std::string out;
  for (const std::string& e : fs.list("/sys/class/hwmon")) out += e + ' ' + fs.readLink("/sys/class/hwmon/" + e) + '\n';
  return out;
}

std::string driveState(const SysFs& fs) {
  // Every partition with its size: a card put in a reader, a new partition.
  std::string out = joined(fs.list("/sys/block")) + fs.readText("/proc/partitions").value_or("") + '\n';
  // A sandbox sees its own mounts, not the system's.
  if (fs.sandboxed()) return out;
  for (const std::string& line : splitLines(fs.readText("/proc/self/mounts", size_t{1024} * 1024).value_or(""))) {
    if (startsWith(line, "/dev/")) out += line + '\n';
  }
  return out;
}

std::string networkState(const SysFs& fs) {
  // With its index: an adapter that comes back has the same name, not the same index.
  std::string out;
  for (const std::string& e : fs.list("/sys/class/net"))
    out += e + ' ' + fs.readText("/sys/class/net/" + e + "/ifindex").value_or("") + '\n';
  return out;
}

std::string monitorState(const SysFs& fs) {
  std::string out;
  for (const std::string& e : fs.list("/sys/class/drm")) {
    if (!startsWith(e, "card") || e.find('-') == std::string::npos) continue;
    const std::string dir = "/sys/class/drm/" + e + '/';
    const std::string status = fs.readText(dir + "status").value_or("");
    for (const std::string& part : {e, status, fs.readText(dir + "enabled").value_or("")}) {
      out += part;
      out += ' ';
    }
    // Another monitor on the same cable, between one look and the next.
    if (status == "connected") {
      const auto edid = fs.readBytes(dir + "edid", size_t{32} * 1024);
      if (edid) out.append(edid->begin(), edid->end());
    }
    out += '\n';
  }
  return out;
}

}  // namespace

bool DeviceWatch::Group::due(std::string state, double now) {
  if (!known_ || state != state_) {
    const bool first = !known_;
    known_ = true;
    state_ = std::move(state);
    changed_ = now;
    looks_ = first ? std::size(kAgain) : 0;
    return !first;
  }
  bool again = false;
  for (; looks_ < std::size(kAgain) && now - changed_ >= kAgain[looks_]; looks_++) again = true;
  return again;
}

DeviceWatch::Due DeviceWatch::check(const SysFs& fs, double now) {
  Due due;
  const std::string chips = chipState(fs);
  due.chips = chips_.due(chips, now);
  // A drive's temperature is one of the chips.
  due.drives = drives_.due(driveState(fs) + chips, now);
  due.networks = networks_.due(networkState(fs), now);
  due.pci = pci_.due(joined(fs.list("/sys/bus/pci/devices")), now);
  if (monitorsState_.empty() || now - monitorsAt_ >= kMonitorsEvery) {
    monitorsAt_ = now;
    monitorsState_ = '\n' + monitorState(fs);
  }
  due.monitors = monitors_.due(monitorsState_, now);
  return due;
}

}  // namespace lhw
