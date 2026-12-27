// Devices plugged in and unplugged while lhwmon runs: what the sampler tells,
// and what every page makes of it.

#include <QHostAddress>
#include <QLabel>
#include <QPointer>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QTcpSocket>
#include <QTreeView>
#include <QTreeWidget>
#include <algorithm>
#include <cmath>
#include <functional>

#include "AlertManager.h"
#include "AlertsPage.h"
#include "ChannelPicker.h"
#include "Channels.h"
#include "Clock.h"
#include "Desktop.h"
#include "DesktopPage.h"
#include "GraphsPage.h"
#include "LoggingPage.h"
#include "MainWindow.h"
#include "ProcessorPage.h"
#include "Remote.h"
#include "RemoteService.h"
#include "SensorLogger.h"
#include "SensorPrefs.h"
#include "SensorsPage.h"
#include "SummaryPage.h"
#include "SystemProfile.h"
#include "UiTestSupport.h"
#include "Widgets.h"

using test::Machine;

namespace {

double now() { return static_cast<double>(lhw::bootClockMs()) / 1000.0; }

// What the kernel shows of a few devices, to plug into a machine. The
// sampler may look at any moment: a device is made aside and linked last, and
// goes with its link, so that it is there whole or not at all.
struct Ports {
  const test::FakeRoot& root;

  void remove(const std::string& path) const { std::filesystem::remove(root.root() + path); }
  // In place of what the link pointed to, if it was there.
  void relink(const std::string& path, const std::string& target) const {
    root.link("/new-link", target);
    std::filesystem::rename(root.root() + "/new-link", root.root() + path);
  }

  // A fan controller on USB, with a temperature of its own.
  void plugController(const char* number = "hwmon7") const {
    const std::string device = "/sys/devices/usb1/1-2", hwmon = device + "/hwmon/" + number;
    root.put(hwmon + "/name", "corsaircpro");
    root.put(hwmon + "/temp1_input", "31000");
    root.put(hwmon + "/fan1_input", "1234");
    root.link(hwmon + "/device", device);
    root.link(std::string("/sys/class/hwmon/") + number, hwmon);
  }
  void unplugController(const char* number = "hwmon7") const {
    remove(std::string("/sys/class/hwmon/") + number);
    std::filesystem::remove_all(root.root() + "/sys/devices/usb1/1-2/hwmon");
  }

  void plugStick() const {
    const std::string disk = "/sys/devices/usb1/1-3/block/sdb";
    root.put(disk + "/size", "60063744");
    root.put(disk + "/dev", "8:16");
    root.put(disk + "/removable", "1");
    root.put(disk + "/device/model", "Ultra");
    root.put(disk + "/device/vendor", "SanDisk");
    root.put(disk + "/stat", "100 0 800 10 0 0 0 0 0 10 10");
    root.put(disk + "/sdb1/partition", "1");
    root.put(disk + "/sdb1/dev", "8:17");
    root.put(disk + "/sdb1/size", "60061696");
    root.link("/sys/block/sdb", disk);
  }
  void udevKnowsStick() const {
    root.put("/run/udev/data/b8:17", "E:ID_FS_TYPE=vfat\nE:ID_FS_LABEL=HOLIDAYS");
    root.put("/run/udev/data/b8:16", "E:ID_SERIAL_SHORT=4C530001");  // the one lhwmon waits for
  }
  void mountStick() const {
    root.mkdir("/run/media/me/HOLIDAYS");
    root.put("/proc/self/mounts", "/dev/sdb1 /run/media/me/HOLIDAYS vfat rw 0 0");
  }
  void unmountStick() const { root.put("/proc/self/mounts", "tmpfs /tmp tmpfs rw 0 0"); }
  // Pulled out as it is: the desktop unmounts it when it is gone.
  void unplugStick() const {
    remove("/sys/block/sdb");
    unmountStick();
    remove("/run/udev/data/b8:16");
    remove("/run/udev/data/b8:17");
  }

  void plugAdapter(const std::string& ifindex = "7") const {
    const std::string net = "/sys/devices/usb1/1-4/" + ifindex + "/net/enx001122334455";
    root.put(net + "/ifindex", ifindex);
    root.put(net + "/operstate", "up");
    root.put(net + "/statistics/rx_bytes", "1000");
    root.put(net + "/statistics/tx_bytes", "2000");
    root.mkdir(net + "/device");
    relink("/sys/class/net/enx001122334455", net);
  }
  void unplugAdapter() const { remove("/sys/class/net/enx001122334455"); }

  void plugPci() const {
    const std::string device = "/sys/devices/pci0000:00/0000:05:00.0";
    root.put(device + "/vendor", "0x8086");
    root.put(device + "/device", "0x15f3");
    root.put(device + "/class", "0x020000");
    relink("/sys/bus/pci/devices/0000:05:00.0", device);
  }
  void unplugPci() const { remove("/sys/bus/pci/devices/0000:05:00.0"); }

  void plugMonitor() const {
    std::string edid("\x00\xff\xff\xff\xff\xff\xff\x00\x1e\x6d\x01\x02", 12);
    edid.resize(128);
    edid[18] = 1;
    edid[19] = 4;
    root.put("/sys/class/drm/card1-DP-1/edid", edid, false);
    root.put("/sys/class/drm/card1-DP-1/enabled", "enabled");
    root.put("/sys/class/drm/card1-DP-1/status", "connected");
  }
  void unplugMonitor() const { root.put("/sys/class/drm/card1-DP-1/status", "disconnected"); }

  // Four processors, two to a core; the clock of each is 3000 MHz and its number.
  void processor(int n, bool online) const {
    const std::string cpu = "/sys/devices/system/cpu/cpu" + std::to_string(n), first = std::to_string(n % 2);
    root.put(cpu + "/topology/physical_package_id", "0");
    root.put(cpu + "/topology/core_id", first);
    root.put(cpu + "/topology/core_cpus_list", first + "," + std::to_string(n % 2 + 2));
    root.put(cpu + "/cpufreq/scaling_cur_freq", std::to_string(3000000 + n * 1000));
    if (n > 0) root.put(cpu + "/online", online ? "1" : "0");
  }
  // What the kernel has counted by then: the load of each is always 10 % and
  // ten times its number.
  void counted(const std::vector<int>& online, int time) const {
    std::string text = "cpu  " + std::to_string(time) + " 0 0 " + std::to_string(time) + "\n";
    for (const int n : online)
      text += "cpu" + std::to_string(n) + ' ' + std::to_string(time * (10 + 10 * n)) + " 0 0 " +
              std::to_string(time * (90 - 10 * n)) + '\n';
    root.put("/proc/stat", text, false);
  }
  void governor(const char* name) const { root.put("/sys/devices/system/cpu/cpu0/cpufreq/scaling_governor", name); }
};

// A machine with a drive and a network adapter, read as at the start.
struct Followed {
  Machine m;
  Ports ports{m.root};
  SystemProfile profile;
  std::unique_ptr<Sampler> sampler;
  int namesAsked = 0;  // times the PCI names were read

  Followed() {
    m.root.put("/sys/block/sda/size", "1000215216");
    m.root.put("/sys/block/sda/dev", "8:0");
    m.root.put("/sys/block/sda/device/model", "Samsung SSD 860");
    m.root.put("/sys/block/sda/stat", "100 0 800 10 0 0 0 0 0 10 10");
    m.root.put("/run/udev/data/b8:0", "E:ID_SERIAL_SHORT=S3Z1");
    m.root.put("/proc/self/mounts", "tmpfs /tmp tmpfs rw 0 0");
    m.root.put("/sys/class/net/enp1s0/ifindex", "2");
    m.root.put("/sys/class/net/enp1s0/operstate", "up");
    m.root.put("/sys/class/net/enp1s0/statistics/rx_bytes", "1000");
    m.root.put("/sys/class/net/enp1s0/statistics/tx_bytes", "1000");
    m.root.mkdir("/sys/class/net/enp1s0/device");
    for (const int n : {0, 1, 2, 3}) ports.processor(n, n != 2);
    ports.governor("powersave");
    lhw::DeviceWatch watch;
    watch.check(m.fs, now());
    const lhw::IdDatabase none;
    profile = SystemProfile::read(m.fs, none, none);
    sampler = std::make_unique<Sampler>(m.fs, m.chips);
    sampler->attachGpus(profile.gpuDetails);
    sampler->attachDrives(profile.drives, profile.filesystems);
    sampler->attachNetworks(profile.networks);
    std::vector<std::string> pciSlots;
    for (const auto& d : profile.pciDevices) pciSlots.push_back(d.addr.slot);
    sampler->attachDevices(pciSlots, {}, nullptr);
    sampler->followDevices(std::move(watch), profile, [this] {
      namesAsked++;
      return lhw::IdDatabase();
    });
  }
};

// The snapshots of its sampler, one by one.
struct Told : Followed {
  QObject here;  // receives on this thread
  std::vector<Snapshot> got;
  size_t read = 0;

  Told() {
    QObject::connect(sampler.get(), &Sampler::sampled, &here, [this](const Snapshot& s) { got.push_back(s); });
    sampler->start(100);
  }
  ~Told() { sampler->stop(5000); }
  // The next one where `wanted` is true.
  Snapshot until(const std::function<bool(const Snapshot&)>& wanted) {
    Snapshot out;
    CHECK(test::waitFor([&] {
      for (; read < got.size(); read++) {
        if (!wanted(got[read])) continue;
        out = got[read++];
        return true;
      }
      return false;
    }));
    return out;
  }
};

bool shows(const QWidget& w, const QString& text) {
  const auto labels = w.findChildren<QLabel*>();
  return std::any_of(labels.begin(), labels.end(), [&text](const QLabel* l) { return l->text().contains(text); });
}

// The chips on the Sensors page, as the user sees them.
QStringList chipsShown(const QWidget& w) {
  QStringList out;
  const auto* view = w.findChild<SensorsPage*>()->findChild<QTreeView*>();
  for (int i = 0; i < view->model()->rowCount(); i++) out << view->model()->index(i, 0).data().toString();
  return out;
}

std::string httpGet(quint16 port, const QByteArray& path, const QByteArray& token) {
  QTcpSocket socket;
  QByteArray answer;
  QObject::connect(&socket, &QTcpSocket::readyRead, &socket, [&] { answer += socket.readAll(); });
  socket.connectToHost(QHostAddress(QHostAddress::LocalHost), port);
  CHECK(test::waitFor([&] { return socket.state() == QAbstractSocket::ConnectedState; }));
  socket.write("GET " + path + " HTTP/1.0\r\nAuthorization: Bearer " + token + "\r\n\r\n");
  CHECK(test::waitFor([&] { return socket.state() == QAbstractSocket::UnconnectedState; }));
  answer += socket.readAll();
  return answer.toStdString();
}

}  // namespace

// A new chip goes after the others, whose readings stay where they were: the
// fans that follow them must not find another one there.
TEST(hotplug_a_chip_goes_after_the_others) {
  Told t;
  lhw::SensorSettings settings;
  lhw::SensorCustom custom;
  custom.offset = 5;
  settings.sensors["corsaircpro@1-2/temp1"] = custom;
  t.sampler->setCorrections(settings);
  const Snapshot before = t.until([](const Snapshot&) { return true; });
  CHECK(!before.changes);
  const auto known = before.rawSensors.size();

  t.ports.plugController();
  const Snapshot after = t.until([](const Snapshot& s) { return s.changes != nullptr; });
  CHECK_EQ(after.changes->newChips.size(), size_t(1));
  const lhw::Chip& chip = after.changes->newChips[0];
  CHECK_EQ(chip.id, std::string("corsaircpro@1-2"));
  CHECK_EQ(chip.sensors.size(), size_t(2));
  CHECK(!after.changes->storage && !after.changes->networks && !after.changes->pciDevices);
  CHECK_EQ(after.rawSensors.size(), known + 2);
  CHECK(std::equal(before.rawSensors.begin(), before.rawSensors.end(), after.rawSensors.begin()));
  CHECK_NEAR(after.rawSensors[known], 31, 0.01);
  CHECK_NEAR(after.sensors[known], 36, 0.01);  // with the correction it had
  CHECK_NEAR(after.rawSensors[known + 1], 1234, 0.1);
  CHECK_EQ(after.hwmon.back(), std::string("hwmon7"));
  CHECK_EQ(t.sampler->chips().size(), t.m.chips.size());

  // Out: it keeps its place. In again, under another number: the same one.
  t.ports.unplugController();
  const Snapshot gone = t.until([](const Snapshot& s) { return s.hwmon.back().empty(); });
  CHECK(!gone.changes);
  CHECK_EQ(gone.rawSensors.size(), known + 2);
  CHECK(std::isnan(gone.rawSensors[known]));
  t.ports.plugController("hwmon9");
  const Snapshot back = t.until([](const Snapshot& s) { return s.hwmon.back() == "hwmon9"; });
  CHECK(!back.changes);
  CHECK_NEAR(back.rawSensors[known + 1], 1234, 0.1);
}

TEST(hotplug_drives_and_adapters) {
  Told t;
  t.until([](const Snapshot& s) { return s.drives.size() == 1 && s.nets.size() == 1; });

  // udev says who it is a moment later: nothing until then.
  t.ports.plugStick();
  test::waitFor([] { return false; }, 500);
  CHECK(std::none_of(t.got.begin(), t.got.end(), [](const Snapshot& s) { return s.changes != nullptr; }));
  t.ports.udevKnowsStick();
  const Snapshot stick = t.until([](const Snapshot& s) { return s.changes != nullptr; });
  CHECK(stick.changes->storage.has_value());
  CHECK_EQ(stick.changes->storage->drives.size(), size_t(2));
  CHECK_EQ(stick.changes->storage->drives[1].serial, std::string("4C530001"));
  CHECK_EQ(stick.changes->storage->drives[1].volumes[0].fsLabel, std::string("HOLIDAYS"));
  CHECK_EQ(stick.drives.size(), size_t(2));
  CHECK_EQ(stick.health.size(), size_t(2));
  CHECK(std::isfinite(stick.drives[0].io.readBps));  // the other one goes on measuring
  CHECK(std::isnan(stick.drives[1].io.readBps));
  CHECK_EQ(t.namesAsked, 0);  // neither is on PCI

  t.ports.mountStick();
  const Snapshot mounted = t.until([](const Snapshot& s) { return s.changes != nullptr; });
  CHECK_EQ(mounted.changes->storage->filesystems.size(), size_t(1));
  CHECK_EQ(mounted.changes->storage->filesystems[0].drive, size_t(1));
  CHECK_EQ(mounted.filesystems.size(), size_t(1));
  CHECK(mounted.filesystems[0].has_value());

  t.ports.unplugStick();
  const Snapshot out = t.until([](const Snapshot& s) { return s.changes != nullptr; });
  CHECK_EQ(out.changes->storage->drives.size(), size_t(1));
  CHECK_EQ(out.drives.size(), size_t(1));
  CHECK(out.filesystems.empty());

  // Unmounted first, as it should be: the volume goes, then the drive.
  t.ports.plugStick();
  t.ports.udevKnowsStick();
  t.ports.mountStick();
  t.until([](const Snapshot& s) { return s.filesystems.size() == 1; });
  t.ports.unmountStick();
  const Snapshot unmounted = t.until([](const Snapshot& s) { return s.changes != nullptr; });
  CHECK_EQ(unmounted.changes->storage->drives.size(), size_t(2));
  CHECK(unmounted.changes->storage->filesystems.empty());
  CHECK_EQ(unmounted.drives.size(), size_t(2));
  t.ports.unplugStick();
  CHECK_EQ(t.until([](const Snapshot& s) { return s.changes != nullptr; }).drives.size(), size_t(1));

  t.ports.plugAdapter();
  const Snapshot net = t.until([](const Snapshot& s) { return s.changes != nullptr; });
  CHECK_EQ(net.changes->networks->networks.size(), size_t(2));
  CHECK_EQ(net.changes->networks->nics.size(), size_t(2));
  CHECK(!net.changes->storage);
  CHECK_EQ(net.nets.size(), size_t(2));
  CHECK_EQ(net.nets[0].name, std::string("enp1s0"));
  CHECK_EQ(net.nets[1].name, std::string("enx001122334455"));
  CHECK(std::isfinite(net.nets[0].rate.rxBps));
  // Out and in between two readings: another one, whose counters start again.
  t.ports.plugAdapter("8");
  const Snapshot again = t.until([](const Snapshot& s) { return s.changes != nullptr; });
  CHECK_EQ(again.changes->networks->networks[1].ifindex, 8);
  CHECK(std::isnan(again.nets[1].rate.rxBps));
}

TEST(hotplug_pci_and_monitors) {
  Told t;
  const Snapshot before = t.until([](const Snapshot&) { return true; });
  t.ports.plugPci();
  const Snapshot pci = t.until([](const Snapshot& s) { return s.changes != nullptr; });
  CHECK_EQ(pci.changes->pciDevices->size(), before.pci.size() + 1);
  CHECK_EQ(pci.pci.size(), before.pci.size() + 1);
  CHECK_EQ(t.namesAsked, 1);
  t.ports.plugMonitor();
  const Snapshot monitor = t.until([](const Snapshot& s) { return s.changes != nullptr; });
  CHECK_EQ(monitor.changes->monitors->size(), size_t(1));
  t.ports.unplugMonitor();
  CHECK(t.until([](const Snapshot& s) { return s.changes != nullptr; }).changes->monitors->empty());
}

// Processors taken offline (a game mode that parks cores) and put online while
// lhwmon runs: each reading stays with its processor.
TEST(hotplug_processors) {
  Told t;
  int time = 1;
  // The next one with the loads of the processors that is as told: those read
  // before the last change may still be in line.
  const auto loaded = [&t, &time](const std::vector<int>& online, const std::function<bool(const Snapshot&)>& ready) {
    Snapshot out;
    CHECK(test::waitFor([&] {
      t.ports.counted(online, ++time);
      for (; t.read < t.got.size(); t.read++) {
        const Snapshot& s = t.got[t.read];
        if (s.changes || s.cpuCores.isEmpty() || !std::isfinite(s.cpuCores[0]) || !ready(s)) continue;
        out = t.got[t.read++];
        return true;
      }
      return false;
    }));
    return out;
  };
  CHECK_EQ(t.profile.cpus.size(), size_t(3));  // one was parked at the start
  const auto reads = [](int cpu) {
    return [cpu](const Snapshot& x) { return std::isfinite(x.cpuCores.value(cpu, qQNaN())); };
  };
  Snapshot s = loaded({0, 1, 3}, reads(1));
  CHECK_EQ(s.cpuCores.size(), 3);
  CHECK_NEAR(s.cpuCores[1], 20, 0.01);
  CHECK_NEAR(s.cpuCores[2], 40, 0.01);
  CHECK_NEAR(s.cpuMhz[2], 3003, 0.01);

  t.ports.processor(1, false);
  s = loaded({0, 3}, [](const Snapshot& x) { return std::isnan(x.cpuCores[1]) && std::isnan(x.cpuMhz.value(1, 0)); });
  CHECK_EQ(s.cpuCores.size(), 3);
  CHECK_NEAR(s.cpuCores[0], 10, 0.01);
  CHECK_NEAR(s.cpuCores[2], 40, 0.01);
  CHECK_NEAR(s.cpuMhz[2], 3003, 0.01);

  t.ports.processor(2, true);
  t.ports.counted({0, 2, 3}, ++time);
  s = t.until([](const Snapshot& x) { return x.changes != nullptr; });
  CHECK(s.changes->cpus.has_value());
  CHECK_EQ(s.changes->cpus->size(), size_t(4));
  CHECK_EQ(s.changes->cpus->at(2).index, 2);
  CHECK_EQ(lhw::groupCores(*s.changes->cpus).size(), size_t(2));
  s = loaded({0, 2, 3}, reads(3));
  CHECK_EQ(s.cpuCores.size(), 4);
  CHECK(std::isnan(s.cpuCores[1]));
  CHECK_NEAR(s.cpuCores[2], 30, 0.01);
  CHECK_NEAR(s.cpuCores[3], 40, 0.01);

  // Another power profile.
  t.ports.governor("performance");
  s = t.until([](const Snapshot& x) { return x.changes != nullptr; });
  CHECK_EQ(s.changes->cpuPower->governor, std::string("performance"));
  CHECK(!s.changes->cpus);
}

// What the pages tell of the processor and of the network is how they are now.
TEST(window_follows_the_processor_and_the_network) {
  Followed f;
  Sampler* sampler = f.sampler.get();
  MainWindow w(f.profile, std::move(f.sampler));
  w.setExpert(true);
  w.show();
  sampler->start(100);
  const auto* processor = w.findChild<ProcessorPage*>();
  const auto* summary = w.findChild<SummaryPage*>();
  CHECK(test::waitFor([&] { return shows(*summary, QStringLiteral("Ethernet · connected")); }));
  CHECK(shows(*processor, QStringLiteral("powersave")));
  CHECK(!shows(*processor, QStringLiteral("CPU 2")));
  f.ports.governor("performance");
  f.m.root.put("/sys/class/net/enp1s0/operstate", "down");
  CHECK(test::waitFor([&] {
    return shows(*processor, QStringLiteral("performance")) && !shows(*processor, QStringLiteral("powersave")) &&
           shows(*summary, QStringLiteral("Ethernet · not connected"));
  }));
}

// The whole window, every page of it: the devices come, are shown, go, and
// come back, while the rest goes on.
TEST(hotplug_in_the_window) {
  Followed f;
  Sampler* sampler = f.sampler.get();
  MainWindow w(f.profile, std::move(f.sampler));
  w.setExpert(true);
  w.show();
  sampler->start(100);
  CHECK(test::waitFor([&] { return shows(w, QStringLiteral("Samsung SSD 860")) && !chipsShown(w).isEmpty(); }));
  const QStringList atStart = chipsShown(w);
  auto* catalog = w.findChild<ChannelCatalog*>();
  const auto* summary = w.findChild<SummaryPage*>();
  const auto offered = [catalog](const char* id) {
    const int i = catalog->indexOf(QLatin1String(id));
    return i >= 0 && catalog->channels()[static_cast<size_t>(i)].offered();
  };
  CHECK(!shows(w, QStringLiteral("Ultra")));

  const auto plugAll = [&f] {
    f.ports.plugController();
    f.ports.plugStick();
    f.ports.udevKnowsStick();
    f.ports.mountStick();
    f.ports.plugAdapter();
    f.ports.plugPci();
    f.ports.plugMonitor();
  };
  const auto unplugAll = [&f] {
    f.ports.unplugController();
    f.ports.unplugStick();
    f.ports.unplugAdapter();
    f.ports.unplugPci();
    f.ports.unplugMonitor();
  };
  const auto allThere = [&] {
    return chipsShown(w).size() == atStart.size() + 1 && offered("corsaircpro@1-2/fan1") &&
           offered("net:enx001122334455:rx") && shows(w, QStringLiteral("HOLIDAYS")) &&
           shows(w, QStringLiteral("SanDisk Ultra")) && shows(*summary, QStringLiteral("Ultra")) &&
           shows(w, QStringLiteral("enx001122334455")) && shows(w, QStringLiteral("DP-1"));
  };
  const auto noneThere = [&] {
    return chipsShown(w) == atStart && !offered("corsaircpro@1-2/fan1") && !offered("net:enx001122334455:rx") &&
           !shows(w, QStringLiteral("HOLIDAYS")) && !shows(*summary, QStringLiteral("Ultra")) &&
           !shows(w, QStringLiteral("enx001122334455")) && !shows(w, QStringLiteral("DP-1"));
  };
  for (const QString& page : MainWindow::pageIds()) CHECK(w.showPage(page));
  plugAll();
  CHECK(test::waitFor(allThere, 30000));
  for (const QString& page : MainWindow::pageIds()) CHECK(w.showPage(page));
  // The report tells of them too, and its lists match the readings.
  QString error;
  const QString file = QString::fromStdString(f.m.root.root()) + QStringLiteral("/report.json");
  CHECK(w.writeReport(file, false, &error));
  const std::string report = f.m.fs.readText("/report.json", size_t{4} << 20).value();
  CHECK(report.find("HOLIDAYS") != std::string::npos);
  CHECK(report.find("corsaircpro@1-2/fan1") != std::string::npos);

  unplugAll();
  CHECK(test::waitFor(noneThere, 30000));
  CHECK(shows(w, QStringLiteral("Samsung SSD 860")));
  plugAll();
  CHECK(test::waitFor(allThere, 30000));
}

// A tab made again while the user reads it stays where it was.
TEST(hotplug_a_tab_keeps_its_place) {
  const auto tall = [] {
    auto* w = new QWidget;
    w->setMinimumHeight(3000);
    return w;
  };
  TabbedPage page;
  page.resize(500, 400);
  page.addTab(QStringLiteral("first"), QStringLiteral("First"), tall());
  const QPointer<QWidget> before = tall();
  const int second = page.addTab(QStringLiteral("second"), QStringLiteral("Second"), before);
  page.show();
  CHECK(page.showTab(QStringLiteral("second")));
  auto* bar = page.findChildren<QScrollArea*>().at(1)->verticalScrollBar();
  CHECK(test::waitFor([bar] { return bar->maximum() > 1000; }));
  bar->setValue(700);
  auto* after = tall();
  page.replaceTab(second, after);
  CHECK(before.isNull());
  test::waitFor([] { return false; }, 50);
  CHECK_EQ(bar->value(), 700);
  CHECK_EQ(page.current(), second);
  CHECK(after->isVisible());
}

// A sensor chosen for a list or a chart is still chosen when lhwmon starts
// without its device, and saves its settings.
TEST(hotplug_choices_wait_for_their_device) {
  const QString load = QStringLiteral("cpu:load"), board = QStringLiteral("nct6798/fan1"),
                fan = QStringLiteral("corsaircpro@1-2/fan1");
  Machine m;
  const SystemProfile profile;
  SensorPrefs prefs(QStringLiteral("test"));
  std::vector<lhw::Chip> chips = m.chips;
  ChannelCatalog catalog(profile, chips, &prefs);
  QSettings().setValue(
      QStringLiteral("graphs/test"),
      QByteArray(R"({"span":300,"charts":[["corsaircpro@1-2/fan1"],["nct6798/fan1","corsaircpro@1-2/fan1"]]})"));
  GraphsPage graphs(&catalog, &prefs, QStringLiteral("test"));
  ChannelPicker picker(&catalog);
  picker.setChosen({fan, load});
  CHECK(picker.chosen() == QStringList({load, fan}));
  CHECK_EQ(graphs.findChildren<GraphChart*>().size(), 1);
  CHECK(graphs.layout() == QList<QStringList>({{board, fan}, {fan}}));
  SensorLogger logger(&catalog, QStringLiteral("test"));
  AlertManager alerts(&catalog, &logger, QStringLiteral("test"));
  Alert slow;
  slow.rule.channel = fan.toStdString();
  slow.rule.condition = lhw::AlertCondition::Below;
  slow.rule.threshold = 300;
  alerts.add(slow);
  AlertsPage page(&alerts, &catalog);
  const auto* row = page.findChild<QTreeWidget*>()->topLevelItem(0);
  CHECK(row->toolTip(0).contains(QStringLiteral("not on this machine")));

  Ports{m.root}.plugController();
  for (const auto& chip : lhw::discoverHwmon(m.fs))
    if (chip.name == "corsaircpro") chips.push_back(chip);
  catalog.devicesAdded(profile);
  CHECK(picker.chosen() == QStringList({load, fan}));
  CHECK(page.findChild<QTreeWidget*>()->topLevelItem(0)->toolTip(0).contains(QStringLiteral("Fan 1")));
  const auto charts = graphs.findChildren<GraphChart*>();
  CHECK_EQ(charts.size(), 2);
  CHECK_EQ(charts[0]->channels().size(), size_t(2));
  CHECK_EQ(charts[1]->channels().size(), size_t(1));
  CHECK(graphs.layout() == QList<QStringList>({{board, fan}, {fan}}));
  // Its values reach the charts from now on.
  m.chips = chips;
  catalog.update(m.snapshot());
  graphs.onSnapshot();
  CHECK_NEAR(catalog.values()[static_cast<size_t>(catalog.indexOf(fan))], 1234, 0.1);
}

// The sensors that are there before anybody chooses any: those of a graphics
// card only once it has told them. Some have no temperature; one of a laptop
// sleeps until it is needed.
namespace {

struct FirstVisit {
  const QString cpu = QStringLiteral("k10temp/temp1"), load = QStringLiteral("cpu:load"),
                own = QStringLiteral("gpu:0000:00:02.0:load"), other = QStringLiteral("gpu:0000:01:00.0:load"),
                hot = QStringLiteral("gpu:0000:01:00.0:temp");
  Machine m;
  SystemProfile profile = cards();
  SensorPrefs prefs{QStringLiteral("test")};
  ChannelCatalog catalog{profile, m.chips, &prefs};
  SensorLogger logger{&catalog, QStringLiteral("test")};
  AlertManager alerts{&catalog, &logger, QStringLiteral("test")};
  QWidget window;
  DesktopManager desktop{&catalog, &alerts, &logger, QStringLiteral("test"), &window};
  GraphsPage graphs{&catalog, &prefs, QStringLiteral("test")};
  LoggingPage loggingPage{&catalog, &logger};
  DesktopPage desktopPage{&catalog, &desktop};

  static SystemProfile cards() {
    SystemProfile p;
    p.gpus.resize(2);
    p.gpus[0].name = "UHD Graphics 770";
    p.gpus[0].pci.slot = "0000:00:02.0";
    p.gpus[1].name = "GeForce RTX 4070";
    p.gpus[1].pci.slot = "0000:01:00.0";
    return p;
  }
  void read(bool awake) {
    Snapshot s = m.snapshot();
    s.cpuTotal = 10;
    s.gpus.resize(2);
    s.gpus[0].load = 5;
    s.gpus[1].asleep = !awake;
    if (awake) s.gpus[1].load = 60, s.gpus[1].temp = 50;
    catalog.update(s);
    graphs.onSnapshot();
    logger.onSnapshot();
    desktop.onSnapshot();
  }
  QStringList chosenOn(const QWidget& page) const { return sorted(page.findChild<ChannelPicker*>()->chosen()); }
  static QStringList sorted(QStringList ids) {
    ids.sort();
    return ids;
  }
  bool all(const QStringList& ids) const {
    return desktop.settings().panelChannels == ids && logger.settings().channels == ids &&
           chosenOn(desktopPage) == sorted(ids) && chosenOn(loggingPage) == sorted(ids);
  }
};

void untick(const QWidget& page, const QString& id) {
  auto* list = page.findChild<ChannelPicker*>()->findChild<QTreeWidget*>();
  for (int g = 0; g < list->topLevelItemCount(); g++)
    for (int i = 0; i < list->topLevelItem(g)->childCount(); i++)
      if (auto* row = list->topLevelItem(g)->child(i); row->data(0, Qt::UserRole).toString() == id) {
        row->setCheckState(0, Qt::Unchecked);
        return;
      }
  throw test::Failure{"not on the list: " + id.toStdString()};
}

}  // namespace

TEST(first_choice_follows_the_graphics_cards) {
  using Charts = QList<QStringList>;
  {
    FirstVisit f;
    CHECK_EQ(f.catalog.channels()[static_cast<size_t>(f.catalog.cpuTemperature())].id.toStdString(),
             f.cpu.toStdString());
    CHECK(f.all({f.cpu, f.load}));
    CHECK(f.graphs.layout() == Charts({{f.cpu}, {f.load}}));
    f.read(false);
    CHECK(f.all({f.cpu, f.load, f.own}));
    CHECK(f.graphs.layout() == Charts({{f.cpu}, {f.load, f.own}}));
    // To change something else is no choice of sensors.
    f.desktopPage.findChild<QSpinBox*>()->setValue(50);
    CHECK_EQ(f.desktop.settings().panelOpacity, 50);
    f.loggingPage.findChild<QSpinBox*>()->setValue(7);
    CHECK_EQ(f.logger.settings().interval, 7);
    CHECK(f.all({f.cpu, f.load, f.own}));
  }
  {
    // The next day.
    FirstVisit f;
    CHECK_EQ(f.desktop.settings().panelOpacity, 50);
    CHECK_EQ(f.logger.settings().interval, 7);
    CHECK(f.all({f.cpu, f.load}));
    f.read(true);
    CHECK(f.all({f.cpu, f.load, f.own, f.hot, f.other}));
    CHECK(f.graphs.layout() == Charts({{f.cpu, f.hot}, {f.load, f.own, f.other}}));
  }
}

TEST(first_choice_until_there_is_another) {
  using Charts = QList<QStringList>;
  const auto still = [](const FirstVisit& f) {
    return f.desktop.settings().panelChannels == QStringList({f.load, f.cpu}) &&
           f.logger.settings().channels == QStringList({f.cpu}) && f.graphs.layout() == Charts({{f.cpu}});
  };
  {
    FirstVisit f;
    f.read(false);
    untick(f.desktopPage, f.own);
    untick(f.loggingPage, f.own);
    untick(f.loggingPage, f.load);
    const auto charts = f.graphs.findChildren<GraphChart*>();
    CHECK_EQ(charts.size(), 2);
    emit charts[1]->removeRequested(charts[1]->channels()[1]);
    CHECK(f.graphs.layout() == Charts({{f.cpu}, {f.load}}));
    emit charts[1]->removeRequested(charts[1]->channels()[0]);
    f.read(true);
    CHECK(still(f));
  }
  FirstVisit f;
  f.read(true);
  CHECK(still(f));
}

// A recording under way has the columns it has; the next one follows.
TEST(first_choice_and_a_recording_under_way) {
  const test::FakeRoot files;
  FirstVisit f;
  f.read(false);
  LogSettings s = f.logger.settings();
  s.directory = QString::fromStdString(files.root());
  f.logger.setSettings(s);
  CHECK(f.logger.start());
  f.read(true);
  CHECK(f.logger.settings().channels == QStringList({f.cpu, f.load, f.own}));
  CHECK_EQ(f.desktop.settings().panelChannels.size(), 5);
  f.logger.stop();
  CHECK(f.logger.start());
  CHECK_EQ(f.logger.settings().channels.size(), 5);
  CHECK(f.chosenOn(f.loggingPage) == FirstVisit::sorted(f.logger.settings().channels));
  f.logger.stop();
}

TEST(hotplug_over_the_network) {
  Followed f;
  SensorPrefs prefs(QStringLiteral("test"));
  RemoteService service(f.profile, f.sampler.get(), &prefs);
  const std::string token = "0123456789abcdef0123";
  QString error;
  lhw::ListenAddress address;
  address.host = "127.0.0.1";
  address.port = 0;  // any free one
  CHECK(service.start(address, token, &error));
  f.sampler->start(100);
  const auto port = static_cast<quint16>(service.server().port());
  const auto has = [&](const char* path, const char* text) {
    return httpGet(port, path, QByteArray::fromStdString(token)).find(text) != std::string::npos;
  };
  CHECK(test::waitFor([&] { return has("/metrics", "drive=\"sda\""); }));
  CHECK(!has("/metrics", "sdb"));
  f.ports.plugController();
  f.ports.plugStick();
  f.ports.udevKnowsStick();
  CHECK(test::waitFor([&] { return has("/metrics", "drive=\"sdb\"") && has("/metrics", "corsaircpro"); }, 10000));
  CHECK(has("/api/v1/sensors", "corsaircpro@1-2/fan1"));
  f.ports.unplugController();
  f.ports.unplugStick();
  CHECK(test::waitFor([&] { return !has("/metrics", "sdb") && !has("/api/v1/sensors", "corsaircpro"); }, 10000));
  f.sampler->stop(5000);
}
