#pragma once

#include <string>
#include <vector>

#include "Hwmon.h"

// Board label profiles: what the Super I/O channels of a known motherboard
// are wired to ("in4" -> "+12V", times 12), and which inputs are not wired
// at all. The data comes from the board configurations users contributed
// to lm-sensors, converted by tools/import-board-profiles.py; a board is
// recognised by its DMI vendor and name.
namespace lhw {

struct BoardChannel {
  const char* attr;   // "in4", "temp3", "fan2"
  const char* label;  // "" = keep the driver's
  double scale;       // reading = raw * scale + offset
  double offset;
  bool ignore;  // not wired on this board
};

struct BoardProfile {
  const char* vendor;               // contained in the DMI board vendor, lower case: "asus", "micro-star"
  const char* source;               // upstream file: "Asus/TUF-GAMING-X570-PLUS.conf"
  std::vector<const char*> boards;  // DMI board names; "MS-7C91" matches MSI's "(MS-7C91)" suffix
  const char* chip;                 // hwmon name: "nct6798"
  std::vector<BoardChannel> channels;
};

const std::vector<BoardProfile>& boardProfiles();

// True when a board name from a profile names this DMI board. Only letters
// and digits are compared, case ignored; a trailing "WIFI" or "CF" on the
// DMI side (Wi-Fi models, Gigabyte's "-CF") is allowed.
bool boardNameMatches(const std::string& profileName, const std::string& dmiBoardName);

// The profile of chip `chipName` on this board, or nullptr.
const BoardProfile* findBoardProfile(const std::string& boardVendor, const std::string& boardName,
                                     const std::string& chipName);

// Applies the matching profiles to the chips: labels, scale and offset
// (limits included), and ignored channels. Returns how many chips got one.
int applyBoardProfiles(const std::string& boardVendor, const std::string& boardName, std::vector<Chip>& chips);

}  // namespace lhw
