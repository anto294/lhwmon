#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "SysFs.h"

// How busy a graphics card is, from what each program has had of its engines
// (/proc/<pid>/fdinfo, Documentation/gpu/drm-usage-stats.rst): for the
// drivers that do not tell the load by themselves, Intel's i915 and xe.
// Without root only the user's own programs can be read, and not even all of
// them: a compositor with a capability of its own (KWin) is closed too.
namespace lhw {

// What one program has had of one kind of engine since it opened the card.
struct DrmEngine {
  uint64_t busy = 0;   // nanoseconds, or cycles when there is a total
  uint64_t total = 0;  // the cycles gone by meanwhile; 0: count in nanoseconds
  int capacity = 1;    // engines of this kind
};
struct DrmClient {
  std::string id;                            // the kernel's, one for each time the card is opened
  std::map<std::string, DrmEngine> engines;  // "render", "compute", "copy", "video", "video-enhance"
};

// One fdinfo text; nullopt when it is not of a graphics card, or of another
// than the one at PCI address `slot`.
std::optional<DrmClient> parseDrmClient(const std::string& text, const std::string& slot);

// The programs that have a card open. Looking for them takes a while (every
// file of every process): done again only every few seconds.
class DrmClients {
 public:
  std::vector<DrmClient> read(const SysFs& fs, const std::string& slot, double now);

 private:
  struct Open {
    std::string info;  // "/proc/<pid>/fdinfo/<fd>"
    std::string slot;  // of the card it is
  };
  std::vector<Open> open_;
  double looked_ = -1;
};

// Percent of the time each kind of engine was busy, between a reading and
// the one before; empty at the first.
class DrmLoad {
 public:
  std::map<std::string, double> update(const std::vector<DrmClient>& clients, double now);

 private:
  std::map<std::string, DrmClient> before_;
  double time_ = -1;
};

// "0000:00:02.0": what a card may be asked for by.
bool validPciSlot(const std::string& slot);
// The clients as one line, for the helper's answer, and back: only what has
// worked at all, so that it stays short.
std::string formatDrmClients(const std::vector<DrmClient>& clients);
std::vector<DrmClient> parseDrmClients(const std::string& line);

}  // namespace lhw
