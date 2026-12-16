#include "HardwareErrors.h"

#include <algorithm>
#include <cctype>
#include <sstream>

#include "SysFs.h"

namespace lhw {

namespace {

uint64_t counter(const SysFs& fs, const std::string& path) {
  return static_cast<uint64_t>(std::max<int64_t>(fs.readInt(path).value_or(0), 0));
}

// "RxErr 0\nBadTLP 3\n...\nTOTAL_ERR_COR 3": the total on the last line.
uint64_t aerTotal(const SysFs& fs, const std::string& path) {
  const auto text = fs.readText(path, 4096);
  if (!text) return 0;
  for (const std::string& line : splitLines(*text)) {
    if (!startsWith(line, "TOTAL_ERR_")) continue;
    std::istringstream in(line);
    std::string name;
    uint64_t n = 0;
    if (in >> name >> n) return n;
  }
  return 0;
}

uint64_t increase(uint64_t before, uint64_t now) { return now > before ? now - before : 0; }

}  // namespace

uint64_t interruptCount(const std::string& interrupts, const std::string& name) {
  for (const std::string& line : splitLines(interrupts)) {
    const std::string t = trim(line);
    if (!startsWith(t, name + ":")) continue;
    uint64_t sum = 0;
    size_t i = name.size() + 1;
    // One number per processor, then words ("Machine check exceptions").
    for (;;) {
      while (i < t.size() && t[i] == ' ') i++;
      uint64_t n = 0;
      size_t digits = 0;
      while (i < t.size() && std::isdigit(static_cast<unsigned char>(t[i])) != 0) {
        n = n * 10 + static_cast<uint64_t>(t[i] - '0');
        i++;
        digits++;
      }
      if (digits == 0) break;
      sum += n;
    }
    return sum;
  }
  return 0;
}

HardwareErrors readHardwareErrors(const SysFs& fs) {
  HardwareErrors e;
  if (const auto text = fs.readText("/proc/interrupts", size_t{4} * 1024 * 1024))
    e.machineChecks = interruptCount(*text, "MCE") + interruptCount(*text, "DFR");
  const std::string edac = "/sys/devices/system/edac/mc";
  for (const std::string& mc : fs.list(edac)) {
    if (mc.size() < 3 || !startsWith(mc, "mc") || std::isdigit(static_cast<unsigned char>(mc[2])) == 0) continue;
    e.memoryCorrected += counter(fs, edac + "/" + mc + "/ce_count");
    e.memoryUncorrected += counter(fs, edac + "/" + mc + "/ue_count");
  }
  const std::string pci = "/sys/bus/pci/devices";
  for (const std::string& slot : fs.list(pci)) {
    const std::string dir = pci + "/" + slot;
    HardwareErrors::Link l;
    l.corrected = aerTotal(fs, dir + "/aer_dev_correctable");
    l.uncorrected = aerTotal(fs, dir + "/aer_dev_nonfatal") + aerTotal(fs, dir + "/aer_dev_fatal");
    if (l.corrected > 0 || l.uncorrected > 0) e.links[slot] = l;
  }
  return e;
}

std::vector<HardwareErrorEvent> hardwareErrorsSince(const HardwareErrors& before, const HardwareErrors& now) {
  using Kind = HardwareErrorEvent::Kind;
  std::vector<HardwareErrorEvent> out;
  const auto add = [&out](Kind kind, uint64_t count, const std::string& device = {}) {
    if (count > 0) out.push_back({kind, count, device});
  };
  add(Kind::MachineCheck, increase(before.machineChecks, now.machineChecks));
  add(Kind::MemoryUncorrected, increase(before.memoryUncorrected, now.memoryUncorrected));
  add(Kind::MemoryCorrected, increase(before.memoryCorrected, now.memoryCorrected));
  for (const auto& [slot, link] : now.links) {
    const auto it = before.links.find(slot);
    const HardwareErrors::Link was = it == before.links.end() ? HardwareErrors::Link{} : it->second;
    add(Kind::LinkUncorrected, increase(was.uncorrected, link.uncorrected), slot);
    add(Kind::LinkCorrected, increase(was.corrected, link.corrected), slot);
  }
  return out;
}

}  // namespace lhw
