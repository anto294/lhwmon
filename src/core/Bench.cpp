#include "Bench.h"

#include <sys/mman.h>
#if defined(__aarch64__)
#include <sys/auxv.h>
#endif

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <locale>
#include <memory>
#include <sstream>

#if defined(__x86_64__) || defined(__i386__)
#include <immintrin.h>
#define LHW_AES_X86 1
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
#include <arm_neon.h>
#define LHW_AES_ARM 1
#endif

#include "Stress.h"

namespace lhw {

namespace {

using Clock = std::chrono::steady_clock;

uint64_t mix64(uint64_t x) {
  x += 0x9E3779B97F4A7C15ULL;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
  return x ^ (x >> 31);
}

// Aligned, zero-cost-to-reserve memory; large blocks are offered to the
// kernel as huge pages, which keeps page walks out of the latency figures.
struct FreeAligned {
  void operator()(void* p) const { std::free(p); }
};
using Buffer = std::unique_ptr<uint8_t, FreeAligned>;

Buffer allocate(size_t bytes) {
  constexpr size_t kHuge = size_t{2} << 20;
  const size_t align = bytes >= kHuge ? kHuge : 64;
  bytes = (bytes + align - 1) / align * align;
  void* p = nullptr;
  if (::posix_memalign(&p, align, bytes) != 0) return nullptr;
#ifdef MADV_HUGEPAGE
  if (bytes >= kHuge) ::madvise(p, bytes, MADV_HUGEPAGE);
#endif
  return Buffer(static_cast<uint8_t*>(p));
}

// ---- Memory kernels: 32-byte vectors (AVX2 where the x86 copy runs, two
// SSE2 / NEON halves elsewhere).
using V4 = uint64_t __attribute__((vector_size(32)));

#if defined(__x86_64__) && defined(__GNUC__) && !defined(__clang__)
#define LHW_CLONES __attribute__((target_clones("arch=x86-64-v3", "default")))
#else
#define LHW_CLONES
#endif

LHW_CLONES uint64_t sumKernel(const uint64_t* words, size_t count) {
  const V4* p = reinterpret_cast<const V4*>(words);
  const size_t n = count / 4;
  V4 a{}, b{}, c{}, d{};
  size_t i = 0;
  for (; i + 4 <= n; i += 4) {
    a += p[i];
    b += p[i + 1];
    c += p[i + 2];
    d += p[i + 3];
  }
  for (; i < n; i++) a += p[i];
  const V4 s = a + b + c + d;
  return s[0] + s[1] + s[2] + s[3];
}

LHW_CLONES void fillKernel(uint64_t* words, size_t count, uint64_t value) {
  V4* p = reinterpret_cast<V4*>(words);
  const V4 v = {value, value, value, value};
  const size_t n = count / 4;
  for (size_t i = 0; i < n; i++) p[i] = v;
}

// Multiply-add on twelve independent vectors: enough chains to keep two
// fused multiply-add units busy. Converges to 0.1, so it never overflows
// or falls into denormals.
constexpr int kFmaChains = 12;
LHW_CLONES uint64_t fmaKernel(uint64_t seed, int rounds) {
  using V4d = double __attribute__((vector_size(32)));
  V4d acc[kFmaChains];
  for (int j = 0; j < kFmaChains; j++) {
    for (int l = 0; l < 4; l++)
      acc[j][l] = static_cast<double>(mix64(seed + static_cast<uint64_t>(j * 4 + l)) >> 11) * 0x1p-53;
  }
  const V4d m = {0.9999999, 0.9999998, 0.9999997, 0.9999996};
  const V4d a = {1e-8, 2e-8, 3e-8, 4e-8};
  for (int r = 0; r < rounds; r++) {
    for (auto& x : acc) x = x * m + a;
  }
  uint64_t h = seed;
  for (const auto& x : acc) {
    for (int l = 0; l < 4; l++) {
      uint64_t bits = 0;
      const double v = x[l];
      std::memcpy(&bits, &v, sizeof bits);
      h = mix64(h ^ bits);
    }
  }
  return h;
}
constexpr uint64_t kFmaFlops = uint64_t{kFmaChains} * 4 * 2;  // per round

// ---- AES -------------------------------------------------------------------

struct AesTables {
  uint8_t sbox[256];
  AesTables() {
    // The S-box from the multiplicative inverse in GF(2^8) and the affine
    // transform, walking 3^i and its inverse together.
    uint8_t p = 1, q = 1;
    auto rotl8 = [](uint8_t x, int s) { return static_cast<uint8_t>((x << s) | (x >> (8 - s))); };
    do {
      p = static_cast<uint8_t>(p ^ (p << 1) ^ ((p & 0x80) ? 0x1B : 0));
      q = static_cast<uint8_t>(q ^ (q << 1));
      q = static_cast<uint8_t>(q ^ (q << 2));
      q = static_cast<uint8_t>(q ^ (q << 4));
      if (q & 0x80) q ^= 0x09;
      sbox[p] = static_cast<uint8_t>(q ^ rotl8(q, 1) ^ rotl8(q, 2) ^ rotl8(q, 3) ^ rotl8(q, 4) ^ 0x63);
    } while (p != 1);
    sbox[0] = 0x63;
  }
};
const AesTables& aesTables() {
  static const AesTables t;
  return t;
}

uint8_t xtime(uint8_t x) { return static_cast<uint8_t>((x << 1) ^ ((x & 0x80) ? 0x1B : 0)); }

void aesSoftwareBlock(const uint8_t* rk, const uint8_t in[16], uint8_t out[16]) {
  const uint8_t* sbox = aesTables().sbox;
  uint8_t s[16];
  for (int i = 0; i < 16; i++) s[i] = in[i] ^ rk[i];
  for (int round = 1; round <= 14; round++) {
    uint8_t t[16];
    // SubBytes and ShiftRows: row r moves r columns to the left.
    for (int c = 0; c < 4; c++) {
      for (int r = 0; r < 4; r++) t[r + 4 * c] = sbox[s[r + 4 * ((c + r) % 4)]];
    }
    if (round < 14) {
      for (size_t c = 0; c < 4; c++) {
        const uint8_t a0 = t[4 * c], a1 = t[4 * c + 1], a2 = t[4 * c + 2], a3 = t[4 * c + 3];
        const uint8_t all = a0 ^ a1 ^ a2 ^ a3;
        t[4 * c] = static_cast<uint8_t>(a0 ^ all ^ xtime(a0 ^ a1));
        t[4 * c + 1] = static_cast<uint8_t>(a1 ^ all ^ xtime(a1 ^ a2));
        t[4 * c + 2] = static_cast<uint8_t>(a2 ^ all ^ xtime(a2 ^ a3));
        t[4 * c + 3] = static_cast<uint8_t>(a3 ^ all ^ xtime(a3 ^ a0));
      }
    }
    for (int i = 0; i < 16; i++) s[i] = t[i] ^ rk[16 * round + i];
  }
  std::memcpy(out, s, 16);
}

void counterBlock(uint64_t nonce, uint64_t counter, uint8_t out[16]) {
  for (int i = 0; i < 8; i++) {
    out[i] = static_cast<uint8_t>(nonce >> (56 - 8 * i));
    out[8 + i] = static_cast<uint8_t>(counter >> (56 - 8 * i));
  }
}

#if defined(LHW_AES_X86)
__attribute__((target("aes,sse2"))) void aesNiCtr(const uint8_t* rkBytes, uint8_t* data, size_t blocks, uint64_t nonce,
                                                  uint64_t counter) {
  __m128i rk[15];
  for (size_t i = 0; i < 15; i++) rk[i] = _mm_loadu_si128(reinterpret_cast<const __m128i*>(rkBytes + 16 * i));
  constexpr size_t kWide = 8;  // blocks in flight: the AES unit is pipelined
  size_t b = 0;
  alignas(16) uint8_t ctr[kWide][16];
  for (; b + kWide <= blocks; b += kWide) {
    __m128i s[kWide];
    for (size_t j = 0; j < kWide; j++) {
      counterBlock(nonce, counter + b + j, ctr[j]);
      s[j] = _mm_xor_si128(_mm_load_si128(reinterpret_cast<const __m128i*>(ctr[j])), rk[0]);
    }
    for (int r = 1; r < 14; r++) {
      for (auto& x : s) x = _mm_aesenc_si128(x, rk[r]);
    }
    for (size_t j = 0; j < kWide; j++) {
      s[j] = _mm_aesenclast_si128(s[j], rk[14]);
      auto* p = reinterpret_cast<__m128i*>(data + 16 * (b + j));
      _mm_storeu_si128(p, _mm_xor_si128(_mm_loadu_si128(p), s[j]));
    }
  }
  for (; b < blocks; b++) {
    counterBlock(nonce, counter + b, ctr[0]);
    __m128i x = _mm_xor_si128(_mm_load_si128(reinterpret_cast<const __m128i*>(ctr[0])), rk[0]);
    for (int r = 1; r < 14; r++) x = _mm_aesenc_si128(x, rk[r]);
    x = _mm_aesenclast_si128(x, rk[14]);
    auto* p = reinterpret_cast<__m128i*>(data + 16 * b);
    _mm_storeu_si128(p, _mm_xor_si128(_mm_loadu_si128(p), x));
  }
}
#elif defined(LHW_AES_ARM)
#if defined(__clang__)
#define LHW_ARM_AES_TARGET __attribute__((target("aes")))
#else
#define LHW_ARM_AES_TARGET __attribute__((target("+crypto")))
#endif
LHW_ARM_AES_TARGET void armCeCtr(const uint8_t* rkBytes, uint8_t* data, size_t blocks, uint64_t nonce,
                                 uint64_t counter) {
  uint8x16_t rk[15];
  for (int i = 0; i < 15; i++) rk[i] = vld1q_u8(rkBytes + 16 * i);
  constexpr size_t kWide = 4;
  size_t b = 0;
  uint8_t ctr[16];
  for (; b + kWide <= blocks; b += kWide) {
    uint8x16_t s[kWide];
    for (size_t j = 0; j < kWide; j++) {
      counterBlock(nonce, counter + b + j, ctr);
      s[j] = vld1q_u8(ctr);
    }
    for (int r = 0; r < 13; r++) {
      for (auto& x : s) x = vaesmcq_u8(vaeseq_u8(x, rk[r]));
    }
    for (size_t j = 0; j < kWide; j++) {
      const uint8x16_t ks = veorq_u8(vaeseq_u8(s[j], rk[13]), rk[14]);
      uint8_t* p = data + 16 * (b + j);
      vst1q_u8(p, veorq_u8(vld1q_u8(p), ks));
    }
  }
  for (; b < blocks; b++) {
    counterBlock(nonce, counter + b, ctr);
    uint8x16_t x = vld1q_u8(ctr);
    for (int r = 0; r < 13; r++) x = vaesmcq_u8(vaeseq_u8(x, rk[r]));
    x = veorq_u8(vaeseq_u8(x, rk[13]), rk[14]);
    uint8_t* p = data + 16 * b;
    vst1q_u8(p, veorq_u8(vld1q_u8(p), x));
  }
}
#endif

// ---- Keccak ------------------------------------------------------------------

void keccakF(uint64_t st[25]) {
  static constexpr uint64_t kRc[24] = {
      0x0000000000000001ULL, 0x0000000000008082ULL, 0x800000000000808aULL, 0x8000000080008000ULL, 0x000000000000808bULL,
      0x0000000080000001ULL, 0x8000000080008081ULL, 0x8000000000008009ULL, 0x000000000000008aULL, 0x0000000000000088ULL,
      0x0000000080008009ULL, 0x000000008000000aULL, 0x000000008000808bULL, 0x800000000000008bULL, 0x8000000000008089ULL,
      0x8000000000008003ULL, 0x8000000000008002ULL, 0x8000000000000080ULL, 0x000000000000800aULL, 0x800000008000000aULL,
      0x8000000080008081ULL, 0x8000000000008080ULL, 0x0000000080000001ULL, 0x8000000080008008ULL};
  static constexpr int kRot[24] = {1,  3,  6,  10, 15, 21, 28, 36, 45, 55, 2,  14,
                                   27, 41, 56, 8,  25, 43, 62, 18, 39, 61, 20, 44};
  static constexpr int kPi[24] = {10, 7,  11, 17, 18, 3, 5,  16, 8,  21, 24, 4,
                                  15, 23, 19, 13, 12, 2, 20, 14, 22, 9,  6,  1};
  auto rotl = [](uint64_t x, int r) { return (x << r) | (x >> (64 - r)); };
  for (uint64_t rc : kRc) {
    uint64_t bc[5];
    for (int i = 0; i < 5; i++) bc[i] = st[i] ^ st[i + 5] ^ st[i + 10] ^ st[i + 15] ^ st[i + 20];
    for (int i = 0; i < 5; i++) {
      const uint64_t t = bc[(i + 4) % 5] ^ rotl(bc[(i + 1) % 5], 1);
      for (int j = 0; j < 25; j += 5) st[j + i] ^= t;
    }
    uint64_t t = st[1];
    for (int i = 0; i < 24; i++) {
      const int j = kPi[i];
      const uint64_t next = st[j];
      st[j] = rotl(t, kRot[i]);
      t = next;
    }
    for (int j = 0; j < 25; j += 5) {
      for (int i = 0; i < 5; i++) bc[i] = st[j + i];
      for (int i = 0; i < 5; i++) st[j + i] ^= (~bc[(i + 1) % 5]) & bc[(i + 2) % 5];
    }
    st[0] ^= rc;
  }
}

uint64_t loadLe64(const uint8_t* p) {
  uint64_t v = 0;
  for (int i = 7; i >= 0; i--) v = (v << 8) | p[i];
  return v;
}

// ---- LZ77 --------------------------------------------------------------------
//
// A stream of sequences: a token byte (high nibble literal count, low
// nibble match length - 4; 15 = more length bytes follow, 255 each), the
// literals, then a 2-byte little-endian offset and the extra length bytes.
// The last sequence holds only literals and ends the input.
constexpr size_t kMinMatch = 4;
constexpr size_t kTail = 5;  // the last bytes are always literals
constexpr int kHashBits = 14;

uint32_t read32(const uint8_t* p) {
  uint32_t v = 0;
  std::memcpy(&v, p, sizeof v);
  return v;
}

void putLength(std::vector<uint8_t>& out, size_t n) {
  while (n >= 255) {
    out.push_back(255);
    n -= 255;
  }
  out.push_back(static_cast<uint8_t>(n));
}

void putSequence(std::vector<uint8_t>& out, const uint8_t* lit, size_t litLen, size_t offset, size_t matchLen) {
  const size_t m = matchLen >= kMinMatch ? matchLen - kMinMatch : 0;
  out.push_back(static_cast<uint8_t>((std::min<size_t>(litLen, 15) << 4) | std::min<size_t>(m, 15)));
  if (litLen >= 15) putLength(out, litLen - 15);
  out.insert(out.end(), lit, lit + litLen);
  if (matchLen == 0) return;
  out.push_back(static_cast<uint8_t>(offset & 0xFF));
  out.push_back(static_cast<uint8_t>(offset >> 8));
  if (m >= 15) putLength(out, m - 15);
}

bool getLength(const uint8_t*& p, const uint8_t* end, size_t& n) {
  for (;;) {
    if (p >= end) return false;
    const uint8_t b = *p++;
    n += b;
    if (b != 255) return true;
  }
}

// Text-like data: a vocabulary of words, numbers and punctuation.
const char* const kWords[] = {
    "the",         "of",      "and",     "to",      "in",      "a",         "is",      "that",      "for",
    "it",          "as",      "was",     "with",    "be",      "by",        "on",      "not",       "he",
    "this",        "are",     "or",      "his",     "from",    "at",        "which",   "but",       "have",
    "an",          "had",     "they",    "you",     "were",    "their",     "one",     "all",       "we",
    "can",         "her",     "has",     "there",   "been",    "if",        "more",    "when",      "will",
    "would",       "who",     "so",      "no",      "memory",  "processor", "voltage", "frequency", "sensor",
    "temperature", "fan",     "system",  "kernel",  "device",  "driver",    "power",   "clock",     "cache",
    "thread",      "core",    "board",   "storage", "network", "battery",   "display", "channel",   "value",
    "result",      "between", "through", "because", "without", "however",   "another", "important", "machine",
};
constexpr size_t kWordCount = sizeof(kWords) / sizeof(kWords[0]);

}  // namespace

// ---- Specs ---------------------------------------------------------------------

const std::vector<BenchSpec>& benchTests() {
  static const std::vector<BenchSpec> tests = {
      {"memory.read", BenchGroup::Memory, "GB/s", true, true},
      {"memory.write", BenchGroup::Memory, "GB/s", true, true},
      {"memory.copy", BenchGroup::Memory, "GB/s", true, true},
      {"memory.latency", BenchGroup::Memory, "ns", false, false},
      {"cache.l1.read", BenchGroup::Cache, "GB/s", true, true},
      {"cache.l2.read", BenchGroup::Cache, "GB/s", true, true},
      {"cache.l3.read", BenchGroup::Cache, "GB/s", true, true},
      {"cache.l1.latency", BenchGroup::Cache, "ns", false, false},
      {"cache.l2.latency", BenchGroup::Cache, "ns", false, false},
      {"cache.l3.latency", BenchGroup::Cache, "ns", false, false},
      {"cpu.integer.single", BenchGroup::Processor, "Mop/s", true, false},
      {"cpu.integer.multi", BenchGroup::Processor, "Mop/s", true, true},
      {"cpu.float.single", BenchGroup::Processor, "GFLOPS", true, false},
      {"cpu.float.multi", BenchGroup::Processor, "GFLOPS", true, true},
      {"crypto.aes", BenchGroup::Crypto, "MB/s", true, true},
      {"crypto.sha3", BenchGroup::Crypto, "MB/s", true, true},
      {"compress.pack", BenchGroup::Compression, "MB/s", true, true},
      {"compress.unpack", BenchGroup::Compression, "MB/s", true, true},
  };
  return tests;
}

const BenchSpec* benchSpec(const std::string& id) {
  for (const auto& s : benchTests()) {
    if (id == s.id) return &s;
  }
  return nullptr;
}

double benchChange(const BenchSpec& spec, double before, double now) {
  if (!(before > 0) || !(now > 0)) return 0;
  return (spec.higherIsBetter ? now / before - 1 : before / now - 1) * 100;
}

// ---- AES -------------------------------------------------------------------------

bool Aes256::hardwareAvailable() {
#if defined(LHW_AES_X86)
  __builtin_cpu_init();
  return __builtin_cpu_supports("aes");
#elif defined(LHW_AES_ARM) && defined(HWCAP_AES)
  return (::getauxval(AT_HWCAP) & HWCAP_AES) != 0;
#else
  return false;
#endif
}

Aes256::Aes256(const uint8_t key[32], bool software) {
  const uint8_t* sbox = aesTables().sbox;
  std::memcpy(roundKeys_, key, 32);
  uint8_t rcon = 1;
  for (size_t i = 8; i < 60; i++) {
    uint8_t t[4];
    std::memcpy(t, roundKeys_ + 4 * (i - 1), 4);
    if (i % 8 == 0) {
      const uint8_t first = t[0];
      t[0] = static_cast<uint8_t>(sbox[t[1]] ^ rcon);
      t[1] = sbox[t[2]];
      t[2] = sbox[t[3]];
      t[3] = sbox[first];
      rcon = xtime(rcon);
    } else if (i % 8 == 4) {
      for (auto& b : t) b = sbox[b];
    }
    for (int j = 0; j < 4; j++) roundKeys_[4 * i + j] = roundKeys_[4 * (i - 8) + j] ^ t[j];
  }
  hardware_ = !software && hardwareAvailable();
}

void Aes256::encryptBlock(const uint8_t in[16], uint8_t out[16]) const { aesSoftwareBlock(roundKeys_, in, out); }

void Aes256::ctr(uint8_t* data, size_t size, uint64_t nonce, uint64_t counter) const {
  const size_t blocks = size / 16;
  if (hardware_) {
#if defined(LHW_AES_X86)
    aesNiCtr(roundKeys_, data, blocks, nonce, counter);
#elif defined(LHW_AES_ARM)
    armCeCtr(roundKeys_, data, blocks, nonce, counter);
#endif
  } else {
    uint8_t in[16], ks[16];
    for (size_t b = 0; b < blocks; b++) {
      counterBlock(nonce, counter + b, in);
      aesSoftwareBlock(roundKeys_, in, ks);
      for (int i = 0; i < 16; i++) data[16 * b + static_cast<size_t>(i)] ^= ks[i];
    }
  }
  if (const size_t rest = size % 16) {
    uint8_t in[16], ks[16];
    counterBlock(nonce, counter + blocks, in);
    aesSoftwareBlock(roundKeys_, in, ks);
    for (size_t i = 0; i < rest; i++) data[16 * blocks + i] ^= ks[i];
  }
}

// ---- SHA-3 ------------------------------------------------------------------------

void sha3_256(const uint8_t* data, size_t size, uint8_t digest[32]) {
  constexpr size_t kRate = 136;
  uint64_t st[25] = {};
  while (size >= kRate) {
    for (size_t i = 0; i < kRate / 8; i++) st[i] ^= loadLe64(data + 8 * i);
    keccakF(st);
    data += kRate;
    size -= kRate;
  }
  uint8_t last[kRate] = {};
  if (size > 0) std::memcpy(last, data, size);
  last[size] ^= 0x06;
  last[kRate - 1] ^= 0x80;
  for (size_t i = 0; i < kRate / 8; i++) st[i] ^= loadLe64(last + 8 * i);
  keccakF(st);
  for (int i = 0; i < 32; i++) digest[i] = static_cast<uint8_t>(st[i / 8] >> (8 * (i % 8)));
}

// ---- LZ77 ---------------------------------------------------------------------------

std::vector<uint8_t> lzCompress(const uint8_t* data, size_t size) {
  std::vector<uint8_t> out;
  out.reserve(size / 2 + 16);
  std::vector<uint32_t> table(size_t{1} << kHashBits, UINT32_MAX);
  size_t anchor = 0;
  size_t ip = 0;
  const size_t limit = size > kTail + kMinMatch ? size - kTail : 0;
  while (ip + kMinMatch <= limit) {
    const uint32_t seq = read32(data + ip);
    const uint32_t h = (seq * 2654435761U) >> (32 - kHashBits);
    const uint32_t ref = table[h];
    table[h] = static_cast<uint32_t>(ip);
    if (ref != UINT32_MAX && ip - ref <= 0xFFFF && read32(data + ref) == seq) {
      size_t len = kMinMatch;
      while (ip + len < limit && data[ref + len] == data[ip + len]) len++;
      putSequence(out, data + anchor, ip - anchor, ip - ref, len);
      ip += len;
      anchor = ip;
    } else {
      ip++;
    }
  }
  putSequence(out, data + anchor, size - anchor, 0, 0);
  return out;
}

bool lzDecompress(const uint8_t* data, size_t size, uint8_t* out, size_t outSize) {
  const uint8_t* p = data;
  const uint8_t* end = data + size;
  size_t op = 0;
  while (p < end) {
    const uint8_t token = *p++;
    size_t lit = token >> 4;
    if (lit == 15 && !getLength(p, end, lit)) return false;
    if (lit > static_cast<size_t>(end - p) || lit > outSize - op) return false;
    if (lit > 0) std::memcpy(out + op, p, lit);  // an empty output may have no buffer at all
    p += lit;
    op += lit;
    if (p == end) break;  // the last sequence: literals only
    if (end - p < 2) return false;
    const size_t offset = static_cast<size_t>(p[0]) | (static_cast<size_t>(p[1]) << 8);
    p += 2;
    size_t len = token & 15;
    if (len == 15 && !getLength(p, end, len)) return false;
    len += kMinMatch;
    if (offset == 0 || offset > op || len > outSize - op) return false;
    // Byte by byte: a match may overlap the bytes it is writing.
    const uint8_t* src = out + op - offset;
    if (offset >= len) {
      std::memcpy(out + op, src, len);
    } else {
      for (size_t i = 0; i < len; i++) out[op + i] = src[i];
    }
    op += len;
  }
  return op == outSize;
}

std::vector<uint8_t> benchText(size_t size, uint64_t seed) {
  std::vector<uint8_t> out;
  out.reserve(size + 32);
  uint64_t state = seed;
  bool capital = true;
  while (out.size() < size) {
    state = mix64(state);
    // Zipf-like: common words much more often than rare ones.
    const double u = static_cast<double>(state >> 11) * 0x1p-53;
    if ((state & 0x3F) == 0) {
      const std::string n = std::to_string((state >> 20) % 10000);
      out.insert(out.end(), n.begin(), n.end());
    } else {
      const auto w = static_cast<size_t>(static_cast<double>(kWordCount) * u * u);
      const char* word = kWords[std::min(w, kWordCount - 1)];
      const size_t start = out.size();
      out.insert(out.end(), word, word + std::strlen(word));
      if (capital) out[start] = static_cast<uint8_t>(std::toupper(out[start]));
    }
    capital = false;
    const uint64_t punct = (state >> 40) % 16;
    if (punct == 0) {
      out.push_back('.');
      capital = true;
    } else if (punct == 1) {
      out.push_back(',');
    }
    out.push_back(((state >> 48) % 24) == 0 ? '\n' : ' ');
  }
  out.resize(size);
  return out;
}

// ---- Runner ----------------------------------------------------------------------------

BenchRunner::~BenchRunner() { cancel(); }

bool BenchRunner::start(const BenchConfig& config, std::string* error) {
  cancel();
  config_ = config;
  queue_.clear();
  for (const auto& s : benchTests()) {
    if (config.tests.empty() || std::find(config.tests.begin(), config.tests.end(), s.id) != config.tests.end())
      queue_.push_back(&s);
  }
  if (queue_.empty()) {
    if (error) *error = "no test selected";
    return false;
  }
  if (config_.memoryBytes == 0) config_.memoryBytes = uint64_t{512} << 20;
  config_.memoryBytes = std::max<uint64_t>(config_.memoryBytes, uint64_t{16} << 20);
  config_.secondsPerTest = std::clamp(config_.secondsPerTest, 0.05, 60.0);
  threads_ = config.threads > 0 ? config.threads : static_cast<int>(std::thread::hardware_concurrency());
  threads_ = std::max(threads_, 1);
  {
    const std::lock_guard<std::mutex> lock(mutex_);
    results_.clear();
    progress_ = {0, static_cast<int>(queue_.size()), {}};
  }
  cancel_ = false;
  finished_ = false;
  thread_ = std::thread(&BenchRunner::run, this);
  return true;
}

void BenchRunner::cancel() {
  if (thread_.joinable()) {
    cancel_ = true;
    thread_.join();
  }
  finished_ = true;
}

BenchProgress BenchRunner::progress() const {
  const std::lock_guard<std::mutex> lock(mutex_);
  return progress_;
}

std::vector<BenchResult> BenchRunner::results() const {
  const std::lock_guard<std::mutex> lock(mutex_);
  return results_;
}

void BenchRunner::run() {
  for (const BenchSpec* spec : queue_) {
    if (cancel_) break;
    {
      const std::lock_guard<std::mutex> lock(mutex_);
      progress_.current = spec->id;
    }
    BenchResult r = runTest(*spec);
    const std::lock_guard<std::mutex> lock(mutex_);
    if (!cancel_ && (r.value > 0 || !r.ok)) results_.push_back(std::move(r));
    progress_.done++;
  }
  {
    const std::lock_guard<std::mutex> lock(mutex_);
    progress_.current.clear();
  }
  finished_ = true;
}

BenchRunner::Measured BenchRunner::parallel(int threads, const std::function<Batch(int)>& make) {
  std::atomic<int> ready{0};
  std::atomic<bool> go{false};
  Clock::time_point t0, deadline;
  std::vector<uint64_t> units(static_cast<size_t>(threads), 0);
  std::vector<Clock::time_point> ends(static_cast<size_t>(threads));
  std::vector<char> ok(static_cast<size_t>(threads), 1);
  std::vector<std::thread> pool;
  pool.reserve(static_cast<size_t>(threads));
  for (int i = 0; i < threads; i++) {
    pool.emplace_back([&, i] {
      const auto k = static_cast<size_t>(i);
      Batch batch = make(i);
      ready++;
      while (!go.load(std::memory_order_acquire)) std::this_thread::yield();
      if (!batch) {
        ok[k] = 0;
        ends[k] = t0;
        return;
      }
      uint64_t done = 0;
      Clock::time_point now;
      do {
        const uint64_t u = batch();
        if (u == 0) {
          ok[k] = 0;
          break;
        }
        done += u;
        now = Clock::now();
      } while (now < deadline && !cancel_.load(std::memory_order_relaxed));
      units[k] = done;
      ends[k] = Clock::now();
    });
  }
  while (ready.load() < threads) std::this_thread::sleep_for(std::chrono::milliseconds(1));
  t0 = Clock::now();
  deadline = t0 + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(config_.secondsPerTest));
  go.store(true, std::memory_order_release);
  for (auto& t : pool) t.join();
  Measured m;
  uint64_t total = 0;
  Clock::time_point last = t0;
  for (size_t k = 0; k < units.size(); k++) {
    total += units[k];
    last = std::max(last, ends[k]);
    if (!ok[k]) m.ok = false;
  }
  const double seconds = std::chrono::duration<double>(last - t0).count();
  if (seconds > 0 && m.ok) m.perSecond = static_cast<double>(total) / seconds;
  return m;
}

// Random reads, each depending on the one before: one cache line per node,
// all nodes in a single random cycle (Sattolo's shuffle), so the processor
// can neither prefetch nor overlap them.
BenchRunner::Measured BenchRunner::latency(size_t bytes) {
  return parallel(1, [this, bytes](int) -> Batch {
    constexpr size_t kLine = 64;
    const size_t nodes = std::max<size_t>(bytes / kLine, 16);
    auto buffer = std::make_shared<Buffer>(allocate(nodes * kLine));
    if (!*buffer) return nullptr;
    uint8_t* base = buffer->get();
    std::vector<uint32_t> order(nodes);
    for (size_t i = 0; i < nodes; i++) order[i] = static_cast<uint32_t>(i);
    uint64_t rng = 0x1A7E2C;
    for (size_t i = nodes - 1; i > 0; i--) {
      rng = mix64(rng);
      std::swap(order[i], order[rng % i]);
    }
    // order[] is now a single cycle: node i points to node order[i].
    for (size_t i = 0; i < nodes; i++)
      *reinterpret_cast<uint8_t**>(base + i * kLine) = base + static_cast<size_t>(order[i]) * kLine;
    // One full lap: loads the working set and checks the cycle closes.
    uint8_t* p = base;
    for (size_t i = 0; i < nodes; i++) p = *reinterpret_cast<uint8_t**>(p);
    if (p != base || cancel_) return nullptr;
    auto cursor = std::make_shared<uint8_t*>(base);
    constexpr uint64_t kSteps = 1 << 18;
    return [buffer, cursor, base, nodes] {
      uint8_t* q = *cursor;
      for (uint64_t i = 0; i < kSteps; i++) q = *reinterpret_cast<uint8_t**>(q);
      *cursor = q;
      // Still inside the buffer, on a node boundary.
      const auto off = static_cast<size_t>(q - base);
      return off < nodes * kLine && off % kLine == 0 ? kSteps : 0;
    };
  });
}

// Bytes of the cache at `level` (data or unified) and how many of the
// threads share one copy of it; 0 when the level is unknown.
uint64_t BenchRunner::cacheSize(int level, int* sharing) const {
  for (const auto& c : config_.caches) {
    if (c.level != level || c.type == "Instruction" || c.sizeBytes == 0) continue;
    const int instances = std::max(c.instances, 1);
    *sharing = std::max(1, (threads_ + instances - 1) / instances);
    return c.sizeBytes;
  }
  *sharing = 1;
  return 0;
}

BenchResult BenchRunner::runTest(const BenchSpec& spec) {
  BenchResult r;
  r.id = spec.id;
  const std::string id = spec.id;
  const int n = spec.allThreads ? threads_ : 1;
  Measured m;
  if (id == "memory.read" || id == "memory.write" || id == "memory.copy") {
    // Each thread its own slice of one large buffer, so all of them stream
    // from memory at once.
    const size_t perThread = static_cast<size_t>(config_.memoryBytes) / static_cast<size_t>(n) / 4096 * 4096;
    const size_t words = perThread / sizeof(uint64_t);
    Buffer buffer = allocate(perThread * static_cast<size_t>(n));
    if (!buffer || words < 1024) return r;
    uint8_t* base = buffer.get();
    m = parallel(n, [&](int i) -> Batch {
      auto* w = reinterpret_cast<uint64_t*>(base + perThread * static_cast<size_t>(i));
      fillKernel(w, words, 1);  // also faults the pages in before the clock
      if (id == "memory.read") {
        return [w, words] { return sumKernel(w, words) == words ? words * sizeof(uint64_t) : 0; };
      }
      if (id == "memory.write") {
        return [w, words] {
          fillKernel(w, words, 3);
          return w[words / 2] == 3 ? words * sizeof(uint64_t) : 0;
        };
      }
      const size_t half = perThread / 2;
      return [w, half] {
        auto* b = reinterpret_cast<uint8_t*>(w);
        std::memcpy(b + half, b, half);
        return std::memcmp(b + half, b, 64) == 0 ? half : 0;
      };
    });
    r.workingSet = config_.memoryBytes;
    if (m.ok) r.value = m.perSecond / 1e9;
  } else if (id == "memory.latency") {
    const size_t bytes = static_cast<size_t>(std::min<uint64_t>(config_.memoryBytes, uint64_t{256} << 20));
    m = latency(bytes);
    r.workingSet = bytes;
    if (m.ok && m.perSecond > 0) r.value = 1e9 / m.perSecond;
  } else if (spec.group == BenchGroup::Cache) {
    const int level = id[7] - '0';  // "cache.lN."
    int sharing = 1;
    uint64_t size = cacheSize(level, &sharing);
    if (size == 0 && level == 1) size = 32 << 10;
    if (size == 0 && level == 2) size = 256 << 10;
    if (size == 0) return r;  // no such level: no result
    if (id.find("latency") != std::string::npos) {
      // Half the level, minus what the level below already holds.
      int below = 1;
      const uint64_t lower = level > 1 ? cacheSize(level - 1, &below) : 0;
      const uint64_t bytes = std::max<uint64_t>(size / 2, lower * 2);
      m = latency(static_cast<size_t>(bytes));
      r.workingSet = bytes;
      if (m.ok && m.perSecond > 0) r.value = 1e9 / m.perSecond;
    } else {
      const size_t bytes =
          std::max<size_t>(static_cast<size_t>(size / 2 / static_cast<uint64_t>(sharing)) / 256 * 256, 4096);
      const size_t words = bytes / sizeof(uint64_t);
      // Enough passes for a batch of a few hundred microseconds.
      const size_t passes = std::max<size_t>(1, (size_t{2} << 20) / bytes);
      m = parallel(n, [&](int) -> Batch {
        auto buffer = std::make_shared<Buffer>(allocate(bytes));
        if (!*buffer) return nullptr;
        auto* w = reinterpret_cast<uint64_t*>(buffer->get());
        fillKernel(w, words, 1);
        return [buffer, w, words, passes] {
          uint64_t sum = 0;
          for (size_t p = 0; p < passes; p++) {
            const uint64_t* data = w;
            // Opaque to the compiler: every pass really reads the buffer
            // (it would otherwise run the pure function once).
            asm volatile("" : "+r"(data)::"memory");  // NOLINT(portability-no-assembler)
            sum += sumKernel(data, words);
          }
          return sum == words * passes ? words * sizeof(uint64_t) * passes : 0;
        };
      });
      r.workingSet = bytes;
      r.perThread = true;
      if (m.ok) r.value = m.perSecond / 1e9;
    }
  } else if (id == "cpu.integer.single" || id == "cpu.integer.multi") {
    constexpr int kRounds = 1 << 16;
    m = parallel(n, [](int i) -> Batch {
      const auto seed = static_cast<uint64_t>(i) + 1;
      const uint64_t expected = integerKernel(seed, kRounds);
      return [seed, expected] { return integerKernel(seed, kRounds) == expected ? uint64_t{kRounds} : 0; };
    });
    if (m.ok) r.value = m.perSecond / 1e6;
  } else if (id == "cpu.float.single" || id == "cpu.float.multi") {
    constexpr int kRounds = 1 << 15;
    m = parallel(n, [](int i) -> Batch {
      const auto seed = static_cast<uint64_t>(i) + 1;
      const uint64_t expected = fmaKernel(seed, kRounds);
      return [seed, expected] { return fmaKernel(seed, kRounds) == expected ? kRounds * kFmaFlops : 0; };
    });
    if (m.ok) r.value = m.perSecond / 1e9;
  } else if (id == "crypto.aes") {
    static constexpr size_t kBlock = 64 << 10;
    bool hw = false;
    m = parallel(n, [&hw](int i) -> Batch {
      uint8_t key[32];
      for (int b = 0; b < 32; b++)
        key[b] = static_cast<uint8_t>(mix64(static_cast<uint64_t>(i) * 32 + static_cast<uint64_t>(b)));
      auto aes = std::make_shared<Aes256>(key);
      auto data = std::make_shared<std::vector<uint8_t>>(benchText(kBlock, static_cast<uint64_t>(i)));
      // The fast path must agree with the plain one, and decrypting must
      // give the text back.
      std::vector<uint8_t> a(*data), b(*data);
      aes->ctr(a.data(), 4096, 7, 0);
      Aes256(key, true).ctr(b.data(), 4096, 7, 0);
      if (a != b) return nullptr;
      aes->ctr(a.data(), 4096, 7, 0);
      if (std::memcmp(a.data(), data->data(), 4096) != 0) return nullptr;
      if (i == 0) hw = aes->hardware();
      auto counter = std::make_shared<uint64_t>(0);
      return [aes, data, counter] {
        aes->ctr(data->data(), kBlock, 1, *counter);
        *counter += kBlock / 16;
        return uint64_t{kBlock};
      };
    });
#if defined(LHW_AES_X86)
    if (hw) r.engine = "AES-NI";
#else
    if (hw) r.engine = "ARMv8 Crypto";
#endif
    if (m.ok) r.value = m.perSecond / 1e6;
  } else if (id == "crypto.sha3") {
    static constexpr size_t kBlock = 64 << 10;
    m = parallel(n, [](int i) -> Batch {
      auto data = std::make_shared<std::vector<uint8_t>>(benchText(kBlock, static_cast<uint64_t>(i)));
      auto expected = std::make_shared<std::array<uint8_t, 32>>();
      sha3_256(data->data(), kBlock, expected->data());
      return [data, expected] {
        std::array<uint8_t, 32> d{};
        sha3_256(data->data(), kBlock, d.data());
        return d == *expected ? uint64_t{kBlock} : 0;
      };
    });
    if (m.ok) r.value = m.perSecond / 1e6;
  } else if (id == "compress.pack" || id == "compress.unpack") {
    static constexpr size_t kBlock = 256 << 10;
    const bool pack = id == "compress.pack";
    std::atomic<size_t> packedSize{0};
    m = parallel(n, [pack, &packedSize](int i) -> Batch {
      auto text = std::make_shared<std::vector<uint8_t>>(benchText(kBlock, static_cast<uint64_t>(i) + 100));
      auto packed = std::make_shared<std::vector<uint8_t>>(lzCompress(text->data(), kBlock));
      auto out = std::make_shared<std::vector<uint8_t>>(kBlock);
      if (!lzDecompress(packed->data(), packed->size(), out->data(), kBlock) || *out != *text) return nullptr;
      if (i == 0) packedSize = packed->size();
      if (pack) {
        return [text, packed] {
          const auto again = lzCompress(text->data(), kBlock);
          return again.size() == packed->size() && again.back() == packed->back() ? uint64_t{kBlock} : 0;
        };
      }
      auto count = std::make_shared<uint64_t>(0);
      return [text, packed, out, count] {
        if (!lzDecompress(packed->data(), packed->size(), out->data(), kBlock)) return uint64_t{0};
        // A full comparison now and then: cheap next to the work.
        if ((++*count & 15) == 0 && *out != *text) return uint64_t{0};
        return uint64_t{kBlock};
      };
    });
    if (packedSize > 0) r.ratio = static_cast<double>(kBlock) / static_cast<double>(packedSize.load());
    if (m.ok) r.value = m.perSecond / 1e6;
  }
  r.ok = m.ok;
  if (cancel_) r.value = 0;
  return r;
}

// ---- Saved runs --------------------------------------------------------------------------

namespace {

std::string clean(const std::string& s) {
  std::string out = s;
  for (char& c : out) {
    if (c == '\t' || c == '\n' || c == '\r') c = ' ';
  }
  return out;
}

std::vector<std::string> splitTabs(const std::string& line) {
  std::vector<std::string> parts;
  size_t start = 0;
  for (;;) {
    const size_t tab = line.find('\t', start);
    parts.push_back(line.substr(start, tab == std::string::npos ? std::string::npos : tab - start));
    if (tab == std::string::npos) break;
    start = tab + 1;
  }
  return parts;
}

}  // namespace

std::string serializeBenchRuns(const std::vector<BenchRun>& runs) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out.precision(17);
  out << "lhwmon-benchmarks\t1\n";
  for (const auto& run : runs) {
    out << "run\t" << run.time << '\t' << run.threads << '\t' << clean(run.label) << '\t' << clean(run.cpu) << '\t'
        << clean(run.system) << '\n';
    for (const auto& [id, value] : run.values) out << "value\t" << clean(id) << '\t' << value << '\n';
  }
  return out.str();
}

std::vector<BenchRun> parseBenchRuns(const std::string& text) {
  std::vector<BenchRun> runs;
  std::istringstream in(text);
  std::string line;
  bool header = false;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    const auto parts = splitTabs(line);
    if (!header) {
      if (parts[0] != "lhwmon-benchmarks") return {};
      header = true;
      continue;
    }
    if (parts[0] == "run" && parts.size() >= 6) {
      BenchRun run;
      run.time = std::strtoll(parts[1].c_str(), nullptr, 10);
      run.threads = static_cast<int>(std::strtol(parts[2].c_str(), nullptr, 10));
      run.label = parts[3];
      run.cpu = parts[4];
      run.system = parts[5];
      runs.push_back(std::move(run));
    } else if (parts[0] == "value" && parts.size() >= 3 && !runs.empty()) {
      // Not strtod: the application's locale may want a decimal comma.
      std::istringstream number(parts[2]);
      number.imbue(std::locale::classic());
      double v = 0;
      if ((number >> v) && std::isfinite(v) && v > 0) runs.back().values[parts[1]] = v;
    }
  }
  return runs;
}

}  // namespace lhw
