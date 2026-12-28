#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

// Ed25519 signatures (RFC 8032). They tell whether an update comes from the
// project (see Updates.h), and whether a score was changed after it was taken
// (see ScoreFile.h).
namespace lhw {

using Ed25519Key = std::array<uint8_t, 32>;
// The private half: the 32 bytes everything else comes from.
using Ed25519Seed = std::array<uint8_t, 32>;

// True when `signature` (64 bytes) is that of `message` made with the
// private half of `key`.
bool ed25519Verify(std::string_view message, std::string_view signature, const Ed25519Key& key);

Ed25519Key ed25519PublicKey(const Ed25519Seed& seed);
// The signature, 64 bytes. Not written to keep a secret from who watches how
// long it takes: the only key lhwmon signs with is inside the program itself.
std::string ed25519Sign(std::string_view message, const Ed25519Seed& seed);

}  // namespace lhw
