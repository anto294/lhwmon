#pragma once

#include "jobs.h"

// Between compile() in jobs.cpp and what it calls in compiler.cpp.
namespace lhw::score {

struct Source {
  const uint8_t* text;
  uint64_t at;
  Branch* trees;
  uint32_t used;  // of them
  Name* names;
  uint32_t* out;
  uint64_t written;
  uint32_t word;   // the last one read: its character, or what compiler.cpp says
  uint64_t value;  // of a number; the place of a name
};

inline constexpr uint32_t kCopies = 32;

}  // namespace lhw::score

// Which copy, of which variant: a function, up to the brace that closes it.
#define LHW_SCORE_COPY2(variant, n) lhw_score_copy_##variant##_##n
#define LHW_SCORE_COPY(variant, n) LHW_SCORE_COPY2(variant, n)
// clang-format off
#define LHW_SCORE_COPIES(F) \
  F(0) F(1) F(2) F(3) F(4) F(5) F(6) F(7) F(8) F(9) F(10) F(11) F(12) F(13) F(14) F(15) \
  F(16) F(17) F(18) F(19) F(20) F(21) F(22) F(23) F(24) F(25) F(26) F(27) F(28) F(29) F(30) F(31)
// clang-format on
#ifndef LHW_SCORE_VARIANT
#define LHW_SCORE_VARIANT source
#endif
