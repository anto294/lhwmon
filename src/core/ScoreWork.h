#pragma once

#include <cstddef>
#include <cstdint>

#include "score/jobs.h"

// The jobs of the score (docs/SCORE.md): what they work on, how much work is
// done in one go, and the answers they must give.
namespace lhw {

enum class ScoreTask {
  Compile,
  Pack,
  Unpack,
  ScriptSmall,
  ScriptLarge,
  Database,
  Aes,
  Sha3,
  Words,
  Soften,
  Path,
  Wide,
  Trace,
};
inline constexpr int kScoreTasks = 13;

// The frozen code for this processor, and which it is ("x86-64-v3"): nullptr
// and "" where there is none.
const score::Code* scoreCode();
const char* scoreCodeName();
// Whether the processor has instructions for AES.
bool scoreAesInstructions();

// How much one go at a task is, in millions of bytes, runs, thousands of rows
// and so on: in the unit its speed is told in.
double scoreWork(ScoreTask task);

// The steps of one go at `cycles`, which measures the clock of a core.
inline constexpr uint64_t kScoreClockSteps = uint64_t{1} << 20;

// What one thread works on, the same bytes for everybody. It fits two large
// pages, and nothing of it is allocated anywhere else.
class ScoreDesk {
 public:
  static constexpr size_t kBytes = size_t{4} << 20;
  // `memory`: kBytes of it, at the beginning of a page, which stay the caller's.
  explicit ScoreDesk(uint8_t* memory);

  // One go at a task; false when its answer was wrong.
  bool go(ScoreTask task, const score::Code& code, bool aesInstructions);
  // Does a job once, and returns its answer.
  uint64_t answer(ScoreTask task, const score::Code& code, bool aesInstructions);
  // Looks at everything the last go left behind, which go() has no time for.
  bool lookOver(ScoreTask task) const;
  // Whether what it works on is what everybody works on.
  bool ready() const { return ready_; }

  static constexpr uint32_t kRows = 32768;
  static constexpr uint32_t kSmallHeap = (1U << 14) + 1, kLargeHeap = (1U << 16) + 1;  // objects: 512 KiB and 2 MiB
  static constexpr uint64_t kScriptText = 48 << 10;                                    // bytes a script reads
  static constexpr uint64_t kAesBlocks = 4096;
  static constexpr uint64_t kSha3Blocks = 481;
  static constexpr uint64_t kWideRounds = 65536;

 private:
  template <typename T>
  T* scratch(size_t offset) const {
    return reinterpret_cast<T*>(scratch_ + offset);
  }

  uint8_t* text_;
  uint8_t* packed_;
  uint8_t* source_;
  score::Row* rows_;
  uint8_t* map_;
  uint8_t* photo_;
  score::Ball* balls_;
  uint8_t* keys_;
  uint32_t* tables_;
  uint32_t* program_;
  uint8_t* scratch_;
  bool ready_ = false;
};

}  // namespace lhw
