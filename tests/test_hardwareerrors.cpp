#include <string>

#include "HardwareErrors.h"
#include "SysFs.h"
#include "TestSupport.h"

using namespace lhw;

TEST(hardware_errors_read_and_compare) {
  test::FakeRoot r;
  const SysFs fs(r.root());
  // A machine with no counters at all.
  const HardwareErrors none = readHardwareErrors(fs);
  CHECK_EQ(none.machineChecks, uint64_t(0));
  CHECK(none.links.empty());
  CHECK(hardwareErrorsSince(none, none).empty());

  r.put("/proc/interrupts",
        "           CPU0       CPU1\n"
        "  0:        120          0  IR-IO-APIC    2-edge      timer\n"
        "MCE:          1          2   Machine check exceptions\n"
        "MCP:        182        182   Machine check polls\n"
        "DFR:          0          4   Deferred Error APIC interrupts");
  r.put("/sys/devices/system/edac/mc/mc0/ce_count", "5");
  r.put("/sys/devices/system/edac/mc/mc0/ue_count", "0");
  r.put("/sys/devices/system/edac/mc/mc1/ce_count", "2");
  r.put("/sys/devices/system/edac/mc/power/ce_count", "99");  // not a controller
  const std::string gpu = "/sys/bus/pci/devices/0000:01:00.0/";
  r.put(gpu + "aer_dev_correctable", "RxErr 1\nBadTLP 2\nTOTAL_ERR_COR 3");
  r.put(gpu + "aer_dev_nonfatal", "Undefined 0\nTOTAL_ERR_NONFATAL 0");
  r.put(gpu + "aer_dev_fatal", "Undefined 0\nTOTAL_ERR_FATAL 0");
  r.put("/sys/bus/pci/devices/0000:02:00.0/aer_dev_correctable", "TOTAL_ERR_COR 0");
  const HardwareErrors a = readHardwareErrors(fs);
  CHECK_EQ(a.machineChecks, uint64_t(7));
  CHECK_EQ(a.memoryCorrected, uint64_t(7));
  CHECK_EQ(a.memoryUncorrected, uint64_t(0));
  CHECK_EQ(a.links.size(), size_t(1));
  CHECK_EQ(a.links.at("0000:01:00.0").corrected, uint64_t(3));

  r.put("/sys/devices/system/edac/mc/mc1/ue_count", "1");
  r.put(gpu + "aer_dev_correctable", "TOTAL_ERR_COR 10");
  r.put(gpu + "aer_dev_fatal", "TOTAL_ERR_FATAL 2");
  const auto events = hardwareErrorsSince(a, readHardwareErrors(fs));
  CHECK_EQ(events.size(), size_t(3));
  CHECK(events[0].kind == HardwareErrorEvent::Kind::MemoryUncorrected && events[0].serious());
  CHECK_EQ(events[0].count, uint64_t(1));
  CHECK(events[1].kind == HardwareErrorEvent::Kind::LinkUncorrected && events[1].serious());
  CHECK_EQ(events[1].device, std::string("0000:01:00.0"));
  CHECK(events[2].kind == HardwareErrorEvent::Kind::LinkCorrected && !events[2].serious());
  CHECK_EQ(events[2].count, uint64_t(7));
  // Counters that went back (a driver loaded again) are not errors.
  CHECK(hardwareErrorsSince(a, none).empty());
}

TEST(hardware_errors_interrupt_lines) {
  CHECK_EQ(interruptCount("", "MCE"), uint64_t(0));
  CHECK_EQ(interruptCount("MCE:", "MCE"), uint64_t(0));
  CHECK_EQ(interruptCount("MCE: 3", "MCE"), uint64_t(3));
  CHECK_EQ(interruptCount("XMCE: 3 4", "MCE"), uint64_t(0));
}
