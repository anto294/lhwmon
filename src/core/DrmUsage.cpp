#include "DrmUsage.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <set>
#include <sstream>

namespace lhw {

namespace {

constexpr double kLookAgain = 5;  // seconds

// xe calls the engines by their short names.
std::string engineName(const std::string& name) {
  static const std::map<std::string, std::string> kXe = {
      {"rcs", "render"}, {"ccs", "compute"}, {"bcs", "copy"}, {"vcs", "video"}, {"vecs", "video-enhance"}};
  const auto it = kXe.find(name);
  return it == kXe.end() ? name : it->second;
}

bool digits(const std::string& s) {
  return !s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c) != 0; });
}

uint64_t number(const std::string& s) { return std::strtoull(s.c_str(), nullptr, 10); }

}  // namespace

std::optional<DrmClient> parseDrmClient(const std::string& text, const std::string& slot) {
  DrmClient c;
  bool here = false;
  for (const std::string& line : splitLines(text)) {
    const auto colon = line.find(':');
    if (colon == std::string::npos || !startsWith(line, "drm-")) continue;
    const std::string key = line.substr(4, colon - 4), value = trim(line.substr(colon + 1));
    // The longer names first: "engine-capacity-render" begins like "engine-render".
    if (key == "pdev")
      here = value == slot;
    else if (key == "client-id")
      c.id = value;
    else if (startsWith(key, "engine-capacity-"))
      c.engines[engineName(key.substr(16))].capacity =
          std::max(1, static_cast<int>(std::min<uint64_t>(number(value), 64)));
    else if (startsWith(key, "engine-"))
      c.engines[engineName(key.substr(7))].busy = number(value);
    else if (startsWith(key, "total-cycles-"))
      c.engines[engineName(key.substr(13))].total = number(value);
    else if (startsWith(key, "cycles-"))
      c.engines[engineName(key.substr(7))].busy = number(value);
  }
  if (!here || !digits(c.id)) return std::nullopt;
  return c;
}

std::vector<DrmClient> DrmClients::read(const SysFs& fs, const std::string& slot, double now) {
  if (looked_ < 0 || now - looked_ >= kLookAgain || now < looked_) {
    looked_ = now;
    open_.clear();
    std::map<std::string, std::string> slots;  // "card1" -> its PCI address
    for (const std::string& pid : fs.list("/proc")) {
      if (!digits(pid)) continue;
      const std::string process = "/proc/" + pid;
      for (const std::string& fd : fs.list(process + "/fd")) {
        std::string file = process;
        file += "/fd/";
        file += fd;
        const std::string target = fs.readLink(file);
        const auto dri = target.rfind("/dev/dri/");
        if (dri == std::string::npos) continue;
        const std::string node = target.substr(dri + 9);
        auto it = slots.find(node);
        if (it == slots.end()) it = slots.emplace(node, fs.linkName("/sys/class/drm/" + node + "/device")).first;
        if (!it->second.empty()) open_.push_back({process + "/fdinfo/" + fd, it->second});
      }
    }
  }
  std::vector<DrmClient> out;
  std::set<std::string> seen;  // one opening can be shared between programs
  for (const Open& o : open_) {
    // Not the ones of another card: xe wakes it up to answer.
    if (o.slot != slot) continue;
    auto client = parseDrmClient(fs.readText(o.info).value_or(""), slot);
    if (client && seen.insert(client->id).second) out.push_back(std::move(*client));
  }
  return out;
}

std::map<std::string, double> DrmLoad::update(const std::vector<DrmClient>& clients, double now) {
  std::map<std::string, double> out;
  const double seconds = now - time_;
  const bool first = time_ < 0 || seconds <= 0;
  std::map<std::string, DrmClient> next;
  for (const DrmClient& c : clients) {
    DrmClient& kept = next.emplace(c.id, c).first->second;
    const auto was = before_.find(c.id);
    for (auto& [name, engine] : kept.engines) {
      double& share = out.emplace(name, 0).first->second;
      if (was == before_.end()) continue;
      const auto old = was->second.engines.find(name);
      if (old == was->second.engines.end()) continue;
      // They may go back for a moment: then the larger one stands.
      engine.busy = std::max(engine.busy, old->second.busy);
      const auto busy = static_cast<double>(engine.busy - old->second.busy);
      const double all =
          engine.total > 0 ? static_cast<double>(engine.total) - static_cast<double>(old->second.total) : seconds * 1e9;
      if (all > 0) share += 100.0 * busy / all / engine.capacity;
    }
  }
  before_ = std::move(next);
  time_ = now;
  if (first) return {};
  for (auto& [name, share] : out) share = std::min(share, 100.0);
  return out;
}

bool validPciSlot(const std::string& slot) {
  static const std::string kShape = "xxxx:xx:xx.x";
  if (slot.size() != kShape.size()) return false;
  for (size_t i = 0; i < slot.size(); i++) {
    const auto c = static_cast<unsigned char>(slot[i]);
    if (kShape[i] == 'x' ? std::isxdigit(c) == 0 : slot[i] != kShape[i]) return false;
  }
  return true;
}

std::string formatDrmClients(const std::vector<DrmClient>& clients) {
  constexpr size_t kLongest = 32 * 1024;
  std::string out;
  for (const DrmClient& c : clients) {
    std::ostringstream one;
    for (const auto& [name, e] : c.engines)
      if (e.busy > 0) one << ',' << name << '=' << e.busy << '/' << e.total << '/' << e.capacity;
    const std::string engines = one.str();
    if (engines.empty()) continue;
    if (out.size() + c.id.size() + engines.size() >= kLongest) break;
    if (!out.empty()) out += ' ';
    out += c.id + engines;
  }
  return out;
}

std::vector<DrmClient> parseDrmClients(const std::string& line) {
  std::vector<DrmClient> out;
  std::istringstream in(line);
  for (std::string word; in >> word;) {
    std::istringstream parts(word);
    DrmClient c;
    if (!std::getline(parts, c.id, ',') || !digits(c.id)) continue;
    for (std::string part; std::getline(parts, part, ',');) {
      const auto equals = part.find('='), one = part.find('/'), two = part.find('/', one + 1);
      if (equals == std::string::npos || one == std::string::npos || two == std::string::npos || one < equals) continue;
      DrmEngine e;
      e.busy = number(part.substr(equals + 1));
      e.total = number(part.substr(one + 1));
      e.capacity = std::max(1, static_cast<int>(std::min<uint64_t>(number(part.substr(two + 1)), 64)));
      c.engines[part.substr(0, equals)] = e;
    }
    out.push_back(std::move(c));
  }
  return out;
}

}  // namespace lhw
