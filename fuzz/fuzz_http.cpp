// The remote server's input: request heads from any client on the network,
// the Authorization header, base64 and the --serve address.
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>

#include "Remote.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
  const std::string_view text(reinterpret_cast<const char*>(data), size);

  lhw::HttpRequest request;
  const lhw::HttpParse result = lhw::parseHttpRequest(text, request, 1024);
  if (result == lhw::HttpParse::Complete) {
    // A parsed request never carries more than the limit allowed in.
    if (request.target.size() > 1024 || request.method.empty()) std::abort();
    (void)lhw::requestAuthorized(request, "0123456789abcdef0123456789abcdef");
    (void)request.header("host");
  }

  const std::string decoded = lhw::base64Decode(text);
  if (!decoded.empty() && lhw::base64Decode(lhw::base64Encode(decoded)) != decoded) std::abort();

  lhw::ListenAddress address;
  (void)lhw::parseListenAddress(std::string(text), address);
  (void)lhw::validToken(std::string(text));
  (void)lhw::constantTimeEquals(std::string(text), "0123456789abcdef");
  return 0;
}
