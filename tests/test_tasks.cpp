// Every task ID mentioned in code, budgets or scripts must exist in docs/TASKS.md.
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

#include "check.h"

namespace fs = std::filesystem;

namespace {
std::string slurp(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}
}  // namespace

TEST(tasks_referenced_in_code_exist) {
  fs::path root(TC_SOURCE_DIR);
  std::string tasks = slurp(root / "docs" / "TASKS.md");
  CHECK(!tasks.empty());
  std::set<std::string> defined;
  std::regex def(R"(\|\s*(TC-\d+)\s*\|)");
  for (std::sregex_iterator it(tasks.begin(), tasks.end(), def), end; it != end; ++it) defined.insert((*it)[1]);
  CHECK(defined.size() >= 150);
  std::regex ref(R"(TC-\d+)");
  int missing = 0;
  for (const char* dir : {"src", "tools", "bench", "web/src"}) {
    for (auto& e : fs::recursive_directory_iterator(root / dir)) {
      if (!e.is_regular_file()) continue;
      std::string body = slurp(e.path());
      for (std::sregex_iterator it(body.begin(), body.end(), ref), end; it != end; ++it)
        if (!defined.count(it->str())) {
          ++missing;
          std::printf("    %s mentions %s, which docs/TASKS.md does not define\n", e.path().c_str(), it->str().c_str());
        }
    }
  }
  CHECK_EQ(missing, 0);
}
