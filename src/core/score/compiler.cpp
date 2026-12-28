// The compiler of the score: a part of jobs.cpp, see there.
//
// Reads a source, finds its names in a table, builds the tree of every
// expression, simplifies it, writes instructions. There are kCopies of all of
// it, which take turns function by function: a real compiler goes through far
// more code than the first cache of the processor holds. freeze.sh takes the
// first one, and has the assembler repeat it.
#include "compiler.h"

using namespace lhw::score;

namespace {

inline bool letter(uint8_t c) { return static_cast<uint8_t>((c | 32) - 'a') < 26; }
inline bool digit(uint8_t c) { return static_cast<uint8_t>(c - '0') < 10; }

constexpr uint32_t kNumber = '0', kIdentifier = 'a', kAndEqual = 128;

// Tells the compiler that the copies are not the same, or it would keep one.
#define ONE_OF_THE_COPIES(C) __asm__ volatile("" : : "i"(C))

template <int C>
__attribute__((noinline)) void readWord(Source& c) {
  ONE_OF_THE_COPIES(C);
  const uint8_t* s = c.text;
  uint64_t i = c.at;
  while (s[i] == ' ' || s[i] == '\n') i++;
  const uint8_t x = s[i];
  if (letter(x) || x == '_') {
    const uint64_t from = i;
    uint64_t h = 14695981039346656037ULL;
    while (letter(s[i]) || digit(s[i]) || s[i] == '_') h = (h ^ s[i++]) * 1099511628211ULL;
    h |= 1;
    const auto length = static_cast<uint32_t>(i - from);
    for (uint32_t k = static_cast<uint32_t>(h >> 20) & (kNames - 1);; k = (k + 1) & (kNames - 1)) {
      Name& y = c.names[k];
      if (!y.hash) {
        y = {h, static_cast<uint32_t>(from), length, 1, k};
        c.value = k;
        break;
      }
      if (y.hash != h || y.length != length) continue;
      uint32_t j = 0;
      while (j < length && s[y.at + j] == s[from + j]) j++;
      if (j == length) {
        y.uses++;
        c.value = k;
        break;
      }
    }
    c.word = kIdentifier;
  } else if (digit(x)) {
    uint64_t v = 0;
    while (digit(s[i])) v = v * 10 + (s[i++] - static_cast<uint64_t>('0'));
    c.value = v;
    c.word = kNumber;
  } else {
    c.word = x;
    if (x) i++;
    if ((x == '=' || x == '<' || x == '>') && s[i] == '=') {
      c.word = x + kAndEqual;
      i++;
    }
  }
  c.at = i;
}

template <int C>
inline uint32_t branch(Source& c, uint32_t what, uint32_t a, uint32_t b, uint64_t value) {
  const uint32_t i = c.used;
  c.used = i + 1 < kBranches ? i + 1 : 1;
  Branch& x = c.trees[i];
  x.what = what;
  x.a = a;
  x.b = b;
  x.value = value;
  return i;
}

template <int C>
__attribute__((noinline)) uint32_t expression(Source& c, int level);

template <int C>
__attribute__((noinline)) uint32_t term(Source& c) {
  ONE_OF_THE_COPIES(C);
  if (c.word == kNumber) {
    const uint32_t r = branch<C>(c, 0, 0, 0, c.value);
    readWord<C>(c);
    return r;
  }
  if (c.word == '(') {
    readWord<C>(c);
    const uint32_t r = expression<C>(c, 0);
    readWord<C>(c);
    return r;
  }
  if (c.word == '-') {
    readWord<C>(c);
    const uint32_t a = term<C>(c);
    return branch<C>(c, 1, a, 0, 0);
  }
  const uint64_t name = c.value;
  readWord<C>(c);
  if (c.word == '[') {
    readWord<C>(c);
    const uint32_t e = expression<C>(c, 0);
    readWord<C>(c);
    return branch<C>(c, 3, e, 0, name);
  }
  return branch<C>(c, 2, 0, 0, name);
}

template <int C>
uint32_t expression(Source& c, int level) {
  ONE_OF_THE_COPIES(C);
  uint32_t left = term<C>(c);
  for (;;) {
    int binds = 0;
    switch (c.word) {
      case '*':
      case '/':
      case '%':
        binds = 6;
        break;
      case '+':
      case '-':
        binds = 5;
        break;
      case '<':
      case '>':
      case '<' + kAndEqual:
      case '>' + kAndEqual:
        binds = 4;
        break;
      case '=' + kAndEqual:
        binds = 3;
        break;
      case '&':
        binds = 2;
        break;
      case '|':
        binds = 1;
        break;
      default:
        return left;
    }
    if (binds <= level) return left;
    const uint32_t what = c.word;
    readWord<C>(c);
    const uint32_t right = expression<C>(c, binds);
    const Branch &x = c.trees[left], &y = c.trees[right];
    if (x.what == 0 && y.what == 0) {
      uint64_t v = 0;
      switch (what) {
        case '*':
          v = x.value * y.value;
          break;
        case '+':
          v = x.value + y.value;
          break;
        case '-':
          v = x.value - y.value;
          break;
        case '&':
          v = x.value & y.value;
          break;
        case '|':
          v = x.value | y.value;
          break;
        case '<':
          v = x.value < y.value;
          break;
        default:
          v = x.value ^ y.value;
      }
      left = branch<C>(c, 0, 0, 0, v);
    } else if (y.what != 0 || ((what != '+' || y.value != 0) && (what != '*' || y.value != 1))) {
      left = branch<C>(c, what + 16, left, right, 0);
    }
  }
}

// Writes the instructions of a tree; returns how many registers they take.
template <int C>
__attribute__((noinline)) uint32_t writeTree(Source& c, uint32_t i, uint32_t place) {
  ONE_OF_THE_COPIES(C);
  const Branch& x = c.trees[i];
  uint32_t need = 1;
  const auto put = [&c](uint32_t instruction) { c.out[c.written++ & (kInstructions - 1)] = instruction; };
  switch (x.what) {
    case 0:
      put(static_cast<uint32_t>(x.value) << 8 | place);
      break;
    case 1:
      need = writeTree<C>(c, x.a, place);
      put(0x10000 | place);
      break;
    case 2:
      put(0x20000 | c.names[x.value].place << 8 | place);
      break;
    case 3:
      need = writeTree<C>(c, x.a, place);
      put(0x30000 | c.names[x.value].place << 8 | place);
      break;
    default: {
      const uint32_t l = writeTree<C>(c, x.a, place), r = writeTree<C>(c, x.b, place + 1);
      need = l > r + 1 ? l : r + 1;
      put(x.what << 16 | place);
    }
  }
  return need;
}

// A function, up to the brace that closes it.
template <int C>
__attribute__((noinline)) uint64_t compileFunction(Source& c) {
  ONE_OF_THE_COPIES(C);
  uint64_t h = 0;
  int depth = 0;
  while (c.word) {
    if (c.word == '{') {
      depth++;
      readWord<C>(c);
      continue;
    }
    if (c.word == '}') {
      readWord<C>(c);
      if (--depth == 0) break;
      continue;
    }
    if (c.word == ';' || c.word == ')' || c.word == ',') {
      readWord<C>(c);
      continue;
    }
    const uint32_t e = expression<C>(c, 0);
    uint32_t v = 0;
    if (c.word == '=') {
      readWord<C>(c);
      v = expression<C>(c, 0);
    }
    h = h * 31 + writeTree<C>(c, e, 1);
    if (v) h = h * 31 + writeTree<C>(c, v, 1);
    if (c.word && c.word != ';' && c.word != ')' && c.word != '{' && c.word != '}') readWord<C>(c);
  }
  return h;
}

}  // namespace

#define COPY(n) \
  extern "C" uint64_t LHW_SCORE_COPY(LHW_SCORE_VARIANT, n)(Source & c) { return compileFunction<n>(c); }
#ifdef LHW_SCORE_FREEZE
COPY(0)
#else
LHW_SCORE_COPIES(COPY)
#endif
