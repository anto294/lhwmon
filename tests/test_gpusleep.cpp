#include "DeviceTree.h"
#include "GpuSleep.h"
#include "TestSupport.h"

using namespace lhw;
using Read = GpuSleep::Read;

namespace {

const char* const kCard = "/sys/devices/pci0000:00/0000:00:01.0/0000:01:00.0";

struct Laptop {
  test::FakeRoot root;
  SysFs fs{root.root()};
  GpuDetails gpu;
  GpuSleep sleep;
  double now = 100;

  Laptop() {
    gpu.devicePath = kCard;
    gpu.driver = "amdgpu";
    status("active");
    root.put(std::string(kCard) + "/power/control", "auto");
    root.put(std::string(kCard) + "/power/autosuspend_delay_ms", "5000");
  }
  void status(const std::string& s) const { root.put(std::string(kCard) + "/power/runtime_status", s); }
  // One second of readings; returns what next() said.
  Read second(double load = 0, bool mayPause = true) {
    const Read r = sleep.next(fs, gpu, now, mayPause);
    if (r == Read::Now) {
      GpuSample s;
      s.load = load;
      sleep.seen(s, now);
    }
    now += 1;
    return r;
  }
  // Seconds until `wanted`, at most `limit`.
  int until(Read wanted, int limit, double load = 0) {
    for (int i = 0; i < limit; i++)
      if (second(load) == wanted) return i;
    return limit;
  }
};

}  // namespace

TEST(gpusleep_idle_card_gets_a_pause) {
  Laptop l;
  CHECK_EQ(l.until(Read::Hold, 60), 5);
  // Longer than the kernel's five seconds, then it would be read again.
  for (int i = 0; i < 6; i++) CHECK(l.second() == Read::Hold);
  // It fell asleep: left alone until something else wakes it.
  l.status("suspended");
  for (int i = 0; i < 100; i++) CHECK(l.second() == Read::Asleep);
  l.status("active");
  CHECK(l.second(40) == Read::Now);
  // Idle again: the next pause comes as soon as the first one did.
  CHECK(l.until(Read::Hold, 60) <= 6);
}

TEST(gpusleep_card_in_use_is_always_read) {
  Laptop l;
  CHECK_EQ(l.until(Read::Hold, 300, 35), 300);
  // A driver that does not report the load still gets its pause.
  CHECK(l.until(Read::Hold, 60, kNaN) < 10);
}

TEST(gpusleep_card_that_cannot_sleep_is_tried_less_often) {
  Laptop l;
  l.until(Read::Hold, 60);
  CHECK_EQ(l.until(Read::Now, 60), 7);
  const int first = l.until(Read::Hold, 3600);
  CHECK(first >= 55 && first <= 65);
  l.until(Read::Now, 60);
  const int second = l.until(Read::Hold, 3600);
  CHECK(second >= 115 && second <= 125);
  int last = 0;
  for (int i = 0; i < 8; i++) {
    l.until(Read::Now, 60);
    last = l.until(Read::Hold, 3600);
  }
  CHECK(last >= 890 && last <= 910);
}

TEST(gpusleep_never_pauses_where_it_makes_no_sense) {
  // Told not to pause: a stability test, a fan curve that follows the card.
  Laptop busy;
  for (int i = 0; i < 100; i++) CHECK(busy.second(0, false) == Read::Now);
  // The card that shows the desktop.
  Laptop boot;
  boot.gpu.bootVga = true;
  CHECK_EQ(boot.until(Read::Hold, 100), 100);
  // Power saving turned off for the card.
  Laptop on;
  on.root.put(std::string(kCard) + "/power/control", "on");
  CHECK_EQ(on.until(Read::Hold, 100), 100);
  // A kernel or a device without runtime power management.
  Laptop none;
  none.status("unsupported");
  CHECK_EQ(none.until(Read::Hold, 100), 100);
  // Asleep is asleep, whoever asks.
  Laptop asleep;
  asleep.status("suspended");
  CHECK(asleep.second(0, false) == Read::Asleep);
}

TEST(gpusleep_nvidia_gets_a_longer_pause) {
  Laptop l;
  l.gpu.driver = "nvidia";
  l.until(Read::Hold, 60);
  CHECK_EQ(l.until(Read::Now, 60), 12);
}

// The link speed is in the device's own registers: reading it wakes it.
TEST(pci_live_state_leaves_a_sleeping_device_alone) {
  Laptop l;
  const std::string slot = "/sys/bus/pci/devices/0000:01:00.0";
  l.root.put(slot + "/current_link_speed", "16.0 GT/s PCIe");
  l.root.put(slot + "/current_link_width", "8");
  l.root.put(slot + "/power_state", "D0");
  l.root.put(slot + "/power/runtime_status", "active");
  CHECK(readPciLiveState(l.fs, "0000:01:00.0").linkNow.known());
  l.root.put(slot + "/power_state", "D3cold");
  l.root.put(slot + "/power/runtime_status", "suspended");
  const PciLiveState s = readPciLiveState(l.fs, "0000:01:00.0");
  CHECK(!s.linkNow.known());
  CHECK_EQ(s.powerState, std::string("D3cold"));
}
