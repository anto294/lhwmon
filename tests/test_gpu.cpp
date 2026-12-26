#include <cmath>

#include "Edid.h"
#include "Gpu.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

std::vector<uint8_t> fromHex(const std::string& hex) {
  std::vector<uint8_t> out;
  for (size_t i = 0; i + 1 < hex.size(); i += 2)
    out.push_back(static_cast<uint8_t>(std::stoi(hex.substr(i, 2), nullptr, 16)));
  return out;
}

// A real 22" LG Full HD monitor on HDMI: EDID 1.3 plus a CTA-861 extension
// with HDMI and FreeSync vendor blocks.
const char* const kLgEdid =
    "00ffffffffffff001e6d555b74680700031f010380301b78ea3135a5554ea1260c5054a54b00714f81809500b300a9c0810081c090402a44"
    "80a07038274030203500e00e1100001e000000fd00304b1e5512000a202020202020000000fc004c472046554c4c2048440a2020023a8018"
    "71382d40582c4500e00e1100001e01cd020324f148900403011012131f230907078301000065030c001000681a00000101304b00023a8018"
    "71382d40582c4500e00e1100001e000000000000000000000000000000000000011d007251d01e206e285500e00e1100001e8c0ad08a20e0"
    "2d10103e9600e00e110000180000000000000000000000000000000000000082";

}  // namespace

TEST(edid_real_monitor) {
  auto e = decodeEdid(fromHex(kLgEdid));
  CHECK(e.has_value());
  CHECK_EQ(e->vendorId, std::string("GSM"));
  CHECK_EQ(e->productCode, 0x5B55);
  CHECK_EQ(e->name, std::string("LG FULL HD"));
  CHECK_EQ(e->week, 3);
  CHECK_EQ(e->year, 2021);
  CHECK_EQ(e->versionMajor, 1);
  CHECK_EQ(e->versionMinor, 3);
  CHECK(e->digital);
  CHECK_EQ(e->bitDepth, 0);  // EDID 1.3 does not say
  CHECK_EQ(e->width, 1920);
  CHECK_EQ(e->height, 1080);
  CHECK_NEAR(e->refresh, 74.97, 0.01);  // its preferred mode is 1080p at 75 Hz
  CHECK_EQ(e->widthMm, 480);
  CHECK_EQ(e->heightMm, 270);
  CHECK_NEAR(e->diagonalInches, 21.7, 0.05);
  CHECK_EQ(e->minRefresh, 48);
  CHECK_EQ(e->maxRefresh, 75);
  CHECK(e->freesync);
  CHECK(!e->hdr);
  CHECK_EQ(e->extensions, 1);
  CHECK_NEAR(e->gamma, 2.2, 0.001);

  auto bad = fromHex(kLgEdid);
  bad[1] = 0;
  CHECK(!decodeEdid(bad).has_value());
  CHECK(!decodeEdid(std::vector<uint8_t>(100, 0)).has_value());
  // A truncated extension block is skipped, not read past the end.
  auto shortEdid = fromHex(kLgEdid);
  shortEdid.resize(128 + 40);
  CHECK(decodeEdid(shortEdid).has_value());
}

TEST(edid_monitors_and_pnp) {
  const std::string pnp = "AAA\tAvolites Ltd\nGSM\tLG Electronics\nSAM\tSamsung Electric Company\n";
  CHECK_EQ(pnpVendor(pnp, "GSM"), std::string("LG Electronics"));
  CHECK_EQ(pnpVendor(pnp, "SAM"), std::string("Samsung Electric Company"));
  CHECK_EQ(pnpVendor(pnp, "XYZ"), std::string());

  test::FakeRoot r;
  const auto bytes = fromHex(kLgEdid);
  r.put("/sys/class/drm/card1-HDMI-A-1/status", "connected");
  r.put("/sys/class/drm/card1-HDMI-A-1/enabled", "enabled");
  r.put("/sys/class/drm/card1-HDMI-A-1/edid", std::string(bytes.begin(), bytes.end()), false);
  r.put("/sys/class/drm/card1-DP-1/status", "disconnected");
  r.put("/sys/class/drm/card1-DP-1/edid", "", false);
  r.put("/sys/class/drm/card1/dev", "226:1");
  r.put("/usr/share/hwdata/pnp.ids", pnp);
  const auto monitors = readMonitors(SysFs(r.root()));
  CHECK_EQ(monitors.size(), size_t(1));
  CHECK_EQ(monitors[0].card, std::string("card1"));
  CHECK_EQ(monitors[0].connector, std::string("HDMI-A-1"));
  CHECK(monitors[0].enabled);
  CHECK_EQ(monitors[0].edid.vendor, std::string("LG Electronics"));

  CHECK(sameMonitors(monitors, readMonitors(SysFs(r.root()))));
  CHECK(!sameMonitors(monitors, {}));
  r.put("/sys/class/drm/card1-HDMI-A-1/enabled", "disabled");
  CHECK(!sameMonitors(monitors, readMonitors(SysFs(r.root()))));
}

TEST(gpu_parsers) {
  CHECK_NEAR(parseDpmTable("0: 500Mhz \n1: 1500Mhz *\n2: 2581Mhz \n"), 1500, 0.01);
  CHECK_NEAR(parseDpmTable("0: 500Mhz \n1: 1500Mhz *\n2: 2581Mhz \n", true), 2581, 0.01);
  CHECK_NEAR(parseDpmTable("S: 19Mhz *\n0: 500Mhz\n"), 19, 0.01);
  CHECK(std::isnan(parseDpmTable("")));
  CHECK_EQ(pcieGeneration(16.0), 4);
  CHECK_EQ(pcieGeneration(2.5), 1);
  CHECK_EQ(pcieGeneration(8.0), 3);
  CHECK_EQ(pcieGeneration(0), 0);
  CHECK_NEAR(parseLinkSpeed("16.0 GT/s PCIe"), 16.0, 0.001);
  CHECK_NEAR(parseLinkSpeed("Unknown"), 0, 0.001);
  const auto reasons = throttleReasons(0x1 | 0x4 | 0x40);
  CHECK_EQ(reasons.size(), size_t(3));
  CHECK_EQ(reasons[0], std::string("idle"));
  CHECK_EQ(reasons[1], std::string("power cap"));
  CHECK_EQ(reasons[2], std::string("hardware thermal"));
}

TEST(gpu_amdgpu_sysfs) {
  test::FakeRoot r;
  const std::string dev = "/sys/devices/pci0000:00/0000:00:03.1/0000:0b:00.0";
  r.put(dev + "/vendor", "0x1002");
  r.put(dev + "/device", "0x73df");
  r.put(dev + "/vbios_version", "113-D5121100-100");
  r.put(dev + "/max_link_speed", "16.0 GT/s PCIe");
  r.put(dev + "/max_link_width", "16");
  r.put(dev + "/current_link_speed", "2.5 GT/s PCIe");
  r.put(dev + "/current_link_width", "16");
  r.put(dev + "/boot_vga", "1");
  r.put(dev + "/mem_info_vram_vendor", "samsung");
  r.put(dev + "/mem_info_vram_total", "12868124672");
  r.put(dev + "/mem_info_vram_used", "1073741824");
  r.put(dev + "/gpu_busy_percent", "37");
  r.put(dev + "/mem_busy_percent", "12");
  r.put(dev + "/pp_dpm_sclk", "0: 500Mhz \n1: 1200Mhz *\n2: 2581Mhz ");
  r.put(dev + "/pp_dpm_mclk", "0: 96Mhz \n1: 1000Mhz *");
  const std::string h = dev + "/hwmon/hwmon5/";
  r.put(h + "name", "amdgpu");
  r.put(h + "temp1_input", "45000");
  r.put(h + "temp1_label", "edge");
  r.put(h + "temp2_input", "52000");
  r.put(h + "temp2_label", "junction");
  r.put(h + "temp3_input", "60000");
  r.put(h + "temp3_label", "mem");
  r.put(h + "power1_average", "35000000");
  r.put(h + "power1_cap", "186000000");
  r.put(h + "fan1_input", "1100");
  r.put(h + "pwm1", "102");
  r.link("/sys/class/drm/card0/device", dev);

  GpuInfo info;
  info.card = "card0";
  info.pci.slot = "0000:0b:00.0";
  info.pci.driver = "amdgpu";
  const SysFs fs(r.root());
  const GpuDetails d = readGpuDetails(fs, info);
  CHECK_EQ(d.devicePath, dev);
  CHECK_EQ(d.vbios, std::string("113-D5121100-100"));
  CHECK_EQ(d.hwmonPath, dev + "/hwmon/hwmon5");
  CHECK_NEAR(d.linkMax.gts, 16.0, 0.01);
  CHECK_EQ(d.linkMax.width, 16);
  CHECK(d.bootVga);
  CHECK_EQ(d.vramVendor, std::string("samsung"));
  CHECK_NEAR(d.maxCoreMhz, 2581, 0.01);
  CHECK_NEAR(d.maxMemMhz, 1000, 0.01);

  GpuSysfsSampler sampler;
  const GpuSample s = sampler.sample(fs, d, 10.0);
  CHECK_NEAR(s.load, 37, 0.01);
  CHECK_NEAR(s.memLoad, 12, 0.01);
  CHECK_NEAR(s.coreMhz, 1200, 0.01);
  CHECK_NEAR(s.memMhz, 1000, 0.01);
  CHECK_EQ(s.vramUsed, uint64_t(1073741824));
  CHECK_NEAR(s.temp, 45, 0.01);
  CHECK_NEAR(s.hotspot, 52, 0.01);
  CHECK_NEAR(s.memTemp, 60, 0.01);
  CHECK_NEAR(s.power, 35, 0.01);
  CHECK_NEAR(s.powerLimit, 186, 0.01);
  CHECK_NEAR(s.fanRpm, 1100, 0.01);
  CHECK_NEAR(s.fanPercent, 40, 0.01);
  CHECK_NEAR(s.link.gts, 2.5, 0.01);
}

// "On APUs this includes the CPU" (amdgpu): told by the northbridge voltage,
// which only graphics built into a processor have.
TEST(gpu_power_of_the_whole_chip) {
  test::FakeRoot r;
  const std::string dev = "/sys/devices/pci0000:00/0000:00:08.1/0000:04:00.0", h = dev + "/hwmon/hwmon4/";
  r.put(h + "name", "amdgpu");
  r.put(h + "in0_label", "vddgfx");
  r.link("/sys/class/drm/card0/device", dev);
  GpuInfo info;
  info.card = "card0";
  info.pci.driver = "amdgpu";
  const SysFs fs(r.root());
  CHECK(!readGpuDetails(fs, info).chipPower);
  r.put(h + "in1_label", "vddnb");
  CHECK(readGpuDetails(fs, info).chipPower);
}

// Intel's xe: 1 is the card, 2 its chip, and older cards have only that;
// "max" the sustained limit, "cap" the burst one, and 0 is none.
TEST(gpu_intel_xe_meters) {
  test::FakeRoot r;
  const std::string dev = "/sys/devices/pci0000:00/0000:03:00.0", h = dev + "/hwmon/hwmon3/";
  r.put(h + "name", "xe");
  r.put(h + "energy2_input", "1000000");
  r.put(h + "power2_max", "190000000");
  r.put(h + "temp2_label", "pkg");
  r.put(h + "temp2_input", "51000");
  r.put(h + "temp3_label", "vram");
  r.put(h + "temp3_input", "62000");
  r.link("/sys/class/drm/card0/device", dev);
  GpuInfo info;
  info.card = "card0";
  info.pci.driver = "xe";
  const SysFs fs(r.root());
  const GpuDetails d = readGpuDetails(fs, info);
  GpuSysfsSampler sampler;
  sampler.sample(fs, d, 100.0);
  r.put(h + "energy2_input", "61000000");
  GpuSample s = sampler.sample(fs, d, 102.0);
  CHECK_NEAR(s.power, 30.0, 0.001);
  CHECK_NEAR(s.powerLimit, 190.0, 0.001);
  CHECK_NEAR(s.temp, 51.0, 0.001);
  CHECK_NEAR(s.memTemp, 62.0, 0.001);

  r.put(h + "power1_max", "0");
  r.put(h + "power1_cap", "252000000");
  CHECK_NEAR(sampler.sample(fs, d, 104.0).powerLimit, 252.0, 0.001);
  r.put(h + "power1_max", "210000000");
  CHECK_NEAR(sampler.sample(fs, d, 106.0).powerLimit, 210.0, 0.001);
}

TEST(gpu_intel_energy_to_power) {
  test::FakeRoot r;
  const std::string dev = "/sys/devices/pci0000:00/0000:03:00.0";
  r.put(dev + "/vendor", "0x8086");
  r.put(dev + "/hwmon/hwmon3/name", "i915");
  r.put(dev + "/hwmon/hwmon3/energy1_input", "1000000");  // µJ
  r.put("/sys/class/drm/card0/gt_act_freq_mhz", "1650");
  r.put("/sys/class/drm/card0/gt_RP0_freq_mhz", "2400");
  r.link("/sys/class/drm/card0/device", dev);
  GpuInfo info;
  info.card = "card0";
  info.pci.driver = "i915";
  const SysFs fs(r.root());
  const GpuDetails d = readGpuDetails(fs, info);
  CHECK_NEAR(d.maxCoreMhz, 2400, 0.01);
  GpuSysfsSampler sampler;
  auto s = sampler.sample(fs, d, 100.0);
  CHECK_NEAR(s.coreMhz, 1650, 0.01);
  CHECK(std::isnan(s.power));  // needs two readings
  CHECK(std::isnan(s.load));
  r.put(dev + "/hwmon/hwmon3/energy1_input", "13000000");  // +12 J
  s = sampler.sample(fs, d, 102.0);
  CHECK_NEAR(s.power, 6.0, 0.001);
}

TEST(nvml_status_is_stable) {
  // Whatever this machine has (no library in CI, a mismatched driver after
  // an update, a working GPU), init() decides once and sampling follows it.
  Nvml nvml;
  const auto first = nvml.init();
  CHECK(first != Nvml::Status::NotTried);
  CHECK(nvml.init() == first);
  if (first != Nvml::Status::Ready) {
    CHECK(!nvml.sample("0000:08:00.0").has_value());
    CHECK(!nvml.info("0000:08:00.0").has_value());
    CHECK(nvml.driverVersion().empty());
  }
  CHECK(!nvml.sample("ffff:ff:1f.7").has_value());
}
