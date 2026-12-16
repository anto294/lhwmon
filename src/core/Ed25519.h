#pragma once

#include <array>
#include <cstdint>
#include <string_view>

// Ed25519 signatures (RFC 8032), checking only: lhwmon holds no private key.
// It tells whether an update comes from the project (see Updates.h).
namespace lhw {

using Ed25519Key = std::array<uint8_t, 32>;

// True when `signature` (64 bytes) is that of `message` made with the
// private half of `key`.
bool ed25519Verify(std::string_view message, std::string_view signature, const Ed25519Key& key);

}  // namespace lhw
