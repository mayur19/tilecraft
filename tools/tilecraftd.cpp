// tilecraftd: serves the map page, reference raster tiles and (once built)
// engine vector tiles for one profile.
//
//   tilecraftd --profile dev [--port 8710] [--host 127.0.0.1] [--web web]
//
// Routes
//   GET /                      map page (web/index.html, web/dist/main.js, web/style.css)
//   GET /api/world             profile, bounds and zoom rules
//   GET /ref/{z}/{x}/{y}.png   reference raster tile (slow, correct)
//   GET /tiles/{z}/{x}/{y}     engine vector tile (501 until TC-801)
#include <cstdio>
#include <fstream>
#include <sstream>

#include "args.h"
#include "common/notimpl.h"
#include "common/png.h"
#include "engine/engine.h"
#include "engine/gather.h"
#include "json/json.h"
#include "raster/raster.h"
#include "server/http.h"

using namespace tc;

namespace {

bool parse_zxy(const std::string& rest, int& z, int& x, int& y) {
  long long a, b, c;
  char tail[8] = {0};
  int n = std::sscanf(rest.c_str(), "%lld/%lld/%lld%7s", &a, &b, &c, tail);
  if (n < 3) return false;
  if (n == 4 && std::string(tail) != ".png") return false;
  if (a < 0 || a > kMaxZoom) return false;
  long long lim = 1LL << a;
  if (b < 0 || c < 0 || b >= lim || c >= lim) return false;
  z = int(a); x = int(b); y = int(c);
  return true;
}

std::string read_file(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return "";
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

http::Response error(int status, const std::string& msg, const std::string& task = "") {
  json::Value v = json::Value::object();
  v.set("error", json::Value::string(msg));
  if (!task.empty()) v.set("task", json::Value::string(task));
  return {status, "application/json", json::dump(v)};
}

}  // namespace

int main(int argc, char** argv) {
  try {
    Args a(argc, argv);
    Profile p = profile_by_name(a.get("profile", "dev"));
    std::string web = a.get("web", "web");
    std::string host = a.get("host", "127.0.0.1");
    int port = int(a.num("port", 8710));
    World world;
    Engine engine({"", 4});

    const std::map<std::string, std::pair<std::string, std::string>> statics = {
        {"/", {"index.html", "text/html; charset=utf-8"}},
        {"/index.html", {"index.html", "text/html; charset=utf-8"}},
        {"/style.css", {"style.css", "text/css"}},
        {"/dist/main.js", {"dist/main.js", "text/javascript"}},
    };

    auto handler = [&](const http::Request& req) -> http::Response {
      if (req.method != "GET") return error(405, "only GET is supported");
      std::string path = req.path.substr(0, req.path.find('?'));
      if (auto it = statics.find(path); it != statics.end()) {
        std::string body = read_file(web + "/" + it->second.first);
        if (body.empty()) return error(404, "missing " + it->second.first + " (run make web)");
        return {200, it->second.second, body};
      }
      if (path == "/api/world") {
        json::Value v = json::Value::object();
        v.set("profile", json::Value::string(p.name));
        v.set("cellSize", json::Value::number(kCell));
        v.set("worldSize", json::Value::number(kWorld));
        json::Value win = json::Value::object();
        win.set("cx0", json::Value::number(p.win.cx0));
        win.set("cy0", json::Value::number(p.win.cy0));
        win.set("cells", json::Value::number(p.win.cells));
        v.set("window", win);
        v.set("maxZoom", json::Value::number(kMaxZoom));
        return {200, "application/json", json::dump(v)};
      }
      int z, x, y;
      if (path.rfind("/ref/", 0) == 0) {
        if (!parse_zxy(path.substr(5), z, x, y)) return error(400, "expected /ref/{z}/{x}/{y}.png");
        auto src = gather_tile_source(world, p.win, z, x, y);
        Image img = render(src, tile_view(z, x, y), z);
        return {200, "image/png", encode_png_rgb(img.w, img.h, img.px)};
      }
      if (path.rfind("/tiles/", 0) == 0) {
        if (!parse_zxy(path.substr(7), z, x, y)) return error(400, "expected /tiles/{z}/{x}/{y}");
        try {
          Tile t = engine.render_tile(z, x, y);
          return {200, "application/octet-stream", encode_tile(t)};
        } catch (const NotImplemented& e) {
          return error(501, e.what(), e.task());
        }
      }
      return error(404, "not found");
    };
    std::printf("tilecraftd: profile %s on http://%s:%d/\n", p.name.c_str(), host.c_str(), port);
    std::fflush(stdout);
    http::serve(host, port, handler);
  } catch (const std::exception& e) {
    std::fprintf(stderr, "tilecraftd: %s\n", e.what());
    return 1;
  }
}
