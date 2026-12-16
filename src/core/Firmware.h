#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "SysFs.h"

// The motherboard's firmware and platform as far as an unprivileged process
// can see them: the full DMI set, UEFI boot state (Secure Boot, boot
// entries, boot loader, firmware boot times), the TPM, the Super I/O
// sensor chip and a few ACPI facts.
namespace lhw {

// Every readable /sys/class/dmi/id field ("board_name" -> "ROG STRIX ..."),
// sorted by name. Root-only ones (serial numbers, UUID) and the derived
// modalias / uevent files are left out.
std::vector<std::pair<std::string, std::string>> readDmiFields(const SysFs& fs);
// Whether a field names this very machine: "product_serial", "product_uuid",
// "chassis_asset_tag".
bool dmiIdentifier(const std::string& field);

// SMBIOS BIOS date ("MM/DD/YYYY", sometimes with a two-digit year).
struct BiosDate {
  int year = 0, month = 0, day = 0;
};
std::optional<BiosDate> parseBiosDate(const std::string& text);

// One Boot#### variable (an EFI_LOAD_OPTION).
struct BootEntry {
  int number = -1;            // 0x0004 for Boot0004
  std::string description;    // "Linux Boot Manager"
  bool active = false;        // LOAD_OPTION_ACTIVE
  bool hidden = false;        // LOAD_OPTION_HIDDEN
  std::string filePath;       // "\EFI\systemd\systemd-bootx64.efi"
  std::string partitionGuid;  // GPT partition holding filePath, lowercase
  int partitionNumber = 0;
  std::string partition;     // "nvme0n1p1" when the GUID is a partition of this machine
  bool network = false;      // PXE / HTTP boot
  bool firmwareApp = false;  // built into the firmware (setup, shell, ...)
  bool current = false;      // what started this boot (BootCurrent)
  int order = -1;            // position in BootOrder, -1 = not in it
};
// Parses a load option (the variable's data, without the 4-byte attributes
// efivarfs puts in front). nullopt when malformed.
std::optional<BootEntry> parseLoadOption(const std::vector<uint8_t>& data);
// "70d0c99c-fa96-45ee-b0c1-1886e7d4035d" from the 16 bytes of an EFI GUID.
std::string formatGuid(const uint8_t* bytes);

struct FirmwareInfo {
  bool uefi = false;        // false: legacy BIOS / CSM boot (or no EFI runtime)
  int uefiBits = 0;         // 64 or 32: the firmware's word size
  std::string uefiVersion;  // "UEFI 2.70", from the boot loader when it says
  // nullopt: no SecureBoot variable (legacy boot, or firmware without it).
  std::optional<bool> secureBoot;
  bool setupMode = false;  // no platform key enrolled: anyone can enrol keys
  bool auditMode = false;  // UEFI 2.5 Secure Boot modes, when present
  bool deployedMode = false;
  bool setupRebootSupported = false;   // the OS can ask for the setup screen at the next boot
  int menuTimeout = -1;                // seconds the firmware boot menu waits, -1 unknown
  std::vector<BootEntry> bootEntries;  // in BootOrder, then the rest by number
  // Boot loader (systemd-boot and loaders following its interface).
  std::string loader;       // "systemd-boot 257.1-1-arch"
  std::string loaderEntry;  // the entry it started: "arch-linux.efi"
  // Firmware Performance Data Table, in seconds; < 0 when not reported.
  double firmwareTime = -1;  // power-on to the boot loader starting
  double loaderTime = -1;    // boot loader start to the kernel taking over
  int resumeCount = 0;       // resumes from sleep since boot
  double resumeTime = -1;    // average firmware part of a resume
};
FirmwareInfo readFirmware(const SysFs& fs);

// The Trusted Platform Module (tpm0).
struct TpmInfo {
  int version = 0;                 // 2 / 1 (1.2); 0 unknown
  std::string driver;              // "tpm_crb", "tpm_tis", ...
  std::string interface;           // "CRB", "TIS", "SPI", "I²C", "Firmware" ...
  std::vector<std::string> banks;  // PCR hash banks: "SHA-1", "SHA-256", ...
};
std::optional<TpmInfo> readTpm(const SysFs& fs);

// A Super I/O chip with its hwmon driver bound: the motherboard's fan,
// voltage and temperature monitor.
struct SuperIoChip {
  std::string name;    // hwmon name, "nct6798"
  std::string model;   // "Nuvoton NCT6798"
  std::string driver;  // "nct6775"
  int ioBase = -1;     // ISA address of the hardware monitor, 0x290
};
std::vector<SuperIoChip> readSuperIo(const SysFs& fs);

struct PlatformInfo {
  int acpiPmProfile = -1;               // FADT preferred PM profile, -1 none
  std::vector<std::string> acpiTables;  // "APIC", "DSDT", "SSDT1", ...
  std::string rtc;                      // RTC driver, "rtc_cmos"
  std::string watchdog;                 // hardware watchdog, "SP5100 TCO timer"
};
PlatformInfo readPlatform(const SysFs& fs);

}  // namespace lhw
