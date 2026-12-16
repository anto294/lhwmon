#include "Firmware.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

const std::string kEfi = "/sys/firmware/efi/efivars/";
const std::string kGlobal = "-8be4df61-93ca-11d2-aa0d-00e098032b8c";
const std::string kLoader = "-4a67b082-0a4c-41cf-b6c7-440b29bb8c4f";

std::string fromHex(const std::string& hex) {
  std::string out;
  for (size_t i = 0; i + 1 < hex.size(); i += 2) out += static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16));
  return out;
}

std::vector<uint8_t> bytesOf(const std::string& s) { return {s.begin(), s.end()}; }

std::string utf16z(const std::string& ascii) {
  std::string out;
  for (char c : ascii) {
    out += c;
    out += '\0';
  }
  out += std::string(2, '\0');
  return out;
}

// Real Boot#### variables of an ASUS B550 board (efivarfs attributes included):
// systemd-boot and the removable-media fallback on the same ESP.
const char* const kSystemdBoot =
    "070000000100000074004c0069006e0075007800200042006f006f00740020004d0061006e006100670065007200000004012a00010000"
    "00000800000000000000002000000000009cc9d07096faee45b0c11886e7d4035d0202040446005c004500460049005c00530059005300"
    "540045004d0044005c00530059005300540045004d0044002d0042004f004f0054005800360034002e0045004600490000007fff0400";
const char* const kUefiOs =
    "07000000010000005e00550045004600490020004f005300000004012a0001000000000800000000000000002000000000009cc9d07096"
    "faee45b0c11886e7d4035d0202040430005c004500460049005c0042004f004f0054005c0042004f004f0054005800360034002e004500"
    "460049000000"
    "7fff04000000424f";

void putVar(const test::FakeRoot& r, const std::string& name, const std::string& guid, const std::string& data) {
  r.put(kEfi + name + guid, std::string("\x07\0\0\0", 4) + data, false);
}

}  // namespace

TEST(load_option_from_real_firmware) {
  const auto raw = bytesOf(fromHex(kSystemdBoot));
  auto e = parseLoadOption(std::vector<uint8_t>(raw.begin() + 4, raw.end()));
  CHECK(e.has_value());
  CHECK_EQ(e->description, std::string("Linux Boot Manager"));
  CHECK(e->active);
  CHECK(!e->hidden);
  CHECK_EQ(e->partitionNumber, 1);
  CHECK_EQ(e->partitionGuid, std::string("70d0c99c-fa96-45ee-b0c1-1886e7d4035d"));
  CHECK_EQ(e->filePath, std::string("\\EFI\\SYSTEMD\\SYSTEMD-BOOTX64.EFI"));
  CHECK(!e->network);

  // Optional data after the device path is ignored.
  const auto raw2 = bytesOf(fromHex(kUefiOs));
  auto f = parseLoadOption(std::vector<uint8_t>(raw2.begin() + 4, raw2.end()));
  CHECK(f.has_value());
  CHECK_EQ(f->description, std::string("UEFI OS"));
  CHECK_EQ(f->filePath, std::string("\\EFI\\BOOT\\BOOTX64.EFI"));

  // Truncated: the path list runs past the end.
  CHECK(!parseLoadOption(std::vector<uint8_t>(raw.begin() + 4, raw.begin() + 60)).has_value());
  CHECK(!parseLoadOption({1, 0, 0}).has_value());
}

TEST(load_option_network_and_builtin) {
  // Inactive PXE entry: MAC address node, then the end node.
  std::string desc = utf16z("PXE IPv4");
  std::string mac = std::string("\x03\x0b\x25\x00", 4) + std::string(33, '\0');
  std::string endNode = std::string("\x7f\xff\x04\x00", 4);
  std::string path = mac + endNode;
  std::string opt = std::string("\x00\x00\x00\x00", 4) + std::string(1, static_cast<char>(path.size())) +
                    std::string(1, '\0') + desc + path;
  auto e = parseLoadOption(bytesOf(opt));
  CHECK(e.has_value());
  CHECK(!e->active);
  CHECK(e->network);
  CHECK_EQ(e->description, std::string("PXE IPv4"));

  // Firmware application (setup screen): hidden, firmware volume file node.
  std::string fv = std::string("\x04\x06\x14\x00", 4) + std::string(16, '\x11');
  path = fv + endNode;
  opt = std::string("\x09\x00\x00\x00", 4) + std::string(1, static_cast<char>(path.size())) + std::string(1, '\0') +
        utf16z("Enter Setup") + path;
  e = parseLoadOption(bytesOf(opt));
  CHECK(e.has_value());
  CHECK(e->active);
  CHECK(e->hidden);
  CHECK(e->firmwareApp);
}

TEST(firmware_uefi_secure_boot_and_entries) {
  test::FakeRoot r;
  r.put("/sys/firmware/efi/fw_platform_size", "64");
  putVar(r, "SecureBoot", kGlobal, std::string("\x01", 1));
  putVar(r, "SetupMode", kGlobal, std::string("\x00", 1));
  putVar(r, "OsIndicationsSupported", kGlobal, std::string("\x03\0\0\0\0\0\0\0", 8));
  putVar(r, "Timeout", kGlobal, std::string("\x01\x00", 2));
  putVar(r, "BootCurrent", kGlobal, std::string("\x00\x00", 2));
  putVar(r, "BootOrder", kGlobal, std::string("\x00\x00\x08\x00", 4));  // 0000, 0008
  putVar(r, "BootOptionSupport", kGlobal, std::string("\x03\0\0\0", 4));
  r.put(kEfi + "Boot0000" + kGlobal, fromHex(kSystemdBoot), false);
  r.put(kEfi + "Boot0008" + kGlobal, fromHex(kUefiOs), false);
  r.put(kEfi + "Boot0004" + kGlobal, fromHex(kUefiOs), false);  // not in BootOrder
  putVar(r, "LoaderInfo", kLoader, utf16z("systemd-boot 262.2-1-arch"));
  putVar(r, "LoaderEntrySelected", kLoader, utf16z("arch-linux.efi"));
  putVar(r, "LoaderFirmwareType", kLoader, utf16z("UEFI 2.70"));
  r.link("/dev/disk/by-partuuid/70d0c99c-fa96-45ee-b0c1-1886e7d4035d", "../../nvme0n1p1");
  r.put("/dev/nvme0n1p1", "");
  r.put("/sys/firmware/acpi/fpdt/boot/firmware_start_ns", "0");
  r.put("/sys/firmware/acpi/fpdt/boot/bootloader_launch_ns", "24479925230");
  r.put("/sys/firmware/acpi/fpdt/boot/exitbootservice_end_ns", "27926975500");
  r.put("/sys/firmware/acpi/fpdt/resume/resume_count", "1");
  r.put("/sys/firmware/acpi/fpdt/resume/resume_avg_ns", "1449513820");

  const auto f = readFirmware(SysFs(r.root()));
  CHECK(f.uefi);
  CHECK_EQ(f.uefiBits, 64);
  CHECK(f.secureBoot.has_value() && *f.secureBoot);
  CHECK(!f.setupMode);
  CHECK(f.setupRebootSupported);
  CHECK_EQ(f.menuTimeout, 1);
  CHECK_EQ(f.loader, std::string("systemd-boot 262.2-1-arch"));
  CHECK_EQ(f.loaderEntry, std::string("arch-linux.efi"));
  CHECK_EQ(f.uefiVersion, std::string("UEFI 2.70"));
  CHECK_EQ(f.bootEntries.size(), size_t(3));
  CHECK_EQ(f.bootEntries[0].number, 0);
  CHECK(f.bootEntries[0].current);
  CHECK_EQ(f.bootEntries[0].partition, std::string("nvme0n1p1"));
  CHECK_EQ(f.bootEntries[1].number, 8);
  CHECK_EQ(f.bootEntries[1].order, 1);
  CHECK(!f.bootEntries[1].current);
  CHECK_EQ(f.bootEntries[2].number, 4);
  CHECK_EQ(f.bootEntries[2].order, -1);
  CHECK_NEAR(f.firmwareTime, 24.480, 0.001);
  CHECK_NEAR(f.loaderTime, 3.447, 0.001);
  CHECK_EQ(f.resumeCount, 1);
  CHECK_NEAR(f.resumeTime, 1.4495, 0.001);
}

TEST(firmware_legacy_boot) {
  test::FakeRoot r;
  r.mkdir("/sys/firmware/acpi");
  const auto f = readFirmware(SysFs(r.root()));
  CHECK(!f.uefi);
  CHECK(!f.secureBoot.has_value());
  CHECK(f.bootEntries.empty());
  CHECK(f.firmwareTime < 0);
  CHECK_EQ(f.resumeCount, 0);
}

TEST(bios_date_parsing) {
  auto d = parseBiosDate("09/11/2026");
  CHECK(d.has_value());
  CHECK_EQ(d->year, 2026);
  CHECK_EQ(d->month, 9);
  CHECK_EQ(d->day, 11);
  CHECK_EQ(parseBiosDate("03/04/19")->year, 2019);
  CHECK(!parseBiosDate("").has_value());
  CHECK(!parseBiosDate("2026-09-11").has_value());
  CHECK(!parseBiosDate("13/01/2020").has_value());
  CHECK(!parseBiosDate("01/01/2020x").has_value());
}

TEST(dmi_fields_skip_root_only) {
  test::FakeRoot r;
  r.put("/sys/class/dmi/id/board_name", "ROG STRIX B550-F GAMING");
  r.put("/sys/class/dmi/id/bios_version", "3646");
  r.put("/sys/class/dmi/id/modalias", "dmi:bvn...");
  r.put("/sys/class/dmi/id/uevent", "MODALIAS=dmi:...");
  r.mkdir("/sys/class/dmi/id/power");
  const auto fields = readDmiFields(SysFs(r.root()));
  CHECK_EQ(fields.size(), size_t(2));
  CHECK_EQ(fields[0].first, std::string("bios_version"));
  CHECK_EQ(fields[1].second, std::string("ROG STRIX B550-F GAMING"));
}

TEST(dmi_identifiers) {
  for (const char* f : {"product_serial", "product_uuid", "board_serial", "board_asset_tag", "chassis_asset_tag"})
    CHECK(dmiIdentifier(f));
  for (const char* f : {"product_name", "board_vendor", "bios_version", "product_sku"}) CHECK(!dmiIdentifier(f));
}

TEST(tpm_and_platform) {
  test::FakeRoot r;
  r.put("/sys/devices/platform/MSFT0101:00/tpm/tpm0/tpm_version_major", "2");
  r.mkdir("/sys/devices/platform/MSFT0101:00/tpm/tpm0/pcr-sha256");
  r.mkdir("/sys/devices/platform/MSFT0101:00/tpm/tpm0/pcr-sha1");
  r.mkdir("/sys/bus/platform/drivers/tpm_crb_acpi");
  r.link("/sys/devices/platform/MSFT0101:00/driver", "/sys/bus/platform/drivers/tpm_crb_acpi");
  r.link("/sys/devices/platform/MSFT0101:00/tpm/tpm0/device", "../..");
  r.link("/sys/class/tpm/tpm0", "/sys/devices/platform/MSFT0101:00/tpm/tpm0");

  r.mkdir("/sys/devices/platform/nct6775.656/hwmon/hwmon8");
  r.put("/sys/devices/platform/nct6775.656/hwmon/hwmon8/name", "nct6798");
  r.link("/sys/devices/platform/nct6775.656/hwmon/hwmon8/device", "../..");
  r.mkdir("/sys/bus/platform/drivers/nct6775");
  r.link("/sys/devices/platform/nct6775.656/driver", "/sys/bus/platform/drivers/nct6775");
  r.link("/sys/class/hwmon/hwmon8", "/sys/devices/platform/nct6775.656/hwmon/hwmon8");
  r.put("/sys/class/hwmon/hwmon2/name", "k10temp");

  r.put("/sys/firmware/acpi/pm_profile", "1");
  for (const char* t : {"APIC", "DSDT", "SSDT1", "TPM2"}) r.put(std::string("/sys/firmware/acpi/tables/") + t, "");
  r.mkdir("/sys/firmware/acpi/tables/dynamic");
  r.put("/sys/class/rtc/rtc0/name", "rtc_cmos PNP0B00:00");
  r.put("/sys/class/watchdog/watchdog0/identity", "SP5100 TCO timer");

  const SysFs fs(r.root());
  auto tpm = readTpm(fs);
  CHECK(tpm.has_value());
  CHECK_EQ(tpm->version, 2);
  CHECK_EQ(tpm->driver, std::string("tpm_crb_acpi"));
  CHECK_EQ(tpm->interface, std::string("CRB"));
  CHECK_EQ(tpm->banks.size(), size_t(2));
  CHECK_EQ(tpm->banks[0], std::string("SHA-1"));
  CHECK_EQ(tpm->banks[1], std::string("SHA-256"));

  auto sio = readSuperIo(fs);
  CHECK_EQ(sio.size(), size_t(1));
  CHECK_EQ(sio[0].model, std::string("Nuvoton NCT6798"));
  CHECK_EQ(sio[0].driver, std::string("nct6775"));
  CHECK_EQ(sio[0].ioBase, 0x290);

  auto p = readPlatform(fs);
  CHECK_EQ(p.acpiPmProfile, 1);
  CHECK_EQ(p.acpiTables.size(), size_t(4));
  CHECK_EQ(p.rtc, std::string("rtc_cmos"));
  CHECK_EQ(p.watchdog, std::string("SP5100 TCO timer"));

  test::FakeRoot empty;
  CHECK(!readTpm(SysFs(empty.root())).has_value());
  CHECK(readSuperIo(SysFs(empty.root())).empty());
}
