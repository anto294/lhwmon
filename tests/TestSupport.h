#pragma once

// Minimal self-contained test harness (no external framework, so the tests
// build anywhere lhwcore does) plus FakeRoot, a synthetic /sys + /proc tree
// that SysFs can be pointed at.

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace test {

struct Case {
  const char* name;
  std::function<void()> fn;
};

inline std::vector<Case>& registry() {
  static std::vector<Case> cases;
  return cases;
}

// The tests to run: all of them, those with argv[1] in their name, or one
// part of them ("2/4") to run beside the others.
inline std::vector<Case> chosen(int argc, char** argv) {
  if (argc < 2) return registry();
  const std::string what = argv[1];
  size_t part = 0, parts = 0;
  if (const size_t slash = what.find('/'); slash != std::string::npos) {
    part = std::stoul(what);
    parts = std::stoul(what.substr(slash + 1));
  }
  std::vector<Case> out;
  for (size_t i = 0; i < registry().size(); i++) {
    const Case& c = registry()[i];
    if (parts > 0 ? i % parts == part % parts : std::string(c.name).find(what) != std::string::npos) out.push_back(c);
  }
  return out;
}

struct Registrar {
  Registrar(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

struct Failure {
  std::string message;
};

#define TEST_CONCAT2(a, b) a##b
#define TEST_CONCAT(a, b) TEST_CONCAT2(a, b)
// Test bodies get external linkage (test names are unique across the
// suite), so static analysers don't report them as unused functions.
#define TEST(name)                                                           \
  void name();                                                               \
  static const ::test::Registrar TEST_CONCAT(registrar_, name)(#name, name); \
  void name()

#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) {                                                       \
      std::ostringstream os_;                                            \
      os_ << __FILE__ << ":" << __LINE__ << ": CHECK(" #cond ") failed"; \
      throw ::test::Failure{os_.str()};                                  \
    }                                                                    \
  } while (0)

#define CHECK_EQ(a, b)                                                                                     \
  do {                                                                                                     \
    const auto va_ = (a);                                                                                  \
    const auto vb_ = (b);                                                                                  \
    if (!(va_ == vb_)) {                                                                                   \
      std::ostringstream os_;                                                                              \
      os_ << __FILE__ << ":" << __LINE__ << ": CHECK_EQ(" #a ", " #b ") failed: " << va_ << " != " << vb_; \
      throw ::test::Failure{os_.str()};                                                                    \
    }                                                                                                      \
  } while (0)

#define CHECK_NEAR(a, b, eps)                                                                                \
  do {                                                                                                       \
    const double va_ = (a);                                                                                  \
    const double vb_ = (b);                                                                                  \
    if (!(std::fabs(va_ - vb_) <= (eps))) {                                                                  \
      std::ostringstream os_;                                                                                \
      os_ << __FILE__ << ":" << __LINE__ << ": CHECK_NEAR(" #a ", " #b ") failed: " << va_ << " vs " << vb_; \
      throw ::test::Failure{os_.str()};                                                                      \
    }                                                                                                        \
  } while (0)

// A fresh directory standing in for "/", removed on scope exit.
class FakeRoot {
 public:
  FakeRoot() {
    std::string name = (std::filesystem::temp_directory_path() / "lhwcore-test-XXXXXX").string();
    if (::mkdtemp(name.data()) == nullptr) throw std::runtime_error("cannot make " + name);
    path_ = name;
  }
  ~FakeRoot() {
    std::error_code ec;
    std::filesystem::remove_all(path_, ec);
  }
  FakeRoot(const FakeRoot&) = delete;
  FakeRoot& operator=(const FakeRoot&) = delete;

  std::string root() const { return path_.string(); }

  // Writes `text` (plus a newline, like sysfs) at absolute path `p` inside the root. In one step: a thread
  // of the code under test may be reading there, and the kernel's files are never found half written.
  void put(const std::string& p, const std::string& text, bool newline = true) const {
    static std::atomic<int> counter{0};
    const std::filesystem::path full = path_.string() + p;
    const std::filesystem::path fresh = path_.string() + "/.put-" + std::to_string(counter++);
    std::filesystem::create_directories(full.parent_path());
    std::ofstream(fresh, std::ios::binary) << text << (newline ? "\n" : "");
    std::filesystem::rename(fresh, full);
  }
  void mkdir(const std::string& p) const { std::filesystem::create_directories(path_.string() + p); }
  // Symlink at `p` pointing to `target` (relative, as sysfs does, or absolute inside the root).
  void link(const std::string& p, const std::string& target) const {
    const std::filesystem::path full = path_.string() + p;
    std::filesystem::create_directories(full.parent_path());
    const std::string t = (!target.empty() && target[0] == '/') ? path_.string() + target : target;
    std::filesystem::create_symlink(t, full);
  }

 private:
  std::filesystem::path path_;
};

}  // namespace test
