#include "Edid.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace lhw {

namespace {

// Detailed timing descriptor (18 bytes) -> mode; false for display descriptors.
struct Timing {
  int width = 0, height = 0, widthMm = 0, heightMm = 0;
  double refresh = 0;
  bool interlaced = false;
};
bool parseTiming(const uint8_t* d, Timing& t) {
  const unsigned clock = d[0] | (static_cast<unsigned>(d[1]) << 8U);  // 10 kHz units
  if (clock == 0) return false;
  const unsigned hActive = d[2] | ((d[4] & 0xF0U) << 4U);
  const unsigned hBlank = d[3] | ((d[4] & 0x0FU) << 8U);
  const unsigned vActive = d[5] | ((d[7] & 0xF0U) << 4U);
  const unsigned vBlank = d[6] | ((d[7] & 0x0FU) << 8U);
  t.width = static_cast<int>(hActive);
  t.height = static_cast<int>(vActive);
  t.widthMm = static_cast<int>(d[12] | ((d[14] & 0xF0U) << 4U));
  t.heightMm = static_cast<int>(d[13] | ((d[14] & 0x0FU) << 8U));
  t.interlaced = (d[17] & 0x80U) != 0;
  const double total = static_cast<double>(hActive + hBlank) * (vActive + vBlank);
  if (total > 0) t.refresh = clock * 10000.0 / total;
  if (t.interlaced) {
    t.height *= 2;
    t.refresh *= 2;
  }
  return true;
}

std::string descriptorText(const uint8_t* d) {
  std::string s;
  for (int i = 5; i < 18; i++) {
    const char c = static_cast<char>(d[i]);
    if (c == '\n' || c == 0) break;
    s += (c >= 32 && c < 127) ? c : ' ';
  }
  return trim(s);
}

void scanCta(const uint8_t* b, EdidInfo& e) {
  const unsigned dtdStart = b[2];
  if (dtdStart >= 4 && dtdStart <= 127) {
    // Data block collection.
    unsigned at = 4;
    while (at < dtdStart) {
      const unsigned tag = b[at] >> 5U, len = b[at] & 0x1FU;
      if (at + 1 + len > dtdStart) break;
      const uint8_t* p = b + at + 1;
      if (tag == 3 && len >= 3) {  // vendor specific, OUI little-endian
        const unsigned oui = p[0] | (static_cast<unsigned>(p[1]) << 8U) | (static_cast<unsigned>(p[2]) << 16U);
        if (oui == 0xC45DD8) e.hdmiForum = true;
        if (oui == 0x00001A) e.freesync = true;
      } else if (tag == 7 && len >= 1 && p[0] == 6) {
        e.hdr = true;  // HDR static metadata
      }
      at += 1 + len;
    }
    for (unsigned off = dtdStart; off + 18 <= 127; off += 18) {
      Timing t;
      if (!parseTiming(b + off, t)) break;
      e.maxTimingRefresh = std::max(e.maxTimingRefresh, t.refresh);
    }
  }
}

}  // namespace

std::optional<EdidInfo> decodeEdid(const std::vector<uint8_t>& b) {
  static const uint8_t kHeader[8] = {0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00};
  if (b.size() < 128 || !std::equal(kHeader, kHeader + 8, b.begin())) return std::nullopt;
  EdidInfo e;
  const unsigned id = (static_cast<unsigned>(b[8]) << 8U) | b[9];
  for (unsigned shift : {10U, 5U, 0U}) {
    const unsigned letter = (id >> shift) & 0x1FU;
    e.vendorId += (letter >= 1 && letter <= 26) ? static_cast<char>('A' + letter - 1) : '?';
  }
  e.productCode = static_cast<uint16_t>(b[10] | (static_cast<unsigned>(b[11]) << 8U));
  e.versionMajor = b[18];
  e.versionMinor = b[19];
  if (b[16] == 0xFF) {
    e.modelYear = true;
  } else if (b[16] <= 54) {
    e.week = b[16];
  }
  e.year = 1990 + b[17];
  e.digital = (b[20] & 0x80U) != 0;
  if (e.digital && (e.versionMajor > 1 || e.versionMinor >= 4)) {
    static const int kDepth[] = {0, 6, 8, 10, 12, 14, 16, 0};
    e.bitDepth = kDepth[(static_cast<unsigned>(b[20]) >> 4U) & 0x7U];
    static const char* const kIface[] = {"", "DVI", "HDMI", "HDMI", "MDDI", "DisplayPort"};
    const unsigned i = b[20] & 0xFU;
    if (i < 6) e.interface = kIface[i];
  }
  e.widthMm = b[21] * 10;
  e.heightMm = b[22] * 10;
  if (b[23] != 0xFF) e.gamma = (b[23] + 100) / 100.0;

  bool preferred = false;
  for (int off = 54; off <= 108; off += 18) {
    const uint8_t* d = b.data() + off;
    Timing t;
    if (parseTiming(d, t)) {
      e.maxTimingRefresh = std::max(e.maxTimingRefresh, t.refresh);
      if (!preferred) {
        preferred = true;
        e.width = t.width;
        e.height = t.height;
        e.refresh = t.refresh;
        e.interlaced = t.interlaced;
        // The timing's size is in mm, more precise than the base block's cm.
        if (t.widthMm > 0 && t.heightMm > 0 && t.widthMm < 4000 && t.heightMm < 4000) {
          e.widthMm = t.widthMm;
          e.heightMm = t.heightMm;
        }
      }
      continue;
    }
    switch (d[3]) {
      case 0xFC:
        e.name = descriptorText(d);
        break;
      case 0xFD: {
        // Range limits; offset flags add 255 for rates above 255 Hz (EDID 1.4).
        const unsigned flags = d[4];
        e.minRefresh = d[5] + ((flags & 0x1U) ? 255 : 0);
        e.maxRefresh = d[6] + ((flags & 0x2U) ? 255 : 0);
        break;
      }
      default:
        break;
    }
  }
  if (e.widthMm > 0 && e.heightMm > 0)
    e.diagonalInches = std::sqrt(double(e.widthMm) * e.widthMm + double(e.heightMm) * e.heightMm) / 25.4;

  e.extensions = b[126];
  for (size_t block = 1; block <= static_cast<size_t>(e.extensions) && (block + 1) * 128 <= b.size(); block++) {
    const uint8_t* x = b.data() + block * 128;
    if (x[0] == 0x02) scanCta(x, e);
  }
  return e;
}

std::string pnpVendor(const std::string& text, const std::string& id) {
  if (id.size() != 3) return {};
  const std::string key = id + "\t";
  size_t at = 0;
  while ((at = text.find(key, at)) != std::string::npos) {
    if (at == 0 || text[at - 1] == '\n') {
      const size_t end = text.find('\n', at);
      return trim(text.substr(at + 4, end == std::string::npos ? std::string::npos : end - at - 4));
    }
    at += key.size();
  }
  return {};
}

std::vector<Monitor> readMonitors(const SysFs& fs) {
  std::vector<Monitor> out;
  std::optional<std::string> pnp;
  for (const auto& e : fs.list("/sys/class/drm")) {
    const auto dash = e.find('-');
    if (!startsWith(e, "card") || dash == std::string::npos) continue;
    const std::string dir = "/sys/class/drm/" + e + "/";
    if (trim(fs.readText(dir + "status").value_or("")) != "connected") continue;
    auto bytes = fs.readBytes(dir + "edid", size_t{32} * 1024);
    if (!bytes) continue;
    auto edid = decodeEdid(*bytes);
    if (!edid) continue;
    if (!pnp) {
      pnp = fs.readText("/usr/share/hwdata/pnp.ids", size_t{1024} * 1024);
      if (!pnp) pnp = fs.readText("/usr/share/misc/pnp.ids", size_t{1024} * 1024);
      if (!pnp) pnp = std::string();
    }
    edid->vendor = pnpVendor(*pnp, edid->vendorId);
    Monitor m;
    m.card = e.substr(0, dash);
    m.connector = e.substr(dash + 1);
    m.enabled = trim(fs.readText(dir + "enabled").value_or("")) == "enabled";
    m.edid = std::move(*edid);
    out.push_back(std::move(m));
  }
  return out;
}

bool sameMonitors(const std::vector<Monitor>& a, const std::vector<Monitor>& b) {
  const auto facts = [](const Monitor& m) {
    const EdidInfo& e = m.edid;
    return std::tie(m.card, m.connector, m.enabled, e.vendorId, e.productCode, e.name, e.week, e.year, e.width,
                    e.height, e.refresh, e.maxRefresh);
  };
  return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                    [&facts](const Monitor& x, const Monitor& y) { return facts(x) == facts(y); });
}

}  // namespace lhw
