#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "SysFs.h"

// The debug file: what the kernel says about this machine's hardware, in one
// readable text file to attach to a bug report. Opened with --sysroot it
// stands in for the machine, so a wrong reading can be seen, fixed and
// turned into a test without having the hardware.
//
// Only files on a list are read, each with a reason to be there. Serial
// numbers, MAC addresses, UUIDs, the host name, network addresses, mount
// points and the names people give to their devices are never in it.
namespace lhw {

struct DebugEntry {
  enum class Kind {
    Text,    // `data` is the file
    Binary,  // the same, written as hexadecimal
    Link,    // `data` is the path it leads to
    Folder,  // exists; what is in it was not taken
    Failed,  // there, but could not be read
  };
  Kind kind = Kind::Text;
  std::string path;  // "/sys/class/hwmon/hwmon0/name"
  std::string data;
};

struct DebugFile {
  std::vector<DebugEntry> entries;
};

DebugFile collectDebugFile(const SysFs& fs);

// `version`: the lhwmon that writes it.
std::string formatDebugFile(const DebugFile& file, const std::string& version);
// nullopt with `error` set when the text is not a debug file, or asks for
// anything outside the folders a debug file describes.
std::optional<DebugFile> parseDebugFile(const std::string& text, std::string* error);
// Lays the entries out under `directory` (existing and empty), for SysFs.
bool unpackDebugFile(const DebugFile& file, const std::string& directory, std::string* error);

// The parts that take identifiers out, for the tests.
namespace debugfile {
// A clean absolute path to something a debug file may hold.
bool pathAllowed(const std::string& path);
// MAC addresses (as such, and in names like "enx001122334455") and UUIDs.
std::string scrub(const std::string& text);
// The monitor's serial number and free text, with the checksums put right;
// extensions other than CTA-861 are dropped. Empty when it is not an EDID.
std::vector<uint8_t> scrubEdid(std::vector<uint8_t> edid);
// The module's serial number, place and date of manufacture.
std::vector<uint8_t> scrubSpd(std::vector<uint8_t> spd);
// The number a USB device gives itself among its capabilities (container id).
std::vector<uint8_t> scrubBos(std::vector<uint8_t> bos);
// Kernel parameters that bear on the hardware; the rest may name disks,
// addresses, users.
std::string scrubCommandLine(const std::string& text);
}  // namespace debugfile

}  // namespace lhw
