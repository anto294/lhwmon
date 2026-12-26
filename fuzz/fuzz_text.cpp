// Text read from /sys, /proc, /etc and data files. The first byte picks the
// parser, the rest is its input, so one target covers them all.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>

#include "Bench.h"
#include "CpuDetails.h"
#include "DeviceTree.h"
#include "Devices.h"
#include "DiskBench.h"
#include "Firmware.h"
#include "Gpu.h"
#include "Memory.h"
#include "Network.h"
#include "OsInfo.h"
#include "PciIds.h"
#include "Power.h"
#include "Privileged.h"
#include "ProcStats.h"
#include "Remote.h"
#include "Report.h"
#include "SingleInstance.h"
#include "LongHistory.h"
#include "Storage.h"
#include "SysFs.h"
#include "SystemInfo.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  if (size == 0) return 0;
  const std::string text(reinterpret_cast<const char*>(data) + 1, size - 1);
  switch (data[0] % 40) {
    case 0:
      (void)lhw::parseCpuList(text);
      break;
    case 1:
      (void)lhw::parsePciResources(text);
      break;
    case 2:
      (void)lhw::parseMilliamps(text);
      break;
    case 3:
      (void)lhw::parseOsReleaseText(text);
      break;
    case 4:
      (void)lhw::parseCpuInfoText(text);
      break;
    case 5:
      (void)lhw::parseBiosDate(text);
      break;
    case 6:
      (void)lhw::parseMemInfoFields(text);
      break;
    case 7:
      (void)lhw::parseSwaps(text);
      break;
    case 8:
      (void)lhw::parseBenchRuns(text);
      break;
    case 9:
      (void)lhw::parseChoices(text);
      break;
    case 10:
      (void)lhw::parseDiskSample(text);
      break;
    case 11:
      (void)lhw::parseProcStat(text);
      break;
    case 12:
      (void)lhw::parseMemInfo(text);
      break;
    case 13:
      (void)lhw::parseUdevProperties(text);
      break;
    case 14:
      (void)lhw::decodeUdevEscapes(text);
      break;
    case 15:
      (void)lhw::parseMounts(text);
      break;
    case 16:
      (void)lhw::parseBlockStat(text);
      break;
    case 17:
      (void)lhw::parseDouble(text);
      break;
    case 18:
      (void)lhw::priv::parseRapl(text);
      break;
    case 19:
      (void)lhw::parseResolvConf(text);
      break;
    case 20:
      (void)lhw::parseProcWireless(text, "wlan0");
      break;
    case 21:
      (void)lhw::decodeInstanceRequest(text);
      break;
    case 22:
      (void)lhw::parseProcVersion(text);
      break;
    case 23:
      (void)lhw::parseProcModules(text);
      break;
    case 24: {
      lhw::IdDatabase db;
      db.parse(text);
      (void)db.vendor(0x8086);
      (void)db.device(0x8086, 0x1234);
      (void)db.subsystem(0x8086, 0x1234, 0x1043, 0x8694);
      break;
    }
    case 25:
      (void)lhw::marketingName(text);
      break;
    case 26:
      (void)lhw::vendorShortName(text);
      break;
    case 27:
      (void)lhw::parseDpmTable(text, data[0] & 0x20);
      break;
    case 28:
      (void)lhw::parseLinkSpeed(text);
      break;
    case 29: {
      // Escaped output must never carry the characters it escapes.
      const std::string html = lhw::escapeHtml(text);
      if (html.find_first_of("<>\"") != std::string::npos) std::abort();
      const std::string json = lhw::escapeJson(text);
      for (unsigned char c : json)
        if (c < 0x20) std::abort();
      break;
    }
    case 30:
      (void)lhw::redactIdentifiers(text, "xx:xx:xx:xx:xx:xx");
      break;
    case 32: {
      lhw::DigestHistory minutes(2, 100);
      lhw::parseMinutes(text, {"cpu:load", "mem:used"}, minutes);
      for (size_t i = 0; i < minutes.size(); i++) {
        if (i > 0 && !(minutes.time(i - 1) < minutes.time(i))) std::abort();
        if (const lhw::Digest d = minutes.at(0, i); d.valid() && !(d.min <= d.mean && d.mean <= d.max)) std::abort();
      }
      break;
    }
    default: {
      lhw::ListenAddress address;
      (void)lhw::parseListenAddress(text, address);
      break;
    }
  }
  return 0;
}
