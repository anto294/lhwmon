#pragma once

#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "SysFs.h"

// Which programs take the processor and the memory, from /proc/<pid>: what any
// user may read about every process, without root.
namespace lhw {

struct ProcessInfo {
  int pid = 0, parent = 0;
  std::string name;       // as the kernel has it, at most 15 characters
  uint64_t ticks = 0;     // of processor time since it started
  uint64_t started = 0;   // ticks since boot: tells it from another with the same number
  uint64_t ownPages = 0;  // in memory, shared with nobody
  std::string file;       // what it runs, "/usr/lib/firefox/firefox"; "" of other users' processes
};
// The text of /proc/<pid>/stat; nullopt when it is none.
std::optional<ProcessInfo> parseProcessStat(const std::string& text);
// Of /proc/<pid>/statm: the pages in memory less those it may share.
uint64_t parseOwnPages(const std::string& statm);

// A program as people know it: a process with those it started that run the
// same file (a browser and its tabs), and any others of that name.
struct Program {
  std::string name;
  bool kernel = false;  // the threads of the kernel, all together; no name
  int processes = 0;
  double cpu = std::numeric_limits<double>::quiet_NaN();  // % of the whole processor since the reading before
  uint64_t memory = 0;                                    // bytes of its own
};
struct ProgramList {
  std::vector<Program> programs;
  bool all = true;  // false: the system shows only the user's own (hidepid)
};

class ProgramMeter {
 public:
  ProgramMeter(double ticksPerSecond, uint64_t pageSize) : hz_(ticksPerSecond), page_(pageSize) {}
  // `cpus`: how many are online. The first reading has no loads yet.
  ProgramList read(const SysFs& fs, double now, int cpus);
  // What was read before does not count any more.
  void reset();

 private:
  double hz_;
  uint64_t page_;
  std::map<int, ProcessInfo> before_;
  double time_ = -1;
};

}  // namespace lhw
