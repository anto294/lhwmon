#include "ScoreWork.h"

#include <cstring>
#include <string>
#include <utility>
#include <vector>

#if defined(__x86_64__)
#include <cpuid.h>
#elif defined(__aarch64__)
#include <sys/auxv.h>
#endif

#if defined(LHWMON_SCORE_X86)
LHW_SCORE_DECLARE(v3)
LHW_SCORE_DECLARE(v1)
#elif defined(LHWMON_SCORE_ARM)
LHW_SCORE_DECLARE(arm)
#endif

namespace lhw {

namespace {

using namespace score;

uint64_t mix(uint64_t x) {
  x += 0x9E3779B97F4A7C15ULL;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
  return x ^ (x >> 31);
}

uint64_t hashOf(const uint8_t* data, size_t size) {
  uint64_t h = size;
  for (size_t i = 0; i + 8 <= size; i += 8) {
    uint64_t v = 0;
    std::memcpy(&v, data + i, 8);
    h = mix(h ^ v);
  }
  return h;
}

// ---- What the jobs work on. Whole numbers only, and one thing at a time: the
// order in which a compiler evaluates the parts of an expression is its own.

// A text of invented words, some much more common than others, with numbers and
// punctuation: it packs about as well as real ones.
std::vector<uint8_t> makeText(size_t size) {
  static const char* const syllables[] = {"ba", "co", "di", "fe", "ga", "li", "mo", "nu",  "pra", "re",  "sto", "ta",
                                          "ve", "zi", "an", "el", "in", "or", "un", "tra", "ner", "son", "mil", "per"};
  std::vector<std::string> words;
  words.reserve(4096);
  for (uint64_t w = 0; w < 4096; w++) {
    std::string s;
    uint64_t r = mix(w);
    for (uint64_t k = 1 + r % 4; k > 0; k--) {
      s += syllables[(r >> 2) % 24];
      r /= 24;
    }
    words.push_back(std::move(s));
  }
  std::vector<uint8_t> out;
  out.reserve(size + 64);
  uint64_t r = 1;
  bool capital = true;
  while (out.size() < size + 64) {
    r = mix(r);
    const uint64_t u = r & 0xFFFF;
    std::string s = (r >> 58) == 0 ? std::to_string((r >> 20) % 10000) : words[(u * u * u) >> 36];
    if (capital && s[0] >= 'a') s[0] = static_cast<char>(s[0] - 32);
    capital = false;
    out.insert(out.end(), s.begin(), s.end());
    const uint64_t mark = (r >> 40) & 15;
    if (mark == 0) {
      out.push_back('.');
      capital = true;
    } else if (mark == 1) {
      out.push_back(',');
    }
    out.push_back((r >> 48) % 24 == 0 ? '\n' : ' ');
  }
  out.resize(size);
  return out;
}

// A source of 64 KiB: functions with names, sums, arrays, conditions.
class SourceMaker {
 public:
  std::string make(size_t size) {
    std::string s;
    for (int f = 0; s.size() < size; f++) {
      s += "int f" + std::to_string(f) + "(int ";
      s += name();
      s += ", int ";
      s += name();
      s += ") {\n";
      for (uint64_t k = 3 + next(9); k > 0; k--) statement(s);
      s += "  return ";
      s += expression(2);
      s += ";\n}\n";
    }
    return s;
  }

 private:
  uint64_t next(uint64_t many) {
    random_ = mix(random_);
    return random_ % many;
  }
  std::string name() {
    const uint64_t u = next(1024);
    return std::string(1, static_cast<char>('a' + u % 23)) + "_" + std::to_string(u * u / 700);
  }
  std::string expression(int depth) {
    static const char* const operators[] = {" + ", " - ", " * ", " / ", " & ", " | ", " < ", " == "};
    const uint64_t k = next(10);
    if (depth == 0 || k < 3) return next(3) ? name() : std::to_string(next(5000));
    if (k == 3) {
      std::string s = name() + "[";
      s += expression(depth - 1);
      return s + "]";
    }
    if (k == 4) return "(" + expression(depth - 1) + ")";
    if (k == 5) return "-" + expression(0);
    std::string s = expression(depth - 1);
    s += operators[next(8)];
    s += expression(depth - 1);
    return s;
  }
  void statement(std::string& s) {
    switch (next(5)) {
      case 0:
        s += "  if (";
        s += expression(2);
        s += ") {\n    ";
        s += name();
        s += " = ";
        s += expression(3);
        s += ";\n  }\n";
        break;
      case 1:
        s += "  while (";
        s += expression(1);
        s += ") {\n    ";
        s += name();
        s += "[";
        s += expression(1);
        s += "] = ";
        s += expression(2);
        s += ";\n  }\n";
        break;
      default:
        s += "  ";
        s += name();
        s += " = ";
        s += expression(3);
        s += ";\n";
    }
  }
  uint64_t random_ = 5;
};

// The script: counts the words of a text and keeps them in a list, goes through
// the list, then does sums.
std::vector<uint32_t> makeProgram() {
  enum : uint32_t { kThis, kList, kSum, kCount };  // variables
  std::vector<uint32_t> code;
  const auto put = [&code](uint32_t instruction, uint32_t operand = 0) {
    code.push_back(operand << 8 | instruction);
    return code.size() - 1;
  };
  const auto here = [&code] { return static_cast<uint32_t>(code.size()); };
  const auto comeHere = [&](size_t jump) { code[jump] |= here() << 8; };
  const auto unlessNothing = [&](uint32_t variable) {  // returns the jump taken when it is nothing
    put(kLoad, variable);
    put(kIsNothing);
    const size_t something = put(kUnless);
    const size_t nothing = put(kJump);
    comeHere(something);
    return nothing;
  };

  put(kWord);
  put(kStore, kThis);
  const size_t allRead = unlessNothing(kThis);
  put(kLoad, kThis);
  put(kLoad, kThis);
  put(kGet);
  put(kConstant, 1);
  put(kAdd);
  put(kSet);
  put(kLoad, kThis);
  put(kLoad, kList);
  put(kPair);
  put(kStore, kList);
  put(kJump, 0);
  comeHere(allRead);

  put(kConstant, 0);
  put(kStore, kSum);
  const uint32_t each = here();
  const size_t allSeen = unlessNothing(kList);
  put(kLoad, kList);
  put(kFirst);
  put(kGet);
  put(kMix);
  put(kRemainder, 1000);
  put(kLoad, kSum);
  put(kAdd);
  put(kStore, kSum);
  put(kLoad, kList);
  put(kRest);
  put(kStore, kList);
  put(kJump, each);
  comeHere(allSeen);

  put(kConstant, 0);
  put(kStore, kCount);
  const uint32_t again = here();
  put(kLoad, kCount);
  put(kConstant, 6000);
  put(kLess);
  const size_t enough = put(kUnless);
  put(kLoad, kSum);
  put(kConstant, 31);
  put(kMultiply);
  put(kLoad, kCount);
  put(kAdd);
  put(kStore, kSum);
  put(kLoad, kCount);
  put(kConstant, 1);
  put(kAdd);
  put(kStore, kCount);
  put(kJump, again);
  comeHere(enough);
  put(kFinish, kSum);
  return code;
}

// The round keys of AES-256 for the key 0, 1, 2 ... 31, and the tables that do
// the work of a round where the processor has no instruction for it.
void makeAes(uint8_t* keys, uint32_t* tables) {
  uint8_t box[256];
  uint8_t p = 1, q = 1;
  const auto rotl8 = [](uint8_t x, int s) { return static_cast<uint8_t>(x << s | x >> (8 - s)); };
  const auto twice = [](uint8_t x) { return static_cast<uint8_t>(x << 1 ^ (x & 0x80 ? 0x1B : 0)); };
  do {  // 3^i and its inverse, together
    p = static_cast<uint8_t>(p ^ twice(p));
    q = static_cast<uint8_t>(q ^ (q << 1));
    q = static_cast<uint8_t>(q ^ (q << 2));
    q = static_cast<uint8_t>(q ^ (q << 4));
    if (q & 0x80) q ^= 9;
    box[p] = static_cast<uint8_t>(q ^ rotl8(q, 1) ^ rotl8(q, 2) ^ rotl8(q, 3) ^ rotl8(q, 4) ^ 0x63);
  } while (p != 1);
  box[0] = 0x63;

  for (int i = 0; i < 32; i++) keys[i] = static_cast<uint8_t>(i);
  uint8_t constant = 1;
  for (size_t i = 8; i < 60; i++) {
    uint8_t t[4];
    std::memcpy(t, keys + 4 * (i - 1), 4);
    if (i % 8 == 0) {
      const uint8_t first = t[0];
      t[0] = static_cast<uint8_t>(box[t[1]] ^ constant);
      t[1] = box[t[2]];
      t[2] = box[t[3]];
      t[3] = box[first];
      constant = twice(constant);
    } else if (i % 8 == 4) {
      for (uint8_t& b : t) b = box[b];
    }
    for (size_t j = 0; j < 4; j++) keys[4 * i + j] = keys[4 * (i - 8) + j] ^ t[j];
  }

  for (size_t i = 0; i < 256; i++) {
    const uint32_t s = box[i], s2 = twice(box[i]), s3 = s ^ s2;
    tables[i] = s2 << 24 | s << 16 | s << 8 | s3;
    tables[256 + i] = s3 << 24 | s2 << 16 | s << 8 | s;
    tables[512 + i] = s << 24 | s3 << 16 | s2 << 8 | s;
    tables[768 + i] = s << 24 | s << 16 | s3 << 8 | s2;
  }
  std::memcpy(tables + 1024, box, sizeof box);
}

// ---- Where everything is. The parts begin at different places of their pages:
// two that began at the same one would be taken for each other by some
// processors, and wait.

constexpr size_t kPage = 4096;
constexpr size_t kMapPoints = size_t{kMapSide} * kMapSide, kPhotoPoints = size_t{kPhotoSide} * kPhotoSide;
constexpr size_t kPackedBytes = 136347;  // the text of the score, packed
constexpr size_t kSourceBytes = 66560;   // room for the source, and zeros after it
constexpr uint32_t kNodes = 6144;        // room for the tree of the database

constexpr size_t pages(size_t bytes) { return (bytes + kPage - 1) / kPage * kPage; }

constexpr size_t kTextAt = 0;
constexpr size_t kPackedAt = kTextAt + pages(kTextBytes) + 512;
constexpr size_t kSourceAt = kPackedAt - 512 + pages(512 + kPackedBytes + kSpare) + 1024;
constexpr size_t kRowsAt = kSourceAt - 1024 + pages(1024 + kSourceBytes);
constexpr size_t kMapAt = kRowsAt + pages(ScoreDesk::kRows * sizeof(Row)) + 1536;
constexpr size_t kPhotoAt = kMapAt - 1536 + pages(1536 + kMapPoints) + 256;
constexpr size_t kSmallAt = kPhotoAt - 256 + pages(256 + kPhotoPoints);
constexpr size_t kTablesAt = kSmallAt, kKeysAt = kTablesAt + 4096 + 256, kBallsAt = kKeysAt + 256,
                 kProgramAt = kBallsAt + kBalls * sizeof(Ball);
constexpr size_t kProgramWords = 64;
constexpr size_t kScratchAt = kSmallAt + pages(kProgramAt - kSmallAt + kProgramWords * 4) + 2048;

// What each job writes, from there on.
constexpr size_t kNamesAt = kBranches * sizeof(Branch) + 1024,
                 kInstructionsAt = kNamesAt + kNames * sizeof(Name) + 1024;
constexpr size_t kPackTableAt = pages(kTextBytes + kTextBytes / 128 + kSpare) + 1024;
constexpr size_t kDictionaryAt = pages(ScoreDesk::kLargeHeap * sizeof(Object)) + 1024;
constexpr size_t kSumsAt = pages(kNodes * sizeof(Node)) + 1024;
constexpr size_t kSoftAt = kPhotoPoints * 2 + 1024;
constexpr size_t kQueueAt = kMapPoints * 4 + 1024;
static_assert(kScratchAt + kInstructionsAt + size_t{kInstructions} * 4 <= ScoreDesk::kBytes);
static_assert(kScratchAt + kDictionaryAt + size_t{kDictionaryPlaces} * 8 <= ScoreDesk::kBytes);
static_assert(kScratchAt + kSumsAt + size_t{kGroups} * 8 <= ScoreDesk::kBytes);
static_assert(kScratchAt + kQueueAt + size_t{kPathPlaces} * 8 <= ScoreDesk::kBytes);

constexpr uint32_t kFrom = kMapSide + 1, kTo = (kMapSide - 2) * (kMapSide + 1);  // on the map: from corner to corner

// ---- The answers, and how many times over a job is done in one go: a go lasts
// at least some tenths of a millisecond, next to which a look at the clock is
// nothing.
struct Task {
  uint64_t answer;
  int times;
  double work;  // of one time
};
constexpr Task kTasks[kScoreTasks] = {
    {0x9cdad7705b6e5dceULL, 1, 65.536e-3},                                   // Compile: MB
    {0x5ba6f3e53e2604c0ULL, 1, 262.144e-3},                                  // Pack: MB
    {0x9fe1393a7f1d7506ULL, 4, 262.144e-3},                                  // Unpack: MB
    {0xd0565234d608ae89ULL, 1, 1},                                           // ScriptSmall: runs
    {0xd0565234d608ae89ULL, 1, 1},                                           // ScriptLarge: runs
    {0xbccd18f23df2330fULL, 1, 32.768},                                      // Database: thousands of rows
    {0xdbb3dc047c236dc6ULL, 32, ScoreDesk::kAesBlocks * 16e-6},              // Aes: MB
    {0x8f1906c9d3aff050ULL, 2, ScoreDesk::kSha3Blocks * 136e-6},             // Sha3: MB
    {0x3c35747e6081b3adULL, 1, 262.144e-3},                                  // Words: MB
    {0x1e7fbd432cfed692ULL, 16, 65.536e-3},                                  // Soften: millions of points
    {0x00000e490002f41dULL, 1, 1},                                           // Path: searches
    {0x33f686b275bc4d5cULL, 1, ScoreDesk::kWideRounds * kWideFlops * 1e-9},  // Wide: Gflop
    {0xc238a12669f745caULL, 1, 1},                                           // Trace: pictures
};
// What everybody works on.
constexpr uint64_t kMaterial = 0xbb7fad20be470ca5ULL;

}  // namespace

const Code* scoreCode() {
#if defined(LHWMON_SCORE_X86)
  static const Code v3 = LHW_SCORE_CODE(v3);
  static const Code v1 = LHW_SCORE_CODE(v1);
  __builtin_cpu_init();
  unsigned a = 0, b = 0, c = 0, d = 0;
  constexpr unsigned kF16c = 1U << 29, kMovbe = 1U << 22, kLzcnt = 1U << 5;
  const bool rest = __get_cpuid(1, &a, &b, &c, &d) && (c & kF16c) && (c & kMovbe) &&
                    __get_cpuid(0x80000001, &a, &b, &c, &d) && (c & kLzcnt);
  static const bool level3 = rest && __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma") &&
                             __builtin_cpu_supports("bmi") && __builtin_cpu_supports("bmi2");
  return level3 ? &v3 : &v1;
#elif defined(LHWMON_SCORE_ARM)
  static const Code arm = LHW_SCORE_CODE(arm);
  return &arm;
#else
  return nullptr;
#endif
}

const char* scoreCodeName() {
#if defined(LHWMON_SCORE_X86)
  return scoreCode()->wide == lhw_score_wide_v3 ? "x86-64-v3" : "x86-64-v1";
#elif defined(LHWMON_SCORE_ARM)
  return "aarch64";
#else
  return "";
#endif
}

bool scoreAesInstructions() {
#if defined(__x86_64__)
  __builtin_cpu_init();
  return __builtin_cpu_supports("aes");
#elif defined(__aarch64__) && defined(HWCAP_AES)
  return (::getauxval(AT_HWCAP) & HWCAP_AES) != 0;
#else
  return false;
#endif
}

double scoreWork(ScoreTask task) {
  const Task& t = kTasks[static_cast<size_t>(task)];
  return t.work * t.times;
}

ScoreDesk::ScoreDesk(uint8_t* memory)
    : text_(memory + kTextAt),
      packed_(memory + kPackedAt),
      source_(memory + kSourceAt),
      rows_(reinterpret_cast<Row*>(memory + kRowsAt)),
      map_(memory + kMapAt),
      photo_(memory + kPhotoAt),
      balls_(reinterpret_cast<Ball*>(memory + kBallsAt)),
      keys_(memory + kKeysAt),
      tables_(reinterpret_cast<uint32_t*>(memory + kTablesAt)),
      program_(reinterpret_cast<uint32_t*>(memory + kProgramAt)),
      scratch_(memory + kScratchAt) {
  std::memset(memory, 0, kBytes);
  const std::vector<uint8_t> text = makeText(kTextBytes);
  std::memcpy(text_, text.data(), text.size());
  const std::string source = SourceMaker().make(65536);
  if (source.size() + 64 > kSourceBytes) return;
  std::memcpy(source_, source.data(), source.size());
  for (uint32_t i = 0; i < kRows; i++) {
    const uint64_t r = mix(i + 99);
    Row& row = rows_[i];
    row.key = r;
    row.group = static_cast<uint32_t>(mix(r) % 700);
    row.amount = static_cast<uint32_t>(r >> 40);
    for (int j = 0; j < 16; j++) row.name[j] = static_cast<uint8_t>(r >> (j * 3));
  }
  for (uint32_t i = 0; i < kMapSide * kMapSide; i++) {
    const uint32_t x = i % kMapSide, y = i / kMapSide;
    const uint64_t r = mix(i + 77);
    const bool wall = x == 0 || y == 0 || x == kMapSide - 1 || y == kMapSide - 1 || r % 100 < 25;
    map_[i] = wall ? 0 : static_cast<uint8_t>(1 + (r >> 32) % 9);
  }
  for (const uint32_t open : {kFrom, kFrom + 1, kFrom + kMapSide, kTo, kTo - 1, kTo - kMapSide}) map_[open] = 1;
  for (uint32_t i = 0; i < kPhotoSide * kPhotoSide; i++)
    photo_[i] = static_cast<uint8_t>((mix(i + 5) & 31) + i % kPhotoSide / 2 + i / kPhotoSide / 3);
  // Balls of different sizes and colours over a square of the floor. Fractions
  // of a power of two: the same numbers for every processor.
  for (uint32_t i = 0; i < kBalls; i++) {
    const uint64_t r = mix(i + 7);
    const uint32_t column = i % 6, row = i / 6;
    const auto part = [r](int at) { return static_cast<float>(r >> at & 255) * 0.00390625F; };
    Ball& b = balls_[i];
    b.radius = 0.375F + 0.5F * part(0);
    b.x = (static_cast<float>(column) - 2.5F) * 1.75F + 0.5F * part(8);
    b.y = b.radius + part(16);
    b.z = static_cast<float>(row) * 2.0F + part(24);
    b.red = 0.25F + 0.75F * part(32);
    b.green = 0.25F + 0.75F * part(40);
    b.blue = 0.25F + 0.75F * part(48);
    b.mirror = 0.125F + 0.5F * part(56);
  }
  makeAes(keys_, tables_);
  uint64_t size = 0;
  if (const Code* code = scoreCode()) code->pack(text_, packed_, scratch<uint32_t>(0), &size);
  const std::vector<uint32_t> program = makeProgram();
  if (program.size() > kProgramWords) return;
  std::memcpy(program_, program.data(), program.size() * sizeof(uint32_t));
  ready_ = size == kPackedBytes && hashOf(memory, kScratchAt) == kMaterial;
}

bool ScoreDesk::go(ScoreTask task, const Code& code, bool aesInstructions) {
  const Task& t = kTasks[static_cast<size_t>(task)];
  for (int i = 0; i < t.times; i++)
    if (answer(task, code, aesInstructions) != t.answer) return false;
  return true;
}

uint64_t ScoreDesk::answer(ScoreTask task, const Code& code, bool aesInstructions) {
  switch (task) {
    case ScoreTask::Compile:
      return code.compile(source_, scratch<Branch>(0), scratch<Name>(kNamesAt), scratch<uint32_t>(kInstructionsAt));
    case ScoreTask::Pack: {
      uint64_t size = 0;
      return code.pack(text_, scratch<uint8_t>(0), scratch<uint32_t>(kPackTableAt), &size);
    }
    case ScoreTask::Unpack:
      return code.unpack(packed_, kPackedBytes, scratch<uint8_t>(0));
    case ScoreTask::ScriptSmall:
      return code.script(program_, scratch<Object>(0), kSmallHeap, scratch<uint32_t>(kDictionaryAt), text_,
                         kScriptText);
    case ScoreTask::ScriptLarge:
      return code.script(program_, scratch<Object>(0), kLargeHeap, scratch<uint32_t>(kDictionaryAt), text_,
                         kScriptText);
    case ScoreTask::Database:
      return code.database(rows_, kRows, scratch<Node>(0), scratch<uint64_t>(kSumsAt));
    case ScoreTask::Aes:
      return aesInstructions ? code.aes(keys_, text_, scratch<uint8_t>(0), kAesBlocks, 1)
                             : code.aesPlain(keys_, tables_, text_, scratch<uint8_t>(0), kAesBlocks, 1);
    case ScoreTask::Sha3:
      return code.sha3(text_, kSha3Blocks);
    case ScoreTask::Words:
      return code.words(text_, kTextBytes, scratch<Word>(0));
    case ScoreTask::Soften:
      return code.soften(photo_, scratch<uint16_t>(0), scratch<uint8_t>(kSoftAt));
    case ScoreTask::Path:
      return code.path(map_, scratch<uint32_t>(0), scratch<uint64_t>(kQueueAt), kFrom, kTo);
    case ScoreTask::Wide:
      return code.wide(1, kWideRounds);
    case ScoreTask::Trace:
      return code.trace(balls_, scratch<uint32_t>(0));
  }
  return 0;
}

bool ScoreDesk::lookOver(ScoreTask task) const {
  switch (task) {
    case ScoreTask::Unpack:
      return std::memcmp(scratch_, text_, kTextBytes) == 0;
    case ScoreTask::Pack:
      return std::memcmp(scratch_, packed_, kPackedBytes) == 0;
    default:
      return true;  // the answer had everything in it
  }
}

}  // namespace lhw
