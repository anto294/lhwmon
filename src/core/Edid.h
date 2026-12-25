#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "SysFs.h"

// Monitors: the EDID block each connected display sends over its cable,
// read from /sys/class/drm/cardN-<connector>/edid (no root needed).
namespace lhw {

struct EdidInfo {
  std::string vendorId;  // PNP id, "GSM"
  std::string vendor;    // "LG Electronics" when the PNP table knows it
  uint16_t productCode = 0;
  std::string name;        // display product name descriptor, "LG FULL HD"
  int week = 0, year = 0;  // manufacture date (week 0 = not stated)
  bool modelYear = false;  // `year` is the model year, not a manufacture date
  int versionMajor = 0, versionMinor = 0;
  bool digital = false;
  int bitDepth = 0;               // bits per colour, EDID 1.4 digital only
  std::string interface;          // "HDMI", "DisplayPort", "DVI" (EDID 1.4)
  int widthMm = 0, heightMm = 0;  // image size, from the preferred timing or the base block
  double diagonalInches = 0;
  double gamma = 0;
  // Preferred (native) mode.
  int width = 0, height = 0;
  double refresh = 0;  // Hz
  bool interlaced = false;
  // Refresh range from the range limits descriptor (variable refresh
  // displays report their range here), 0 when absent.
  int minRefresh = 0, maxRefresh = 0;
  double maxTimingRefresh = 0;  // fastest detailed timing in any block
  bool hdr = false;             // CTA HDR static metadata block
  bool hdmiForum = false;       // HDMI 2.x vendor block
  bool freesync = false;        // AMD vendor block
  int extensions = 0;
};
// nullopt when the bytes are not an EDID (bad header or too short).
std::optional<EdidInfo> decodeEdid(const std::vector<uint8_t>& edid);

struct Monitor {
  std::string card;       // "card1"
  std::string connector;  // "HDMI-A-1", "DP-2", "eDP-1"
  bool enabled = false;   // the desktop drives it (not just plugged in)
  EdidInfo edid;
};
// Connected displays with a readable EDID; the vendor name is looked up
// in hwdata's pnp.ids when installed.
std::vector<Monitor> readMonitors(const SysFs& fs);
// Whether two readings show the same monitors, on the same connectors.
bool sameMonitors(const std::vector<Monitor>& a, const std::vector<Monitor>& b);

// "LG Electronics" for "GSM" from pnp.ids text, "" if not listed.
std::string pnpVendor(const std::string& pnpIdsText, const std::string& id);

}  // namespace lhw
