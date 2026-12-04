// Every unbuilt entry point must say which task builds it.
#include "check.h"
#include "common/notimpl.h"
#include "engine/engine.h"

using namespace tc;

namespace {
template <class Fn>
std::string task_of(Fn fn) {
  try { fn(); } catch (const NotImplemented& e) { return e.task(); }
  return "";
}
}  // namespace

TEST(stubs_name_their_tasks) {
  World w;
  Engine eng({"", 4});
  CHECK_EQ(task_of([&] { build_store(w, profile_by_name("dev"), "out"); }), std::string("TC-1301"));
  CHECK_EQ(task_of([&] { SpatialIndex::build("out"); }), std::string("TC-201"));
  CHECK_EQ(task_of([&] { clip_to_tile(Feature{}, 1, 0, 0); }), std::string("TC-301"));
  CHECK_EQ(task_of([&] { simplify({}, false, 1.0); }), std::string("TC-401"));
  CHECK_EQ(task_of([&] { encode_tile(Tile{}); }), std::string("TC-501"));
  CHECK_EQ(task_of([&] { decode_tile(""); }), std::string("TC-502"));
  CHECK_EQ(task_of([&] { place_labels({}, 15, 0, 0); }), std::string("TC-601"));
  CHECK_EQ(task_of([&] { eng.render_tile(14, 0, 0); }), std::string("TC-310"));
  CHECK_EQ(task_of([&] { eng.apply_edit(Edit{}); }), std::string("TC-901"));
}
