#include <sys/stat.h>

#include "Diagnostics.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

void hwmon(const test::FakeRoot& r, int n, const std::string& name) {
  r.put("/sys/class/hwmon/hwmon" + std::to_string(n) + "/name", name);
}

void desktopBoard(const test::FakeRoot& r, const std::string& vendor) {
  r.put("/sys/class/dmi/id/board_vendor", vendor);
  r.put("/sys/class/dmi/id/chassis_type", "3");
}

void kernelModules(const test::FakeRoot& r, const std::string& dep) {
  r.put("/proc/sys/kernel/osrelease", "6.12.0-test");
  r.put("/lib/modules/6.12.0-test/modules.dep", dep);
  r.put("/lib/modules/6.12.0-test/modules.builtin", "kernel/drivers/hwmon/hwmon.ko");
}

const Diagnosis& area(const std::vector<Diagnosis>& all, DiagArea a) {
  for (const auto& d : all) {
    if (d.area == a) return d;
  }
  throw test::Failure{"area missing"};
}

}  // namespace

TEST(diagnostics_report_every_area_and_nothing_on_an_empty_machine) {
  test::FakeRoot r;
  const auto all = diagnose(SysFs(r.root()), {});
  CHECK_EQ(all.size(), size_t{6});
  for (const auto& d : all) CHECK(d.state == DiagState::NotApplicable);
}

TEST(diagnostics_cpu_temperature_driver) {
  test::FakeRoot r;
  r.put("/proc/cpuinfo", "processor\t: 0\nvendor_id\t: AuthenticAMD\n");
  const SysFs fs(r.root());
  auto d = area(diagnose(fs, {}), DiagArea::CpuTemperature);
  CHECK(d.state == DiagState::Problem);
  CHECK_EQ(d.code, std::string("cpu-no-driver"));
  CHECK_EQ(d.module, std::string("k10temp"));
  CHECK_EQ(d.commands.front(), std::string("sudo modprobe k10temp"));

  r.mkdir("/sys/module/k10temp");  // loaded, bound to nothing: a CPU newer than the kernel
  d = area(diagnose(fs, {}), DiagArea::CpuTemperature);
  CHECK(d.state == DiagState::Info);
  CHECK_EQ(d.code, std::string("cpu-unsupported"));

  hwmon(r, 0, "k10temp");
  CHECK(area(diagnose(fs, {}), DiagArea::CpuTemperature).state == DiagState::Ok);
}

TEST(diagnostics_intel_cpu_wants_coretemp) {
  test::FakeRoot r;
  r.put("/proc/cpuinfo", "processor\t: 0\nvendor_id\t: GenuineIntel\n");
  const auto d = area(diagnose(SysFs(r.root()), {}), DiagArea::CpuTemperature);
  CHECK_EQ(d.module, std::string("coretemp"));
}

TEST(diagnostics_desktop_board_without_its_super_io_driver) {
  test::FakeRoot r;
  desktopBoard(r, "Gigabyte Technology Co., Ltd.");
  kernelModules(r, "kernel/drivers/hwmon/it87.ko.zst: kernel/drivers/hwmon/hwmon-vid.ko.zst\n");
  const SysFs fs(r.root());
  auto d = area(diagnose(fs, {}), DiagArea::Motherboard);
  CHECK(d.state == DiagState::Problem);
  CHECK_EQ(d.code, std::string("superio-no-driver"));
  CHECK_EQ(d.module, std::string("it87"));
  CHECK_EQ(d.commands.size(), size_t{2});
  CHECK_EQ(d.commands[1], std::string("echo it87 | sudo tee /etc/modules-load.d/it87.conf"));

  hwmon(r, 3, "it8689");
  d = area(diagnose(fs, {}), DiagArea::Motherboard);
  CHECK(d.state == DiagState::Ok);
  CHECK_EQ(d.subjects.front(), std::string("it8689"));
}

TEST(diagnostics_loaded_super_io_driver_that_found_nothing_is_an_acpi_conflict) {
  test::FakeRoot r;
  desktopBoard(r, "ASUSTeK COMPUTER INC.");
  r.mkdir("/sys/module/nct6775");
  r.put("/proc/cmdline", "root=/dev/sda2 quiet");
  const SysFs fs(r.root());
  auto d = area(diagnose(fs, {}), DiagArea::Motherboard);
  CHECK(d.state == DiagState::Problem);
  CHECK_EQ(d.code, std::string("superio-not-found"));
  CHECK_EQ(d.module, std::string("nct6775"));
  CHECK(!d.acpiLax);

  r.put("/proc/cmdline", "root=/dev/sda2 acpi_enforce_resources=lax quiet");
  d = area(diagnose(fs, {}), DiagArea::Motherboard);
  CHECK(d.acpiLax);
  CHECK_EQ(d.commands.front(), std::string("sudo sensors-detect"));
}

TEST(diagnostics_it87_conflict_is_fixed_with_its_module_option) {
  test::FakeRoot r;
  desktopBoard(r, "Gigabyte Technology Co., Ltd.");
  r.mkdir("/sys/module/it87");
  const auto d = area(diagnose(SysFs(r.root()), {}), DiagArea::Motherboard);
  CHECK_EQ(d.commands[1], std::string("sudo modprobe it87 ignore_resource_conflict=1"));
}

TEST(diagnostics_unknown_board_maker_or_missing_module_falls_back_to_sensors_detect) {
  test::FakeRoot r;
  desktopBoard(r, "Some Maker");
  const SysFs fs(r.root());
  auto d = area(diagnose(fs, {}), DiagArea::Motherboard);
  CHECK_EQ(d.code, std::string("superio-unknown"));
  CHECK_EQ(d.commands.front(), std::string("sudo sensors-detect"));

  desktopBoard(r, "Gigabyte Technology Co., Ltd.");
  kernelModules(r, "kernel/drivers/hwmon/nct6775.ko.zst:\n");  // this kernel has no it87
  d = area(diagnose(fs, {}), DiagArea::Motherboard);
  CHECK_EQ(d.code, std::string("superio-unknown"));
}

TEST(diagnostics_laptops_are_not_expected_to_have_a_super_io_chip) {
  test::FakeRoot r;
  r.put("/sys/class/dmi/id/board_vendor", "LENOVO");
  r.put("/sys/class/dmi/id/chassis_type", "10");
  CHECK(area(diagnose(SysFs(r.root()), {}), DiagArea::Motherboard).state == DiagState::NotApplicable);
}

TEST(diagnostics_sata_drives_without_drivetemp) {
  test::FakeRoot r;
  r.mkdir("/sys/devices/pci0000:00/0000:00:17.0/ata1/host0/target0:0:0/0:0:0:0/block/sda");
  r.link("/sys/block/sda", "../devices/pci0000:00/0000:00:17.0/ata1/host0/target0:0:0/0:0:0:0/block/sda");
  r.put("/sys/block/sda/device/model", "Samsung SSD 870");
  r.mkdir("/sys/devices/pci0000:00/0000:00:14.0/usb2/2-1/host6/target6:0:0/6:0:0:0/block/sdb");
  r.link("/sys/block/sdb", "../devices/pci0000:00/0000:00:14.0/usb2/2-1/host6/target6:0:0/6:0:0:0/block/sdb");
  kernelModules(r, "kernel/drivers/hwmon/drivetemp.ko.zst:\n");
  const SysFs fs(r.root());
  auto d = area(diagnose(fs, {}), DiagArea::Drives);
  CHECK(d.state == DiagState::Problem);
  CHECK_EQ(d.code, std::string("drivetemp-not-loaded"));
  CHECK_EQ(d.subjects.size(), size_t{1});  // the USB drive is left out
  CHECK_EQ(d.subjects.front(), std::string("sda Samsung SSD 870"));

  r.mkdir("/sys/module/drivetemp");
  CHECK_EQ(area(diagnose(fs, {}), DiagArea::Drives).code, std::string("drivetemp-no-sensor"));
  hwmon(r, 1, "drivetemp");
  CHECK(area(diagnose(fs, {}), DiagArea::Drives).state == DiagState::Ok);
}

TEST(diagnostics_rapl_counters_that_only_root_reads) {
  test::FakeRoot r;
  r.put("/sys/class/powercap/intel-rapl:0/name", "package-0");
  const SysFs fs(r.root());
  auto d = area(diagnose(fs, {}), DiagArea::CpuPower);
  CHECK(d.state == DiagState::Info);
  CHECK_EQ(d.code, std::string("rapl-root-only"));
  DiagnosticsInput in;
  in.elevated = true;
  CHECK_EQ(area(diagnose(fs, in), DiagArea::CpuPower).code, std::string("rapl-helper"));
  // An AMD processor with graphics tells its power another way.
  r.put("/sys/class/hwmon/hwmon3/name", "amdgpu");
  r.put("/sys/class/hwmon/hwmon3/in1_label", "vddnb");
  CHECK_EQ(area(diagnose(fs, {}), DiagArea::CpuPower).code, std::string("rapl-graphics"));
  r.put("/sys/class/powercap/intel-rapl:0/energy_uj", "123456");
  CHECK(area(diagnose(fs, {}), DiagArea::CpuPower).state == DiagState::Ok);
}

TEST(diagnostics_nvidia_without_nvml) {
  test::FakeRoot r;
  r.put("/sys/bus/pci/devices/0000:01:00.0/vendor", "0x10de");
  r.put("/sys/bus/pci/devices/0000:01:00.0/class", "0x030000");
  r.mkdir("/sys/bus/pci/drivers/nvidia");
  r.link("/sys/bus/pci/devices/0000:01:00.0/driver", "/sys/bus/pci/drivers/nvidia");
  r.put("/sys/module/nvidia/version", "570.86.16");
  r.put("/etc/os-release", "ID=linuxmint\nID_LIKE=\"ubuntu debian\"\n");
  const SysFs fs(r.root());
  DiagnosticsInput in;
  in.nvml = Nvml::Status::NoLibrary;
  auto d = area(diagnose(fs, in), DiagArea::Nvidia);
  CHECK(d.state == DiagState::Problem);
  CHECK_EQ(d.code, std::string("nvidia-no-library"));
  CHECK_EQ(d.commands.front(), std::string("sudo apt install libnvidia-compute-570"));

  in.nvml = Nvml::Status::VersionMismatch;
  CHECK_EQ(area(diagnose(fs, in), DiagArea::Nvidia).code, std::string("nvidia-reboot"));
  in.nvml = Nvml::Status::Ready;
  CHECK(area(diagnose(fs, in), DiagArea::Nvidia).state == DiagState::Ok);
}

TEST(diagnostics_nvidia_on_nouveau) {
  test::FakeRoot r;
  r.put("/sys/bus/pci/devices/0000:01:00.0/vendor", "0x10de");
  r.put("/sys/bus/pci/devices/0000:01:00.0/class", "0x030000");
  r.put("/sys/bus/pci/devices/0000:01:00.1/vendor", "0x10de");  // its audio function
  r.put("/sys/bus/pci/devices/0000:01:00.1/class", "0x040300");
  r.mkdir("/sys/bus/pci/drivers/nouveau");
  r.link("/sys/bus/pci/devices/0000:01:00.0/driver", "/sys/bus/pci/drivers/nouveau");
  const auto d = area(diagnose(SysFs(r.root()), {}), DiagArea::Nvidia);
  CHECK(d.state == DiagState::Info);
  CHECK_EQ(d.code, std::string("nvidia-nouveau"));
}

TEST(diagnostics_nvml_package_per_distribution) {
  CHECK_EQ(nvmlInstallCommand("arch", "", "570.86"), std::string("sudo pacman -S nvidia-utils"));
  CHECK_EQ(nvmlInstallCommand("endeavouros", "arch", ""), std::string("sudo pacman -S nvidia-utils"));
  CHECK_EQ(nvmlInstallCommand("debian", "", "535.1"), std::string("sudo apt install libnvidia-ml1"));
  CHECK_EQ(nvmlInstallCommand("ubuntu", "debian", ""), std::string());  // needs the driver series
  CHECK_EQ(nvmlInstallCommand("fedora", "", ""), std::string("sudo dnf install xorg-x11-drv-nvidia-cuda-libs"));
  CHECK_EQ(nvmlInstallCommand("gentoo", "", "570"), std::string());
}

TEST(diagnostics_board_makers) {
  CHECK_EQ(superIoDriverFor("Gigabyte Technology Co., Ltd."), std::string("it87"));
  CHECK_EQ(superIoDriverFor("ASUSTeK COMPUTER INC."), std::string("nct6775"));
  CHECK_EQ(superIoDriverFor("Micro-Star International Co., Ltd."), std::string("nct6775"));
  CHECK_EQ(superIoDriverFor("ASRock"), std::string("nct6775"));
  CHECK_EQ(superIoDriverFor("Dell Inc."), std::string());
}

TEST(diagnostics_module_lists) {
  test::FakeRoot r;
  const SysFs fs(r.root());
  CHECK(moduleAvailable(fs, "it87"));  // no lists to read: never hide a fix on a guess
  kernelModules(r, "kernel/drivers/hwmon/nct6775-core.ko.zst:\nkernel/drivers/hwmon/nct6775.ko.zst: x\n");
  CHECK(moduleAvailable(fs, "nct6775"));
  CHECK(moduleAvailable(fs, "nct6775_core"));
  CHECK(moduleAvailable(fs, "hwmon"));  // built in
  CHECK(!moduleAvailable(fs, "it87"));
  r.mkdir("/sys/module/it87");
  CHECK(moduleLoaded(fs, "it87"));
  CHECK(moduleAvailable(fs, "it87"));
}

TEST(diagnostics_radeon_whose_fan_takes_a_curve_alone) {
  test::FakeRoot r;
  const SysFs fs(r.root());
  const std::string hw = "/sys/class/hwmon/hwmon3/";
  const auto fan = [&fs] { return area(diagnose(fs, {}), DiagArea::AmdFan); };
  r.put(hw + "name", "amdgpu");
  CHECK(fan().state == DiagState::NotApplicable);  // built into the processor: no fan of its own
  r.put(hw + "pwm1", "77");
  CHECK(fan().state == DiagState::Ok);
  // RX 9000: to be read only.
  CHECK_EQ(::chmod((r.root() + hw + "pwm1").c_str(), 0444), 0);
  r.put("/sys/module/amdgpu/parameters/ppfeaturemask", "0xfff7bfff");
  CHECK(fan().state == DiagState::Info);
  CHECK_EQ(fan().code, std::string("amd-overdrive-off"));
  CHECK_EQ(fan().option, std::string("amdgpu.ppfeaturemask=0xfff7ffff"));
  r.put("/sys/module/amdgpu/parameters/ppfeaturemask", "0xffffffff");
  CHECK_EQ(fan().code, std::string("amd-no-curve"));
  r.put(hw + "device/gpu_od/fan_ctrl/fan_curve", "OD_FAN_CURVE:");
  CHECK(fan().state == DiagState::Ok);
  // Next to one that can be set, one that cannot is what matters.
  std::filesystem::remove_all(r.root() + hw + "device");
  r.put("/sys/class/hwmon/hwmon9/name", "amdgpu");
  r.put("/sys/class/hwmon/hwmon9/pwm1", "0");
  CHECK_EQ(fan().code, std::string("amd-no-curve"));
}
