#include "BoardProfiles.h"

#include <algorithm>
#include <cctype>

namespace lhw {

namespace {

std::string letters(const std::string& s) {
  std::string out;
  for (unsigned char c : s) {
    if (std::isalnum(c)) out += static_cast<char>(std::toupper(c));
  }
  return out;
}

std::string lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}

std::optional<double> mapped(const std::optional<double>& v, const BoardChannel& ch) {
  if (!v) return v;
  return *v * ch.scale + ch.offset;
}

}  // namespace

const std::vector<BoardProfile>& boardProfiles() {
  static const std::vector<BoardProfile> profiles = {
#include "BoardProfilesData.inc"
  };
  return profiles;
}

bool boardNameMatches(const std::string& profileName, const std::string& dmiBoardName) {
  const std::string want = letters(profileName);
  const std::string have = letters(dmiBoardName);
  if (want.empty() || have.empty()) return false;
  // MSI boards by their MS-xxxx code: "MAG B550 TOMAHAWK (MS-7C91)".
  if (want.size() == 6 && want.compare(0, 2, "MS") == 0 && profileName.compare(0, 3, "MS-") == 0)
    return have.find(want) != std::string::npos;
  if (have.compare(0, want.size(), want) != 0) return false;
  const std::string rest = have.substr(want.size());
  return rest.empty() || rest == "WIFI" || rest == "CF" || rest == "WIFICF";
}

const BoardProfile* findBoardProfile(const std::string& boardVendor, const std::string& boardName,
                                     const std::string& chipName) {
  const std::string vendor = lower(boardVendor);
  for (const auto& p : boardProfiles()) {
    if (chipName != p.chip || vendor.find(p.vendor) == std::string::npos) continue;
    for (const char* b : p.boards) {
      if (boardNameMatches(b, boardName)) return &p;
    }
  }
  return nullptr;
}

int applyBoardProfiles(const std::string& boardVendor, const std::string& boardName, std::vector<Chip>& chips) {
  int applied = 0;
  for (auto& chip : chips) {
    const BoardProfile* p = findBoardProfile(boardVendor, boardName, chip.name);
    if (!p) continue;
    applied++;
    chip.profile = p->source;
    for (auto& s : chip.sensors) {
      const auto ch = std::find_if(p->channels.begin(), p->channels.end(),
                                   [&s](const BoardChannel& c) { return s.attr == c.attr; });
      if (ch == p->channels.end()) continue;
      if (*ch->label) {
        s.label = ch->label;
        s.hasLabel = true;
      }
      s.factor = ch->scale;
      s.shift = ch->offset;
      s.min = mapped(s.min, *ch);
      s.max = mapped(s.max, *ch);
      s.crit = mapped(s.crit, *ch);
      s.ignoredByProfile = ch->ignore;
    }
  }
  return applied;
}

}  // namespace lhw
