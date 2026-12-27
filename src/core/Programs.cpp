#include "Programs.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <sstream>

namespace lhw {

namespace {

constexpr int kKernelThreads = 2;    // kthreadd, the parent of them all; in a container, anybody
constexpr size_t kLongestName = 15;  // the kernel cuts them there

bool isNumber(const std::string& s) {
  return !s.empty() && s.size() < 10 && std::all_of(s.begin(), s.end(), [](char c) { return c >= '0' && c <= '9'; });
}

std::string fileName(const std::string& path) { return path.substr(path.rfind('/') + 1); }

bool sameProgram(const ProcessInfo& a, const ProcessInfo& b) {
  // What the file is may be seen of one's own processes alone; of the others
  // there is the name.
  return a.file.empty() || b.file.empty() ? a.file.empty() && b.file.empty() && a.name == b.name : a.file == b.file;
}

}  // namespace

std::optional<ProcessInfo> parseProcessStat(const std::string& text) {
  // "1234 (a (strange) name) S 1 ...": the name may hold anything, brackets too.
  const size_t open = text.find('('), close = text.rfind(')');
  if (open == std::string::npos || close == std::string::npos || close < open) return std::nullopt;
  ProcessInfo p;
  p.pid = std::atoi(text.c_str());
  p.name = text.substr(open + 1, close - open - 1);
  std::istringstream rest(text.substr(close + 1));
  std::string state;
  uint64_t skip = 0, user = 0, system = 0;
  int64_t any = 0;
  rest >> state >> p.parent;
  for (int i = 0; i < 4; i++) rest >> any;   // group, session, terminal, its group: may be -1
  for (int i = 0; i < 5; i++) rest >> skip;  // flags, page faults
  rest >> user >> system;
  for (int i = 0; i < 6; i++) rest >> any;  // children's times, priority, nice, threads, timer
  rest >> p.started;
  if (!rest || p.pid <= 0) return std::nullopt;
  p.ticks = user + system;
  return p;
}

uint64_t parseOwnPages(const std::string& statm) {
  std::istringstream in(statm);
  uint64_t size = 0, resident = 0, shared = 0;
  in >> size >> resident >> shared;
  return in && resident > shared ? resident - shared : 0;
}

void ProgramMeter::reset() {
  before_.clear();
  time_ = -1;
}

ProgramList ProgramMeter::read(const SysFs& fs, double now, int cpus) {
  std::map<int, ProcessInfo> processes;
  for (const std::string& entry : fs.list("/proc")) {
    if (!isNumber(entry)) continue;
    const std::string dir = "/proc/" + entry;
    // It may end at any moment, between one file and the next.
    auto p = parseProcessStat(fs.readText(dir + "/stat").value_or(""));
    if (!p) continue;
    p->ownPages = parseOwnPages(fs.readText(dir + "/statm").value_or(""));
    const auto known = before_.find(p->pid);
    const bool same = known != before_.end() && known->second.started == p->started;
    // Another program may take its place (exec), which has another name then.
    if (same && known->second.name == p->name) {
      p->file = known->second.file;
    } else {
      p->file = fs.readLink(dir + "/exe");
      // Updated while it runs: still the same program.
      static const std::string kGone = " (deleted)";
      if (p->file.size() > kGone.size() && p->file.compare(p->file.size() - kGone.size(), kGone.size(), kGone) == 0)
        p->file.erase(p->file.size() - kGone.size());
    }
    processes.emplace(p->pid, std::move(*p));
  }

  const double seconds = time_ >= 0 ? now - time_ : 0;
  ProgramList out;
  out.all = processes.count(1) > 0;
  const auto threads = processes.find(kKernelThreads);
  const bool withKernel = threads != processes.end() && threads->second.name == "kthreadd";
  std::map<std::pair<bool, std::string>, Program> programs;
  for (const auto& [pid, p] : processes) {
    // Up to the first of the family.
    const ProcessInfo* root = &p;
    for (int steps = 0; steps < 64; steps++) {
      const auto up = processes.find(root->parent);
      if (up == processes.end() || &up->second == root || !sameProgram(*root, up->second)) break;
      root = &up->second;
    }
    const bool kernel = withKernel && (pid == kKernelThreads || p.parent == kKernelThreads);
    std::string name = kernel ? std::string() : root->name;
    // One that was cut short is whole in the name of the file.
    if (const std::string file = fileName(root->file); name.size() == kLongestName && startsWith(file, name))
      name = file;
    Program& program = programs[{kernel, name}];
    program.name = name;
    program.kernel = kernel;
    program.processes++;
    program.memory += p.ownPages * page_;
    if (seconds > 0 && cpus > 0 && hz_ > 0) {
      const auto was = before_.find(pid);
      const bool same = was != before_.end() && was->second.started == p.started && was->second.ticks <= p.ticks;
      // One that has started since then has had all of its time since then.
      const uint64_t ticks = p.ticks - (same ? was->second.ticks : 0);
      if (std::isnan(program.cpu)) program.cpu = 0;
      program.cpu += 100.0 * static_cast<double>(ticks) / (hz_ * seconds * cpus);
    }
  }
  for (auto& [key, program] : programs) {
    if (program.cpu > 100) program.cpu = 100;  // the clocks do not tick together
    out.programs.push_back(std::move(program));
  }
  before_ = std::move(processes);
  time_ = now;
  return out;
}

}  // namespace lhw
