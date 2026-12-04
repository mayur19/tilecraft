// A small test runner: TEST(name) { CHECK(...); CHECK_EQ(a, b); }
#pragma once
#include <cstdio>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace tct {

struct Case {
  const char* name;
  std::function<void()> fn;
};
std::vector<Case>& registry();
void fail(const char* file, int line, const std::string& msg);

struct Registrar {
  Registrar(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

template <class A, class B>
void check_eq(const A& a, const B& b, const char* ea, const char* eb, const char* file, int line) {
  if (!(a == b)) {
    std::ostringstream ss;
    ss << ea << " == " << eb << " (got " << a << " vs " << b << ")";
    fail(file, line, ss.str());
  }
}

}  // namespace tct

#define TCT_CAT2(a, b) a##b
#define TCT_CAT(a, b) TCT_CAT2(a, b)
#define TEST(name)                                                              \
  static void name();                                                           \
  static tct::Registrar TCT_CAT(reg_, name)(#name, name);                       \
  static void name()
#define CHECK(cond) \
  do { if (!(cond)) tct::fail(__FILE__, __LINE__, #cond); } while (0)
#define CHECK_EQ(a, b) tct::check_eq((a), (b), #a, #b, __FILE__, __LINE__)
#define CHECK_THROWS(expr)                                        \
  do {                                                            \
    bool thrown_ = false;                                         \
    try { (void)(expr); } catch (...) { thrown_ = true; }         \
    if (!thrown_) tct::fail(__FILE__, __LINE__, "expected throw: " #expr); \
  } while (0)
