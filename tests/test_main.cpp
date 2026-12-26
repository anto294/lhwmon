#include <exception>
#include <iostream>

#include "TestSupport.h"

int main(int argc, char** argv) {
  size_t failed = 0;
  const auto cases = test::chosen(argc, argv);
  for (const test::Case& c : cases) {
    try {
      c.fn();
      std::cout << "PASS " << c.name << "\n";
    } catch (const test::Failure& f) {
      failed++;
      std::cout << "FAIL " << c.name << "\n  " << f.message << "\n";
    } catch (const std::exception& e) {
      failed++;
      std::cout << "FAIL " << c.name << "\n  unexpected exception: " << e.what() << "\n";
    }
  }
  std::cout << (cases.size() - failed) << "/" << cases.size() << " passed\n";
  return failed == 0 ? 0 : 1;
}
