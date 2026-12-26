// A debug file comes from someone else's computer: reading it must never
// crash, accept a path outside /sys and /proc, or change what it says when
// written again. The parts that take identifiers out read whatever a
// device gives.
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "DebugFile.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  const std::string text(reinterpret_cast<const char*>(data), size);
  std::string error;
  for (const std::string& in : {text, "lhwmon debug file 1\n" + text}) {
    const auto file = lhw::parseDebugFile(in, &error);
    if (!file) continue;
    for (const auto& e : file->entries) {
      if (!lhw::debugfile::pathAllowed(e.path) || e.path.find("/../") != std::string::npos) std::abort();
      if (e.kind == lhw::DebugEntry::Kind::Link && !lhw::debugfile::pathAllowed(e.data)) std::abort();
    }
    const auto again = lhw::parseDebugFile(lhw::formatDebugFile(*file, "1"), &error);
    if (!again || again->entries.size() != file->entries.size()) std::abort();
  }
  const std::string clean = lhw::debugfile::scrub(text);
  if (lhw::debugfile::scrub(clean) != clean) std::abort();
  (void)lhw::debugfile::scrubCommandLine(text);
  const std::vector<uint8_t> bytes(data, data + size);
  (void)lhw::debugfile::scrubEdid(bytes);
  (void)lhw::debugfile::scrubSpd(bytes);
  (void)lhw::debugfile::scrubBos(bytes);
  return 0;
}
