#include "Stress.h"

#include <sched.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iterator>
#include <new>
#include <system_error>
#include <thread>

#include "SysFs.h"
#include "SystemInfo.h"

namespace lhw {

namespace {

// Round counts that keep one round in the low milliseconds, so stop() and
// the move to the next load are never long in coming.
constexpr int kIntRounds = 1 << 18;
constexpr int kFloatRounds = 4096;
constexpr int kSeeds = 8;
constexpr size_t kBlockWords = size_t{1} << 17;  // 1 MiB of memory between stop checks
constexpr size_t kMaxLoggedErrors = 32;
// Transform sizes in complex points, one per round in turn.
constexpr size_t kSmallFft[] = {1u << 10, 1u << 11, 1u << 12, 1u << 13, 1u << 14};
constexpr size_t kLargeFft[] = {1u << 16, 1u << 17, 1u << 18, 1u << 19};
constexpr int kMatrixN = 384;
// Variable load: on for a step, off for as long, through these steps (s).
constexpr double kVariableSteps[] = {0.1, 0.25, 0.5, 1.0, 2.0};

uint64_t splitmix(uint64_t x) {
  x += 0x9E3779B97F4A7C15ULL;
  x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
  x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
  return x ^ (x >> 31);
}

uint64_t rotl(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }

uint64_t seedFor(uint64_t round) { return splitmix(0x5EED0000ULL + (round % kSeeds)); }

StressError patternError(StressKind kind, int thread, uint64_t words, size_t first, uint64_t seed, uint64_t read) {
  StressError e;
  e.kind = kind;
  e.what = StressError::What::Pattern;
  e.thread = thread;
  e.words = words;
  e.byteOffset = static_cast<uint64_t>(first) * sizeof(uint64_t);
  e.expected = patternWord(first, seed);
  e.read = read;
  return e;
}

}  // namespace

uint64_t StressCounters::totalErrors() const {
  uint64_t n = 0;
  for (uint64_t e : errors) n += e;
  return n;
}

uint64_t integerKernel(uint64_t seed, int rounds) {
  uint64_t a = seed | 1;
  uint64_t b = splitmix(seed) | 1;
  uint64_t c = ~seed;
  uint64_t h = 0;
  for (int i = 0; i < rounds; i++) {
    a = a * 6364136223846793005ULL + 1442695040888963407ULL;
    b ^= b << 13;
    b ^= b >> 7;
    b ^= b << 17;
    c += (a >> 33) / ((b & 0xFFFF) | 1);
    h = rotl(h ^ a ^ c, 29) + static_cast<uint64_t>(__builtin_popcountll(b));
    if ((h & 1) != 0)
      c ^= a;
    else
      c -= b;
  }
  return h ^ a ^ b ^ c;
}

// The x86-64 build also gets an AVX2/FMA copy of the floating-point kernel,
// picked at load time where the processor has it: that is the load that
// heats a modern core the most. Each thread compares with itself, so the
// two copies giving different (equally valid) results does not matter.
#if defined(__x86_64__) && defined(__GNUC__) && !defined(__clang__) && defined(__linux__)
__attribute__((target_clones("arch=x86-64-v3", "default")))
#endif
uint64_t floatKernel(uint64_t seed, int rounds) {
  constexpr int kLanes = 128;
  double x[kLanes];
  double y[kLanes];
  for (int i = 0; i < kLanes; i++) {
    // Start points in (0.1, 0.9): the logistic map below stays in (0, 1).
    const double u = static_cast<double>(splitmix(seed + static_cast<uint64_t>(i)) >> 11) * 0x1p-53;
    x[i] = 0.1 + 0.8 * u;
    y[i] = 1.0 + u;
  }
  for (int r = 0; r < rounds; r++) {
    for (int i = 0; i < kLanes; i++) {
      const double v = 3.9 * x[i] * (1.0 - x[i]);
      x[i] = v;
      y[i] = y[i] * 0.5 + std::sqrt(v) / (1.0 + v);
    }
  }
  uint64_t h = seed;
  for (int i = 0; i < kLanes; i++) {
    uint64_t bx = 0;
    uint64_t by = 0;
    std::memcpy(&bx, &x[i], sizeof bx);
    std::memcpy(&by, &y[i], sizeof by);
    h = splitmix(h ^ bx) ^ by;
  }
  return h;
}

// ---- Transforms and matrix: one body, compiled for each instruction set.

namespace {

#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#define LHW_STRESS_X86 1
#endif
#define LHW_INLINE inline __attribute__((always_inline))

// One stage of the radix-2 transform below for a small, fixed stride S
// (the first stages): the loop runs over p, whose data are consecutive,
// so it vectorises where the general form's inner loop would be 1 or 2
// long.
template <size_t S>
LHW_INLINE void fftStageSmall(const double* __restrict xr, const double* __restrict xi, double* __restrict yr,
                              double* __restrict yi, const double* cr, const double* ci, size_t m, double sign) {
  for (size_t p = 0; p < m; p++) {
    const double c = cr[p];
    const double sn = -sign * ci[p];
    for (size_t q = 0; q < S; q++) {
      const double ur = xr[q + S * p], ui = xi[q + S * p];
      const double vr = xr[q + S * (p + m)], vi = xi[q + S * (p + m)];
      yr[q + S * 2 * p] = ur + vr;
      yi[q + S * 2 * p] = ui + vi;
      const double dr = ur - vr, di = ui - vi;
      yr[q + S * (2 * p + 1)] = dr * c - di * sn;
      yi[q + S * (2 * p + 1)] = dr * sn + di * c;
    }
  }
}

// Radix-2 transform without the bit-reversal shuffle (Stockham's autosort
// form): each stage reads one buffer and writes the other in order, so
// the inner loops run over contiguous data and vectorise. `sign` -1
// forward, +1 inverse (unscaled). The twiddles for a stage of half-size m
// sit at m - 1 .. 2m - 2: e^(-i pi p / m).
LHW_INLINE void fftBody(double* re, double* im, double* tre, double* tim, const double* wr, const double* wi, size_t n,
                        double sign) {
  double* xr = re;
  double* xi = im;
  double* yr = tre;
  double* yi = tim;
  size_t s = 1;
  for (size_t len = n; len > 1; len >>= 1) {
    const size_t m = len / 2;
    const double* cr = wr + m - 1;
    const double* ci = wi + m - 1;
    if (s == 1) {
      fftStageSmall<1>(xr, xi, yr, yi, cr, ci, m, sign);
    } else if (s == 2) {
      fftStageSmall<2>(xr, xi, yr, yi, cr, ci, m, sign);
    } else {
      for (size_t p = 0; p < m; p++) {
        const double c = cr[p];
        const double sn = -sign * ci[p];
        const double* __restrict ar = xr + s * p;
        const double* __restrict ai = xi + s * p;
        const double* __restrict br = xr + s * (p + m);
        const double* __restrict bi = xi + s * (p + m);
        double* __restrict y0r = yr + s * 2 * p;
        double* __restrict y0i = yi + s * 2 * p;
        double* __restrict y1r = y0r + s;
        double* __restrict y1i = y0i + s;
        for (size_t q = 0; q < s; q++) {
          const double ur = ar[q], ui = ai[q], vr = br[q], vi = bi[q];
          y0r[q] = ur + vr;
          y0i[q] = ui + vi;
          const double dr = ur - vr, di = ui - vi;
          y1r[q] = dr * c - di * sn;
          y1i[q] = dr * sn + di * c;
        }
      }
    }
    s *= 2;
    std::swap(xr, yr);
    std::swap(xi, yi);
  }
  if (xr != re) {
    std::memcpy(re, xr, n * sizeof(double));
    std::memcpy(im, xi, n * sizeof(double));
  }
}

// C = A x B with a register-blocked kernel: a 4 x (2 vectors) block of C
// stays in registers over the whole of k, fed by two vector loads of B and
// four broadcasts of A for eight fused multiply-adds: the arithmetic units,
// not the caches, set the pace, as in tuned linear-algebra libraries. B's
// column panel (n x 2 vectors) stays in the L1 cache across the rows.
// `V` is a vector of `L` doubles: 2 (SSE2, NEON), 4 (AVX2), 8 (AVX-512).
template <typename V, size_t L>
LHW_INLINE void matrixBody(const double* a, const double* b, double* c, double* panel, int n) {
  const auto un = static_cast<size_t>(n);
  for (size_t j = 0; j + 2 * L <= un; j += 2 * L) {
    // B's panel copied into consecutive memory: its rows are n doubles
    // apart, which in place would crowd a few cache sets.
    for (size_t k = 0; k < un; k++) std::memcpy(panel + k * 2 * L, b + k * un + j, 2 * L * sizeof(double));
    for (size_t i = 0; i + 4 <= un; i += 4) {
      V c00{}, c01{}, c10{}, c11{}, c20{}, c21{}, c30{}, c31{};
      const double* r0 = a + i * un;
      const double* r1 = r0 + un;
      const double* r2 = r1 + un;
      const double* r3 = r2 + un;
      for (size_t k = 0; k < un; k++) {
        V b0, b1;
        std::memcpy(&b0, panel + k * 2 * L, sizeof b0);
        std::memcpy(&b1, panel + k * 2 * L + L, sizeof b1);
        // Each element of A spread over a vector (1.0 x a folds to a plain
        // broadcast, where 0.0 + a would cost an addition).
        const V one = V{} + 1.0;
        const V a0 = one * r0[k], a1 = one * r1[k], a2 = one * r2[k], a3 = one * r3[k];
        c00 += a0 * b0;
        c01 += a0 * b1;
        c10 += a1 * b0;
        c11 += a1 * b1;
        c20 += a2 * b0;
        c21 += a2 * b1;
        c30 += a3 * b0;
        c31 += a3 * b1;
      }
      double* out = c + i * un + j;
      std::memcpy(out, &c00, sizeof c00);
      std::memcpy(out + L, &c01, sizeof c01);
      std::memcpy(out + un, &c10, sizeof c10);
      std::memcpy(out + un + L, &c11, sizeof c11);
      std::memcpy(out + 2 * un, &c20, sizeof c20);
      std::memcpy(out + 2 * un + L, &c21, sizeof c21);
      std::memcpy(out + 3 * un, &c30, sizeof c30);
      std::memcpy(out + 3 * un + L, &c31, sizeof c31);
    }
  }
}

using V2d = double __attribute__((vector_size(16)));
using V4d = double __attribute__((vector_size(32)));
using V8d = double __attribute__((vector_size(64)));

void fftPlain(double* re, double* im, double* tre, double* tim, const double* wr, const double* wi, size_t n,
              double sign) {
  fftBody(re, im, tre, tim, wr, wi, n, sign);
}
void matrixPlain(const double* a, const double* b, double* c, double* p, int n) { matrixBody<V2d, 2>(a, b, c, p, n); }

#if defined(LHW_STRESS_X86)
#if defined(__clang__)
#define LHW_AVX512 __attribute__((target("avx512f,avx512dq,avx512vl,avx2,fma")))
#else
// GCC keeps to 256-bit vectors on AVX-512 machines unless told otherwise.
#define LHW_AVX512 __attribute__((target("avx512f,avx512dq,avx512vl,avx2,fma,prefer-vector-width=512")))
#endif
#define LHW_AVX2 __attribute__((target("avx2,fma")))
LHW_AVX2 void fftAvx2(double* re, double* im, double* tre, double* tim, const double* wr, const double* wi, size_t n,
                      double sign) {
  fftBody(re, im, tre, tim, wr, wi, n, sign);
}
LHW_AVX2 void matrixAvx2(const double* a, const double* b, double* c, double* p, int n) {
  matrixBody<V4d, 4>(a, b, c, p, n);
}
LHW_AVX512 void fftAvx512(double* re, double* im, double* tre, double* tim, const double* wr, const double* wi,
                          size_t n, double sign) {
  fftBody(re, im, tre, tim, wr, wi, n, sign);
}
LHW_AVX512 void matrixAvx512(const double* a, const double* b, double* c, double* p, int n) {
  matrixBody<V8d, 8>(a, b, c, p, n);
}
#endif

void runFft(StressIsa isa, FftWork& w, size_t n, double sign) {
  double* re = w.re.data();
  double* im = w.im.data();
  double* tre = w.tempRe.data();
  double* tim = w.tempIm.data();
  const double* wr = w.twiddleRe.data();
  const double* wi = w.twiddleIm.data();
#if defined(LHW_STRESS_X86)
  if (isa == StressIsa::Avx512) return fftAvx512(re, im, tre, tim, wr, wi, n, sign);
  if (isa == StressIsa::Avx2) return fftAvx2(re, im, tre, tim, wr, wi, n, sign);
#endif
  (void)isa;
  fftPlain(re, im, tre, tim, wr, wi, n, sign);
}

void runMatrix(StressIsa isa, MatrixWork& w, int n) {
  const double* a = w.a.data();
  const double* b = w.b.data();
  double* c = w.c.data();
  double* p = w.panel.data();
#if defined(LHW_STRESS_X86)
  if (isa == StressIsa::Avx512) return matrixAvx512(a, b, c, p, n);
  if (isa == StressIsa::Avx2) return matrixAvx2(a, b, c, p, n);
#endif
  (void)isa;
  matrixPlain(a, b, c, p, n);
}

uint64_t hashDoubles(const double* v, size_t n, uint64_t h) {
  for (size_t i = 0; i < n; i++) {
    uint64_t bits = 0;
    std::memcpy(&bits, &v[i], sizeof bits);
    h = (h ^ bits) * 0x100000001B3ULL;
  }
  return splitmix(h);
}

// A value in [-1, 1) for input element i of `seed`.
double inputValue(uint64_t seed, size_t i) {
  return static_cast<double>(splitmix(seed ^ (static_cast<uint64_t>(i) * 0x9E3779B97F4A7C15ULL)) >> 11) * 0x1p-52 - 1.0;
}

}  // namespace

bool stressIsaAvailable(StressIsa isa) {
#if defined(LHW_STRESS_X86)
  __builtin_cpu_init();
  switch (isa) {
    case StressIsa::Auto:
    case StressIsa::Sse2:
      return true;
    case StressIsa::Avx2:
      return __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
    case StressIsa::Avx512:
      return __builtin_cpu_supports("avx512f") && __builtin_cpu_supports("avx512dq") &&
             __builtin_cpu_supports("avx512vl") && __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
  }
  return false;
#else
  return isa == StressIsa::Auto;
#endif
}

StressIsa resolveIsa(StressIsa isa) {
#if defined(LHW_STRESS_X86)
  if (isa != StressIsa::Auto && stressIsaAvailable(isa)) return isa;
  for (StressIsa best : {StressIsa::Avx512, StressIsa::Avx2}) {
    if (stressIsaAvailable(best)) return best;
  }
  return StressIsa::Sse2;
#else
  (void)isa;
  return StressIsa::Auto;
#endif
}

const char* stressIsaName(StressIsa isa) {
  switch (isa) {
    case StressIsa::Avx512:
      return "AVX-512";
    case StressIsa::Avx2:
      return "AVX2 + FMA";
    case StressIsa::Sse2:
      return "SSE2";
    case StressIsa::Auto:
      break;
  }
  return "";
}

uint64_t fftKernel(uint64_t seed, size_t points, StressIsa isa, FftWork& w, double* error) {
  if (points < 2 || (points & (points - 1)) != 0) return 0;
  if (w.twiddleRe.size() < points - 1) {
    // Stage tables for every size up to `points`: e^(-i pi k / h), k < h.
    w.twiddleRe.resize(points - 1);
    w.twiddleIm.resize(points - 1);
    for (size_t half = 1; half < points; half <<= 1) {
      for (size_t k = 0; k < half; k++) {
        const double angle = -M_PI * static_cast<double>(k) / static_cast<double>(half);
        w.twiddleRe[half - 1 + k] = std::cos(angle);
        w.twiddleIm[half - 1 + k] = std::sin(angle);
      }
    }
  }
  w.re.resize(points);
  w.im.resize(points);
  w.tempRe.resize(points);
  w.tempIm.resize(points);
  for (size_t i = 0; i < points; i++) {
    w.re[i] = inputValue(seed, 2 * i);
    w.im[i] = inputValue(seed, 2 * i + 1);
  }
  // There and back a few times for the small ones: the transforms, not
  // making the input, should take the time. Once for the large ones, which
  // take long enough already.
  const double scale = 1.0 / static_cast<double>(points);
  const int passes = points <= (size_t{1} << 14) ? 4 : 1;
  for (int pass = 0; pass < passes; pass++) {
    runFft(isa, w, points, -1.0);
    runFft(isa, w, points, 1.0);
    for (size_t i = 0; i < points; i++) {
      w.re[i] *= scale;
      w.im[i] *= scale;
    }
  }
  double worst = 0;
  // Something that is no number at all counts too: std::max() leaves it out.
  const auto off = [&worst](double by) {
    if (!(by <= worst) && !std::isnan(worst)) worst = by;
  };
  for (size_t i = 0; i < points; i++) {
    off(std::abs(w.re[i] - inputValue(seed, 2 * i)));
    off(std::abs(w.im[i] - inputValue(seed, 2 * i + 1)));
  }
  if (error) *error = worst;
  return hashDoubles(w.im.data(), points, hashDoubles(w.re.data(), points, seed));
}

uint64_t matrixKernel(uint64_t seed, int n, StressIsa isa, MatrixWork& w, double* error) {
  n = std::max(16, n / 16 * 16);  // whole register blocks for every vector width
  const auto un = static_cast<size_t>(n);
  w.a.resize(un * un);
  w.b.resize(un * un);
  w.c.resize(un * un);
  w.panel.resize(un * 16);
  // Positive values: the checksum's sums never cancel out.
  for (size_t i = 0; i < un * un; i++) {
    w.a[i] = 1.0 + 0.5 * inputValue(seed, i);
    w.b[i] = 1.0 + 0.5 * inputValue(~seed, i);
  }
  // Several products of the same matrices: the multiplying, not making
  // the input, takes the time. Each starts from a cleared C.
  for (int pass = 0; pass < 12; pass++) runMatrix(isa, w, n);
  // sum(C) = sum over k of (column k of A) x (row k of B).
  std::vector<double> cols(un, 0.0);
  for (size_t i = 0; i < un; i++) {
    for (size_t k = 0; k < un; k++) cols[k] += w.a[i * un + k];
  }
  double expect = 0;
  for (size_t k = 0; k < un; k++) {
    double row = 0;
    for (size_t j = 0; j < un; j++) row += w.b[k * un + j];
    expect += cols[k] * row;
  }
  double sum = 0;
  for (double v : w.c) sum += v;
  if (error) *error = std::abs(sum - expect) / expect;
  return hashDoubles(w.c.data(), un * un, seed);
}

uint64_t patternWord(size_t index, uint64_t seed) {
  return splitmix(seed ^ (static_cast<uint64_t>(index) * 0xD6E8FEB86659FD93ULL));
}

void fillPattern(uint64_t* words, size_t count, uint64_t seed) {
  for (size_t i = 0; i < count; i++) words[i] = patternWord(i, seed);
}

size_t verifyPattern(const uint64_t* words, size_t count, uint64_t seed, size_t* firstBad) {
  size_t bad = 0;
  for (size_t i = 0; i < count; i++) {
    if (words[i] != patternWord(i, seed)) {
      if (bad == 0 && firstBad) *firstBad = i;
      bad++;
    }
  }
  return bad;
}

StressEngine::~StressEngine() { stop(); }

bool StressEngine::start(const StressConfig& config, std::string* error) {
  stop();
  config_ = config;
  enabled_.clear();
  for (int k = 0; k < kStressKinds; k++) {
    if (!config.kinds[static_cast<size_t>(k)]) continue;
    if (static_cast<StressKind>(k) == StressKind::Memory && config.memoryBytes < (uint64_t{1} << 20)) continue;
    enabled_.push_back(static_cast<StressKind>(k));
  }
  if (enabled_.empty()) {
    if (error) *error = "no load selected";
    return false;
  }
  int n = config.threads > 0 ? config.threads : static_cast<int>(std::thread::hardware_concurrency());
  n = std::max(n, 1);
  // Core by core: one thread, carried from core to core.
  if (!config.cores.empty()) {
    n = 1;
    config_.coreSeconds = std::max(config.coreSeconds, 1.0);
  }
  isa_ = resolveIsa(config.isa);

  memory_.reset();
  memoryWords_ = 0;
  if (std::find(enabled_.begin(), enabled_.end(), StressKind::Memory) != enabled_.end()) {
    // Whole per-thread regions; not touched here (the workers write them),
    // so reserving even many GiB returns at once.
    const size_t per = static_cast<size_t>(config.memoryBytes / sizeof(uint64_t)) / static_cast<size_t>(n);
    memoryWordsPerThread_ = per;
    memoryWords_ = per * static_cast<size_t>(n);
    memory_.reset(new (std::nothrow) uint64_t[memoryWords_]);
    if (!memory_) {
      memoryWords_ = 0;
      if (error) *error = "not enough memory";
      return false;
    }
  }

  for (auto& r : rounds_) r = 0;
  for (auto& e : errors_) e = 0;
  {
    const std::lock_guard<std::mutex> lock(errorMutex_);
    errorLog_.clear();
    coreRuns_.clear();
    for (int cpu : config.cores) coreRuns_.push_back({cpu, 0, 0});
  }
  currentCpu_ = -1;
  started_ = std::chrono::steady_clock::now();
  stop_ = false;
  threadCount_ = n;
  workers_.reserve(static_cast<size_t>(n));
  try {
    for (int i = 0; i < n; i++) workers_.emplace_back(&StressEngine::worker, this, i);
  } catch (const std::system_error&) {  // a limit on processes
    stop();
    if (error) *error = "cannot start a thread for every processor";
    return false;
  }
  return true;
}

void StressEngine::stop() {
  stop_ = true;
  for (auto& t : workers_) {
    if (t.joinable()) t.join();
  }
  workers_.clear();
  memory_.reset();
  memoryWords_ = memoryWordsPerThread_ = 0;
}

StressCounters StressEngine::counters() const {
  StressCounters c;
  for (size_t k = 0; k < kStressKinds; k++) {
    c.rounds[k] = rounds_[k].load();
    c.errors[k] = errors_[k].load();
  }
  return c;
}

std::vector<StressError> StressEngine::errors() const {
  const std::lock_guard<std::mutex> lock(errorMutex_);
  return errorLog_;
}

std::vector<CoreRun> StressEngine::coreRuns() const {
  const std::lock_guard<std::mutex> lock(errorMutex_);
  return coreRuns_;
}

void StressEngine::report(const StressError& error, uint64_t count) {
  StressError e = error;
  e.cpu = currentCpu_.load();
  errors_[static_cast<size_t>(e.kind)] += count;
  const std::lock_guard<std::mutex> lock(errorMutex_);
  for (auto& c : coreRuns_) {
    if (c.cpu == e.cpu) c.errors += count;
  }
  if (errorLog_.size() < kMaxLoggedErrors) errorLog_.push_back(e);
}

bool StressEngine::pinTo(int cpu) {
  if (cpu < 0 || cpu >= CPU_SETSIZE) return false;
  cpu_set_t set;
  CPU_ZERO(&set);
  CPU_SET(static_cast<size_t>(cpu), &set);
  return ::sched_setaffinity(0, sizeof set, &set) == 0;
}

bool StressEngine::resting() const {
  double period = 0;
  for (double step : kVariableSteps) period += 2 * step;
  double t = std::fmod(std::chrono::duration<double>(std::chrono::steady_clock::now() - started_).count(), period);
  for (double step : kVariableSteps) {
    if (t < step) return false;     // running
    if (t < 2 * step) return true;  // resting
    t -= 2 * step;
  }
  return false;
}

// Compares a transform's or the matrix's result with the thread's
// reference for the same input, first checking the result on its own.
bool StressEngine::checked(int index, StressKind kind, uint64_t key, uint64_t got, double error, double limit,
                           WorkerState& w, const std::function<uint64_t()>& again) {
  if (!(error <= limit)) {
    StressError e;
    e.kind = kind;
    e.what = StressError::What::RoundTrip;
    e.thread = index;
    e.input = static_cast<int>(key & 0xFF);
    e.deviation = error;
    report(e, 1);
    return false;
  }
  const auto it = w.refs.find(key);
  if (it == w.refs.end()) {
    // No reference yet: this result becomes it only if a second run agrees,
    // or a first wrong one would blame every later run, on other cores too.
    if (again() == got) {
      w.refs.emplace(key, got);
      return true;
    }
    StressError e;
    e.kind = kind;
    e.what = StressError::What::Unrepeatable;
    e.thread = index;
    e.input = static_cast<int>(key & 0xFF);
    report(e, 1);
    return false;
  }
  if (it->second != got) {
    StressError e;
    e.kind = kind;
    e.what = StressError::What::Differs;
    e.thread = index;
    e.input = static_cast<int>(key & 0xFF);
    e.expected = it->second;
    e.read = got;
    report(e, 1);
    return false;
  }
  return true;
}

void StressEngine::worker(int index) {
  // Below the desktop: the test still gets every idle cycle.
  if (config_.lowerPriority) ::setpriority(PRIO_PROCESS, static_cast<id_t>(::syscall(SYS_gettid)), 10);
  WorkerState state;
  // Threads start on different loads, so a mix runs at any moment.
  size_t k = static_cast<size_t>(index) % enabled_.size();
  uint64_t round = static_cast<uint64_t>(index);
  const auto slice = std::chrono::milliseconds(std::max(config_.sliceMs, 10));
  const bool cycling = !config_.cores.empty();
  size_t slot = SIZE_MAX;
  bool pinned = false;  // time on a core it could not be moved to is not that core's
  auto last = std::chrono::steady_clock::now();
  // Core by core: on to the next core when its time is up; the time spent
  // goes to the core it was spent on.
  auto moveOn = [&] {
    const auto now = std::chrono::steady_clock::now();
    const double t = std::chrono::duration<double>(now - started_).count();
    const size_t want = static_cast<size_t>(t / config_.coreSeconds) % config_.cores.size();
    {
      const std::lock_guard<std::mutex> lock(errorMutex_);
      if (pinned && slot < coreRuns_.size())
        coreRuns_[slot].seconds += std::chrono::duration<double>(now - last).count();
    }
    last = now;
    if (want != slot) {
      slot = want;
      const int cpu = config_.cores[slot];
      pinned = pinTo(cpu);
      currentCpu_ = pinned ? cpu : -1;
    }
  };
  if (cycling) moveOn();
  while (!stop_) {
    if (config_.variableLoad && resting()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
      continue;
    }
    const StressKind kind = enabled_[k];
    const auto until = std::chrono::steady_clock::now() + slice;
    do {
      if (!runRound(index, kind, round, state)) break;
      round++;
      if (cycling) moveOn();
    } while (!stop_ && std::chrono::steady_clock::now() < until && !(config_.variableLoad && resting()));
    k = (k + 1) % enabled_.size();
  }
  if (cycling) moveOn();
}

bool StressEngine::runRound(int index, StressKind kind, uint64_t round, WorkerState& w) {
  const auto ki = static_cast<size_t>(kind);
  switch (kind) {
    case StressKind::Cpu:
    case StressKind::Fpu: {
      // The first time a thread meets an input it runs it twice: the two
      // must agree, and that result is the reference from then on.
      const bool isInt = kind == StressKind::Cpu;
      auto& ref = isInt ? w.intRef : w.fpRef;
      uint32_t& have = isInt ? w.intKnown : w.fpKnown;
      const size_t s = round % kSeeds;
      const uint64_t seed = seedFor(round);
      const auto run = [&] { return isInt ? integerKernel(seed, kIntRounds) : floatKernel(seed, kFloatRounds); };
      const uint64_t got = run();
      const uint32_t refBit = uint32_t{1} << s;
      if ((have & refBit) == 0) {
        const uint64_t again = run();
        if (again != got) {
          StressError e;
          e.kind = kind;
          e.what = StressError::What::Unrepeatable;
          e.thread = index;
          e.input = static_cast<int>(s);
          report(e, 1);
        } else {
          ref[s] = got;
          have |= refBit;
        }
      } else if (got != ref[s]) {
        StressError e;
        e.kind = kind;
        e.what = StressError::What::Differs;
        e.thread = index;
        e.input = static_cast<int>(s);
        e.expected = ref[s];
        e.read = got;
        report(e, 1);
      }
      rounds_[ki]++;
      return true;
    }
    case StressKind::SmallFft:
    case StressKind::LargeFft: {
      const bool small = kind == StressKind::SmallFft;
      const size_t sizes = small ? std::size(kSmallFft) : std::size(kLargeFft);
      const size_t si = round % sizes;
      const size_t points = small ? kSmallFft[si] : kLargeFft[si];
      const uint64_t s = (round / sizes) % kSeeds;
      double error = 0;
      const auto run = [&](double* e) { return fftKernel(seedFor(s) ^ points, points, isa_, w.fft, e); };
      const uint64_t got = run(&error);
      const uint64_t key = (static_cast<uint64_t>(ki) << 56) | (static_cast<uint64_t>(si) << 8) | s;
      // A healthy run comes back within about 1e-15.
      checked(index, kind, key, got, error, 1e-9, w, [&run] {
        double ignored = 0;
        return run(&ignored);
      });
      rounds_[ki]++;
      return !stop_;
    }
    case StressKind::Matrix: {
      const uint64_t s = round % kSeeds;
      double error = 0;
      const auto run = [&](double* e) { return matrixKernel(seedFor(s), kMatrixN, isa_, w.matrix, e); };
      const uint64_t got = run(&error);
      const uint64_t key = (static_cast<uint64_t>(ki) << 56) | s;
      checked(index, kind, key, got, error, 1e-9, w, [&run] {
        double ignored = 0;
        return run(&ignored);
      });
      rounds_[ki]++;
      return !stop_;
    }
    case StressKind::Cache: {
      std::vector<uint64_t>& cache = w.cache;
      if (cache.empty()) {
        const uint64_t bytes = config_.cacheBytes ? config_.cacheBytes : uint64_t{256} * 1024;
        cache.resize(std::max<size_t>(static_cast<size_t>(bytes / sizeof(uint64_t)), 512));
      }
      for (int pass = 0; pass < 16 && !stop_; pass++) {
        const uint64_t seed =
            splitmix((round << 8) ^ static_cast<uint64_t>(pass) ^ (static_cast<uint64_t>(index) << 40));
        fillPattern(cache.data(), cache.size(), seed);
        size_t first = 0;
        if (const size_t bad = verifyPattern(cache.data(), cache.size(), seed, &first); bad > 0) {
          report(patternError(kind, index, bad, first, seed, cache[first]), bad);
        }
      }
      rounds_[ki]++;
      return !stop_;
    }
    case StressKind::Memory: {
      const size_t per = memoryWordsPerThread_;
      if (per == 0) return false;
      uint64_t* base = memory_.get() + per * static_cast<size_t>(index);
      const uint64_t seed = splitmix(round ^ (static_cast<uint64_t>(index) << 48) ^ 0xA5A5A5A5ULL);
      // The pattern is a function of the absolute word index: fill and
      // verify in blocks, checking for stop() between them.
      for (size_t at = 0; at < per; at += kBlockWords) {
        if (stop_) return false;
        const size_t n = std::min(kBlockWords, per - at);
        for (size_t i = 0; i < n; i++) base[at + i] = patternWord(at + i, seed);
      }
      uint64_t bad = 0;
      size_t first = 0;
      for (size_t at = 0; at < per; at += kBlockWords) {
        if (stop_) return false;
        const size_t n = std::min(kBlockWords, per - at);
        for (size_t i = 0; i < n; i++) {
          if (base[at + i] != patternWord(at + i, seed)) {
            if (bad == 0) first = at + i;
            bad++;
          }
        }
      }
      if (bad > 0) {
        report(patternError(kind, index, bad, first, seed, base[first]), bad);
      }
      rounds_[ki]++;
      return true;
    }
  }
  return false;
}

void ThrottleDetector::reset() {
  start_ = -1;
  recent_.clear();
  best_ = lowest_ = 0;
  dropped_ = false;
  drops_ = 0;
  lastCount_.reset();
  counted_ = 0;
}

std::vector<ThrottleEvent> ThrottleDetector::push(const LoadSample& s) {
  std::vector<ThrottleEvent> out;
  if (start_ < 0) start_ = s.t;
  if (s.throttleCount) {
    if (lastCount_ && *s.throttleCount > *lastCount_) {
      ThrottleEvent e;
      e.kind = ThrottleEvent::Kind::Counter;
      e.t = s.t;
      e.count = *s.throttleCount - *lastCount_;
      e.temp = s.cpuTemp;
      counted_ += e.count;
      out.push_back(e);
    }
    lastCount_ = s.throttleCount;
  }
  if (!(s.cpuMhz > 0) || s.t - start_ < warmup_) return out;
  recent_.push_back(s.cpuMhz);
  if (recent_.size() > window_) recent_.erase(recent_.begin());
  if (recent_.size() < window_) return out;
  double sum = 0;
  for (double v : recent_) sum += v;
  const double avg = sum / static_cast<double>(recent_.size());
  best_ = std::max(best_, avg);
  lowest_ = lowest_ > 0 ? std::min(lowest_, avg) : avg;
  // Back within half the margin counts as recovered: no flapping around
  // the threshold.
  const double recovered = 1.0 - (1.0 - dropRatio_) / 2;
  if (!dropped_ && avg < best_ * dropRatio_) {
    dropped_ = true;
    drops_++;
    ThrottleEvent e;
    e.kind = ThrottleEvent::Kind::ClockDrop;
    e.t = s.t;
    e.fromMhz = best_;
    e.toMhz = avg;
    e.temp = s.cpuTemp;
    out.push_back(e);
  } else if (dropped_ && avg >= best_ * recovered) {
    dropped_ = false;
    ThrottleEvent e;
    e.kind = ThrottleEvent::Kind::Recovered;
    e.t = s.t;
    e.fromMhz = best_;
    e.toMhz = avg;
    e.temp = s.cpuTemp;
    out.push_back(e);
  }
  return out;
}

double stressTemperatureLimit(const CpuInfo& cpu) {
  const bool zen4 = cpu.family == 25 && cpu.modelNumber == 97;  // Ryzen 7000, and 7045 for laptops
  const bool zen5 = cpu.family == 26 && cpu.modelNumber == 68;  // Ryzen 9000, and 9055 for laptops
  if (cpu.vendor != "AuthenticAMD" || (!zen4 && !zen5)) return 95;
  // The stacked cache of the 7000X3D holds them at 89 °C.
  if (zen4 && cpu.model.find("X3D") != std::string::npos) return 95;
  return cpu.model.find("HX") != std::string::npos ? 105 : 100;
}

std::optional<uint64_t> readThrottleCount(const SysFs& fs) {
  // Core counters add up over the CPUs; the package one repeats on every
  // CPU of the package, so only the highest counts.
  uint64_t cores = 0;
  uint64_t package = 0;
  bool any = false;
  for (const std::string& e : fs.list("/sys/devices/system/cpu")) {
    if (e.size() < 4 || e.compare(0, 3, "cpu") != 0 || !std::isdigit(static_cast<unsigned char>(e[3]))) continue;
    const std::string base = "/sys/devices/system/cpu/" + e + "/thermal_throttle/";
    if (auto c = fs.readInt(base + "core_throttle_count")) {
      cores += static_cast<uint64_t>(std::max<int64_t>(*c, 0));
      any = true;
    }
    if (auto p = fs.readInt(base + "package_throttle_count")) {
      package = std::max(package, static_cast<uint64_t>(std::max<int64_t>(*p, 0)));
      any = true;
    }
  }
  if (!any) return std::nullopt;
  return cores + package;
}

uint64_t newGpuThrottle(uint64_t before, uint64_t now) {
  constexpr uint64_t kMeaningful = kGpuPowerCap | kGpuHeatReasons | kGpuPowerBrake;
  return now & ~before & kMeaningful;
}

}  // namespace lhw
