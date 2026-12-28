#include "Memory.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "Storage.h"

namespace lhw {

namespace {

// "\040" in /proc/swaps paths (octal escapes for blanks) -> ' '.
std::string unescapeOctal(const std::string& s) {
  std::string out;
  for (size_t i = 0; i < s.size(); i++) {
    const auto octal = [&](size_t k) { return k < s.size() && s[k] >= '0' && s[k] <= '7'; };
    if (s[i] == '\\' && octal(i + 1) && octal(i + 2) && octal(i + 3)) {
      out += static_cast<char>((s[i + 1] - '0') * 64 + (s[i + 2] - '0') * 8 + (s[i + 3] - '0'));
      i += 3;
    } else {
      out += s[i];
    }
  }
  return out;
}

uint64_t toU64(const std::string& s) {
  char* end = nullptr;
  const unsigned long long v = std::strtoull(s.c_str(), &end, 10);
  return end && *end == '\0' ? v : 0;
}

}  // namespace

std::vector<std::pair<std::string, uint64_t>> parseMemInfoFields(const std::string& text) {
  std::vector<std::pair<std::string, uint64_t>> out;
  for (const std::string& line : splitLines(text)) {
    const auto colon = line.find(':');
    if (colon == std::string::npos || colon == 0) continue;
    std::istringstream in(line.substr(colon + 1));
    uint64_t v = 0;
    if (!(in >> v)) continue;
    std::string unit;
    in >> unit;
    if (unit == "kB") v *= 1024;
    out.emplace_back(line.substr(0, colon), v);
  }
  return out;
}

std::vector<SwapDevice> parseSwaps(const std::string& text) {
  std::vector<SwapDevice> out;
  for (const std::string& line : splitLines(text)) {
    std::istringstream in(line);
    std::string path, type, size, used, prio;
    if (!(in >> path >> type >> size >> used >> prio)) continue;
    if (path == "Filename") continue;  // header
    SwapDevice d;
    d.path = unescapeOctal(path);
    d.type = type;
    d.size = toU64(size) * 1024;
    d.used = toU64(used) * 1024;
    char* end = nullptr;
    const long prioValue = std::strtol(prio.c_str(), &end, 10);
    if (end && *end == '\0') d.priority = static_cast<int>(prioValue);
    out.push_back(d);
  }
  return out;
}

std::vector<SwapDevice> readSwaps(const SysFs& fs) {
  auto text = fs.readText("/proc/swaps");
  return text ? parseSwaps(*text) : std::vector<SwapDevice>{};
}

std::vector<ZramDevice> readZram(const SysFs& fs) {
  std::vector<ZramDevice> out;
  for (const std::string& name : fs.list("/sys/block")) {
    if (!startsWith(name, "zram")) continue;
    const std::string dir = "/sys/block/" + name;
    ZramDevice z;
    z.name = name;
    z.diskSize = static_cast<uint64_t>(std::max<int64_t>(0, fs.readInt(dir + "/disksize").value_or(0)));
    if (z.diskSize == 0) continue;  // not initialised
    // "lzo-rle lzo lz4 [zstd]": the bracketed one is in use.
    if (auto algos = fs.readText(dir + "/comp_algorithm")) {
      const auto open = algos->find('['), close = algos->find(']');
      if (open != std::string::npos && close != std::string::npos && close > open)
        z.algorithm = algos->substr(open + 1, close - open - 1);
    }
    // orig_data_size compr_data_size mem_used_total mem_limit mem_used_max ...
    if (auto mm = fs.readText(dir + "/mm_stat")) {
      std::istringstream in(*mm);
      in >> z.original >> z.compressed >> z.memUsed >> z.memLimit;
    }
    out.push_back(z);
  }
  return out;
}

std::optional<ZswapInfo> readZswap(const SysFs& fs) {
  const std::string dir = "/sys/module/zswap/parameters";
  auto enabled = fs.readText(dir + "/enabled");
  if (!enabled) return std::nullopt;
  ZswapInfo z;
  z.enabled = *enabled == "Y" || *enabled == "1";
  z.compressor = fs.readText(dir + "/compressor").value_or("");
  z.zpool = fs.readText(dir + "/zpool").value_or("");
  z.maxPoolPercent = static_cast<int>(fs.readInt(dir + "/max_pool_percent").value_or(0));
  return z;
}

InstalledMemory readInstalledMemory(const SysFs& fs) {
  InstalledMemory m;
  const auto properties = parseUdevProperties(fs.readText("/run/udev/data/+dmi:id").value_or(""));
  const auto text = [&properties](const std::string& key) {
    const auto it = properties.find(key);
    return it == properties.end() ? std::string() : it->second;
  };
  bool same = true;
  for (int i = 0; i < 256; i++) {
    const std::string device = "MEMORY_DEVICE_" + std::to_string(i) + "_";
    const uint64_t size = std::strtoull(text(device + "SIZE").c_str(), nullptr, 10);
    if (size == 0) continue;  // an empty slot, or none
    const std::string type = text(device + "TYPE");
    const std::string set = text(device + "CONFIGURED_SPEED_MTS");
    const int speed = std::atoi((set.empty() ? text(device + "SPEED_MTS") : set).c_str());
    if (m.modules > 0 && (type != m.type || speed != m.speed)) same = false;
    m.bytes += size;
    m.modules++;
    m.type = type;
    m.speed = speed;
  }
  // "RAM", "Other", "Unknown": what virtual machines and poor firmware say.
  if (!same || m.type.find("DDR") == std::string::npos) m.type.clear();
  if (!same || m.speed < 100) m.speed = 0;
  return m;
}

// ---- SPD -----------------------------------------------------------------------

std::string jedecManufacturer(uint8_t continuation, uint8_t id) {
  // Bank = continuation codes + 1; bit 7 of both bytes is odd parity.
  const int bank = static_cast<int>(continuation & 0x7Fu) + 1;
  const int code = id;
  struct Entry {
    int bank, code;
    const char* name;
  };
  // Module and DRAM makers seen on PC memory.
  static const Entry table[] = {
      {1, 0x2C, "Micron"},   {1, 0xCE, "Samsung"},   {1, 0xAD, "SK hynix"}, {1, 0x98, "Toshiba"},
      {2, 0x98, "Kingston"}, {3, 0x9E, "Corsair"},   {4, 0x0B, "Nanya"},    {5, 0xCD, "G.Skill"},
      {5, 0xCB, "ADATA"},    {5, 0xEF, "TeamGroup"}, {6, 0x9B, "Crucial"},
  };
  for (const Entry& e : table) {
    if (e.bank == bank && e.code == code) return e.name;
  }
  if (code == 0 || code == 0xFF) return "";
  char buf[48];
  std::snprintf(buf, sizeof buf, "JEDEC bank %d, 0x%02X", bank, code);
  return buf;
}

int speedFromTck(double tckPs) {
  if (!(tckPs > 0)) return 0;
  const double rate = 2e6 / tckPs;
  const double hundred = std::round(rate / 100) * 100;
  if (std::fabs(rate - hundred) / rate < 0.005) return static_cast<int>(hundred);
  // JEDEC grades are multiples of 133.33 MT/s and named truncated: 2666, 2933.
  const double step = 400.0 / 3.0;
  const double grade = std::round(rate / step) * step;
  if (std::fabs(rate - grade) / rate < 0.005) return static_cast<int>(grade);
  return static_cast<int>(std::lround(rate));
}

namespace {

int8_t fine(uint8_t b) { return static_cast<int8_t>(b); }

// Bits [shift, shift + width) of an SPD byte, as `mask` selects them.
int field(uint8_t byte, unsigned shift, unsigned mask) { return static_cast<int>((unsigned{byte} >> shift) & mask); }
// base * 2^n, for widths stored as exponents.
int scaled(unsigned base, int n) { return static_cast<int>(base << static_cast<unsigned>(n)); }
// Little-endian 16-bit value at `at`.
double le16(const std::vector<uint8_t>& s, size_t at) {
  return static_cast<double>(s[at] | (unsigned{s[at + 1]} << 8u));
}
// DDR4 tRAS: upper nibble in one byte, low byte in the next, in 125 ps units.
double tras125(uint8_t upper, uint8_t low) { return static_cast<double>(((upper & 0x0Fu) << 8u) | low) * 125.0; }

// DDR4 rounding (JEDEC "nCK = truncate(tParam / tCK + 0.974)").
int cyclesDdr4(double tPs, double tckPs) {
  return tPs > 0 && tckPs > 0 ? static_cast<int>(std::floor(tPs / tckPs + 0.974)) : 0;
}
// DDR5 rounding (0.3 % guard band, then up).
int cyclesDdr5(double tPs, double tckPs) {
  return tPs > 0 && tckPs > 0 ? static_cast<int>(std::floor(tPs * 0.997 / tckPs)) + 1 : 0;
}

std::string asciiField(const std::vector<uint8_t>& s, size_t from, size_t len) {
  std::string out;
  for (size_t i = from; i < from + len && i < s.size(); i++) {
    const uint8_t c = s[i];
    out += c >= 0x20 && c < 0x7F ? static_cast<char>(c) : ' ';
  }
  return trim(out);
}

int bcd(uint8_t b) {
  const int hi = field(b, 4, 0x0F), lo = field(b, 0, 0x0F);
  return hi <= 9 && lo <= 9 ? hi * 10 + lo : 0;
}

void decodeDate(MemoryModule& m, uint8_t year, uint8_t week) {
  const int y = bcd(year), w = bcd(week);
  if (y > 0 && w >= 1 && w <= 53) {
    m.year = 2000 + y;
    m.week = w;
  }
}

const char* ddr4FormFactor(int t) {
  switch (t) {
    case 1:
      return "RDIMM";
    case 2:
      return "UDIMM";
    case 3:
      return "SO-DIMM";
    case 4:
      return "LRDIMM";
    case 5:
      return "Mini-RDIMM";
    case 6:
      return "Mini-UDIMM";
    case 8:
      return "SO-RDIMM";
    case 9:
      return "SO-UDIMM";
    default:
      return "";
  }
}

const char* ddr5FormFactor(int t) {
  switch (t) {
    case 1:
      return "RDIMM";
    case 2:
      return "UDIMM";
    case 3:
      return "SO-DIMM";
    case 4:
      return "LRDIMM";
    case 5:
      return "CUDIMM";
    case 6:
      return "CSODIMM";
    default:
      return "";
  }
}

void decodeDdr4(const std::vector<uint8_t>& s, MemoryModule& m) {
  m.formFactor = ddr4FormFactor(field(s[3], 0, 0x0F));
  static const int dieMbit[] = {256, 512, 1024, 2048, 4096, 8192, 16384, 32768, 12288, 24576};
  const int capCode = field(s[4], 0, 0x0F);
  const int mbit = capCode < 10 ? dieMbit[capCode] : 0;
  m.dieGbit = mbit / 1024;
  m.chipWidth = scaled(4, field(s[12], 0, 0x07));
  m.ranks = field(s[12], 3, 0x07) + 1;
  m.dataWidth = scaled(8, field(s[13], 0, 0x07));
  m.ecc = field(s[13], 3, 0x03) == 1;
  // 3DS stacks: every die is a logical rank.
  int logicalRanks = m.ranks;
  if (field(s[6], 0, 0x03) == 2) logicalRanks *= field(s[6], 4, 0x07) + 1;
  if (mbit > 0 && m.chipWidth > 0)
    m.sizeBytes = static_cast<uint64_t>(mbit) / 8 * 1024 * 1024 * static_cast<uint64_t>(m.dataWidth / m.chipWidth) *
                  static_cast<uint64_t>(logicalRanks);

  // Timings: medium timebase 125 ps plus a signed fine correction in ps.
  const auto t = [&](size_t mtb, size_t fineAt) { return s[mtb] * 125.0 + fine(s[fineAt]); };
  const double tck = t(18, 125);
  m.jedec.speed = speedFromTck(tck);
  m.jedec.cl = cyclesDdr4(t(24, 123), tck);
  m.jedec.trcd = cyclesDdr4(t(25, 122), tck);
  m.jedec.trp = cyclesDdr4(t(26, 121), tck);
  m.jedec.tras = cyclesDdr4(tras125(s[27], s[28]), tck);
  m.jedec.voltage = 1.2;

  if (s.size() >= 512) {
    m.manufacturer = jedecManufacturer(s[320], s[321]);
    decodeDate(m, s[323], s[324]);
    m.partNumber = asciiField(s, 329, 20);
    m.dramManufacturer = jedecManufacturer(s[350], s[351]);

    // XMP 2.0: header at 384, profiles at 393 and 440.
    if (s[384] == 0x0C && s[385] == 0x4A) {
      m.hasXmp = true;
      for (int p = 0; p < 2; p++) {
        if (field(s[386], static_cast<unsigned>(p), 0x01) == 0) continue;
        const size_t b = p == 0 ? 393 : 440;
        const auto x = [&](size_t mtb, size_t fineAt) { return s[b + mtb] * 125.0 + fine(s[b + fineAt]); };
        MemoryTimings xt;
        const double xtck = x(3, 38);
        xt.speed = speedFromTck(xtck);
        xt.cl = cyclesDdr4(x(8, 37), xtck);
        xt.trcd = cyclesDdr4(x(9, 36), xtck);
        xt.trp = cyclesDdr4(x(10, 35), xtck);
        xt.tras = cyclesDdr4(tras125(s[b + 11], s[b + 12]), xtck);
        const uint8_t v = s[b];
        xt.voltage = field(v, 7, 0x01) + field(v, 0, 0x7F) / 100.0;
        if (xt.speed > 0) m.xmp.push_back(xt);
      }
    }
  }
}

void decodeDdr5(const std::vector<uint8_t>& s, MemoryModule& m) {
  m.formFactor = ddr5FormFactor(field(s[3], 0, 0x0F));
  static const int dieGbit[] = {0, 4, 8, 12, 16, 24, 32, 48, 64};
  const int densityCode = field(s[4], 0, 0x1F);
  m.dieGbit = densityCode < 9 ? dieGbit[densityCode] : 0;
  static const int diesPerPackage[] = {1, 0, 2, 4, 8, 16, 0, 0};
  const int dies = diesPerPackage[field(s[4], 5, 0x07)];
  m.chipWidth = scaled(4, field(s[6], 5, 0x07));
  m.ranks = field(s[234], 3, 0x07) + 1;
  const int subchannels = field(s[235], 5, 0x03) + 1;
  const int busPerSub = scaled(8, field(s[235], 0, 0x07));
  m.dataWidth = subchannels * busPerSub;
  m.ecc = field(s[235], 3, 0x03) != 0;
  if (m.dieGbit > 0 && dies > 0 && m.chipWidth > 0)
    m.sizeBytes = static_cast<uint64_t>(subchannels) * static_cast<uint64_t>(busPerSub / m.chipWidth) *
                  static_cast<uint64_t>(dies) * static_cast<uint64_t>(m.dieGbit) * (1024ull * 1024 * 1024 / 8) *
                  static_cast<uint64_t>(m.ranks);

  // DDR5 stores timings directly in picoseconds, little endian.
  const auto ps = [&](size_t at) { return le16(s, at); };
  const double tck = ps(20);
  m.jedec.speed = speedFromTck(tck);
  m.jedec.cl = cyclesDdr5(ps(30), tck);
  m.jedec.trcd = cyclesDdr5(ps(32), tck);
  m.jedec.trp = cyclesDdr5(ps(34), tck);
  m.jedec.tras = cyclesDdr5(ps(36), tck);
  m.jedec.voltage = 1.1;

  if (s.size() >= 1024) {
    m.manufacturer = jedecManufacturer(s[512], s[513]);
    decodeDate(m, s[515], s[516]);
    m.partNumber = asciiField(s, 521, 30);
    m.dramManufacturer = jedecManufacturer(s[552], s[553]);
    m.hasXmp = s[0x280] == 0x0C && s[0x281] == 0x4A;
    m.hasExpo = s[0x340] == 'E' && s[0x341] == 'X' && s[0x342] == 'P' && s[0x343] == 'O';
  }
}

}  // namespace

std::optional<MemoryModule> decodeSpd(const std::vector<uint8_t>& spd) {
  if (spd.size() < 256) return std::nullopt;
  MemoryModule m;
  switch (spd[2]) {
    case 0x0B:
      m.type = "DDR3";
      break;
    case 0x0C:
      m.type = "DDR4";
      break;
    case 0x0E:
      m.type = "DDR4E";
      break;
    case 0x10:
      m.type = "LPDDR4";
      break;
    case 0x11:
      m.type = "LPDDR4X";
      break;
    case 0x12:
      m.type = "DDR5";
      break;
    case 0x13:
      m.type = "LPDDR5";
      break;
    case 0x15:
      m.type = "LPDDR5X";
      break;
    default:
      return std::nullopt;
  }
  if (spd[2] == 0x0C)
    decodeDdr4(spd, m);
  else if (spd[2] == 0x12 && spd.size() >= 640)
    decodeDdr5(spd, m);
  return m;
}

namespace {

std::string toHex(const std::vector<uint8_t>& bytes) {
  static const char kDigits[] = "0123456789abcdef";
  std::string out;
  out.reserve(bytes.size() * 2);
  for (const uint8_t b : bytes) {
    out += kDigits[static_cast<unsigned>(b) >> 4U];
    out += kDigits[static_cast<unsigned>(b) & 0x0FU];
  }
  return out;
}

std::optional<std::vector<uint8_t>> fromHex(const std::string& text) {
  if (text.size() % 2 != 0) return std::nullopt;
  const auto digit = [](char c) -> int {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
  };
  std::vector<uint8_t> out(text.size() / 2);
  for (size_t i = 0; i < out.size(); i++) {
    const int hi = digit(text[2 * i]), lo = digit(text[2 * i + 1]);
    if (hi < 0 || lo < 0) return std::nullopt;
    out[i] = static_cast<uint8_t>(hi * 16 + lo);
  }
  return out;
}

constexpr const char* kSpdCacheHeader = "lhwmon-spd-cache 1";

}  // namespace

SpdCache SpdCache::load(const std::string& file) {
  SpdCache cache;
  std::ifstream in(file);
  std::string line;
  if (!std::getline(in, line) || line != kSpdCacheHeader) return cache;
  while (std::getline(in, line)) {
    std::istringstream fields(line);
    std::string dev, identity, image;
    if (!(fields >> dev >> identity >> image)) return {};
    auto id = fromHex(identity), img = fromHex(image);
    if (!id || !img || id->empty() || img->empty()) return {};
    cache.entries[dev] = {std::move(*id), std::move(*img)};
  }
  return cache;
}

bool SpdCache::save(const std::string& file) const {
  // Written aside and renamed: a crash never leaves half a cache.
  const std::string tmp = file + ".tmp";
  {
    std::ofstream out(tmp, std::ios::trunc);
    if (!out) return false;
    out << kSpdCacheHeader << '\n';
    for (const auto& [dev, e] : entries) out << dev << ' ' << toHex(e.identity) << ' ' << toHex(e.image) << '\n';
    if (!out.flush()) return false;
  }
  return std::rename(tmp.c_str(), file.c_str()) == 0;
}

std::vector<uint8_t> spdIdentity(const SysFs& fs, const std::string& eepromPath) {
  const auto type = fs.readBytesAt(eepromPath, 2, 1);
  if (!type || type->size() != 1) return {};
  std::vector<std::pair<size_t, size_t>> ranges;  // offset, count
  if ((*type)[0] == 0x0C) {
    // DDR4: CRCs of blocks 0 and 1, then maker, location, date, serial, part number.
    ranges = {{126, 2}, {254, 2}, {320, 29}};
  } else if ((*type)[0] == 0x12) {
    // DDR5: CRC of the base block, then the same manufacturing fields.
    ranges = {{510, 2}, {512, 39}};
  } else {
    return {};
  }
  std::vector<uint8_t> id = *type;
  for (const auto& [offset, count] : ranges) {
    const auto part = fs.readBytesAt(eepromPath, offset, count);
    if (!part || part->size() != count) return {};
    id.insert(id.end(), part->begin(), part->end());
  }
  return id;
}

std::vector<MemoryModule> readMemoryModules(const SysFs& fs, SpdCache* cache, bool* cacheChanged) {
  std::vector<MemoryModule> out;
  std::map<std::string, SpdCache::Entry> seen;
  const std::string base = "/sys/bus/i2c/devices/";
  for (const std::string& dev : fs.list(base)) {
    const std::string name = fs.readText(base + dev + "/name").value_or("");
    if (name != "ee1004" && name != "spd5118") continue;
    const std::string eeprom = base + dev + "/eeprom";
    std::optional<std::vector<uint8_t>> bytes;
    std::vector<uint8_t> identity;
    if (cache) {
      identity = spdIdentity(fs, eeprom);
      const auto hit = cache->entries.find(dev);
      if (!identity.empty() && hit != cache->entries.end() && hit->second.identity == identity)
        bytes = hit->second.image;
    }
    if (!bytes) bytes = fs.readBytes(eeprom, 1024);
    if (!bytes) continue;
    if (cache && !identity.empty()) seen[dev] = {identity, *bytes};
    auto m = decodeSpd(*bytes);
    if (!m) continue;
    m->device = dev;
    // "1-0050": bus 1, address 0x50.
    const auto dash = dev.find('-');
    if (dash == std::string::npos) continue;
    const std::string bus = dev.substr(0, dash);
    const std::string addrText = dev.substr(dash + 1);
    char* end = nullptr;
    const long addr = std::strtol(addrText.c_str(), &end, 16);
    if (addrText.empty() || !end || *end != '\0') continue;
    m->slot = static_cast<int>(addr) - 0x50;
    if (name == "spd5118") {
      // The SPD5 hub carries the thermal sensor itself.
      m->sensorDevice = fs.linkTarget(base + dev);
    } else {
      // DDR4: a JC-42.4 sensor at 0x18 + the same offset on the same bus.
      char sensor[32];
      std::snprintf(sensor, sizeof sensor, "%s-%04x", bus.c_str(), 0x18 + m->slot);
      if (fs.readText(base + sensor + "/name").value_or("") == "jc42") m->sensorDevice = fs.linkTarget(base + sensor);
    }
    out.push_back(*m);
  }
  std::sort(out.begin(), out.end(), [](const MemoryModule& a, const MemoryModule& b) {
    return a.device.size() != b.device.size() ? a.device.size() < b.device.size() : a.device < b.device;
  });
  if (cache) {
    // Only the modules present now: a removed one leaves the cache too.
    const auto same = [](const auto& a, const auto& b) {
      return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](const auto& x, const auto& y) {
               return x.first == y.first && x.second.identity == y.second.identity && x.second.image == y.second.image;
             });
    };
    const bool changed = !same(cache->entries, seen);
    cache->entries = std::move(seen);
    if (cacheChanged) *cacheChanged = changed;
  }
  return out;
}

}  // namespace lhw
