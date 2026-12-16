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
