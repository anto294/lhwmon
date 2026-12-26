#include "DrmUsage.h"
#include "Privileged.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

const std::string kSlot = "0000:00:02.0";

// As i915 writes it.
std::string i915(int client, uint64_t render, uint64_t video) {
  return "pos:\t0\nflags:\t02100002\nmnt_id:\t26\nino:\t632\ndrm-driver:\ti915\ndrm-client-id:\t" +
         std::to_string(client) + "\ndrm-pdev:\t0000:00:02.0\ndrm-total-system0:\t4096 KiB\ndrm-engine-render:\t" +
         std::to_string(render) + " ns\ndrm-engine-copy:\t0 ns\ndrm-engine-video:\t" + std::to_string(video) +
         " ns\ndrm-engine-capacity-video:\t2\ndrm-engine-video-enhance:\t0 ns";
}
std::string xe(int client, uint64_t cycles, uint64_t total) {
  return "drm-driver:\txe\ndrm-client-id:\t" + std::to_string(client) + "\ndrm-pdev:\t0000:03:00.0\ndrm-cycles-rcs:\t" +
         std::to_string(cycles) + "\ndrm-total-cycles-rcs:\t" + std::to_string(total) +
         "\ndrm-cycles-ccs:\t0\ndrm-total-cycles-ccs:\t" + std::to_string(total) + "\ndrm-engine-capacity-ccs:\t4";
}

// A computer with two cards, and what programs have them open.
struct Programs {
  test::FakeRoot r;
  Programs() {
    for (const auto& [slot, card, node] :
         {std::tuple{"0000:00:02.0", "card1", "renderD128"}, {"0000:03:00.0", "card0", "renderD129"}}) {
      const std::string device = std::string("/sys/devices/pci0000:00/") + slot;
      r.mkdir(device);
      r.link(std::string("/sys/class/drm/") + card + "/device", device);
      r.link(std::string("/sys/class/drm/") + node + "/device", device);
    }
    r.put("/proc/uptime", "1 1");
    r.put("/proc/self/fd/none", "");
  }
  void open(int pid, int fd, const std::string& node, const std::string& info) const {
    const std::string p = "/proc/" + std::to_string(pid);
    r.link(p + "/fd/" + std::to_string(fd), "/dev/dri/" + node);
    tell(pid, fd, info);
  }
  void tell(int pid, int fd, const std::string& info) const {
    r.put("/proc/" + std::to_string(pid) + "/fdinfo/" + std::to_string(fd), info);
  }
};

}  // namespace

TEST(drm_fdinfo_text) {
  const auto a = parseDrmClient(i915(7, 1000, 50), kSlot);
  CHECK(a.has_value());
  CHECK_EQ(a->id, std::string("7"));
  CHECK_EQ(a->engines.size(), size_t(4));
  CHECK_EQ(a->engines.at("render").busy, uint64_t(1000));
  CHECK_EQ(a->engines.at("video").capacity, 2);
  CHECK_EQ(a->engines.at("video-enhance").capacity, 1);
  CHECK(!parseDrmClient(i915(7, 1000, 50), "0000:03:00.0"));   // of another card
  CHECK(!parseDrmClient("pos:\t0\nflags:\t02\n", kSlot));      // not of a card at all
  CHECK(!parseDrmClient("drm-pdev:\t0000:00:02.0\n", kSlot));  // no number to know it by
  const auto b = parseDrmClient(xe(3, 40, 1000), "0000:03:00.0");
  CHECK_EQ(b->engines.at("render").busy, uint64_t(40));
  CHECK_EQ(b->engines.at("render").total, uint64_t(1000));
  CHECK_EQ(b->engines.at("compute").capacity, 4);
}

TEST(drm_load_from_the_programs) {
  const Programs p;
  const SysFs fs(p.r.root());
  constexpr uint64_t kMs = 1000000;
  p.open(100, 5, "card1", i915(1, 500 * kMs, 0));
  p.open(200, 9, "renderD128", i915(2, 100 * kMs, 10 * kMs));
  p.open(200, 10, "renderD128", i915(2, 100 * kMs, 10 * kMs));  // the same opening, twice
  p.open(300, 4, "renderD129", xe(9, 0, 0));                    // the other card
  p.r.put("/proc/300/fd/notalink", "");
  DrmClients clients;
  DrmLoad load;
  auto now = clients.read(fs, kSlot, 10);
  CHECK_EQ(now.size(), size_t(2));
  CHECK(load.update(now, 10).empty());  // nothing to compare with yet

  // In one second: 300 + 200 ms of the one render engine, 400 ms on two video ones.
  p.tell(100, 5, i915(1, 800 * kMs, 0));
  for (const int fd : {9, 10}) p.tell(200, fd, i915(2, 300 * kMs, 410 * kMs));
  auto busy = load.update(clients.read(fs, kSlot, 11), 11);
  CHECK_NEAR(busy.at("render"), 50, 1e-6);
  CHECK_NEAR(busy.at("video"), 20, 1e-6);
  CHECK_NEAR(busy.at("copy"), 0, 1e-6);

  // A counter that goes back for a moment is not time given back.
  p.tell(100, 5, i915(1, 700 * kMs, 0));
  busy = load.update(clients.read(fs, kSlot, 12), 12);
  CHECK_NEAR(busy.at("render"), 0, 1e-6);
  p.tell(100, 5, i915(1, 900 * kMs, 0));
  busy = load.update(clients.read(fs, kSlot, 13), 13);
  CHECK_NEAR(busy.at("render"), 10, 1e-6);

  // A program that has just come has no share yet; one that went, none any more.
  p.open(400, 3, "card1", i915(5, 9000 * kMs, 0));
  std::filesystem::remove_all(p.r.root() + "/proc/100");
  CHECK_EQ(clients.read(fs, kSlot, 13.5).size(), size_t(1));  // not looked for every time
  now = clients.read(fs, kSlot, 16);
  CHECK_EQ(now.size(), size_t(2));
  busy = load.update(now, 16);
  CHECK_NEAR(busy.at("render"), 0, 1e-6);
}

TEST(drm_load_in_cycles) {
  DrmLoad load;
  const std::string slot = "0000:03:00.0";
  load.update({*parseDrmClient(xe(1, 1000, 100000), slot), *parseDrmClient(xe(2, 0, 100000), slot)}, 1);
  // Of the clock of the card, whatever time has gone by here.
  const auto busy =
      load.update({*parseDrmClient(xe(1, 5000, 120000), slot), *parseDrmClient(xe(2, 1000, 110000), slot)}, 99);
  CHECK_NEAR(busy.at("render"), 30, 1e-6);  // 4000 of 20000, and 1000 of 10000
}

TEST(drm_clients_in_one_line) {
  const auto a = *parseDrmClient(i915(7, 1000, 50), kSlot), idle = *parseDrmClient(i915(8, 0, 0), kSlot);
  const std::string line = formatDrmClients({a, idle});
  CHECK_EQ(line, std::string("7,render=1000/0/1,video=50/0/2"));  // the idle one has nothing to say
  const auto back = parseDrmClients(line);
  CHECK_EQ(back.size(), size_t(1));
  CHECK_EQ(back[0].engines.at("video").busy, uint64_t(50));
  CHECK_EQ(back[0].engines.at("video").capacity, 2);
  CHECK(parseDrmClients("").empty());
  CHECK(parseDrmClients("x,render=1/2/3 ,,, =").empty());
  CHECK(parseDrmClients("5,render,=/,copy=1/2").front().engines.empty());
  // However many programs there are, the answer fits the pipe.
  std::vector<DrmClient> many(5000, a);
  for (size_t i = 0; i < many.size(); i++) many[i].id = std::to_string(100000 + i);
  CHECK(formatDrmClients(many).size() < 40 * 1024);
  for (const char* good : {"0000:00:02.0", "0001:af:1f.7"}) CHECK(validPciSlot(good));
  for (const char* bad : {"", "0000:00:02", "0000:00:02.0 ", "../0:00:02.0", "0000-00:02.0"}) CHECK(!validPciSlot(bad));
}

TEST(drm_clients_through_the_helper) {
  const Programs p;
  p.open(100, 5, "card1", i915(1, 500, 0));
  priv::Executor ex{SysFs(p.r.root())};
  const std::string answer = ex.handle("gpu-clients 0000:00:02.0");
  CHECK(answer.rfind("ok ", 0) == 0);
  CHECK(answer.find(" 1,render=500/0/1") != std::string::npos);
  const std::string other = ex.handle("gpu-clients 0000:03:00.0");  // nobody has it open
  CHECK(other.rfind("ok ", 0) == 0);
  CHECK(other.find(',') == std::string::npos);
  for (const char* bad : {"gpu-clients", "gpu-clients ../../etc", "gpu-clients 0000:00:02.0 x"})
    CHECK(ex.handle(bad).rfind("err ", 0) == 0);
  CHECK(ex.handle("bg gpu-clients 0000:00:02.0").rfind("ok ", 0) == 0);
}
