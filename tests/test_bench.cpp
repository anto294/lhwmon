#include <chrono>
#include <clocale>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "Bench.h"
#include "TestSupport.h"

using namespace lhw;

namespace {

std::vector<uint8_t> unhex(const std::string& s) {
  std::vector<uint8_t> out;
  for (size_t i = 0; i + 1 < s.size(); i += 2)
    out.push_back(static_cast<uint8_t>(std::stoi(s.substr(i, 2), nullptr, 16)));
  return out;
}

std::string hexOf(const uint8_t* p, size_t n) {
  static const char* digits = "0123456789abcdef";
  std::string s;
  for (size_t i = 0; i < n; i++) {
    s += digits[p[i] >> 4];
    s += digits[p[i] & 15];
  }
  return s;
}

}  // namespace

// FIPS 197, appendix C.3.
TEST(bench_aes256_block) {
  const auto key = unhex("000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f");
  const auto pt = unhex("00112233445566778899aabbccddeeff");
  uint8_t out[16];
  Aes256(key.data()).encryptBlock(pt.data(), out);
  CHECK_EQ(hexOf(out, 16), std::string("8ea2b7ca516745bfeafc49904b496089"));
}

// SP 800-38A, F.5.5 (CTR-AES256), on both the processor's instructions and
// the plain code, across the 8-block fast path and the single-block tail.
TEST(bench_aes256_ctr_both_paths) {
  const auto key = unhex("603deb1015ca71be2b73aef0857d77811f352c073b6108d72d9810a30914dff4");
  const auto pt = unhex(
      "6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e51"
      "30c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710");
  const std::string ct =
      "601ec313775789a5b7a7f504bbf3d228f443e3ca4d62b59aca84e990cacaf5c5"
      "2b0930daa23de94ce87017ba2d84988ddfc9c58db67aada613c2dd08457941a6";
  const uint64_t nonce = 0xf0f1f2f3f4f5f6f7ULL, counter = 0xf8f9fafbfcfdfeffULL;
  for (bool software : {true, false}) {
    std::vector<uint8_t> data = pt;
    const Aes256 aes(key.data(), software);
    aes.ctr(data.data(), data.size(), nonce, counter);
    CHECK_EQ(hexOf(data.data(), data.size()), ct);
    aes.ctr(data.data(), data.size(), nonce, counter);
    CHECK(data == pt);
  }
  // Many blocks plus a partial one: the fast path agrees with the plain one.
  std::vector<uint8_t> a = benchText(16 * 37 + 5, 3), b = a;
  Aes256(key.data()).ctr(a.data(), a.size(), 9, 1);
  Aes256(key.data(), true).ctr(b.data(), b.size(), 9, 1);
  CHECK(a == b);
}

// FIPS 202 examples, including a message longer than one 136-byte block.
TEST(bench_sha3_256) {
  uint8_t d[32];
  sha3_256(nullptr, 0, d);
  CHECK_EQ(hexOf(d, 32), std::string("a7ffc6f8bf1ed76651c14756a061d662f580ff4de43b49fa82d80a4b80f8434a"));
  const uint8_t abc[] = {'a', 'b', 'c'};
  sha3_256(abc, 3, d);
  CHECK_EQ(hexOf(d, 32), std::string("3a985da74fe225b2045c172d6bd390bd855f086e3e9d525b46bfe24511431532"));
  const std::vector<uint8_t> a3(200, 0xa3);
  sha3_256(a3.data(), a3.size(), d);
  CHECK_EQ(hexOf(d, 32), std::string("79f38adec5c20307a98ef76e8324afbfd46cfd81b22e3973c65fa1bd9de31787"));
}

TEST(bench_lz_round_trip) {
  auto roundTrip = [](const std::vector<uint8_t>& in) {
    const auto packed = lzCompress(in.data(), in.size());
    std::vector<uint8_t> out(in.size());
    return lzDecompress(packed.data(), packed.size(), out.data(), out.size()) && out == in;
  };
  const auto text = benchText(1 << 20, 1);
  CHECK(roundTrip(text));
  // Text compresses; the ratio stays where ordinary documents are.
  const double ratio =
      static_cast<double>(text.size()) / static_cast<double>(lzCompress(text.data(), text.size()).size());
  CHECK(ratio > 1.5 && ratio < 8);
  CHECK(roundTrip(std::vector<uint8_t>(100000, 0)));  // long overlapping matches
  std::vector<uint8_t> noise(70000);
  uint32_t x = 1;
  for (auto& b : noise) {
    x = x * 1103515245u + 12345u;
    b = static_cast<uint8_t>(x >> 24);
  }
  CHECK(roundTrip(noise));
  for (size_t n = 0; n < 24; n++) CHECK(roundTrip(benchText(n, n)));
  // Damaged input is refused, never read or written past the ends.
  auto packed = lzCompress(text.data(), 4096);
  std::vector<uint8_t> out(4096);
  CHECK(!lzDecompress(packed.data(), packed.size() / 2, out.data(), out.size()));
  CHECK(!lzDecompress(packed.data(), packed.size(), out.data(), out.size() - 1));
  for (size_t i = 0; i < packed.size(); i += 7) packed[i] ^= 0x5A;
  lzDecompress(packed.data(), packed.size(), out.data(), out.size());
}

TEST(bench_change_follows_the_unit) {
  const BenchSpec* read = benchSpec("memory.read");
  const BenchSpec* lat = benchSpec("memory.latency");
  CHECK(read != nullptr && lat != nullptr);
  CHECK(benchSpec("nope") == nullptr);
  CHECK(std::abs(benchChange(*read, 40, 50) - 25) < 1e-9);  // more bandwidth: better
  CHECK(std::abs(benchChange(*lat, 80, 64) - 25) < 1e-9);   // less latency: better
  CHECK(benchChange(*lat, 64, 80) < 0);
  CHECK_EQ(benchChange(*read, 0, 50), 0.0);
}

TEST(bench_runs_save_and_load) {
  BenchRun a;
  a.time = 1765000000;
  a.label = "XMP\ton";  // tabs never break the file
  a.cpu = "Test CPU";
  a.system = "Linux 6.1";
  a.threads = 12;
  a.values["memory.read"] = 41.25;
  a.values["cache.l1.latency"] = 0.9512345;
  BenchRun b;
  b.time = 1765000100;
  b.values["crypto.aes256"] = 12000;
  // A decimal-comma locale in the application must not change the file.
  const char* old = std::setlocale(LC_NUMERIC, "it_IT.UTF-8");
  const std::string text = serializeBenchRuns({a, b});
  const auto runs = parseBenchRuns(text + "future\tline\n");
  if (old) std::setlocale(LC_NUMERIC, "C");
  CHECK_EQ(runs.size(), size_t(2));
  CHECK_EQ(runs[0].label, std::string("XMP on"));
  CHECK_EQ(runs[0].threads, 12);
  CHECK_EQ(runs[0].time, int64_t(1765000000));
  CHECK_EQ(runs[0].values.at("memory.read"), 41.25);
  CHECK_EQ(runs[0].values.at("cache.l1.latency"), 0.9512345);
  CHECK_EQ(runs[1].values.size(), size_t(1));
  CHECK(parseBenchRuns("something else\n").empty());
}

namespace {

// `count` caches of `kib` KiB, `sharing` logical CPUs each, from CPU `first` on.
CacheInfo cache(int level, uint64_t kib, int count, int sharing, int first = 0) {
  CacheInfo c;
  c.level = level;
  c.type = level == 1 ? "Data" : "Unified";
  c.sizeBytes = kib * 1024;
  c.instances = count;
  c.sharing = sharing;
  for (int i = 0; i < count * sharing; i++) c.cpus.push_back(first + i);
  return c;
}

uint64_t total(const std::vector<CacheWork>& work) {
  uint64_t sum = 0;
  for (const CacheWork& w : work) sum += w.bytes;
  return sum;
}

constexpr uint64_t kKib = 1024, kMibs = 1024 * 1024;

}  // namespace

// What a cache bandwidth test works on must fit in that cache and not in the
// one below, or it measures something else.
TEST(bench_cache_work_fits_the_level) {
  // Six equal cores, two threads each, one large L3.
  const std::vector<CacheInfo> six = {cache(1, 32, 6, 2), cache(2, 512, 6, 2), cache(3, 32768, 1, 12)};
  auto l1 = cacheWork(six, 1, 12), l2 = cacheWork(six, 2, 12), l3 = cacheWork(six, 3, 12);
  CHECK_EQ(l1.size(), size_t(12));
  CHECK_EQ(l1[0].bytes, 8 * kKib);
  CHECK_EQ(l2[0].bytes, 128 * kKib);
  CHECK_EQ(l3[0].bytes, uint64_t(32768 * 1024 / 12 / 2 / 256 * 256));
  CHECK_EQ(l3[11].cpu, 11);
  // Half the threads: twice as much each, on whichever CPU.
  l3 = cacheWork(six, 3, 6);
  CHECK_EQ(l3.size(), size_t(6));
  CHECK_EQ(l3[0].cpu, -1);
  CHECK(l3[0].bytes > 2600 * kKib && l3[0].bytes <= 32768 * kKib / 12);
  CHECK_EQ(cacheWork(six, 3, 1)[0].bytes, 16 * kMibs);

  // 8 fast cores (two threads, 2 MiB of L2), 16 small ones (4 MiB for four)
  // and 36 MiB of L3: less L3 than L2 for each thread.
  const std::vector<CacheInfo> hybrid = {cache(1, 48, 8, 2), cache(1, 32, 16, 1, 16), cache(2, 2048, 8, 2),
                                         cache(2, 4096, 4, 4, 16), cache(3, 36864, 1, 32)};
  l3 = cacheWork(hybrid, 3, 32);
  CHECK_EQ(l3.size(), size_t(32));
  for (const CacheWork& w : l3) CHECK(w.bytes >= 1536 * kKib);  // its share of the L2 is 1 MiB
  CHECK(total(l3) < (36 + 16 + 16) * kMibs);
  l2 = cacheWork(hybrid, 2, 32);
  CHECK_EQ(l2[0].bytes, 512 * kKib);
  CHECK_EQ(l2[31].bytes, 512 * kKib);
  l1 = cacheWork(hybrid, 1, 32);
  CHECK_EQ(l1[0].bytes, 12 * kKib);
  CHECK_EQ(l1[31].bytes, 16 * kKib);

  // Fast cores without a second thread, small ones without an L3.
  const std::vector<CacheInfo> mobile = {cache(1, 48, 4, 1), cache(1, 32, 4, 1, 4), cache(2, 2560, 4, 1),
                                         cache(2, 4096, 1, 4, 4), cache(3, 12288, 1, 4)};
  l3 = cacheWork(mobile, 3, 8);
  CHECK_EQ(l3.size(), size_t(4));  // the others have nothing to measure
  for (const CacheWork& w : l3) CHECK(w.cpu < 4 && w.bytes > 2560 * kKib);
  CHECK(total(l3) < (12 + 10) * kMibs);

  CHECK(cacheWork(six, 4, 12).empty());
  CHECK(cacheWork({}, 1, 4).empty());
  // From before the lists were known: sizes alone.
  CacheInfo bare = cache(2, 512, 0, 0);
  bare.instances = 2;
  CHECK_EQ(cacheWork({bare}, 2, 4)[0].bytes, 128 * kKib);
}

// Every test runs, checks itself and gives a figure; cancelling is quick.
TEST(bench_runner_all_tests) {
  BenchConfig c;
  c.threads = 2;
  c.secondsPerTest = 0.05;
  c.memoryBytes = 16 << 20;
  c.caches = {cache(1, 32, 2, 1), cache(2, 512, 2, 1), cache(3, 4096, 1, 2)};
  BenchRunner runner;
  std::string error;
  CHECK(runner.start(c, &error));
  const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(60);
  while (runner.running() && std::chrono::steady_clock::now() < until)
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  CHECK(!runner.running());
  const auto results = runner.results();
  CHECK_EQ(results.size(), benchTests().size());
  for (const auto& r : results) {
    CHECK(r.ok);
    CHECK(r.value > 0);
    if (!r.ok || !(r.value > 0)) std::fprintf(stderr, "  failed: %s\n", r.id.c_str());
  }
  const auto p = runner.progress();
  CHECK_EQ(p.done, p.total);
  CHECK(p.current.empty());

  c.tests = {"cpu.integer.multi", "cpu.fma.multi"};
  c.secondsPerTest = 30;
  CHECK(runner.start(c));
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  const auto stopAt = std::chrono::steady_clock::now();
  runner.cancel();
  CHECK(std::chrono::steady_clock::now() - stopAt < std::chrono::seconds(2));
  CHECK(!runner.running());

  c.tests = {"no.such.test"};
  CHECK(!runner.start(c, &error));
}
