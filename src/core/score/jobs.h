#pragma once

#include <cstdint>

// The timed work of the score (docs/SCORE.md): what it works on and how it is
// called. It exists as machine code made once from jobs.cpp and never compiled
// again, see there.
namespace lhw::score {

struct Word {  // a place of the table of the words of a text
  uint64_t hash;
  uint32_t at, length, count, unused;
};
struct Object {  // a value of the little dynamic language
  uint32_t holders, type;
  uint64_t value;
  uint32_t a, b;
  uint64_t unused;
};
struct Row {  // of the database
  uint64_t key;
  uint32_t group, amount;
  uint8_t name[16];
};
struct Node {  // of the tree its rows are found with
  uint32_t count, leaf, next, unused;
  uint64_t key[15];
  uint32_t to[16];
  uint64_t unused2;
};
struct Branch {  // of the tree of an expression, in the compiler
  uint32_t what, a, b, unused;
  uint64_t value;
};
struct Name {  // the compiler has met
  uint64_t hash;
  uint32_t at, length, uses, place;
};
struct Ball {  // of the scene
  float x, y, z, radius;
  float red, green, blue, mirror;
};
struct Step {  // of the walk through the memory: a whole line of its caches
  Step* next;
  uint64_t number;
  uint64_t unused[6];
};

// The instructions of the little language: the low byte of a word, with what
// they need above it.
enum Instruction : uint32_t {
  kConstant,
  kLoad,
  kStore,
  kAdd,
  kMultiply,
  kLess,
  kJump,
  kUnless,
  kWord,  // the next one of the text, or nothing
  kGet,
  kSet,
  kPair,
  kFirst,
  kRest,
  kMix,
  kRemainder,
  kDrop,
  kFinish,
  kIsNothing,
};

inline constexpr uint32_t kTextBytes = 256 << 10;    // of the text of pack(), unpack() and words()
inline constexpr uint32_t kPackPlaces = 16384;       // in the table of pack()
inline constexpr uint32_t kSpare = 32;               // bytes pack() and unpack() may write after the end
inline constexpr uint32_t kBranches = 65536;         // the trees of compile()
inline constexpr uint32_t kNames = 8192;             // its names
inline constexpr uint32_t kInstructions = 65536;     // what it writes
inline constexpr uint32_t kWords = 8192;             // the table of words()
inline constexpr uint32_t kGroups = 1024;            // the sums of database()
inline constexpr uint32_t kPhotoSide = 256;          // of the picture of soften()
inline constexpr uint32_t kMapSide = 512;            // of the map of path()
inline constexpr uint32_t kPathPlaces = 65536;       // in the queue of path()
inline constexpr uint32_t kBalls = 24;               // in the scene of trace()
inline constexpr uint32_t kFrameSide = 64;           // of its picture
inline constexpr uint32_t kSha3Block = 136;          // bytes
inline constexpr uint32_t kDictionaryPlaces = 8192;  // of script()

// Each returns its answer, the same on every processor; 0 when it gave up.
struct Code {
  // Reads `source`, up to its zero, as a compiler does.
  uint64_t (*compile)(const uint8_t* source, Branch* trees, Name* names, uint32_t* out);
  // LZ77, kTextBytes at a time.
  uint64_t (*pack)(const uint8_t* in, uint8_t* out, uint32_t* table, uint64_t* size);
  uint64_t (*unpack)(const uint8_t* in, uint64_t size, uint8_t* out);
  // Runs `program` on `length` bytes of `text`, with `objects` values at most.
  uint64_t (*script)(const uint32_t* program, Object* heap, uint32_t objects, uint32_t* dictionary, const uint8_t* text,
                     uint64_t length);
  uint64_t (*database)(const Row* rows, uint32_t count, Node* nodes, uint64_t* sums);
  // AES-256 in counter mode, a multiple of 8 blocks: with the processor's own
  // instructions, and without. `keys` are the 15 round keys; `tables` the
  // four of 256 words and the S-box after them.
  uint64_t (*aes)(const uint8_t* keys, const uint8_t* in, uint8_t* out, uint64_t blocks, uint64_t counter);
  uint64_t (*aesPlain)(const uint8_t* keys, const uint32_t* tables, const uint8_t* in, uint8_t* out, uint64_t blocks,
                       uint64_t counter);
  uint64_t (*sha3)(const uint8_t* in, uint64_t blocks);
  uint64_t (*words)(const uint8_t* text, uint64_t length, Word* table);
  uint64_t (*soften)(const uint8_t* photo, uint16_t* lines, uint8_t* out);
  uint64_t (*path)(const uint8_t* cost, uint32_t* distance, uint64_t* queue, uint32_t from, uint32_t to);
  uint64_t (*wide)(uint64_t seed, uint64_t rounds);
  uint64_t (*trace)(const Ball* balls, uint32_t* picture);
  // Additions that wait for one another: one a cycle, on every processor.
  uint64_t (*cycles)(uint64_t steps);
  uint64_t (*read)(const uint64_t* from, uint64_t words);
  void (*write)(uint64_t* to, uint64_t words, uint64_t value);
  void (*copy)(uint64_t* to, const uint64_t* from, uint64_t words);
  const Step* (*walk)(const Step* from, uint64_t steps);
};

// The flops of a round of wide().
inline constexpr uint64_t kWideFlops = 48 * 2 * 2;

}  // namespace lhw::score

// The functions of one variant.
#define LHW_SCORE_DECLARE(V)                                                                                          \
  extern "C" {                                                                                                        \
  uint64_t lhw_score_compile_##V(const uint8_t*, lhw::score::Branch*, lhw::score::Name*, uint32_t*);                  \
  uint64_t lhw_score_pack_##V(const uint8_t*, uint8_t*, uint32_t*, uint64_t*);                                        \
  uint64_t lhw_score_unpack_##V(const uint8_t*, uint64_t, uint8_t*);                                                  \
  uint64_t lhw_score_script_##V(const uint32_t*, lhw::score::Object*, uint32_t, uint32_t*, const uint8_t*, uint64_t); \
  uint64_t lhw_score_database_##V(const lhw::score::Row*, uint32_t, lhw::score::Node*, uint64_t*);                    \
  uint64_t lhw_score_aes_##V(const uint8_t*, const uint8_t*, uint8_t*, uint64_t, uint64_t);                           \
  uint64_t lhw_score_aesPlain_##V(const uint8_t*, const uint32_t*, const uint8_t*, uint8_t*, uint64_t, uint64_t);     \
  uint64_t lhw_score_sha3_##V(const uint8_t*, uint64_t);                                                              \
  uint64_t lhw_score_words_##V(const uint8_t*, uint64_t, lhw::score::Word*);                                          \
  uint64_t lhw_score_soften_##V(const uint8_t*, uint16_t*, uint8_t*);                                                 \
  uint64_t lhw_score_path_##V(const uint8_t*, uint32_t*, uint64_t*, uint32_t, uint32_t);                              \
  uint64_t lhw_score_wide_##V(uint64_t, uint64_t);                                                                    \
  uint64_t lhw_score_trace_##V(const lhw::score::Ball*, uint32_t*);                                                   \
  uint64_t lhw_score_cycles_##V(uint64_t);                                                                            \
  uint64_t lhw_score_read_##V(const uint64_t*, uint64_t);                                                             \
  void lhw_score_write_##V(uint64_t*, uint64_t, uint64_t);                                                            \
  void lhw_score_copy_##V(uint64_t*, const uint64_t*, uint64_t);                                                      \
  const lhw::score::Step* lhw_score_walk_##V(const lhw::score::Step*, uint64_t);                                      \
  }
#define LHW_SCORE_CODE(V)                                                                                             \
  {lhw_score_compile_##V, lhw_score_pack_##V,     lhw_score_unpack_##V, lhw_score_script_##V, lhw_score_database_##V, \
   lhw_score_aes_##V,     lhw_score_aesPlain_##V, lhw_score_sha3_##V,   lhw_score_words_##V,  lhw_score_soften_##V,   \
   lhw_score_path_##V,    lhw_score_wide_##V,     lhw_score_trace_##V,  lhw_score_cycles_##V, lhw_score_read_##V,     \
   lhw_score_write_##V,   lhw_score_copy_##V,     lhw_score_walk_##V}
