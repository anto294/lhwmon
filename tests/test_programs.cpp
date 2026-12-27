#include <algorithm>
#include <cmath>
#include <string>

#include "Programs.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

std::string statLine(int pid, const std::string& name, int parent, uint64_t ticks, uint64_t started) {
  return std::to_string(pid) + " (" + name + ") S " + std::to_string(parent) + " 100 100 0 -1 4194560 5 6 7 8 " +
         std::to_string(ticks / 2) + " " + std::to_string(ticks - ticks / 2) + " 3 4 20 0 12 0 " +
         std::to_string(started) + " 1000000 2000 18446744073709551615 1 1 0";
}

struct Computer {
  test::FakeRoot tree;
  SysFs fs{tree.root()};
  ProgramMeter meter{100, 4096};

  // `pages`: in memory, of which 100 may be shared.
  void runs(int pid, const std::string& name, int parent, uint64_t ticks, uint64_t pages = 100,
            const std::string& file = "", uint64_t started = 500) const {
    const std::string dir = "/proc/" + std::to_string(pid);
    tree.put(dir + "/stat", statLine(pid, name, parent, ticks, started));
    tree.put(dir + "/statm", "9999 " + std::to_string(pages) + " 100 1 0 1 0");
    if (!file.empty()) tree.link(dir + "/exe", file);
  }
};

const Program* find(const ProgramList& list, const std::string& name) {
  const auto it = std::find_if(list.programs.begin(), list.programs.end(),
                               [&name](const Program& p) { return !p.kernel && p.name == name; });
  return it == list.programs.end() ? nullptr : &*it;
}

}  // namespace

TEST(process_stat_line) {
  const auto p = parseProcessStat(statLine(4242, "tricky) (name", 17, 1234, 987654));
  CHECK(p.has_value());
  CHECK_EQ(p->pid, 4242);
  CHECK_EQ(p->parent, 17);
  CHECK_EQ(p->name, std::string("tricky) (name"));
  CHECK_EQ(p->ticks, uint64_t{1234});
  CHECK_EQ(p->started, uint64_t{987654});
  for (const char* bad : {"", "12", "12 (cut", "12 (short) S 1 2 3", ") 12 (", "x (name) S 1 2 3 4 5 6 7 8 9 10 11 12"})
    CHECK(!parseProcessStat(bad).has_value());
  CHECK_EQ(parseOwnPages("5000 700 200 10 0 300 0"), uint64_t{500});
  CHECK_EQ(parseOwnPages("5000 200 700 10 0 300 0"), uint64_t{0});
  CHECK_EQ(parseOwnPages(""), uint64_t{0});
}

TEST(programs_of_many_processes) {
  const std::string fox = "/usr/lib/firefox/firefox";
  Computer c;
  c.runs(1, "systemd", 0, 100, 600);
  c.runs(10, "firefox", 1, 1000, 1100, fox);
  c.runs(11, "Web Content", 10, 500, 2100, fox);
  c.runs(12, "Isolated Web Co", 11, 0, 3100, fox);  // started by a tab, not by the browser itself
  c.runs(20, "bash", 1, 10, 200, "/usr/bin/bash");
  c.runs(21, "make", 20, 10, 200, "/usr/bin/make");  // another program, whoever started it
  c.runs(2, "kthreadd", 0, 0, 100);
  c.runs(30, "kworker/0:1", 2, 40);
  c.runs(31, "kswapd0", 2, 60);

  // The first reading has the memory alone.
  auto list = c.meter.read(c.fs, 10, 4);
  CHECK(list.all);
  const Program* browser = find(list, "firefox");
  CHECK(browser != nullptr);
  CHECK_EQ(browser->processes, 3);
  CHECK_EQ(browser->memory, uint64_t{(1000 + 2000 + 3000) * 4096});
  CHECK(std::isnan(browser->cpu));
  CHECK(find(list, "Web Content") == nullptr);
  CHECK(find(list, "bash") != nullptr && find(list, "make") != nullptr);

  // Two seconds later, on four processors: 800 ticks are all of them.
  c.runs(10, "firefox", 1, 1100, 1100);
  c.runs(12, "Isolated Web Co", 11, 300, 3100);
  c.runs(30, "kworker/0:1", 2, 48);
  c.runs(40, "cc1plus", 21, 160, 5100, "/usr/lib/gcc/cc1plus", 1100);  // since the reading before
  list = c.meter.read(c.fs, 12, 4);
  CHECK_NEAR(find(list, "firefox")->cpu, 50, 1e-9);
  CHECK_NEAR(find(list, "cc1plus")->cpu, 20, 1e-9);
  CHECK_NEAR(find(list, "bash")->cpu, 0, 1e-9);
  int kernels = 0;
  for (const Program& p : list.programs) {
    if (!p.kernel) continue;
    kernels++;
    CHECK_EQ(p.processes, 3);
    CHECK_NEAR(p.cpu, 1, 1e-9);
  }
  CHECK_EQ(kernels, 1);
}

TEST(programs_whose_file_is_not_for_us) {
  // Those of root and of other users: their names must do.
  Computer c;
  c.runs(1, "systemd", 0, 0);
  c.runs(50, "nginx", 1, 0, 300);
  c.runs(51, "nginx", 50, 0, 400);
  c.runs(60, "nginx", 1, 0, 500);  // another one, in a container
  c.runs(70, "systemd-resolve", 1, 0, 300, "/usr/lib/systemd/systemd-resolved");
  const auto list = c.meter.read(c.fs, 1, 1);
  CHECK_EQ(find(list, "nginx")->processes, 3);
  // The kernel keeps fifteen letters of a name.
  CHECK(find(list, "systemd-resolved") != nullptr);
}

// There the second process is no kernel's, nor are those it started.
TEST(programs_in_a_container) {
  Computer c;
  c.runs(1, "bash", 0, 0, 200);
  c.runs(2, "node", 1, 0, 300);
  c.runs(3, "worker", 2, 0, 400);
  const auto list = c.meter.read(c.fs, 1, 1);
  CHECK(std::none_of(list.programs.begin(), list.programs.end(), [](const Program& p) { return p.kernel; }));
  CHECK(find(list, "node") != nullptr && find(list, "worker") != nullptr);
}

TEST(programs_come_and_go) {
  Computer c;
  c.runs(100, "game", 1, 5000, 200, "/opt/game");
  auto list = c.meter.read(c.fs, 1, 2);
  CHECK(!list.all);  // no process 1: only one's own are shown (hidepid)

  // Its number is given to another, whose time is all since then.
  c.runs(100, "game", 1, 20, 200, "", 9000);
  list = c.meter.read(c.fs, 2, 2);
  CHECK_NEAR(find(list, "game")->cpu, 10, 1e-9);
  // A clock that stands still, or goes back, gives no load at all.
  CHECK(std::isnan(c.meter.read(c.fs, 2, 2).programs.front().cpu));
  CHECK(std::isnan(c.meter.read(c.fs, 1, 2).programs.front().cpu));
  c.meter.reset();
  CHECK(std::isnan(c.meter.read(c.fs, 50, 2).programs.front().cpu));
  // More than there is: the kernel's ticks and our clock do not go together.
  c.runs(100, "game", 1, 90000, 200, "", 9000);
  CHECK_NEAR(c.meter.read(c.fs, 51, 2).programs.front().cpu, 100, 1e-9);
  // Two that say to have started each other.
  c.runs(7, "loop", 8, 0);
  c.runs(8, "loop", 7, 0);
  CHECK(find(c.meter.read(c.fs, 52, 2), "loop") != nullptr);
}
