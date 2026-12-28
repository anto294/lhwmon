#include "Ed25519.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

std::string fromHex(const std::string& hex) {
  std::string out;
  for (size_t i = 0; i + 1 < hex.size(); i += 2) out += static_cast<char>(std::stoi(hex.substr(i, 2), nullptr, 16));
  return out;
}

Ed25519Key key(const std::string& hex) {
  const std::string raw = fromHex(hex);
  Ed25519Key k{};
  for (size_t i = 0; i < k.size() && i < raw.size(); i++) k[i] = static_cast<uint8_t>(raw[i]);
  return k;
}

struct Vector {
  const char* seed;
  const char* key;
  const char* message;
  const char* signature;
};
// RFC 8032, section 7.1: tests 1, 2, 3 and SHA(abc).
constexpr Vector kVectors[] = {
    {"9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60",
     "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a", "",
     "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe246"
     "55141438e7a100b"},
    {"4ccd089b28ff96da9db6c346ec114e0f5b8a319f35aba624da8cf6ed4fb8a6fb",
     "3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c", "72",
     "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb"
     "00d291612bb0c00"},
    {"c5aa8df43f9f837bedb7442f31dcb7b166d38535076f094b85ce3a2e0b4458f7",
     "fc51cd8e6218a1a38da47ed00230f0580816ed13ba3303ac5deb911548908025", "af82",
     "6291d657deec24024827e69c3abe01a30ce548a284743a445e3680d7db5ac3ac18ff9b538d16f290ae67f760984dc6594a7c15e9716ed28dc"
     "027beceea1ec40a"},
    {"833fe62409237b9d62ec77587520911e9a759cec1d19755b7da901b96dca3d42",
     "ec172b93ad5e563bf4932c70e1245034c35467ef2efd4d64ebf819683467e2bf",
     "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2"
     "a9ac94fa54ca49f",
     "dc2a4459e7369633a52b1bf277839a00201009a3efbf3ecb69bea2186c26b58909351fc9ac90b3ecfdfbc7c66431e0303dca179c138ac17ad"
     "9bef1177331a704"},
};

}  // namespace

TEST(ed25519_rfc_vectors) {
  for (const Vector& v : kVectors) CHECK(ed25519Verify(fromHex(v.message), fromHex(v.signature), key(v.key)));
}

TEST(ed25519_signs_as_the_rfc) {
  for (const Vector& v : kVectors) {
    const Ed25519Seed seed = key(v.seed);
    CHECK(ed25519PublicKey(seed) == key(v.key));
    CHECK(ed25519Sign(fromHex(v.message), seed) == fromHex(v.signature));
  }
  // Longer than a block, and of every length around it.
  const Ed25519Seed seed = key(kVectors[0].seed);
  for (size_t n : {60, 63, 64, 111, 112, 127, 128, 129, 5000}) {
    const std::string message(n, 'x');
    CHECK(ed25519Verify(message, ed25519Sign(message, seed), ed25519PublicKey(seed)));
    CHECK(!ed25519Verify(message + "x", ed25519Sign(message, seed), ed25519PublicKey(seed)));
  }
}

TEST(ed25519_refuses_any_change) {
  const Vector& v = kVectors[2];
  const std::string message = fromHex(v.message), signature = fromHex(v.signature);
  const Ed25519Key k = key(v.key);
  CHECK(!ed25519Verify(message + "x", signature, k));
  CHECK(!ed25519Verify("", signature, k));
  for (size_t i = 0; i < signature.size(); i++) {
    std::string bad = signature;
    bad[i] = static_cast<char>(bad[i] ^ 1);
    CHECK(!ed25519Verify(message, bad, k));
  }
  for (size_t i = 0; i < k.size(); i++) {
    Ed25519Key bad = k;
    bad[i] ^= 1;
    CHECK(!ed25519Verify(message, signature, bad));
  }
  CHECK(!ed25519Verify(message, "", k));
  CHECK(!ed25519Verify(message, signature.substr(1), k));
  CHECK(!ed25519Verify(message, signature + "x", k));
  CHECK(!ed25519Verify(message, std::string(64, '\0'), k));
}

// The order of the base point added to the second half: the same number to the
// curve, but not the one signature there is.
TEST(ed25519_one_signature_makes_no_other) {
  const Vector& v = kVectors[2];
  const std::string message = fromHex(v.message);
  std::string signature = fromHex(v.signature);
  CHECK(ed25519Verify(message, signature, key(v.key)));
  const std::string order = fromHex("edd3f55c1a631258d69cf7a2def9de1400000000000000000000000000000010");
  int carry = 0;
  for (size_t i = 0; i < 32; i++) {
    const int sum = static_cast<uint8_t>(signature[32 + i]) + static_cast<uint8_t>(order[i]) + carry;
    signature[32 + i] = static_cast<char>(sum & 255);
    carry = sum >> 8;
  }
  CHECK_EQ(carry, 0);
  CHECK(!ed25519Verify(message, signature, key(v.key)));
}
