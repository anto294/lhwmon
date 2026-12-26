// Binary blobs read from devices and the kernel: EDID, SPD, USB capabilities,
// NVMe and ATA SMART pages, EFI load options, wtmp records, netlink attributes.
#include <cstddef>
#include <cstdint>
#include <vector>

#include "DeviceTree.h"
#include "DrmUsage.h"
#include "Edid.h"
#include "Firmware.h"
#include "Memory.h"
#include "Network.h"
#include "OsInfo.h"
#include "Smart.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  const std::vector<uint8_t> bytes(data, data + size);
  (void)lhw::decodeEdid(bytes);
  (void)lhw::decodeSpd(bytes);
  (void)lhw::canSuperSpeed(bytes);
  const std::string text(bytes.begin(), bytes.end());
  (void)lhw::parseDrmClient(text, "0000:00:02.0");
  (void)lhw::parseDrmClients(text);
  (void)lhw::parseNvmeHealth(bytes);
  const size_t half = size / 2;
  (void)lhw::parseAtaSmart(std::vector<uint8_t>(data, data + half), std::vector<uint8_t>(data + half, data + size));
  (void)lhw::parseLoadOption(bytes);
  (void)lhw::parseWtmp(bytes, 1700000000, 50);
  const lhw::NlAttributes attrs = lhw::parseNlAttributes(data, size);
  (void)lhw::parseRateInfo(attrs);
  lhw::WifiLink link;
  lhw::applyInterfaceAttributes(link, attrs);
  lhw::applyStationInfo(link, attrs);
  return 0;
}
