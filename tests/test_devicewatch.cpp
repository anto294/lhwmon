#include <string>

#include "DeviceWatch.h"
#include "SysFs.h"
#include "TestSupport.h"

using namespace lhw;
using test::FakeRoot;

namespace {

// Which lists are due, as letters: "" none, "cdnpm" all of them.
std::string due(const DeviceWatch::Due& d) {
  std::string out;
  if (d.chips) out += 'c';
  if (d.drives) out += 'd';
  if (d.networks) out += 'n';
  if (d.pci) out += 'p';
  if (d.monitors) out += 'm';
  return out;
}

struct Watched {
  FakeRoot root;
  SysFs fs{root.root()};
  DeviceWatch watch;

  Watched() {
    root.put("/sys/devices/pci0/hwmon/hwmon0/name", "k10temp");
    root.link("/sys/class/hwmon/hwmon0", "/sys/devices/pci0/hwmon/hwmon0");
    root.put("/sys/block/sda/size", "1000");
    root.put("/proc/partitions", "major minor  #blocks  name\n\n   8        0     500 sda\n");
    root.put("/proc/self/mounts", "/dev/sda1 / ext4 rw,relatime 0 0\ntmpfs /tmp tmpfs rw 0 0\n");
    root.put("/sys/class/net/enp1s0/ifindex", "2");
    root.mkdir("/sys/bus/pci/devices/0000:00:01.0");
    root.put("/sys/class/drm/card0-DP-1/status", "disconnected");
  }
  std::string at(double seconds) { return due(watch.check(fs, seconds)); }
};

}  // namespace

TEST(device_watch_is_quiet_until_something_changes) {
  Watched w;
  // The lists were read around now: nothing is due for being there.
  CHECK_EQ(w.at(100), std::string());
  CHECK_EQ(w.at(101), std::string());
  CHECK_EQ(w.at(200), std::string());
  // An empty machine too.
  FakeRoot nothing;
  DeviceWatch watch;
  for (double t : {0.0, 1.0, 5.0, 20.0}) CHECK_EQ(due(watch.check(SysFs(nothing.root()), t)), std::string());
}

TEST(device_watch_looks_again_after_a_change) {
  Watched w;
  w.at(100);
  // A sensor chip; a drive's temperature may be one, so the drives as well.
  w.root.put("/sys/devices/usb1/hwmon/hwmon1/name", "corsaircpro");
  w.root.link("/sys/class/hwmon/hwmon1", "/sys/devices/usb1/hwmon/hwmon1");
  CHECK_EQ(w.at(110), std::string("cd"));
  CHECK_EQ(w.at(110.5), std::string());
  CHECK_EQ(w.at(110.99), std::string("cd"));  // its driver may not have been done
  CHECK_EQ(w.at(112), std::string());
  CHECK_EQ(w.at(113.2), std::string("cd"));
  CHECK_EQ(w.at(117), std::string());
  CHECK_EQ(w.at(118), std::string("cd"));
  CHECK_EQ(w.at(119), std::string());
  CHECK_EQ(w.at(500), std::string());
  // Its number to another chip, between one check and the next.
  std::filesystem::remove(w.root.root() + "/sys/class/hwmon/hwmon1");
  w.root.link("/sys/class/hwmon/hwmon1", "/sys/devices/pci0/hwmon/hwmon0");
  CHECK_EQ(w.at(501), std::string("cd"));
  // Checks far apart: what they skipped is due once.
  CHECK_EQ(w.at(560), std::string("cd"));
  CHECK_EQ(w.at(561), std::string());
}

TEST(device_watch_drives) {
  Watched w;
  const std::string table = w.fs.readText("/proc/partitions").value();
  const std::string mounts = w.fs.readText("/proc/self/mounts").value();
  w.at(0);
  // A stick, then its partition, then its file system where it is mounted.
  w.root.put("/sys/block/sdb/size", "2000");
  CHECK_EQ(w.at(10), std::string("d"));
  w.root.put("/proc/partitions", table + "\n   8       16    1000 sdb\n   8       17     999 sdb1\n");
  CHECK_EQ(w.at(10.2), std::string("d"));
  w.root.put("/proc/self/mounts", mounts + "\n/dev/sdb1 /run/media/me/STICK vfat rw 0 0\n");
  CHECK_EQ(w.at(10.4), std::string("d"));
  w.at(100);
  // Errors on it: the kernel makes it read-only.
  w.root.put("/proc/self/mounts", mounts + "\n/dev/sdb1 /run/media/me/STICK vfat ro 0 0\n");
  CHECK_EQ(w.at(101), std::string("d"));
  w.at(200);
  // What is on no drive does not count.
  w.root.put("/proc/self/mounts",
             mounts + "\n/dev/sdb1 /run/media/me/STICK vfat ro 0 0\noverlay /merged overlay rw 0 0\n");
  CHECK_EQ(w.at(201), std::string());
  // In a sandbox the mounts are its own.
  w.fs.setHostRoot("/run/host");
  w.at(202);
  w.at(300);
  w.root.put("/proc/self/mounts", mounts);
  CHECK_EQ(w.at(301), std::string());
}

TEST(device_watch_networks_and_pci) {
  Watched w;
  w.at(0);
  w.root.put("/sys/class/net/wlan0/ifindex", "3");
  CHECK_EQ(w.at(10), std::string("n"));
  w.at(100);
  // Out and in again: the same name, another adapter for the kernel.
  w.root.put("/sys/class/net/wlan0/ifindex", "4");
  CHECK_EQ(w.at(101), std::string("n"));
  w.at(200);
  w.root.mkdir("/sys/bus/pci/devices/0000:05:00.0");
  CHECK_EQ(w.at(201), std::string("p"));
}

TEST(device_watch_monitors) {
  Watched w;
  w.at(0);
  // Looked at every few seconds only.
  w.root.put("/sys/class/drm/card0-DP-1/status", "connected");
  w.root.put("/sys/class/drm/card0-DP-1/edid", "first");
  CHECK_EQ(w.at(1), std::string());
  CHECK_EQ(w.at(3), std::string("m"));
  w.at(100);
  // Another one on the same connector.
  w.root.put("/sys/class/drm/card0-DP-1/edid", "second");
  CHECK_EQ(w.at(104), std::string("m"));
  w.at(200);
  CHECK_EQ(w.at(300), std::string());
}
