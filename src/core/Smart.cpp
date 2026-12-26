#include "Smart.h"

#include <algorithm>
#include <cmath>

namespace lhw {

namespace {

uint64_t le(const std::vector<uint8_t>& b, size_t offset, size_t bytes) {
  uint64_t v = 0;
  for (size_t i = 0; i < bytes; i++) v |= static_cast<uint64_t>(b[offset + i]) << (8 * i);
  return v;
}

// NVMe counters are 128-bit; nothing real comes near 2^64, but stay exact
// up to 2^53 and approximate beyond.
double le128(const std::vector<uint8_t>& b, size_t offset) {
  return static_cast<double>(le(b, offset, 8)) + static_cast<double>(le(b, offset + 8, 8)) * 18446744073709551616.0;
}

double kelvin(uint64_t k) { return k > 0 ? static_cast<double>(k) - 273.15 : kNaN; }

const AtaAttribute* find(const AtaSmart& s, int id) {
  for (const auto& a : s.attributes) {
    if (a.id == id) return &a;
  }
  return nullptr;
}

}  // namespace

std::optional<NvmeHealth> parseNvmeHealth(const std::vector<uint8_t>& p) {
  if (p.size() < 512) return std::nullopt;
  NvmeHealth h;
  h.criticalWarning = p[0];
  h.temperature = kelvin(le(p, 1, 2));
  h.availableSpare = p[3];
  h.spareThreshold = p[4];
  h.percentUsed = p[5];
  h.dataUnitsRead = le128(p, 32);
  h.dataUnitsWritten = le128(p, 48);
  h.hostReads = le128(p, 64);
  h.hostWrites = le128(p, 80);
  h.busyMinutes = le128(p, 96);
  h.powerCycles = le128(p, 112);
  h.powerOnHours = le128(p, 128);
  h.unsafeShutdowns = le128(p, 144);
  h.mediaErrors = le128(p, 160);
  h.errorLogEntries = le128(p, 176);
  h.warningTempMinutes = static_cast<uint32_t>(le(p, 192, 4));
  h.criticalTempMinutes = static_cast<uint32_t>(le(p, 196, 4));
  for (size_t i = 0; i < 8; i++) {
    if (const uint64_t k = le(p, 200 + 2 * i, 2); k > 0) h.sensors.push_back(kelvin(k));
  }
  return h;
}

std::optional<AtaSmart> parseAtaSmart(const std::vector<uint8_t>& data, const std::vector<uint8_t>& thresholds) {
  if (data.size() < 512) return std::nullopt;
  AtaSmart s;
  uint8_t sum = 0;
  for (size_t i = 0; i < 512; i++) sum = static_cast<uint8_t>(sum + data[i]);
  s.checksumOk = sum == 0;
  const bool haveThresholds = thresholds.size() >= 512;
  for (size_t i = 0; i < 30; i++) {
    const size_t o = 2 + i * 12;
    const int id = data[o];
    if (id == 0) continue;
    AtaAttribute a;
    a.id = id;
    a.flags = static_cast<uint16_t>(le(data, o + 1, 2));
    a.value = data[o + 3];
    a.worst = data[o + 4];
    a.raw = le(data, o + 5, 6);
    if (haveThresholds) {
      // Same slot layout; match by id in case a drive orders them differently.
      for (size_t j = 0; j < 30; j++) {
        if (thresholds[2 + j * 12] == id) {
          a.threshold = thresholds[2 + j * 12 + 1];
          break;
        }
      }
    }
    s.attributes.push_back(a);
  }
  s.selfTestStatus = data[363] / 16;
  s.selfTestRemaining = (data[363] % 16) * 10;
  if (s.attributes.empty()) return std::nullopt;
  return s;
}

std::string ataAttributeName(int id) {
  switch (id) {
    case 1:
      return "Read error rate";
    case 2:
      return "Throughput performance";
    case 3:
      return "Spin-up time";
    case 4:
      return "Start/stop count";
    case 5:
      return "Reallocated sectors";
    case 7:
      return "Seek error rate";
    case 8:
      return "Seek time performance";
    case 9:
      return "Power-on hours";
    case 10:
      return "Spin-up retries";
    case 11:
      return "Calibration retries";
    case 12:
      return "Power cycles";
    case 13:
      return "Soft read error rate";
    case 22:
      return "Helium level";
    case 170:
      return "Available reserved space";
    case 171:
      return "Program fail count";
    case 172:
      return "Erase fail count";
    case 173:
      return "Wear levelling count";
    case 174:
      return "Unexpected power losses";
    case 177:
      return "Wear levelling count";
    case 179:
      return "Used reserved blocks";
    case 180:
      return "Unused reserved blocks";
    case 181:
      return "Program fail count";
    case 182:
      return "Erase fail count";
    case 183:
      return "Runtime bad blocks";
    case 184:
      return "End-to-end errors";
    case 187:
      return "Reported uncorrectable errors";
    case 188:
      return "Command timeouts";
    case 189:
      return "High fly writes";
    case 190:
      return "Airflow temperature";
    case 191:
      return "Shock events";
    case 192:
      return "Power-off retracts";
    case 193:
      return "Load/unload cycles";
    case 194:
      return "Temperature";
    case 195:
      return "Hardware ECC recovered";
    case 196:
      return "Reallocation events";
    case 197:
      return "Pending sectors";
    case 198:
      return "Offline uncorrectable sectors";
    case 199:
      return "Interface CRC errors";
    case 200:
      return "Write error rate";
    case 202:
      return "Lifetime remaining";
    case 206:
      return "Flying height";
    case 220:
      return "Disk shift";
    case 222:
      return "Loaded hours";
    case 223:
      return "Load retries";
    case 224:
      return "Load friction";
    case 225:
      return "Load/unload cycles";
    case 226:
      return "Load-in time";
    case 231:
      return "Life left";
    case 232:
      return "Endurance remaining";
    case 233:
      return "Media wearout indicator";
    case 234:
      return "Erase count";
    case 235:
      return "Good block count";
    case 240:
      return "Head flying hours";
    case 241:
      return "Total LBAs written";
    case 242:
      return "Total LBAs read";
    case 246:
      return "Host sectors written";
    case 247:
      return "Host program pages";
    case 248:
      return "Background program pages";
    case 249:
      return "NAND writes";
    case 250:
      return "Read error retry rate";
    case 254:
      return "Free fall events";
    default:
      return {};
  }
}

uint64_t ataRawValue(const AtaAttribute& a) {
  switch (a.id) {
    case 190:
    case 194:
      return a.raw & 0xffU;  // the higher bytes hold the minimum and maximum
    case 9:
    case 240:
      return a.raw & 0xffffffffU;  // some drives keep minutes or milliseconds above
    default:
      return a.raw;
  }
}

DriveHealth summarize(const NvmeHealth& h) {
  DriveHealth d;
  d.level = DriveHealth::Level::Good;
  const auto bad = [&](const char* why) {
    d.reasons.emplace_back(why);
    d.level = DriveHealth::Level::Bad;
  };
  const auto warn = [&](const char* why) {
    d.reasons.emplace_back(why);
    if (d.level == DriveHealth::Level::Good) d.level = DriveHealth::Level::Warning;
  };
  if ((h.criticalWarning & 0x01U) != 0) bad("spare low");
  if ((h.criticalWarning & 0x02U) != 0) warn("temperature");
  if ((h.criticalWarning & 0x04U) != 0) bad("reliability");
  if ((h.criticalWarning & 0x08U) != 0) bad("read only");
  if ((h.criticalWarning & 0x10U) != 0) bad("backup failed");
  if ((h.criticalWarning & 0x20U) != 0) warn("persistent memory");
  if (h.mediaErrors > 0) warn("media errors");
  if (h.percentUsed >= 100) warn("endurance used");
  d.wearPercent = h.percentUsed;
  d.powerOnHours = h.powerOnHours;
  d.temperature = h.temperature;
  d.powerCycles = h.powerCycles;
  d.unsafeShutdowns = h.unsafeShutdowns;
  d.bytesRead = h.bytesRead();
  d.bytesWritten = h.bytesWritten();
  return d;
}

DriveHealth summarize(const AtaSmart& s, bool solidState) {
  DriveHealth d;
  d.level = DriveHealth::Level::Good;
  const auto addReason = [&](const char* why, DriveHealth::Level level) {
    if (std::find(d.reasons.begin(), d.reasons.end(), why) == d.reasons.end()) d.reasons.emplace_back(why);
    if (static_cast<int>(level) > static_cast<int>(d.level)) d.level = level;
  };
  for (const auto& a : s.attributes) {
    if (a.failingNow())
      addReason("failing attribute", a.prefail() ? DriveHealth::Level::Bad : DriveHealth::Level::Warning);
    else if (a.failedInPast())
      addReason("failed in the past", DriveHealth::Level::Warning);
  }
  if (const auto* a = find(s, 5); a && a->raw > 0) addReason("reallocated sectors", DriveHealth::Level::Warning);
  if (const auto* a = find(s, 197); a && a->raw > 0) addReason("pending sectors", DriveHealth::Level::Warning);
  if (const auto* a = find(s, 198); a && a->raw > 0) addReason("uncorrectable sectors", DriveHealth::Level::Warning);
  if (s.selfTestStatus != 0 && s.selfTestStatus != 15 && s.selfTestStatus != 1 && s.selfTestStatus != 2)
    addReason("self-test failed", DriveHealth::Level::Warning);  // 1 aborted by host, 2 interrupted by reset

  if (const auto* a = find(s, 9)) d.powerOnHours = static_cast<double>(ataRawValue(*a));
  if (const auto* a = find(s, 12)) d.powerCycles = static_cast<double>(a->raw);
  if (const auto* a = find(s, 174)) d.unsafeShutdowns = static_cast<double>(a->raw);
  if (const auto* a = find(s, 194); a && ataRawValue(*a) > 0 && ataRawValue(*a) < 128)
    d.temperature = static_cast<double>(ataRawValue(*a));
  else if (const auto* b = find(s, 190); b && ataRawValue(*b) > 0 && ataRawValue(*b) < 128)
    d.temperature = static_cast<double>(ataRawValue(*b));
  if (solidState) {
    // The normalised value of these counts down from 100 as the flash wears.
    for (int id : {231, 233, 202, 177, 169, 173}) {
      const auto* a = find(s, id);
      if (!a || a->value > 100 || a->value == 0) continue;
      d.wearPercent = 100 - a->value;
      break;
    }
    if (std::isfinite(d.wearPercent) && d.wearPercent >= 100) addReason("endurance used", DriveHealth::Level::Warning);
  }
  return d;
}

std::optional<int> ataSenseCount(const std::vector<uint8_t>& sense) {
  if (sense.size() < 8) return std::nullopt;
  const unsigned format = sense[0] & 0x7fU;
  if (format == 0x72 || format == 0x73) {
    // Descriptors after the 8-byte header; 09h is the ATA Status Return one.
    const size_t end = std::min(sense.size(), size_t{8} + sense[7]);
    for (size_t o = 8; o + 1 < end;) {
      const size_t len = size_t{2} + sense[o + 1];
      if (sense[o] == 0x09 && o + 5 < end) return sense[o + 5];
      o += len;
    }
    return std::nullopt;
  }
  // Fixed format: the information field carries error, status, device, count.
  if ((format == 0x70 || format == 0x71) && sense.size() >= 7) return sense[6];
  return std::nullopt;
}

std::string toHex(const std::vector<uint8_t>& bytes) {
  static const char* const kDigits = "0123456789abcdef";
  std::string out;
  out.reserve(bytes.size() * 2);
  for (uint8_t b : bytes) {
    out += kDigits[b / 16];
    out += kDigits[b % 16];
  }
  return out;
}

std::optional<std::vector<uint8_t>> fromHex(const std::string& hex) {
  if (hex.size() % 2 != 0) return std::nullopt;
  const auto digit = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
  };
  std::vector<uint8_t> out;
  out.reserve(hex.size() / 2);
  for (size_t i = 0; i < hex.size(); i += 2) {
    const int hi = digit(hex[i]), lo = digit(hex[i + 1]);
    if (hi < 0 || lo < 0) return std::nullopt;
    out.push_back(static_cast<uint8_t>(hi * 16 + lo));
  }
  return out;
}

}  // namespace lhw
