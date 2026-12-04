// A very small HTTP/1.1 server for the local map page. One request per
// connection, a thread per connection, loopback only by default.
#pragma once
#include <functional>
#include <map>
#include <string>

namespace tc::http {

struct Request {
  std::string method;
  std::string path;
  std::map<std::string, std::string> headers;
};

struct Response {
  int status = 200;
  std::string content_type = "application/json";
  std::string body;
};

using Handler = std::function<Response(const Request&)>;

// Blocks forever serving requests. Throws if the socket cannot be opened.
void serve(const std::string& host, int port, Handler handler, int max_connections = 64);

}  // namespace tc::http
