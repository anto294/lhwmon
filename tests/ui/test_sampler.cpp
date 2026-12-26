#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <QObject>
#include <cmath>

#include "Sampler.h"
#include "SystemProfile.h"
#include "UiTestSupport.h"

using test::Machine;

namespace {

// The real sampler, thread included, on the synthetic machine.
struct Running {
  Machine m;
  SystemProfile profile;
  Sampler sampler{m.fs, m.chips};
  QObject here;  // receives on this thread
  std::vector<Snapshot> got;

  Running() {
    profile = SystemProfile::read(m.fs, lhw::IdDatabase(), lhw::IdDatabase());
    sampler.attachGpus(profile.gpuDetails);
    std::vector<std::string> pciSlots;
    for (const auto& d : profile.pciDevices) pciSlots.push_back(d.addr.slot);
    sampler.attachDevices(pciSlots, {}, nullptr);
    QObject::connect(&sampler, &Sampler::sampled, &here, [this](const Snapshot& s) { got.push_back(s); });
  }
  // Waits for `count` more samples and returns the last.
  const Snapshot& next(size_t count = 2) {
    const size_t want = got.size() + count;
    CHECK(test::waitFor([&] { return got.size() >= want; }));
    return got.back();
  }
  double sensor(const Snapshot& s, const std::string& chipName) const {
    int flat = 0;
    for (const auto& chip : sampler.chips()) {
      if (chip.name == chipName) return s.rawSensors.value(flat, qQNaN());
      flat += static_cast<int>(chip.sensors.size());
    }
    throw test::Failure{"no chip " + chipName};
  }
};

}  // namespace

TEST(sampler_reads_and_corrects) {
  Running r;
  lhw::SensorSettings settings;
  lhw::SensorCustom custom;
  custom.offset = -10;
  settings.sensors[r.m.chips[0].sensors[0].id] = custom;
  r.sampler.setCorrections(settings);
  r.sampler.start(100);
  const Snapshot& s = r.next();
  CHECK_NEAR(s.rawSensors[0], 40, 0.01);
  CHECK_NEAR(s.sensors[0], 30, 0.01);
  CHECK_EQ(s.gpus.size(), size_t(1));
  CHECK_NEAR(s.gpus[0].temp, 45, 0.01);
  CHECK(r.got.back().monotonicMs > r.got.front().monotonicMs);
}

// The graphics of an AMD processor give the power of the whole chip: it is
// the processor's, for as long as its own meter cannot be read.
TEST(sampler_takes_the_power_of_the_whole_chip) {
  Running r;
  const std::string gpu = std::string(Machine::kGpu) + "/hwmon/hwmon3/";
  r.m.root.put(gpu + "power1_average", "21500000");
  CHECK(!r.profile.cpuEnergyMeter);
  r.m.root.put(gpu + "in1_label", "vddnb");
  r.profile = SystemProfile::read(r.m.fs, lhw::IdDatabase(), lhw::IdDatabase());
  CHECK(r.profile.cpuEnergyMeter);
  r.sampler.attachGpus(r.profile.gpuDetails);
  r.sampler.start(100);
  const Snapshot& s = r.next();
  CHECK_NEAR(s.cpuPowerW, 21.5, 0.001);
  CHECK_NEAR(s.gpus[0].power, 21.5, 0.001);
}

// A second graphics card that the kernel has powered off is left alone:
// its temperature, its sensors, its place on the PCI bus.
TEST(sampler_leaves_a_sleeping_graphics_card_alone) {
  Running r;
  r.sampler.start(100);
  const Snapshot awake = r.next();
  CHECK(!awake.gpus[0].asleep);
  CHECK_NEAR(r.sensor(awake, "amdgpu"), 45, 0.01);
  CHECK_EQ(awake.pci.size(), size_t(1));
  CHECK(awake.pci[0].linkNow.known());

  r.m.root.put(std::string(Machine::kGpu) + "/power/runtime_status", "suspended");
  const Snapshot asleep = r.next();
  CHECK(asleep.gpus[0].asleep);
  CHECK(std::isnan(asleep.gpus[0].temp));
  CHECK(std::isnan(r.sensor(asleep, "amdgpu")));
  CHECK(!asleep.pci[0].linkNow.known());
  CHECK_NEAR(r.sensor(asleep, "k10temp"), 40, 0.01);  // the rest goes on

  r.m.root.put(std::string(Machine::kGpu) + "/power/runtime_status", "active");
  const Snapshot again = r.next();
  CHECK(!again.gpus[0].asleep);
  CHECK_NEAR(r.sensor(again, "amdgpu"), 45, 0.01);
}

// A USB controller unplugged and plugged in again gets another number, and
// its old one may go to another chip, which must not pass for it.
TEST(sampler_follows_chips_that_change_number) {
  Running r;
  // As the kernel has it: a link for each number, to the device it is now.
  const std::string root = r.m.root.root(), chip = "/sys/devices/usb1/hwmon/";
  std::filesystem::create_directories(root + chip);
  std::filesystem::rename(root + "/sys/class/hwmon/hwmon2", root + chip + "hwmon2");
  r.m.root.link("/sys/class/hwmon/hwmon2", chip + "hwmon2");
  r.sampler.start(100);
  const Snapshot before = r.next();
  const auto place = [&r](const Snapshot& s, const std::string& name) {
    for (size_t i = 0; i < r.sampler.chips().size(); i++)
      if (r.sampler.chips()[i].name == name) return s.hwmon.at(i);
    throw test::Failure{"no chip " + name};
  };
  CHECK_EQ(place(before, "nct6798"), std::string("hwmon2"));
  CHECK_NEAR(r.sensor(before, "nct6798"), 900, 0.1);  // fan1

  // Another one has the number already at the next reading.
  r.m.root.put("/sys/devices/usb2/hwmon/hwmon2/name", "corsaircpro");
  r.m.root.put("/sys/devices/usb2/hwmon/hwmon2/fan1_input", "1234");
  std::filesystem::remove(root + "/sys/class/hwmon/hwmon2");
  r.m.root.link("/sys/class/hwmon/hwmon2", "/sys/devices/usb2/hwmon/hwmon2");
  const Snapshot gone = r.next();
  CHECK_EQ(place(gone, "nct6798"), std::string());
  CHECK(std::isnan(r.sensor(gone, "nct6798")));
  CHECK_NEAR(r.sensor(gone, "k10temp"), 40, 0.01);

  std::filesystem::rename(root + chip + "hwmon2", root + chip + "hwmon9");
  r.m.root.link("/sys/class/hwmon/hwmon9", chip + "hwmon9");
  const Snapshot back = r.next();
  CHECK_EQ(place(back, "nct6798"), std::string("hwmon9"));
  CHECK_NEAR(r.sensor(back, "nct6798"), 900, 0.1);
}

// A drive that fails, a sensor that never answers: closing lhwmon must not
// wait for them.
TEST(sampler_that_hangs_is_left_behind) {
  Running r;
  r.sampler.start(100);
  r.next();
  // A pipe with nobody writing holds whoever opens it to read.
  const std::string path = r.m.root.root() + Machine::kCpu + "temp1_input";
  std::filesystem::remove(path);
  CHECK_EQ(::mkfifo(path.c_str(), 0600), 0);
  test::waitFor([] { return false; }, 300);
  CHECK(!r.sampler.stop(200));
  // It answers at last.
  int fd = -1;
  CHECK(test::waitFor([&] { return (fd = ::open(path.c_str(), O_WRONLY | O_NONBLOCK)) >= 0; }));
  CHECK(::write(fd, "41000\n", 6) == 6);
  ::close(fd);
  std::filesystem::remove(path);
  CHECK(r.sampler.stop(5000));
}
