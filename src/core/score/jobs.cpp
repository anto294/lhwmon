// The timed work of the score (docs/SCORE.md), and nothing else.
//
// lhwmon does not run this file. It runs the machine code that freeze.sh made
// from it once, in x86-64-v3.s, x86-64-v1.s and aarch64.s: compiled by each
// distribution with its own compiler, the same work gave results up to 12 %
// apart on one processor. The tests do compile it, and check that the frozen
// code gives the same answers.
//
// So nothing here calls a library or allocates, and nothing is left for a
// compiler or a processor to decide: whole numbers of a stated size, and
// floating point without contraction (-ffp-contract=off). A change here, or in
// the frozen code, is a new scale.
#include <cstddef>

#include "compiler.h"
#if defined(__x86_64__)
#include <immintrin.h>
#elif defined(__aarch64__)
#include <arm_neon.h>
#endif

// LHW_SCORE_VARIANT is what this is compiled as: "v3", "v1", "arm", or "source"
// for the tests.
#define LHW_JOIN2(name, variant) lhw_score_##name##_##variant
#define LHW_JOIN(name, variant) LHW_JOIN2(name, variant)
#define JOB(type, name) __attribute__((noinline)) type LHW_JOIN(name, LHW_SCORE_VARIANT)

LHW_SCORE_DECLARE(source)

using namespace lhw::score;

namespace {

using V4 = uint64_t __attribute__((vector_size(32)));

inline uint64_t mix(uint64_t x) {
  x += 0x9E3779B97F4A7C15ULL;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
  return x ^ (x >> 31);
}
inline uint64_t rotl(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }
inline uint64_t get64(const uint8_t* p) {
  uint64_t v;
  __builtin_memcpy(&v, p, 8);
  return v;
}
inline void copy16(uint8_t* to, const uint8_t* from) {
  uint64_t a, b;
  __builtin_memcpy(&a, from, 8);
  __builtin_memcpy(&b, from + 8, 8);
  __builtin_memcpy(to, &a, 8);
  __builtin_memcpy(to + 8, &b, 8);
}
inline bool letter(uint8_t c) { return static_cast<uint8_t>((c | 32) - 'a') < 26; }
inline bool digit(uint8_t c) { return static_cast<uint8_t>(c - '0') < 10; }

// ---- Scripts -------------------------------------------------------------------
//
// A dynamic language. Every value is an object on a heap, counted by those who
// hold it, as in Python. The program counts the words of a text in a
// dictionary, keeps them in a list, goes through the list, and does sums.

struct Machine {
  Object* heap;
  uint32_t free;  // the first of the objects nobody holds; `a` is the next
  uint32_t* dictionary;
  const uint8_t* text;
  uint32_t variables[32];
};

inline uint32_t make(Machine& m, uint32_t type, uint64_t value, uint32_t a, uint32_t b) {
  const uint32_t i = m.free;
  Object& o = m.heap[i];
  m.free = o.a;
  o.holders = 1;
  o.type = type;
  o.value = value;
  o.a = a;
  o.b = b;
  return i;
}
inline uint32_t hold(Machine& m, uint32_t i) {
  m.heap[i].holders++;
  return i;
}
__attribute__((noinline)) void release(Machine& m, uint32_t i) {
  while (i) {
    Object& o = m.heap[i];
    if (--o.holders) return;
    const uint32_t next = o.a, other = o.b;
    const bool pair = o.type >= 2;
    o.a = m.free;
    m.free = i;
    if (!pair) return;
    if (other) release(m, other);
    i = next;
  }
}
// The place of a string in the dictionary, or the empty one where it goes. Of a
// string, `value` is the hash, `a` where it begins, `b` how long it is.
__attribute__((noinline)) uint32_t* find(Machine& m, uint32_t key) {
  const Object& k = m.heap[key];
  for (uint32_t s = static_cast<uint32_t>(k.value >> 7) & (kDictionaryPlaces - 1);;
       s = (s + 1) & (kDictionaryPlaces - 1)) {
    uint32_t* entry = m.dictionary + size_t{2} * s;
    if (!entry[0]) return entry;
    const Object& o = m.heap[entry[0]];
    if (o.value != k.value || o.b != k.b) continue;
    uint32_t j = 0;
    while (j < k.b && m.text[o.a + j] == m.text[k.a + j]) j++;
    if (j == k.b) return entry;
  }
}

// ---- Database --------------------------------------------------------------------
//
// Rows put in a tree in the order they come, looked up one by one, then read in
// order and added up by group.

constexpr uint32_t kNodeKeys = 14;

struct Index {
  Node* nodes;
  uint32_t used, root;
};

// How many of the node's keys come before `key`; no jump depends on them.
inline uint32_t placeOf(const Node& x, uint64_t key) {
  uint32_t c = 0;
  for (uint32_t i = 0; i < kNodeKeys; i++)
    c += static_cast<uint32_t>(x.key[i] < key) & static_cast<uint32_t>(i < x.count);
  return c;
}

// True when the node had to be split: `upKey` and `upTo` are then for the one above.
__attribute__((noinline)) bool insert(Index& t, uint32_t at, uint64_t key, uint32_t value, uint64_t* upKey,
                                      uint32_t* upTo) {
  Node& x = t.nodes[at];
  uint32_t i = placeOf(x, key);
  if (!x.leaf) {
    if (i < x.count && x.key[i] == key) i++;
    uint64_t childKey = 0;
    uint32_t childTo = 0;
    if (!insert(t, x.to[i], key, value, &childKey, &childTo)) return false;
    key = childKey;
    value = childTo;
  }
  if (x.count < kNodeKeys) {
    for (uint32_t j = x.count; j > i; j--) x.key[j] = x.key[j - 1];
    if (x.leaf) {
      for (uint32_t j = x.count; j > i; j--) x.to[j] = x.to[j - 1];
      x.to[i] = value;
    } else {
      for (uint32_t j = x.count + 1; j > i + 1; j--) x.to[j] = x.to[j - 1];
      x.to[i + 1] = value;
    }
    x.key[i] = key;
    x.count++;
    return false;
  }
  constexpr uint32_t kHalf = kNodeKeys / 2;
  const uint32_t other = t.used++;
  Node& y = t.nodes[other];
  y.leaf = x.leaf;
  if (x.leaf) {
    y.count = kHalf;
    for (uint32_t j = 0; j < kHalf; j++) {
      y.key[j] = x.key[kHalf + j];
      y.to[j] = x.to[kHalf + j];
    }
    x.count = kHalf;
    y.next = x.next;
    x.next = other;
    uint64_t a = 0;
    uint32_t b = 0;
    insert(t, key < y.key[0] ? at : other, key, value, &a, &b);
    *upKey = y.key[0];
  } else {
    const uint64_t middle = x.key[kHalf];
    y.count = kHalf - 1;
    for (uint32_t j = 0; j < kHalf - 1; j++) y.key[j] = x.key[kHalf + 1 + j];
    for (uint32_t j = 0; j < kHalf; j++) y.to[j] = x.to[kHalf + 1 + j];
    x.count = kHalf;
    Node& z = key < middle ? x : y;
    const uint32_t q = placeOf(z, key);
    for (uint32_t j = z.count; j > q; j--) z.key[j] = z.key[j - 1];
    for (uint32_t j = z.count + 1; j > q + 1; j--) z.to[j] = z.to[j - 1];
    z.key[q] = key;
    z.to[q + 1] = value;
    z.count++;
    *upKey = middle;
  }
  *upTo = other;
  return true;
}

// ---- Compression -------------------------------------------------------------------

inline uint8_t* putLength(uint8_t* o, uint64_t n) {
  while (n >= 255) {
    *o++ = 255;
    n -= 255;
  }
  *o++ = static_cast<uint8_t>(n);
  return o;
}
inline uint32_t packPlace(uint64_t v) { return static_cast<uint32_t>((v << 24) * 889523592379ULL >> 50); }

// ---- Encryption --------------------------------------------------------------------

constexpr size_t kRounds = 14;  // of AES-256

inline uint32_t big32(const uint8_t* p) {
  uint32_t v;
  __builtin_memcpy(&v, p, 4);
  return __builtin_bswap32(v);
}

// ---- Geometry ----------------------------------------------------------------------

struct Vec {
  float x, y, z;
};
inline Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec operator*(Vec a, float f) { return {a.x * f, a.y * f, a.z * f}; }
inline float dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float root(float x) { return __builtin_sqrtf(x); }

// The first ball on the way from `from` towards `to` that is nearer than
// `distance`, which becomes its own; none: kBalls.
inline uint32_t nearest(const Ball* balls, Vec from, Vec to, float& distance) {
  uint32_t found = kBalls;
  for (uint32_t i = 0; i < kBalls; i++) {
    const Vec c = Vec{balls[i].x, balls[i].y, balls[i].z} - from;
    const float along = dot(c, to);
    const float inside = balls[i].radius * balls[i].radius - (dot(c, c) - along * along);
    if (along <= 0.0F || inside <= 0.0F) continue;
    const float t = along - root(inside);
    if (t > 0.001F && t < distance) {
      distance = t;
      found = i;
    }
  }
  return found;
}
// Whether anything stands between a point and the light.
inline bool inShadow(const Ball* balls, Vec from, Vec to) {
  for (uint32_t i = 0; i < kBalls; i++) {
    const Vec c = Vec{balls[i].x, balls[i].y, balls[i].z} - from;
    const float along = dot(c, to);
    if (along > 0.0F && balls[i].radius * balls[i].radius > dot(c, c) - along * along) return true;
  }
  return false;
}
inline uint32_t shade(float x) { return x >= 1.0F ? 255U : static_cast<uint32_t>(x * 255.0F); }

}  // namespace

extern "C" {

#define DECLARE_COPY(n) uint64_t LHW_SCORE_COPY(LHW_SCORE_VARIANT, n)(Source&);
LHW_SCORE_COPIES(DECLARE_COPY)
#define COPY(n) LHW_SCORE_COPY(LHW_SCORE_VARIANT, n),

// Reads a source as a compiler does, see compiler.cpp.
JOB(uint64_t, compile)(const uint8_t* source, Branch* trees, Name* names, uint32_t* out) {
  static uint64_t (*const copies[kCopies])(Source&) = {LHW_SCORE_COPIES(COPY)};
  Source c = {source, 0, trees, 1, names, out, 0, ';', 0};
  for (uint32_t i = 0; i < kNames; i++) names[i].hash = 0;
  uint64_t h = 0;
  for (uint32_t f = 0; c.word; f++) h = mix(h ^ copies[static_cast<uint32_t>(mix(f) >> 8) % kCopies](c));
  return h ^ c.written ^ static_cast<uint64_t>(c.used) << 40;
}

// Written as today's programs do: eight and sixteen bytes at a time, few jumps
// that cannot be foreseen, longer steps where nothing repeats.
JOB(uint64_t, pack)(const uint8_t* in, uint8_t* out, uint32_t* table, uint64_t* size) {
  for (uint32_t i = 0; i < kPackPlaces; i++) table[i] = 0;
  constexpr uint64_t kLimit = kTextBytes - kSpare;
  uint8_t* o = out;
  uint64_t at = 1, done = 0, misses = 0, h = 0;
  while (at < kLimit) {
    const uint64_t v = get64(in + at);
    uint32_t& place = table[packPlace(v)];
    const uint64_t before = place;
    place = static_cast<uint32_t>(at);
    if (at - before > 65535 || static_cast<uint32_t>(get64(in + before)) != static_cast<uint32_t>(v)) {
      at += 1 + (misses++ >> 6);
      continue;
    }
    misses = 0;
    uint64_t length = 4;
    while (at + length < kLimit) {
      const uint64_t x = get64(in + at + length) ^ get64(in + before + length);
      if (x) {
        length += static_cast<uint64_t>(__builtin_ctzll(x)) >> 3;
        break;
      }
      length += 8;
    }
    const uint64_t fresh = at - done, more = length - 4;
    *o++ = static_cast<uint8_t>((fresh < 15 ? fresh : 15) << 4 | (more < 15 ? more : 15));
    if (fresh >= 15) o = putLength(o, fresh - 15);
    for (uint64_t i = 0; i < fresh; i += 16) copy16(o + i, in + done + i);
    o += fresh;
    *o++ = static_cast<uint8_t>(at - before);
    *o++ = static_cast<uint8_t>((at - before) >> 8);
    if (more >= 15) o = putLength(o, more - 15);
    h = h * 31 + ((at - before) ^ length << 20 ^ fresh << 40);
    at += length;
    done = at;
    table[packPlace(get64(in + at - 2))] = static_cast<uint32_t>(at - 2);
  }
  const uint64_t fresh = kTextBytes - done;
  *o++ = static_cast<uint8_t>((fresh < 15 ? fresh : 15) << 4);
  if (fresh >= 15) o = putLength(o, fresh - 15);
  for (uint64_t i = 0; i < fresh; i++) o[i] = in[done + i];
  *size = static_cast<uint64_t>(o + fresh - out);
  return h ^ *size;
}

JOB(uint64_t, unpack)(const uint8_t* in, uint64_t size, uint8_t* out) {
  const uint8_t* p = in;
  const uint8_t* const end = in + size;
  uint8_t* o = out;
  uint64_t h = 0;
  for (;;) {
    const uint32_t token = *p++;
    uint64_t fresh = token >> 4;
    if (fresh == 15) {
      uint8_t b = 255;
      for (; b == 255; fresh += b) b = *p++;
    }
    if (static_cast<uint64_t>(end - p) <= fresh) {
      for (uint64_t i = 0; i < fresh; i++) o[i] = p[i];
      o += fresh;
      break;
    }
    copy16(o, p);
    for (uint64_t i = 16; i < fresh; i += 16) copy16(o + i, p + i);
    p += fresh;
    o += fresh;
    const uint64_t back = static_cast<uint64_t>(p[0]) | static_cast<uint64_t>(p[1]) << 8;
    p += 2;
    uint64_t length = token & 15;
    if (length == 15) {
      uint8_t b = 255;
      for (; b == 255; length += b) b = *p++;
    }
    length += 4;
    const uint8_t* from = o - back;
    if (back >= 16) {
      copy16(o, from);
      for (uint64_t i = 16; i < length; i += 16) copy16(o + i, from + i);
    } else {
      for (uint64_t i = 0; i < length; i++) o[i] = from[i];
    }
    o += length;
    h = h * 31 + length;
  }
  return h ^ static_cast<uint64_t>(o - out);
}

JOB(uint64_t, script)(const uint32_t* program, Object* heap, uint32_t objects, uint32_t* dictionary,
                      const uint8_t* text, uint64_t length) {
  Machine m = {heap, 1, dictionary, text, {}};
  for (uint32_t i = 0; i < 2 * kDictionaryPlaces; i++) dictionary[i] = 0;
  // An old heap: what is made one after the other is not one beside the other.
  const uint32_t last = objects - 1, step = (2654435761U % (last - 1)) | 1;
  for (uint32_t i = 1, p = 1; i < objects; i++) {
    uint32_t next = p + step;
    if (next >= objects) next -= last;
    heap[p].a = i < last ? next : 0;
    heap[p].holders = 0;
    p = next;
  }
  uint32_t stack[64];
  uint32_t* top = stack;  // past the last one
  uint64_t at = 0, pc = 0, done = 0;
  const auto number = [&](uint64_t v) { *top++ = make(m, 0, v, 0, 0); };
  for (;;) {
    const uint32_t w = program[pc++], k = w >> 8;
    done++;
    switch (w & 255) {
      case kConstant:
        number(k);
        break;
      case kLoad:
        *top++ = m.variables[k] ? hold(m, m.variables[k]) : 0;
        break;
      case kStore: {
        const uint32_t old = m.variables[k];
        m.variables[k] = *--top;
        if (old) release(m, old);
        break;
      }
      case kAdd: {
        const uint32_t b = *--top, a = *--top;
        number(heap[a].value + heap[b].value);
        release(m, a);
        release(m, b);
        break;
      }
      case kMultiply: {
        const uint32_t b = *--top, a = *--top;
        number(heap[a].value * heap[b].value);
        release(m, a);
        release(m, b);
        break;
      }
      case kMix: {
        const uint32_t a = *--top;
        number(mix(heap[a].value));
        release(m, a);
        break;
      }
      case kRemainder: {
        const uint32_t a = *--top;
        number(heap[a].value % k);
        release(m, a);
        break;
      }
      case kLess: {
        const uint32_t b = *--top, a = *--top;
        number(heap[a].value < heap[b].value);
        release(m, a);
        release(m, b);
        break;
      }
      case kJump:
        pc = k;
        break;
      case kUnless: {
        const uint32_t a = *--top;
        const bool yes = a && heap[a].value;
        if (a) release(m, a);
        if (!yes) pc = k;
        break;
      }
      case kWord: {
        while (at < length && !letter(text[at])) at++;
        const uint64_t from = at;
        uint64_t h = 5381;
        while (at < length && letter(text[at])) h = h * 33 ^ text[at++];
        *top++ = at > from ? make(m, 1, h * 0x9E3779B97F4A7C15ULL, static_cast<uint32_t>(from),
                                  static_cast<uint32_t>(at - from))
                           : 0;
        break;
      }
      case kGet: {
        const uint32_t a = *--top;
        const uint32_t* entry = find(m, a);
        *top++ = entry[0] ? hold(m, entry[1]) : make(m, 0, 0, 0, 0);
        release(m, a);
        break;
      }
      case kSet: {
        const uint32_t v = *--top, a = *--top;
        uint32_t* entry = find(m, a);
        if (entry[0]) {
          release(m, entry[1]);
          release(m, a);
        } else {
          entry[0] = a;
        }
        entry[1] = v;
        break;
      }
      case kPair: {  // `a`: the rest of the list, `b`: its first
        const uint32_t b = *--top, a = *--top;
        *top++ = make(m, 2, a && b ? heap[a].value ^ heap[b].value : 0, b, a);
        break;
      }
      case kFirst: {
        const uint32_t a = *--top;
        *top++ = hold(m, heap[a].b);
        release(m, a);
        break;
      }
      case kRest: {
        const uint32_t a = *--top;
        *top++ = heap[a].a ? hold(m, heap[a].a) : 0;
        release(m, a);
        break;
      }
      case kIsNothing: {
        const uint32_t a = *--top;
        number(a == 0);
        if (a) release(m, a);
        break;
      }
      case kDrop: {
        const uint32_t a = *--top;
        if (a) release(m, a);
        break;
      }
      case kFinish: {
        uint64_t h = done;
        for (uint32_t i = 0; i < 2 * kDictionaryPlaces; i += 2)
          if (dictionary[i]) h += mix(heap[dictionary[i]].value ^ heap[dictionary[i + 1]].value);
        return h ^ heap[m.variables[k]].value;
      }
      default:
        return 0;
    }
  }
}

JOB(uint64_t, database)(const Row* rows, uint32_t count, Node* nodes, uint64_t* sums) {
  Index t = {nodes, 2, 1};
  nodes[1].count = 0;
  nodes[1].leaf = 1;
  nodes[1].next = 0;
  for (uint32_t i = 0; i < count; i++) {
    uint64_t key = 0;
    uint32_t to = 0;
    if (insert(t, t.root, rows[i].key, i, &key, &to)) {
      const uint32_t r = t.used++;
      Node& x = nodes[r];
      x.count = 1;
      x.leaf = 0;
      x.key[0] = key;
      x.to[0] = t.root;
      x.to[1] = to;
      t.root = r;
    }
  }
  uint64_t h = t.used;
  for (uint32_t i = 0; i < count; i++) {
    const uint64_t key = rows[mix(i) % count].key;
    uint32_t at = t.root;
    while (!nodes[at].leaf) {
      const Node& x = nodes[at];
      uint32_t j = placeOf(x, key);
      if (j < x.count && x.key[j] == key) j++;
      at = x.to[j];
    }
    const Node& x = nodes[at];
    const uint32_t j = placeOf(x, key);
    if (j < x.count && x.key[j] == key) {
      const Row& r = rows[x.to[j]];
      h = h * 31 + r.amount + r.name[h & 15];
    }
  }
  for (uint32_t i = 0; i < kGroups; i++) sums[i] = 0;
  uint32_t at = t.root;
  while (!nodes[at].leaf) at = nodes[at].to[0];
  for (; at; at = nodes[at].next) {
    for (uint32_t j = 0; j < nodes[at].count; j++) {
      const Row& r = rows[nodes[at].to[j]];
      if (r.amount & 3) sums[r.group & (kGroups - 1)] += r.amount;
    }
  }
  for (uint32_t i = 0; i < kGroups; i++) h = mix(h ^ sums[i]);
  return h;
}

// The counter is in the second half of the block, its high byte first; the
// first half is always 7. The answer has every byte written in it.
#if defined(__x86_64__)
#define AES_TARGET __attribute__((target("aes,sse2")))
AES_TARGET JOB(uint64_t, aes)(const uint8_t* keys, const uint8_t* in, uint8_t* out, uint64_t blocks, uint64_t counter) {
  __m128i k[kRounds + 1];
  for (size_t i = 0; i <= kRounds; i++) k[i] = _mm_loadu_si128(reinterpret_cast<const __m128i*>(keys + 16 * i));
  __m128i all = _mm_setzero_si128();
#define EACH(F) F(0) F(1) F(2) F(3) F(4) F(5) F(6) F(7)
#define BEGIN(i) \
  __m128i a##i = _mm_xor_si128(_mm_set_epi64x(static_cast<int64_t>(__builtin_bswap64(counter + b + (i))), 7), k[0]);
#define ROUND(i) a##i = _mm_aesenc_si128(a##i, key);
#define END(i)                                                                                  \
  a##i = _mm_xor_si128(_mm_aesenclast_si128(a##i, k[kRounds]),                                  \
                       _mm_loadu_si128(reinterpret_cast<const __m128i*>(in + 16 * (b + (i))))); \
  _mm_storeu_si128(reinterpret_cast<__m128i*>(out + 16 * (b + (i))), a##i);                     \
  all = _mm_xor_si128(all, a##i);
  for (uint64_t b = 0; b < blocks; b += 8) {
    EACH(BEGIN)
    for (size_t r = 1; r < kRounds; r++) {
      const __m128i key = k[r];
      EACH(ROUND)
    }
    EACH(END)
  }
#undef EACH
#undef BEGIN
#undef ROUND
#undef END
  uint64_t h[2];
  _mm_storeu_si128(reinterpret_cast<__m128i*>(h), all);
  return mix(h[0]) ^ h[1];
}
#elif defined(__aarch64__)
#if defined(__clang__)
#define AES_TARGET __attribute__((target("aes")))
#else
#define AES_TARGET __attribute__((target("+crypto")))
#endif
AES_TARGET JOB(uint64_t, aes)(const uint8_t* keys, const uint8_t* in, uint8_t* out, uint64_t blocks, uint64_t counter) {
  uint8x16_t k[kRounds + 1];
  for (size_t i = 0; i <= kRounds; i++) k[i] = vld1q_u8(keys + 16 * i);
  uint8x16_t all = vdupq_n_u8(0);
#define EACH(F) F(0) F(1) F(2) F(3) F(4) F(5) F(6) F(7)
#define BEGIN(i)    \
  uint8x16_t a##i = \
      vreinterpretq_u8_u64(vcombine_u64(vcreate_u64(7), vcreate_u64(__builtin_bswap64(counter + b + (i)))));
#define ROUND(i) a##i = vaesmcq_u8(vaeseq_u8(a##i, key));
#define END(i)                                                                                           \
  a##i = veorq_u8(vld1q_u8(in + 16 * (b + (i))), veorq_u8(vaeseq_u8(a##i, k[kRounds - 1]), k[kRounds])); \
  vst1q_u8(out + 16 * (b + (i)), a##i);                                                                  \
  all = veorq_u8(all, a##i);
  for (uint64_t b = 0; b < blocks; b += 8) {
    EACH(BEGIN)
    for (size_t r = 0; r < kRounds - 1; r++) {
      const uint8x16_t key = k[r];
      EACH(ROUND)
    }
    EACH(END)
  }
#undef EACH
#undef BEGIN
#undef ROUND
#undef END
  uint64_t h[2];
  vst1q_u8(reinterpret_cast<uint8_t*>(h), all);
  return mix(h[0]) ^ h[1];
}
#else
JOB(uint64_t, aes)(const uint8_t*, const uint8_t*, uint8_t*, uint64_t, uint64_t) { return 0; }
#endif

JOB(uint64_t, aesPlain)(const uint8_t* keys, const uint32_t* tables, const uint8_t* in, uint8_t* out, uint64_t blocks,
                        uint64_t counter) {
  uint32_t k[4 * (kRounds + 1)];
  for (size_t i = 0; i < 4 * (kRounds + 1); i++) k[i] = big32(keys + 4 * i);
  const uint32_t *t0 = tables, *t1 = tables + 256, *t2 = tables + 512, *t3 = tables + 768;
  const auto* box = reinterpret_cast<const uint8_t*>(tables + 1024);
  uint64_t first = 0, second = 0;
  for (uint64_t b = 0; b < blocks; b++) {
    const uint64_t count = counter + b;
    uint32_t a0 = 0x07000000U ^ k[0], a1 = k[1], a2 = static_cast<uint32_t>(count >> 32) ^ k[2],
             a3 = static_cast<uint32_t>(count) ^ k[3];
    const uint32_t* key = k + 4;
    for (size_t r = 1; r < kRounds; r++, key += 4) {
      const uint32_t b0 = t0[a0 >> 24] ^ t1[a1 >> 16 & 255] ^ t2[a2 >> 8 & 255] ^ t3[a3 & 255] ^ key[0];
      const uint32_t b1 = t0[a1 >> 24] ^ t1[a2 >> 16 & 255] ^ t2[a3 >> 8 & 255] ^ t3[a0 & 255] ^ key[1];
      const uint32_t b2 = t0[a2 >> 24] ^ t1[a3 >> 16 & 255] ^ t2[a0 >> 8 & 255] ^ t3[a1 & 255] ^ key[2];
      const uint32_t b3 = t0[a3 >> 24] ^ t1[a0 >> 16 & 255] ^ t2[a1 >> 8 & 255] ^ t3[a2 & 255] ^ key[3];
      a0 = b0;
      a1 = b1;
      a2 = b2;
      a3 = b3;
    }
    const auto last = [box](uint32_t w, uint32_t x, uint32_t y, uint32_t z) {
      return static_cast<uint32_t>(box[w >> 24]) << 24 | static_cast<uint32_t>(box[x >> 16 & 255]) << 16 |
             static_cast<uint32_t>(box[y >> 8 & 255]) << 8 | box[z & 255];
    };
    const uint64_t high = static_cast<uint64_t>(last(a0, a1, a2, a3) ^ key[0]) << 32 | (last(a1, a2, a3, a0) ^ key[1]);
    const uint64_t low = static_cast<uint64_t>(last(a2, a3, a0, a1) ^ key[2]) << 32 | (last(a3, a0, a1, a2) ^ key[3]);
    const uint64_t x = get64(in + 16 * b) ^ __builtin_bswap64(high),
                   y = get64(in + 16 * b + 8) ^ __builtin_bswap64(low);
    __builtin_memcpy(out + 16 * b, &x, 8);
    __builtin_memcpy(out + 16 * b + 8, &y, 8);
    first ^= x;
    second ^= y;
  }
  return mix(first) ^ second;
}

// SHA3-256 over whole blocks. Written out lane by lane, or the state stays in
// memory and the figure measures that.
JOB(uint64_t, sha3)(const uint8_t* in, uint64_t blocks) {
  static const uint64_t constants[24] = {
      0x0000000000000001ULL, 0x0000000000008082ULL, 0x800000000000808aULL, 0x8000000080008000ULL, 0x000000000000808bULL,
      0x0000000080000001ULL, 0x8000000080008081ULL, 0x8000000000008009ULL, 0x000000000000008aULL, 0x0000000000000088ULL,
      0x0000000080008009ULL, 0x000000008000000aULL, 0x000000008000808bULL, 0x800000000000008bULL, 0x8000000000008089ULL,
      0x8000000000008003ULL, 0x8000000000008002ULL, 0x8000000000000080ULL, 0x000000000000800aULL, 0x800000008000000aULL,
      0x8000000080008081ULL, 0x8000000000008080ULL, 0x0000000080000001ULL, 0x8000000080008008ULL};
  uint64_t a[25] = {};
  for (uint64_t n = 0; n < blocks; n++, in += kSha3Block) {
    for (size_t i = 0; i < kSha3Block / 8; i++) a[i] ^= get64(in + 8 * i);
    for (const uint64_t constant : constants) {
      const uint64_t c0 = a[0] ^ a[5] ^ a[10] ^ a[15] ^ a[20];
      const uint64_t c1 = a[1] ^ a[6] ^ a[11] ^ a[16] ^ a[21];
      const uint64_t c2 = a[2] ^ a[7] ^ a[12] ^ a[17] ^ a[22];
      const uint64_t c3 = a[3] ^ a[8] ^ a[13] ^ a[18] ^ a[23];
      const uint64_t c4 = a[4] ^ a[9] ^ a[14] ^ a[19] ^ a[24];
      const uint64_t d0 = c4 ^ rotl(c1, 1);
      const uint64_t d1 = c0 ^ rotl(c2, 1);
      const uint64_t d2 = c1 ^ rotl(c3, 1);
      const uint64_t d3 = c2 ^ rotl(c4, 1);
      const uint64_t d4 = c3 ^ rotl(c0, 1);
      const uint64_t b0 = a[0] ^ d0;
      const uint64_t b1 = rotl(a[6] ^ d1, 44);
      const uint64_t b2 = rotl(a[12] ^ d2, 43);
      const uint64_t b3 = rotl(a[18] ^ d3, 21);
      const uint64_t b4 = rotl(a[24] ^ d4, 14);
      const uint64_t b5 = rotl(a[3] ^ d3, 28);
      const uint64_t b6 = rotl(a[9] ^ d4, 20);
      const uint64_t b7 = rotl(a[10] ^ d0, 3);
      const uint64_t b8 = rotl(a[16] ^ d1, 45);
      const uint64_t b9 = rotl(a[22] ^ d2, 61);
      const uint64_t b10 = rotl(a[1] ^ d1, 1);
      const uint64_t b11 = rotl(a[7] ^ d2, 6);
      const uint64_t b12 = rotl(a[13] ^ d3, 25);
      const uint64_t b13 = rotl(a[19] ^ d4, 8);
      const uint64_t b14 = rotl(a[20] ^ d0, 18);
      const uint64_t b15 = rotl(a[4] ^ d4, 27);
      const uint64_t b16 = rotl(a[5] ^ d0, 36);
      const uint64_t b17 = rotl(a[11] ^ d1, 10);
      const uint64_t b18 = rotl(a[17] ^ d2, 15);
      const uint64_t b19 = rotl(a[23] ^ d3, 56);
      const uint64_t b20 = rotl(a[2] ^ d2, 62);
      const uint64_t b21 = rotl(a[8] ^ d3, 55);
      const uint64_t b22 = rotl(a[14] ^ d4, 39);
      const uint64_t b23 = rotl(a[15] ^ d0, 41);
      const uint64_t b24 = rotl(a[21] ^ d1, 2);
      a[0] = b0 ^ (~b1 & b2) ^ constant;
      a[1] = b1 ^ (~b2 & b3);
      a[2] = b2 ^ (~b3 & b4);
      a[3] = b3 ^ (~b4 & b0);
      a[4] = b4 ^ (~b0 & b1);
      a[5] = b5 ^ (~b6 & b7);
      a[6] = b6 ^ (~b7 & b8);
      a[7] = b7 ^ (~b8 & b9);
      a[8] = b8 ^ (~b9 & b5);
      a[9] = b9 ^ (~b5 & b6);
      a[10] = b10 ^ (~b11 & b12);
      a[11] = b11 ^ (~b12 & b13);
      a[12] = b12 ^ (~b13 & b14);
      a[13] = b13 ^ (~b14 & b10);
      a[14] = b14 ^ (~b10 & b11);
      a[15] = b15 ^ (~b16 & b17);
      a[16] = b16 ^ (~b17 & b18);
      a[17] = b17 ^ (~b18 & b19);
      a[18] = b18 ^ (~b19 & b15);
      a[19] = b19 ^ (~b15 & b16);
      a[20] = b20 ^ (~b21 & b22);
      a[21] = b21 ^ (~b22 & b23);
      a[22] = b22 ^ (~b23 & b24);
      a[23] = b23 ^ (~b24 & b20);
      a[24] = b24 ^ (~b20 & b21);
    }
  }
  return a[0];
}

// Finds the words of a text, makes them lower case and counts how often each comes.
JOB(uint64_t, words)(const uint8_t* text, uint64_t length, Word* table) {
  for (uint32_t i = 0; i < kWords; i++) {
    table[i].hash = 0;
    table[i].count = 0;
  }
  uint64_t found = 0, i = 0;
  while (i < length) {
    while (i < length && !letter(text[i]) && !digit(text[i])) i++;
    const uint64_t at = i;
    uint64_t h = 0xcbf29ce484222325ULL;
    for (; i < length; i++) {
      uint8_t c = text[i];
      if (static_cast<uint8_t>(c - 'A') < 26)
        c |= 32;
      else if (static_cast<uint8_t>(c - 'a') >= 26 && !digit(c))
        break;
      h = (h ^ c) * 0x100000001b3ULL;
    }
    if (i == at) break;
    h |= 1;
    found++;
    const auto size = static_cast<uint32_t>(i - at);
    for (uint64_t s = (h ^ (h >> 29)) & (kWords - 1);; s = (s + 1) & (kWords - 1)) {
      Word& e = table[s];
      if (e.count == 0) {
        e.hash = h;
        e.at = static_cast<uint32_t>(at);
        e.length = size;
        e.count = 1;
        break;
      }
      if (e.hash != h || e.length != size) continue;
      uint32_t j = 0;
      while (j < size && (text[e.at + j] | 32) == (text[at + j] | 32)) j++;
      if (j == size) {
        e.count++;
        break;
      }
    }
  }
  uint64_t sum = found;
  for (uint32_t k = 0; k < kWords; k++)
    if (table[k].count) sum += mix(table[k].hash * table[k].count);
  return sum;
}

// A photograph made softer, line by line and then column by column.
#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("O3")))
#endif
JOB(uint64_t, soften)(const uint8_t* __restrict photo, uint16_t* __restrict lines, uint8_t* __restrict out) {
  constexpr size_t kSide = kPhotoSide;
  for (size_t y = 0; y < kSide; y++) {
    const uint8_t* __restrict a = photo + y * kSide;
    uint16_t* __restrict t = lines + y * kSide;
    for (size_t x = 2; x < kSide - 2; x++)
      t[x] = static_cast<uint16_t>(a[x - 2] + 4 * a[x - 1] + 6 * a[x] + 4 * a[x + 1] + a[x + 2]);
  }
  for (size_t y = 2; y < kSide - 2; y++) {
    const uint16_t* __restrict t = lines + y * kSide;
    uint8_t* __restrict o = out + y * kSide;
    for (size_t x = 2; x < kSide - 2; x++) {
      const auto s = static_cast<uint16_t>(t[x - 2 * kSide] + 4 * t[x - kSide] + 6 * t[x] + 4 * t[x + kSide] +
                                           t[x + 2 * kSide] + 128);
      o[x] = static_cast<uint8_t>(s >> 8);
    }
  }
  uint64_t sum = 0;
  for (size_t y = 2; y < kSide - 2; y++)
    for (size_t x = 2 + y % 61; x < kSide - 2; x += 61) sum = sum * 31 + out[y * kSide + x];
  return sum;
}

// The cheapest way across a map, as games and navigators look for it. The map
// has a wall all around it: no edges to look out for.
JOB(uint64_t, path)(const uint8_t* cost, uint32_t* distance, uint64_t* queue, uint32_t from, uint32_t to) {
  for (uint32_t i = 0; i < kMapSide * kMapSide; i++) distance[i] = 0xFFFFFFFFU;
  // The queue is a heap from place 1 on, with nothing after its last.
  uint64_t n = 1, seen = 0;
  queue[1] = from;
  queue[2] = queue[3] = ~0ULL;
  distance[from] = 0;
  while (n) {
    const uint64_t top = queue[1], last = queue[n];
    queue[n] = ~0ULL;
    n--;
    if (n) {
      uint64_t i = 1;
      for (uint64_t c = 2; c <= n; c = 2 * i) {
        c += static_cast<uint64_t>(queue[c + 1] < queue[c]);
        if (queue[c] >= last) break;
        queue[i] = queue[c];
        i = c;
      }
      queue[i] = last;
    }
    const auto at = static_cast<uint32_t>(top), d = static_cast<uint32_t>(top >> 32);
    if (d > distance[at]) continue;
    seen++;
    if (at == to) break;
    if (n + 6 > kPathPlaces) return 0;
    const uint32_t next[4] = {at + 1, at - 1, at + kMapSide, at - kMapSide};
    for (const uint32_t u : next) {
      const uint32_t e = d + cost[u];
      if (cost[u] == 0 || e >= distance[u]) continue;
      distance[u] = e;
      const uint64_t key = static_cast<uint64_t>(e) << 32 | u;
      uint64_t j = ++n;
      queue[n + 1] = ~0ULL;
      for (; j > 1 && queue[j / 2] > key; j /= 2) queue[j] = queue[j / 2];
      queue[j] = key;
    }
  }
  return static_cast<uint64_t>(distance[to]) << 32 | seen;
}

// 48 numbers, each made a little larger and then a little smaller, time and
// again: x += x * k. As many at once as the registers hold.
JOB(uint64_t, wide)(uint64_t seed, uint64_t rounds) {
  double s[48];
  for (size_t i = 0; i < 48; i++) s[i] = static_cast<double>(mix(seed + i) >> 11) * 0x1p-53 + 0.5;
  constexpr double kUp = 0x1p-10, kDown = -0x1p-10 / (1 + 0x1p-10);
#if defined(__aarch64__)
  // clang-format off
#define EACH(F) \
  F(0) F(1) F(2) F(3) F(4) F(5) F(6) F(7) F(8) F(9) F(10) F(11) \
  F(12) F(13) F(14) F(15) F(16) F(17) F(18) F(19) F(20) F(21) F(22) F(23)
// clang-format on
#define FETCH(i) float64x2_t x##i = vld1q_f64(s + 2 * (i));
#define GROW(i) x##i = vfmaq_f64(x##i, x##i, up);
#define SHRINK(i) x##i = vfmaq_f64(x##i, x##i, down);
#define PUT(i) vst1q_f64(s + 2 * (i), x##i);
  const float64x2_t up = vdupq_n_f64(kUp), down = vdupq_n_f64(kDown);
  EACH(FETCH)
  for (uint64_t r = 0; r < rounds; r++) {
    EACH(GROW)
    EACH(SHRINK)
  }
  EACH(PUT)
#elif defined(__FMA__) && defined(__AVX2__)
#define EACH(F) F(0) F(1) F(2) F(3) F(4) F(5) F(6) F(7) F(8) F(9) F(10) F(11)
#define FETCH(i) __m256d x##i = _mm256_loadu_pd(s + 4 * (i));
#define GROW(i) x##i = _mm256_fmadd_pd(x##i, up, x##i);
#define SHRINK(i) x##i = _mm256_fmadd_pd(x##i, down, x##i);
#define PUT(i) _mm256_storeu_pd(s + 4 * (i), x##i);
  const __m256d up = _mm256_set1_pd(kUp), down = _mm256_set1_pd(kDown);
  EACH(FETCH)
  for (uint64_t r = 0; r < rounds; r++) {
    EACH(GROW)
    EACH(SHRINK)
  }
  EACH(PUT)
#else
  // Sixteen registers of two numbers: a third of them at a time.
  using V2d = double __attribute__((vector_size(16)));
#define EACH(F) F(0) F(1) F(2) F(3) F(4) F(5) F(6) F(7)
#define FETCH(i) \
  V2d x##i;      \
  __builtin_memcpy(&x##i, third + size_t{2} * (i), 16);
#define GROW(i) x##i = x##i + x##i * up;
#define SHRINK(i) x##i = x##i + x##i * down;
#define PUT(i) __builtin_memcpy(third + size_t{2} * (i), &x##i, 16);
  const V2d up = {kUp, kUp}, down = {kDown, kDown};
  for (double* third = s; third < s + 48; third += 16) {
    EACH(FETCH)
    for (uint64_t r = 0; r < rounds; r++) {
      EACH(GROW)
      EACH(SHRINK)
    }
    EACH(PUT)
  }
#endif
#undef EACH
#undef FETCH
#undef GROW
#undef SHRINK
#undef PUT
  uint64_t h = seed;
  for (const double x : s) {
    uint64_t bits;
    __builtin_memcpy(&bits, &x, 8);
    h = mix(h ^ bits);
  }
  return h;
}

// A picture of balls over a chequered floor: every point is followed through
// three mirrors, with its shadows. One number after the other, square roots,
// jumps: most of the arithmetic of real programs looks like this.
JOB(uint64_t, trace)(const Ball* balls, uint32_t* picture) {
  constexpr Vec kLight = {0.48F, 0.8F, -0.36F};
  constexpr float kFar = 100.0F;
  uint64_t h = 0;
  for (uint32_t py = 0; py < kFrameSide; py++) {
    for (uint32_t px = 0; px < kFrameSide; px++) {
      Vec from = {0.0F, 3.5F, -6.0F};
      Vec to = {(static_cast<float>(px) - 31.5F) * 0.03125F, (23.5F - static_cast<float>(py)) * 0.03125F - 0.25F, 1.5F};
      to = to * (1.0F / root(dot(to, to)));
      Vec seen = {0.0F, 0.0F, 0.0F};
      float left = 1.0F;  // of the light that reaches the eye
      for (int mirrors = 0; mirrors <= 3 && left > 0.01F; mirrors++) {
        float distance = kFar;
        const uint32_t ball = nearest(balls, from, to, distance);
        const float floor = to.y < 0.0F ? -from.y / to.y : kFar;
        Vec at, up, colour;
        float mirror = 0.0F;
        if (floor < distance) {
          at = from + to * floor;
          up = {0.0F, 1.0F, 0.0F};
          const bool dark = ((static_cast<int32_t>(at.x + 128.0F) ^ static_cast<int32_t>(at.z + 128.0F)) & 1) != 0;
          colour = dark ? Vec{0.2F, 0.2F, 0.25F} : Vec{0.9F, 0.9F, 0.85F};
          mirror = 0.2F;
        } else if (ball < kBalls) {
          const Ball& b = balls[ball];
          at = from + to * distance;
          up = (at - Vec{b.x, b.y, b.z}) * (1.0F / b.radius);
          colour = {b.red, b.green, b.blue};
          mirror = b.mirror;
        } else {
          const float sky = 0.5F + 0.5F * to.y;
          seen = seen + Vec{0.4F, 0.6F, 1.0F} * (sky * left);
          break;
        }
        from = at + up * 0.001F;
        float light = 0.15F;
        const float facing = dot(up, kLight);
        if (facing > 0.0F && !inShadow(balls, from, kLight)) light = 0.15F + 0.85F * facing;
        seen = seen + colour * (light * left * (1.0F - mirror));
        left = left * mirror;
        to = to - up * (2.0F * dot(to, up));
      }
      const uint32_t point = shade(seen.x) << 16 | shade(seen.y) << 8 | shade(seen.z);
      picture[py * kFrameSide + px] = point;
      h = (h ^ point) * 0x100000001b3ULL;
    }
  }
  return h;
}

JOB(uint64_t, cycles)(uint64_t steps) {
  uint64_t x = 1;
  const uint64_t y = 0x9E3779B97F4A7C15ULL;
#define TWO \
  x += y;   \
  x ^= y;   \
  __asm__ volatile("" : "+r"(x));
  for (uint64_t i = 0; i < steps; i += 16) {
    TWO TWO TWO TWO TWO TWO TWO TWO
  }
#undef TWO
  return x;
}

JOB(uint64_t, read)(const uint64_t* from, uint64_t words) {
  const V4* v = reinterpret_cast<const V4*>(from);
  V4 a{}, b{}, c{}, d{};
  for (uint64_t i = 0; i < words / 4; i += 4) {
    a += v[i];
    b += v[i + 1];
    c += v[i + 2];
    d += v[i + 3];
  }
  const V4 s = a + b + c + d;
  return s[0] + s[1] + s[2] + s[3];
}

JOB(void, write)(uint64_t* to, uint64_t words, uint64_t value) {
  V4* v = reinterpret_cast<V4*>(to);
  const V4 x = {value, value, value, value};
  for (uint64_t i = 0; i < words / 4; i += 4) {
    v[i] = x;
    v[i + 1] = x;
    v[i + 2] = x;
    v[i + 3] = x;
  }
}

JOB(void, copy)(uint64_t* to, const uint64_t* from, uint64_t words) {
  V4* v = reinterpret_cast<V4*>(to);
  const V4* f = reinterpret_cast<const V4*>(from);
  for (uint64_t i = 0; i < words / 4; i += 4) {
    const V4 a = f[i], b = f[i + 1], c = f[i + 2], d = f[i + 3];
    v[i] = a;
    v[i + 1] = b;
    v[i + 2] = c;
    v[i + 3] = d;
  }
}

// Each step says where the next one goes: none can begin before the one before it ends.
JOB(const Step*, walk)(const Step* from, uint64_t steps) {
  const Step* p = from;
  for (uint64_t i = 0; i < steps; i += 8) p = p->next->next->next->next->next->next->next->next;
  return p;
}

}  // extern "C"
