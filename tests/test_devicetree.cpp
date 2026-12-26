#include "DeviceTree.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

void pciDevice(const test::FakeRoot& r, const std::string& path, const std::string& vendor, const std::string& device,
               const std::string& cls) {
  r.put(path + "/vendor", vendor);
  r.put(path + "/device", device);
  r.put(path + "/class", cls);
  r.put(path + "/revision", "0x01");
  const std::string slot = path.substr(path.rfind('/') + 1);
  r.link("/sys/bus/pci/devices/" + slot, path);
}

void usbDevice(const test::FakeRoot& r, const std::string& path, const std::string& vendor, const std::string& product,
               const std::string& cls, const std::string& speed, const std::string& version) {
  r.put(path + "/idVendor", vendor);
  r.put(path + "/idProduct", product);
  r.put(path + "/bDeviceClass", cls);
  r.put(path + "/speed", speed);
  r.put(path + "/version", version);
  const std::string id = path.substr(path.rfind('/') + 1);
  r.link("/sys/bus/usb/devices/" + id, path);
}

void usbInterface(const test::FakeRoot& r, const std::string& devPath, const std::string& name,
                  const std::string& number, const std::string& cls, const std::string& driver) {
  const std::string path = devPath + "/" + name;
  r.put(path + "/bInterfaceNumber", number);
  r.put(path + "/bInterfaceClass", cls);
  r.put(path + "/bInterfaceSubClass", "01");
  r.put(path + "/bInterfaceProtocol", "01");
  if (!driver.empty()) {
    r.mkdir("/sys/bus/usb/drivers/" + driver);
    r.link(path + "/driver", "/sys/bus/usb/drivers/" + driver);
  }
  r.link("/sys/bus/usb/devices/" + name, path);
}

}  // namespace

TEST(pci_resources_and_rebar) {
  const std::string text =
      "0x00000000fb000000 0x00000000fbffffff 0x0000000000040200\n"
      "0x0000007800000000 0x0000007bffffffff 0x000000000014220c\n"
      "0x0000000000000000 0x0000000000000000 0x0000000000000000\n"
      "0x0000007c00000000 0x0000007c01ffffff 0x000000000014220c\n"
      "0x0000000000000000 0x0000000000000000 0x0000000000000000\n"
      "0x000000000000f000 0x000000000000f07f 0x0000000000040101\n"
      "0x00000000fc000000 0x00000000fc07ffff 0x0000000000046200\n";
  const auto bars = parsePciResources(text);
  CHECK_EQ(bars.size(), size_t{4});  // the ROM (7th line) is not a BAR
  CHECK_EQ(bars[0].index, 0);
  CHECK_EQ(bars[0].size, uint64_t{16} << 20);
  CHECK(!bars[0].prefetchable);
  CHECK_EQ(bars[1].index, 1);
  CHECK_EQ(bars[1].size, uint64_t{16} << 30);
  CHECK(bars[1].prefetchable);
  CHECK_EQ(bars[2].index, 3);
  CHECK_EQ(bars[3].index, 5);
  CHECK(bars[3].io);
  CHECK_EQ(bars[3].size, uint64_t{128});

  CHECK_EQ(resizableBarMax(0x7fc0), uint64_t{16} << 30);  // 64 MB .. 16 GB
  CHECK_EQ(resizableBarMax(0x1), uint64_t{1} << 20);
  CHECK_EQ(resizableBarMax(0), uint64_t{0});
}

TEST(pci_tree) {
  test::FakeRoot r;
  const std::string root = "/sys/devices/pci0000:00";
  pciDevice(r, root + "/0000:00:00.0", "0x1022", "0x1480", "0x060000");
  pciDevice(r, root + "/0000:00:03.1", "0x1022", "0x1483", "0x060400");
  const std::string gpu = root + "/0000:00:03.1/0000:08:00.0";
  pciDevice(r, gpu, "0x10de", "0x2704", "0x030000");
  r.put(gpu + "/subsystem_vendor", "0x1462");
  r.put(gpu + "/subsystem_device", "0x5110");
  r.put(gpu + "/current_link_speed", "2.5 GT/s PCIe");
  r.put(gpu + "/current_link_width", "16");
  r.put(gpu + "/max_link_speed", "16.0 GT/s PCIe");
  r.put(gpu + "/max_link_width", "16");
  r.put(gpu + "/power_state", "D0");
  r.put(gpu + "/numa_node", "-1");
  r.put(gpu + "/irq", "82");
  r.put(gpu + "/boot_vga", "1");
  r.put(gpu + "/link/l1_aspm", "1");
  r.put(gpu + "/link/l0s_aspm", "0");
  r.put(gpu + "/resource",
        "0x00000000fb000000 0x00000000fbffffff 0x0000000000040200\n"
        "0x0000007800000000 0x0000007bffffffff 0x000000000014220c\n");
  r.put(gpu + "/resource1_resize", "0000000000007fc0");
  r.mkdir("/sys/kernel/iommu_groups/16");
  r.link(gpu + "/iommu_group", "/sys/kernel/iommu_groups/16");
  r.mkdir("/sys/bus/pci/drivers/nvidia");
  r.link(gpu + "/driver", "/sys/bus/pci/drivers/nvidia");
  pciDevice(r, root + "/0000:00:03.1/0000:08:00.1", "0x10de", "0x22bb", "0x040300");
  pciDevice(r, root + "/0000:00:14.0", "0x1022", "0x790b", "0x0c0500");

  IdDatabase ids;
  ids.parse(
      "10de  NVIDIA Corporation\n"
      "\t2704  AD103 [GeForce RTX 4080]\n"
      "\t\t1462 5110  RTX 4080 16GB GAMING X TRIO\n");

  const auto devs = readPciDevices(SysFs(r.root()), ids);
  CHECK_EQ(devs.size(), size_t{5});
  // Tree order: the bridge is followed by what is behind it.
  CHECK_EQ(devs[0].addr.slot, std::string("0000:00:00.0"));
  CHECK_EQ(devs[1].addr.slot, std::string("0000:00:03.1"));
  CHECK_EQ(devs[2].addr.slot, std::string("0000:08:00.0"));
  CHECK_EQ(devs[3].addr.slot, std::string("0000:08:00.1"));
  CHECK_EQ(devs[4].addr.slot, std::string("0000:00:14.0"));
  CHECK_EQ(devs[0].parent, std::string());
  CHECK_EQ(devs[0].depth, 0);
  CHECK(devs[1].isBridge());
  CHECK_EQ(devs[2].parent, std::string("0000:00:03.1"));
  CHECK_EQ(devs[2].depth, 1);
  CHECK_EQ(devs[4].depth, 0);

  const PciDevice& g = devs[2];
  CHECK_EQ(g.classCode, uint32_t{0x030000});
  CHECK_EQ(static_cast<int>(g.baseClass()), 3);
  CHECK_EQ(g.revision, 1);
  CHECK_EQ(g.addr.driver, std::string("nvidia"));
  CHECK_EQ(g.vendorName, std::string("NVIDIA Corporation"));
  CHECK_EQ(g.deviceName, std::string("AD103 [GeForce RTX 4080]"));
  CHECK_EQ(g.subsystemName, std::string("RTX 4080 16GB GAMING X TRIO"));
  CHECK_NEAR(g.linkNow.gts, 2.5, 1e-9);
  CHECK_EQ(g.linkMax.width, 16);
  CHECK_EQ(g.powerState, std::string("D0"));
  CHECK_EQ(g.iommuGroup, 16);
  CHECK_EQ(g.numaNode, -1);
  CHECK_EQ(g.irq, 82);
  CHECK(g.bootVga);
  CHECK_EQ(g.aspm.size(), size_t{1});
  CHECK_EQ(g.aspm[0], std::string("L1"));
  CHECK_EQ(g.bars.size(), size_t{2});
  CHECK_EQ(g.bars[1].maxResizable, uint64_t{16} << 30);
  CHECK_EQ(g.bars[0].maxResizable, uint64_t{0});

  // Devices without a driver, link or names read as unknown.
  CHECK_EQ(devs[4].addr.driver, std::string());
  CHECK(!devs[4].linkNow.known());
  CHECK_EQ(devs[4].iommuGroup, -1);
  CHECK_EQ(devs[4].deviceName, std::string());

  r.put(gpu + "/current_link_speed", "16.0 GT/s PCIe");
  r.put(gpu + "/power_state", "D3hot");
  const auto live = readPciLiveState(SysFs(r.root()), "0000:08:00.0");
  CHECK_NEAR(live.linkNow.gts, 16.0, 1e-9);
  CHECK_EQ(live.powerState, std::string("D3hot"));

  // No PCI bus at all (some ARM boards): an empty list.
  test::FakeRoot empty;
  CHECK(readPciDevices(SysFs(empty.root()), ids).empty());
}

TEST(pci_same_devices) {
  test::FakeRoot r;
  r.put("/sys/bus/pci/devices/0000:00:01.0/vendor", "0x8086");
  r.put("/sys/bus/pci/devices/0000:00:01.0/device", "0x15f3");
  r.put("/sys/bus/pci/devices/0000:00:01.0/class", "0x020000");
  r.put("/sys/bus/pci/devices/0000:00:01.0/current_link_speed", "5.0 GT/s PCIe");
  const lhw::SysFs fs(r.root());
  const lhw::IdDatabase none;
  const auto before = lhw::readPciDevices(fs, none);
  CHECK_EQ(before.size(), size_t(1));
  r.put("/sys/bus/pci/devices/0000:00:01.0/current_link_speed", "2.5 GT/s PCIe");
  r.put("/sys/bus/pci/devices/0000:00:01.0/power_state", "D3hot");
  CHECK(lhw::samePciDevices(before, lhw::readPciDevices(fs, none)));
  // Its driver comes a moment after it.
  r.link("/sys/bus/pci/devices/0000:00:01.0/driver", "/sys/bus/pci/drivers/igc");
  r.mkdir("/sys/bus/pci/drivers/igc");
  CHECK(!lhw::samePciDevices(before, lhw::readPciDevices(fs, none)));
}

TEST(usb_tree) {
  test::FakeRoot r;
  const std::string ctrl = "/sys/devices/pci0000:00/0000:00:08.1/0000:0a:00.3";
  const std::string hub = ctrl + "/usb3";
  usbDevice(r, hub, "1d6b", "0002", "09", "480", " 2.00");
  r.put(hub + "/busnum", "3");
  r.put(hub + "/maxchild", "4");
  r.put(hub + "/manufacturer", "Linux 7.3.6 xhci-hcd");
  usbInterface(r, hub, "3-0:1.0", "00", "09", "hub");
  const std::string ext = hub + "/3-1";
  usbDevice(r, ext, "0bda", "5411", "09", "480", " 2.10");
  r.put(ext + "/maxchild", "4");
  usbInterface(r, ext, "3-1:1.0", "00", "09", "hub");
  const std::string wifi = ext + "/3-1.3";
  usbDevice(r, wifi, "3625", "010b", "ef", "480", " 2.00");
  r.put(wifi + "/busnum", "3");
  r.put(wifi + "/devnum", "4");
  r.put(wifi + "/manufacturer", "Realtek");
  r.put(wifi + "/product", "802.11ax WLAN Adapter");
  r.put(wifi + "/bMaxPower", "500mA");
  r.put(wifi + "/bmAttributes", "e0");
  r.put(wifi + "/bcdDevice", "0100");
  r.put(wifi + "/removable", "removable");
  r.put(wifi + "/power/runtime_status", "active");
  r.put(wifi + "/power/control", "auto");
  // Interfaces in sysfs order: 1.10 sorts after 1.2 naturally, by number anyway.
  usbInterface(r, wifi, "3-1.3:1.2", "02", "ff", "rtw89_8851bu");
  r.put(wifi + "/3-1.3:1.2/net/wlan0/type", "1");
  r.mkdir(wifi + "/3-1.3:1.2/net/wlan0/phy80211");
  usbInterface(r, wifi, "3-1.3:1.0", "00", "e0", "btusb");
  usbInterface(r, wifi, "3-1.3:1.1", "01", "e0", "btusb");
  const std::string mouse = ext + "/3-1.1";
  usbDevice(r, mouse, "05ac", "0265", "00", "12", " 1.10");
  r.put(mouse + "/manufacturer", " ");
  usbInterface(r, mouse, "3-1.1:1.0", "00", "03", "usbhid");
  // A USB 3 drive on a USB 2 port.
  const std::string disk = hub + "/3-2";
  usbDevice(r, disk, "0781", "5581", "00", "480", " 3.20");
  usbInterface(r, disk, "3-2:1.0", "00", "08", "usb-storage");

  IdDatabase ids;
  ids.parse(
      "05ac  Apple, Inc.\n"
      "\t0265  Magic Mouse\n"
      "1d6b  Linux Foundation\n"
      "\t0002  2.0 root hub\n");

  const auto devs = readUsbDevices(SysFs(r.root()), ids);
  CHECK_EQ(devs.size(), size_t{5});
  CHECK_EQ(devs[0].id, std::string("usb3"));
  CHECK(devs[0].rootHub);
  CHECK_EQ(devs[0].controller, std::string("0000:0a:00.3"));
  CHECK_EQ(devs[0].depth, 0);
  CHECK_EQ(devs[0].ports, 4);
  CHECK_EQ(devs[0].productDb, std::string("2.0 root hub"));
  CHECK_EQ(devs[1].id, std::string("3-1"));
  CHECK_EQ(devs[1].parent, std::string("usb3"));
  CHECK_EQ(devs[1].port, 1);
  CHECK_EQ(devs[1].depth, 1);
  CHECK(devs[1].isHub());
  // Behind the hub, by port: 1 then 3.
  CHECK_EQ(devs[2].id, std::string("3-1.1"));
  CHECK_EQ(devs[2].depth, 2);
  CHECK_EQ(devs[3].id, std::string("3-1.3"));
  CHECK_EQ(devs[3].parent, std::string("3-1"));
  CHECK_EQ(devs[3].port, 3);
  CHECK_EQ(devs[4].id, std::string("3-2"));

  const UsbDevice& w = devs[3];
  CHECK_EQ(w.vendor, uint16_t{0x3625});
  CHECK_EQ(w.product, uint16_t{0x010b});
  CHECK_EQ(w.manufacturer, std::string("Realtek"));
  CHECK_EQ(w.productName, std::string("802.11ax WLAN Adapter"));
  CHECK_EQ(w.bus, 3);
  CHECK_EQ(w.address, 4);
  CHECK_NEAR(w.speedMbps, 480, 1e-9);
  CHECK_EQ(w.version, std::string("2.00"));
  CHECK_EQ(w.deviceVersion, std::string("1.00"));
  CHECK_EQ(w.maxPowerMa, 500);
  CHECK(w.selfPowered);
  CHECK(w.remoteWakeup);
  CHECK_EQ(w.removable, std::string("removable"));
  CHECK_EQ(w.runtimeStatus, std::string("active"));
  CHECK(w.autosuspend);
  CHECK_EQ(w.interfaces.size(), size_t{3});
  CHECK_EQ(w.interfaces[0].number, 0);
  CHECK_EQ(w.interfaces[2].number, 2);
  CHECK_EQ(w.interfaces[2].driver, std::string("rtw89_8851bu"));
  CHECK_EQ(w.interfaces[2].netInterface, std::string("wlan0"));
  CHECK(w.interfaces[2].wireless);
  CHECK_EQ(w.interfaces[0].netInterface, std::string());
  CHECK_EQ(static_cast<int>(w.mainClass()), 0xe0);  // composite: the first meaningful interface
  CHECK_EQ(w.drivers().size(), size_t{2});
  CHECK_EQ(w.drivers()[0], std::string("btusb"));
  CHECK(!w.slowerThanCapable());

  const UsbDevice& m = devs[2];
  CHECK_EQ(m.manufacturer, std::string());  // blank string
  CHECK_EQ(m.vendorDb, std::string("Apple, Inc."));
  CHECK_EQ(m.productDb, std::string("Magic Mouse"));
  CHECK_NEAR(m.speedMbps, 12, 1e-9);
  CHECK_EQ(static_cast<int>(m.mainClass()), 0x03);

  CHECK(devs[4].slowerThanCapable());
  CHECK_EQ(static_cast<int>(devs[4].mainClass()), 0x08);

  CHECK_EQ(parseMilliamps("500mA"), 500);
  CHECK_EQ(parseMilliamps(""), 0);

  test::FakeRoot empty;
  CHECK(readUsbDevices(SysFs(empty.root()), ids).empty());
}

// What a USB 3 device is worth on a USB 2 port, where it calls itself USB
// 2.1: only its BOS descriptors tell. These are a real hub's.
TEST(usb_3_at_usb_2_speed) {
  const std::vector<uint8_t> bos = {0x05, 0x0f, 0x2a, 0x00, 0x03, 0x07, 0x10, 0x02, 0x1e, 0xf4, 0x00, 0x00, 0x0a, 0x10,
                                    0x03, 0x00, 0x0e, 0x00, 0x01, 0x0a, 0xff, 0x03, 0x14, 0x10, 0x04, 0x00, 0xe5, 0xcd,
                                    0xb9, 0x20, 0x39, 0x70, 0x11, 0xe0, 0xa9, 0x35, 0x00, 0x02, 0xa5, 0xd5, 0xc5, 0x1b};
  CHECK(canSuperSpeed(bos));
  CHECK(!canSuperSpeed({}));
  CHECK(!canSuperSpeed({0x05, 0x0f, 0x0c, 0x00, 0x01, 0x07, 0x10, 0x02, 0x1e, 0xf4, 0x00, 0x00}));  // USB 2.1 alone
  CHECK(!canSuperSpeed(std::vector<uint8_t>(bos.begin(), bos.begin() + 15)));                       // cut short
  std::vector<uint8_t> endless = bos;
  endless[5] = 0;
  CHECK(!canSuperSpeed(endless));

  test::FakeRoot r;
  const std::string bus = "/sys/devices/pci0000:00/0000:00:14.0", text(bos.begin(), bos.end());
  usbDevice(r, bus + "/usb1", "1d6b", "0002", "09", "480", " 2.00");
  usbDevice(r, bus + "/usb1/1-1", "05e3", "0610", "09", "480", " 2.10");
  r.put(bus + "/usb1/1-1/bos_descriptors", text, false);
  usbDevice(r, bus + "/usb1/1-1/1-1.2", "0781", "5581", "00", "480", " 2.10");
  r.put(bus + "/usb1/1-1/1-1.2/bos_descriptors", text, false);
  usbDevice(r, bus + "/usb1/1-3", "1050", "0407", "00", "12", " 2.10");  // no descriptors kept: nothing known
  const SysFs fs(r.root());
  const IdDatabase none;
  auto devs = readUsbDevices(fs, none);
  CHECK_EQ(devs.size(), size_t(4));
  CHECK(!devs[0].slowerThanCapable());
  CHECK(devs[1].slowerThanCapable());  // the hub, through a USB 2 cable
  CHECK(devs[2].slowerThanCapable());
  CHECK(!devs[3].slowerThanCapable());

  // The hub on a fast port: its other half is there as well.
  usbDevice(r, bus + "/usb2", "1d6b", "0003", "09", "10000", " 3.10");
  usbDevice(r, bus + "/usb2/2-1", "05e3", "0626", "09", "5000", " 3.20");
  devs = readUsbDevices(fs, none);
  CHECK_EQ(devs.size(), size_t(6));
  for (const auto& d : devs) CHECK_EQ(d.slowerThanCapable(), d.id == "1-1.2");
}

TEST(vendor_short_names) {
  CHECK_EQ(vendorShortName("Realtek Semiconductor Corp."), std::string("Realtek"));
  CHECK_EQ(vendorShortName("Genesys Logic, Inc."), std::string("Genesys Logic"));
  CHECK_EQ(vendorShortName("Advanced Micro Devices, Inc. [AMD]"), std::string("AMD"));
  CHECK_EQ(vendorShortName("Kingston Technology Company, Inc."), std::string("Kingston"));
  CHECK_EQ(vendorShortName("Samsung Electronics Co Ltd"), std::string("Samsung"));
  CHECK_EQ(vendorShortName("Intel Corporation"), std::string("Intel"));
  CHECK_EQ(vendorShortName("Logitech"), std::string("Logitech"));
  CHECK_EQ(vendorShortName("Technology"), std::string("Technology"));  // never empty
  CHECK_EQ(vendorShortName(""), std::string());
}
