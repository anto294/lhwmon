// The signatures of TweetNaCl, version 20140427, by Daniel J. Bernstein,
// Bernard van Gastel, Wesley Janssen, Tanja Lange, Peter Schwabe and Sjaak
// Smetsers (https://tweetnacl.cr.yp.to), which is in the public domain. The
// arithmetic is theirs, function by function; what changed is the notation:
// C++ types and names, and multiplications where C++17 leaves the shift of a
// negative number undefined. What is signed here is signed with a key that is
// inside the program (see ScoreFile.h), so nothing has to take the same time
// whatever the data.
#include "Ed25519.h"

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

namespace lhw {

namespace {

// A number modulo 2^255 - 19, as 16 limbs of 16 bits.
using Field = std::array<int64_t, 16>;
// A point of the curve: X, Y, Z, T.
using Point = std::array<Field, 4>;

constexpr Field kZero{};
constexpr Field kOne{1};
constexpr Field kD{0x78a3, 0x1359, 0x4dca, 0x75eb, 0xd8ab, 0x4141, 0x0a4d, 0x0070,
                   0xe898, 0x7779, 0x4079, 0x8cc7, 0xfe73, 0x2b6f, 0x6cee, 0x5203};
constexpr Field kD2{0xf159, 0x26b2, 0x9b94, 0xebd6, 0xb156, 0x8283, 0x149a, 0x00e0,
                    0xd130, 0xeef3, 0x80f2, 0x198e, 0xfce7, 0x56df, 0xd9dc, 0x2406};
constexpr Field kBaseX{0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c,
                       0xdc5c, 0xfdd6, 0xe231, 0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169};
constexpr Field kBaseY{0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666,
                       0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666};
constexpr Field kSqrtMinusOne{0xa0b0, 0x4a0e, 0x1b27, 0xc4ee, 0xe478, 0xad2f, 0x1806, 0x2f43,
                              0xd7a7, 0x3dfb, 0x0099, 0x2b4d, 0xdf0b, 0x4fc1, 0x2480, 0x2b83};

// SHA-512.

constexpr uint64_t kRound[80] = {
    0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL, 0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL, 0x3956c25bf348b538ULL,
    0x59f111f1b605d019ULL, 0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL, 0xd807aa98a3030242ULL, 0x12835b0145706fbeULL,
    0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL, 0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL, 0x9bdc06a725c71235ULL,
    0xc19bf174cf692694ULL, 0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL, 0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
    0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL, 0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL, 0x983e5152ee66dfabULL,
    0xa831c66d2db43210ULL, 0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL, 0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL,
    0x06ca6351e003826fULL, 0x142929670a0e6e70ULL, 0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL, 0x4d2c6dfc5ac42aedULL,
    0x53380d139d95b3dfULL, 0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL, 0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
    0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL, 0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL, 0xd192e819d6ef5218ULL,
    0xd69906245565a910ULL, 0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL, 0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL,
    0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL, 0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL, 0x5b9cca4f7763e373ULL,
    0x682e6ff3d6b2b8a3ULL, 0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL, 0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
    0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL, 0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL, 0xca273eceea26619cULL,
    0xd186b8c721c0c207ULL, 0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL, 0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL,
    0x113f9804bef90daeULL, 0x1b710b35131c471bULL, 0x28db77f523047d84ULL, 0x32caab7b40c72493ULL, 0x3c9ebe0a15c9bebcULL,
    0x431d67c49c100d4cULL, 0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL, 0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL};

uint64_t load64(const uint8_t* x) {
  uint64_t u = 0;
  for (int i = 0; i < 8; i++) u = (u << 8) | x[i];
  return u;
}

void store64(uint8_t* x, uint64_t u) {
  for (int i = 7; i >= 0; i--) {
    x[i] = static_cast<uint8_t>(u);
    u >>= 8;
  }
}

uint64_t rotr(uint64_t x, int c) { return (x >> c) | (x << (64 - c)); }

using HashState = std::array<uint64_t, 8>;

void hashBlock(HashState& state, const uint8_t* block) {
  HashState a = state;
  std::array<uint64_t, 16> w{};
  for (size_t i = 0; i < 16; i++) w[i] = load64(block + 8 * i);
  for (size_t i = 0; i < 80; i++) {
    HashState b = a;
    const uint64_t t = a[7] + (rotr(a[4], 14) ^ rotr(a[4], 18) ^ rotr(a[4], 41)) + ((a[4] & a[5]) ^ (~a[4] & a[6])) +
                       kRound[i] + w[i % 16];
    b[7] = t + (rotr(a[0], 28) ^ rotr(a[0], 34) ^ rotr(a[0], 39)) + ((a[0] & a[1]) ^ (a[0] & a[2]) ^ (a[1] & a[2]));
    b[3] += t;
    for (size_t j = 0; j < 8; j++) a[(j + 1) % 8] = b[j];
    if (i % 16 != 15) continue;
    for (size_t j = 0; j < 16; j++) {
      const uint64_t s0 = w[(j + 1) % 16], s1 = w[(j + 14) % 16];
      w[j] += w[(j + 9) % 16] + (rotr(s0, 1) ^ rotr(s0, 8) ^ (s0 >> 7)) + (rotr(s1, 19) ^ rotr(s1, 61) ^ (s1 >> 6));
    }
  }
  for (size_t i = 0; i < 8; i++) state[i] += a[i];
}

std::array<uint8_t, 64> sha512(std::vector<uint8_t> data) {
  HashState state{0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL, 0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
                  0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL, 0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL};
  // Padding: a one bit, zeros, the length in bits on 16 bytes.
  const uint64_t length = data.size();
  data.push_back(0x80);
  data.resize((data.size() + 16 + 127) / 128 * 128);
  data[data.size() - 9] = static_cast<uint8_t>(length >> 61);
  store64(&data[data.size() - 8], length << 3);
  for (size_t at = 0; at < data.size(); at += 128) hashBlock(state, &data[at]);
  std::array<uint8_t, 64> out{};
  for (size_t i = 0; i < 8; i++) store64(&out[8 * i], state[i]);
  return out;
}

// The field.

void carry(Field& o) {
  for (size_t i = 0; i < 16; i++) {
    o[i] += 65536;
    const int64_t c = o[i] >> 16;
    if (i < 15)
      o[i + 1] += c - 1;
    else
      o[0] += 38 * (c - 1);
    o[i] -= c * 65536;
  }
}

std::array<uint8_t, 32> packField(Field t) {
  carry(t);
  carry(t);
  carry(t);
  for (int round = 0; round < 2; round++) {
    Field m{};
    m[0] = t[0] - 0xffed;
    for (size_t i = 1; i < 15; i++) {
      m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1);
      m[i - 1] &= 0xffff;
    }
    m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
    const bool below = ((m[15] >> 16) & 1) != 0;
    m[14] &= 0xffff;
    if (!below) t = m;
  }
  std::array<uint8_t, 32> o{};
  for (size_t i = 0; i < 16; i++) {
    o[2 * i] = static_cast<uint8_t>(t[i] & 0xff);
    o[2 * i + 1] = static_cast<uint8_t>(t[i] >> 8);
  }
  return o;
}

Field unpackField(const uint8_t* n) {
  Field o{};
  for (size_t i = 0; i < 16; i++) o[i] = n[2 * i] + int64_t{n[2 * i + 1]} * 256;
  o[15] &= 0x7fff;
  return o;
}

bool same(const Field& a, const Field& b) { return packField(a) == packField(b); }
int parity(const Field& a) { return packField(a)[0] & 1; }

Field add(const Field& a, const Field& b) {
  Field o{};
  for (size_t i = 0; i < 16; i++) o[i] = a[i] + b[i];
  return o;
}

Field sub(const Field& a, const Field& b) {
  Field o{};
  for (size_t i = 0; i < 16; i++) o[i] = a[i] - b[i];
  return o;
}

Field mul(const Field& a, const Field& b) {
  std::array<int64_t, 31> t{};
  for (size_t i = 0; i < 16; i++)
    for (size_t j = 0; j < 16; j++) t[i + j] += a[i] * b[j];
  for (size_t i = 0; i < 15; i++) t[i] += 38 * t[i + 16];
  Field o{};
  std::copy_n(t.begin(), 16, o.begin());
  carry(o);
  carry(o);
  return o;
}

Field square(const Field& a) { return mul(a, a); }

// 1 / i, as i^(2^255 - 21).
Field invert(const Field& i) {
  Field c = i;
  for (int a = 253; a >= 0; a--) {
    c = square(c);
    if (a != 2 && a != 4) c = mul(c, i);
  }
  return c;
}

// i^(2^252 - 3), for square roots.
Field power2523(const Field& i) {
  Field c = i;
  for (int a = 250; a >= 0; a--) {
    c = square(c);
    if (a != 1) c = mul(c, i);
  }
  return c;
}

// The curve.

Point add(const Point& p, const Point& q) {
  const Field a = mul(sub(p[1], p[0]), sub(q[1], q[0]));
  const Field b = mul(add(p[0], p[1]), add(q[0], q[1]));
  const Field c = mul(mul(p[3], q[3]), kD2);
  const Field zz = mul(p[2], q[2]);
  const Field d = add(zz, zz);
  const Field e = sub(b, a), f = sub(d, c), g = add(d, c), h = add(b, a);
  return {mul(e, f), mul(h, g), mul(g, f), mul(e, h)};
}

Point multiply(Point q, const uint8_t* s) {
  Point p{kZero, kOne, kOne, kZero};
  for (int i = 255; i >= 0; i--) {
    const bool bit = ((s[i / 8] >> (i & 7)) & 1) != 0;
    if (bit) std::swap(p, q);
    q = add(q, p);
    p = add(p, p);
    if (bit) std::swap(p, q);
  }
  return p;
}

std::array<uint8_t, 32> packPoint(const Point& p) {
  const Field z = invert(p[2]);
  auto r = packField(mul(p[1], z));
  r[31] = static_cast<uint8_t>(r[31] ^ (parity(mul(p[0], z)) << 7));
  return r;
}

// The point with the opposite sign of the one packed in `p`; false when
// `p` is not on the curve.
bool unpackNegative(Point& r, const Ed25519Key& p) {
  r[2] = kOne;
  r[1] = unpackField(p.data());
  const Field yy = square(r[1]);
  const Field num = sub(yy, r[2]);
  const Field den = add(r[2], mul(yy, kD));
  const Field den2 = square(den);
  const Field den6 = mul(square(den2), den2);
  const Field t = mul(power2523(mul(mul(den6, num), den)), num);
  r[0] = mul(mul(mul(t, den), den), den);
  if (!same(mul(square(r[0]), den), num)) r[0] = mul(r[0], kSqrtMinusOne);
  if (!same(mul(square(r[0]), den), num)) return false;
  if (parity(r[0]) == (p[31] >> 7)) r[0] = sub(kZero, r[0]);
  r[3] = mul(r[0], r[1]);
  return true;
}

// The order of the base point, 2^252 + 27742317777372353535851937790883648493.
constexpr int64_t kOrder[32] = {0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58, 0xd6, 0x9c, 0xf7,
                                0xa2, 0xde, 0xf9, 0xde, 0x14, 0,    0,    0,    0,    0,    0,
                                0,    0,    0,    0,    0,    0,    0,    0,    0,    0x10};

// Whether the second half of a signature is the one number it should be: the
// same with the order added to it would do as well, and one signature would
// make others (RFC 8032, 5.1.7).
bool belowOrder(const uint8_t* s) {
  for (size_t i = 32; i-- > 0;)
    if (s[i] != kOrder[i]) return s[i] < kOrder[i];
  return false;
}

// A number of 64 digits in base 256, which may each be more than that, modulo the order.
std::array<uint8_t, 32> reduceModOrder(std::array<int64_t, 64> x) {
  for (size_t i = 63; i >= 32; i--) {
    int64_t c = 0;
    size_t j = i - 32;
    for (; j < i - 12; j++) {
      x[j] += c - 16 * x[i] * kOrder[j - (i - 32)];
      c = (x[j] + 128) >> 8;
      x[j] -= c * 256;
    }
    x[j] += c;
    x[i] = 0;
  }
  int64_t c = 0;
  const int64_t top = x[31] >> 4;
  for (size_t j = 0; j < 32; j++) {
    x[j] += c - top * kOrder[j];
    c = x[j] >> 8;
    x[j] &= 255;
  }
  for (size_t j = 0; j < 32; j++) x[j] -= c * kOrder[j];
  std::array<uint8_t, 32> r{};
  for (size_t i = 0; i < 32; i++) {
    x[i + 1] += x[i] >> 8;
    r[i] = static_cast<uint8_t>(x[i] & 255);
  }
  return r;
}

std::array<uint8_t, 32> reduceModOrder(const std::array<uint8_t, 64>& hash) {
  std::array<int64_t, 64> x{};
  std::copy(hash.begin(), hash.end(), x.begin());
  return reduceModOrder(x);
}

Point basePoint() { return {kBaseX, kBaseY, kOne, mul(kBaseX, kBaseY)}; }

// What a seed becomes: the number that is multiplied by the base point, and
// after it the bytes that make each signature different.
std::array<uint8_t, 64> expandSeed(const Ed25519Seed& seed) {
  auto d = sha512({seed.begin(), seed.end()});
  d[0] &= 248;
  d[31] = static_cast<uint8_t>((d[31] & 127) | 64);
  return d;
}

}  // namespace

bool ed25519Verify(std::string_view message, std::string_view signature, const Ed25519Key& key) {
  if (signature.size() != 64) return false;
  const auto* sig = reinterpret_cast<const uint8_t*>(signature.data());
  Point a{};
  if (!belowOrder(sig + 32) || !unpackNegative(a, key)) return false;
  std::vector<uint8_t> data;
  data.reserve(64 + message.size() + 256);
  data.insert(data.end(), sig, sig + 32);
  data.insert(data.end(), key.begin(), key.end());
  data.insert(data.end(), message.begin(), message.end());
  const auto h = reduceModOrder(sha512(std::move(data)));
  const auto r = packPoint(add(multiply(a, h.data()), multiply(basePoint(), sig + 32)));
  return std::equal(r.begin(), r.end(), sig);
}

Ed25519Key ed25519PublicKey(const Ed25519Seed& seed) {
  return packPoint(multiply(basePoint(), expandSeed(seed).data()));
}

std::string ed25519Sign(std::string_view message, const Ed25519Seed& seed) {
  const auto d = expandSeed(seed);
  const Ed25519Key key = packPoint(multiply(basePoint(), d.data()));
  std::vector<uint8_t> data(d.begin() + 32, d.end());
  data.insert(data.end(), message.begin(), message.end());
  const auto r = reduceModOrder(sha512(std::move(data)));
  const auto first = packPoint(multiply(basePoint(), r.data()));

  data.assign(first.begin(), first.end());
  data.insert(data.end(), key.begin(), key.end());
  data.insert(data.end(), message.begin(), message.end());
  const auto h = reduceModOrder(sha512(std::move(data)));
  // r + h * d, modulo the order.
  std::array<int64_t, 64> x{};
  std::copy(r.begin(), r.end(), x.begin());
  for (size_t i = 0; i < 32; i++)
    for (size_t j = 0; j < 32; j++) x[i + j] += int64_t{h[i]} * int64_t{d[j]};
  const auto second = reduceModOrder(x);

  std::string signature(first.begin(), first.end());
  signature.append(second.begin(), second.end());
  return signature;
}

}  // namespace lhw
