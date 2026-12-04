#include "check.h"
#include "json/json.h"

using namespace tc;

TEST(json_parses_and_dumps) {
  auto v = json::parse(R"({"a": [1, 2.5, "x\n"], "b": {"c": true, "d": null}})");
  CHECK_EQ(v["a"].items().size(), size_t(3));
  CHECK_EQ(v["a"].items()[1].as_number(), 2.5);
  CHECK_EQ(v["a"].items()[2].as_string(), std::string("x\n"));
  CHECK(v["b"]["c"].as_bool());
  CHECK(v["b"]["d"].is_null());
  CHECK(v["missing"].is_null());
  CHECK_EQ(json::dump(json::parse(json::dump(v))), json::dump(v));
}

TEST(json_rejects_bad_input) {
  CHECK_THROWS(json::parse("{"));
  CHECK_THROWS(json::parse("[1,]"));
  CHECK_THROWS(json::parse("{\"a\":1} x"));
  CHECK_THROWS(json::parse(std::string(100, '[') + std::string(100, ']')));
}
