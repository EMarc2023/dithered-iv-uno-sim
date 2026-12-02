// Minimal unit test framework: no dependencies, one header. Use TEST(name) { CHECK(...); } and end each test
// program with `int main() { return runAllTests(); }`. A failing check prints file, line and values, and the
// test continues, so one run reports every failure.
#pragma once
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

struct TestCase {
  const char *name;
  void (*fn)();
};
inline std::vector<TestCase> &registry() {
  static std::vector<TestCase> r;
  return r;
}
inline int g_failures = 0;  // total failed checks so far
struct Registrar {
  Registrar(const char *name, void (*fn)()) { registry().push_back({name, fn}); }
};

#define TEST(name)                                       \
  static void test_##name();                             \
  static Registrar registrar_##name(#name, test_##name); \
  static void test_##name()

#define CHECK(cond)                                                   \
  do {                                                                \
    if (!(cond)) {                                                    \
      printf("  FAIL %s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
      g_failures++;                                                   \
    }                                                                 \
  } while (0)

#define CHECK_EQ_STR(actual, expected)                                                               \
  do {                                                                                               \
    std::string a_ = (actual), e_ = (expected);                                                      \
    if (a_ != e_) {                                                                                  \
      printf("  FAIL %s:%d: expected [%s], got [%s]\n", __FILE__, __LINE__, e_.c_str(), a_.c_str()); \
      g_failures++;                                                                                  \
    }                                                                                                \
  } while (0)

#define CHECK_NEAR(actual, expected, tol)                                                                 \
  do {                                                                                                    \
    double a_ = (actual), e_ = (expected);                                                                \
    if (!(std::fabs(a_ - e_) <= (tol))) {                                                                 \
      printf("  FAIL %s:%d: expected %.6f +- %g, got %.6f\n", __FILE__, __LINE__, e_, (double)(tol), a_); \
      g_failures++;                                                                                       \
    }                                                                                                     \
  } while (0)

inline int runAllTests() {
  int failedTests = 0;
  for (const TestCase &t : registry()) {
    // cppcheck-suppress-begin knownConditionTrueFalse ; t.fn() changes g_failures through a function pointer
    int before = g_failures;
    t.fn();
    const bool ok = g_failures == before;
    printf("%s %s\n", ok ? "[ ok ]" : "[FAIL]", t.name);
    if (!ok) failedTests++;
    // cppcheck-suppress-end knownConditionTrueFalse
  }
  printf("%zu tests, %d failed\n", registry().size(), failedTests);
  return failedTests == 0 ? 0 : 1;
}
