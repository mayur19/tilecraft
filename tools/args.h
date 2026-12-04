// Tiny command-line flag reader shared by the tools.
#pragma once
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

namespace tc {

class Args {
 public:
  Args(int argc, char** argv) : v_(argv + 1, argv + argc) {}
  std::string positional(size_t i, const std::string& def = "") const {
    size_t seen = 0;
    for (size_t k = 0; k < v_.size(); ++k) {
      if (v_[k].rfind("--", 0) == 0) { ++k; continue; }
      if (seen++ == i) return v_[k];
    }
    return def;
  }
  std::string get(const std::string& name, const std::string& def) const {
    for (size_t k = 0; k + 1 < v_.size(); ++k)
      if (v_[k] == "--" + name) return v_[k + 1];
    return def;
  }
  long long num(const std::string& name, long long def) const {
    std::string s = get(name, "");
    if (s.empty()) return def;
    char* end = nullptr;
    long long n = std::strtoll(s.c_str(), &end, 10);
    if (*end) throw std::invalid_argument("--" + name + " expects a number");
    return n;
  }

 private:
  std::vector<std::string> v_;
};

}  // namespace tc
