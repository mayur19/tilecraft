#include <chrono>
#include <cstring>
#include <stdexcept>

#include "check.h"

namespace tct {

std::vector<Case>& registry() {
  static std::vector<Case> r;
  return r;
}

namespace {
int failures_in_case = 0;
}

void fail(const char* file, int line, const std::string& msg) {
  ++failures_in_case;
  std::printf("    FAIL %s:%d: %s\n", file, line, msg.c_str());
}

}  // namespace tct

int main(int argc, char** argv) {
  int failed = 0, run = 0;
  for (auto& c : tct::registry()) {
    if (argc > 1 && !std::strstr(c.name, argv[1])) continue;
    ++run;
    tct::failures_in_case = 0;
    auto t0 = std::chrono::steady_clock::now();
    try {
      c.fn();
    } catch (const std::exception& e) {
      tct::fail("?", 0, std::string("uncaught exception: ") + e.what());
    }
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    bool ok = tct::failures_in_case == 0;
    if (!ok) ++failed;
    std::printf("%s %-44s %8.1f ms\n", ok ? "ok  " : "FAIL", c.name, ms);
  }
  std::printf("%d/%d tests passed\n", run - failed, run);
  return failed ? 1 : 0;
}
