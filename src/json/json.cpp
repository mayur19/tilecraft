#include "json/json.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace tc::json {

namespace {
const Value kNull;

class Parser {
 public:
  explicit Parser(const std::string& s) : s_(s) {}
  Value document() {
    Value v = value(0);
    ws();
    if (i_ != s_.size()) fail("trailing characters");
    return v;
  }

 private:
  const std::string& s_;
  size_t i_ = 0;

  [[noreturn]] void fail(const char* why) {
    throw ParseError(std::string("json: ") + why + " at offset " + std::to_string(i_));
  }
  void ws() {
    while (i_ < s_.size() && (s_[i_] == ' ' || s_[i_] == '\n' || s_[i_] == '\r' || s_[i_] == '\t')) ++i_;
  }
  bool lit(const char* w) {
    size_t n = std::char_traits<char>::length(w);
    if (s_.compare(i_, n, w) == 0) { i_ += n; return true; }
    return false;
  }
  Value value(int depth) {
    if (depth > 64) fail("nesting too deep");
    ws();
    if (i_ >= s_.size()) fail("unexpected end");
    char c = s_[i_];
    if (c == '{') return object(depth);
    if (c == '[') return array(depth);
    if (c == '"') return Value::string(str());
    if (lit("true")) return Value::boolean(true);
    if (lit("false")) return Value::boolean(false);
    if (lit("null")) return Value();
    return Value::number(num());
  }
  Value object(int depth) {
    Value v = Value::object();
    ++i_;
    ws();
    if (i_ < s_.size() && s_[i_] == '}') { ++i_; return v; }
    for (;;) {
      ws();
      if (i_ >= s_.size() || s_[i_] != '"') fail("expected key");
      std::string k = str();
      ws();
      if (i_ >= s_.size() || s_[i_] != ':') fail("expected ':'");
      ++i_;
      v.set(k, value(depth + 1));
      ws();
      if (i_ < s_.size() && s_[i_] == ',') { ++i_; continue; }
      if (i_ < s_.size() && s_[i_] == '}') { ++i_; return v; }
      fail("expected ',' or '}'");
    }
  }
  Value array(int depth) {
    Value v = Value::array();
    ++i_;
    ws();
    if (i_ < s_.size() && s_[i_] == ']') { ++i_; return v; }
    for (;;) {
      v.push(value(depth + 1));
      ws();
      if (i_ < s_.size() && s_[i_] == ',') { ++i_; continue; }
      if (i_ < s_.size() && s_[i_] == ']') { ++i_; return v; }
      fail("expected ',' or ']'");
    }
  }
  std::string str() {
    ++i_;
    std::string out;
    while (i_ < s_.size()) {
      char c = s_[i_++];
      if (c == '"') return out;
      if (c == '\\') {
        if (i_ >= s_.size()) break;
        char e = s_[i_++];
        switch (e) {
          case '"': out += '"'; break;
          case '\\': out += '\\'; break;
          case '/': out += '/'; break;
          case 'n': out += '\n'; break;
          case 't': out += '\t'; break;
          case 'r': out += '\r'; break;
          case 'b': out += '\b'; break;
          case 'f': out += '\f'; break;
          case 'u': {
            if (i_ + 4 > s_.size()) fail("bad escape");
            unsigned cp = unsigned(std::strtoul(s_.substr(i_, 4).c_str(), nullptr, 16));
            i_ += 4;
            if (cp < 0x80) out += char(cp);
            else if (cp < 0x800) { out += char(0xC0 | (cp >> 6)); out += char(0x80 | (cp & 0x3F)); }
            else { out += char(0xE0 | (cp >> 12)); out += char(0x80 | ((cp >> 6) & 0x3F)); out += char(0x80 | (cp & 0x3F)); }
            break;
          }
          default: fail("bad escape");
        }
      } else {
        out += c;
      }
    }
    fail("unterminated string");
  }
  double num() {
    size_t start = i_;
    if (i_ < s_.size() && (s_[i_] == '-' || s_[i_] == '+')) ++i_;
    while (i_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[i_])) || s_[i_] == '.' || s_[i_] == 'e' ||
                              s_[i_] == 'E' || s_[i_] == '-' || s_[i_] == '+'))
      ++i_;
    if (start == i_) fail("unexpected character");
    std::string t = s_.substr(start, i_ - start);
    char* end = nullptr;
    double d = std::strtod(t.c_str(), &end);
    if (end != t.c_str() + t.size()) fail("bad number");
    return d;
  }
};

void dump_to(const Value& v, std::string& out) {
  switch (v.type()) {
    case Value::Type::Null: out += "null"; break;
    case Value::Type::Bool: out += v.as_bool() ? "true" : "false"; break;
    case Value::Type::Number: {
      double d = v.as_number();
      char buf[64];
      if (d == double(int64_t(d)) && d < 9e15 && d > -9e15) std::snprintf(buf, sizeof buf, "%lld", (long long)d);
      else std::snprintf(buf, sizeof buf, "%.6g", d);
      out += buf;
      break;
    }
    case Value::Type::String: out += quote(v.as_string()); break;
    case Value::Type::Array: {
      out += '[';
      bool first = true;
      for (const auto& x : v.items()) { if (!first) out += ','; first = false; dump_to(x, out); }
      out += ']';
      break;
    }
    case Value::Type::Object: {
      out += '{';
      bool first = true;
      for (const auto& [k, x] : v.fields()) {
        if (!first) out += ',';
        first = false;
        out += quote(k);
        out += ':';
        dump_to(x, out);
      }
      out += '}';
      break;
    }
  }
}
}  // namespace

bool Value::as_bool() const { if (type_ != Type::Bool) throw ParseError("json: not a bool"); return b_; }
double Value::as_number() const { if (type_ != Type::Number) throw ParseError("json: not a number"); return n_; }
const std::string& Value::as_string() const { if (type_ != Type::String) throw ParseError("json: not a string"); return s_; }
const std::vector<Value>& Value::items() const { if (type_ != Type::Array) throw ParseError("json: not an array"); return a_; }
const std::map<std::string, Value>& Value::fields() const { if (type_ != Type::Object) throw ParseError("json: not an object"); return o_; }
bool Value::has(const std::string& k) const { return type_ == Type::Object && o_.count(k) != 0; }
const Value& Value::operator[](const std::string& k) const {
  if (type_ != Type::Object) throw ParseError("json: not an object");
  auto it = o_.find(k);
  return it == o_.end() ? kNull : it->second;
}
void Value::push(Value v) { a_.push_back(std::move(v)); }
void Value::set(const std::string& k, Value v) { o_[k] = std::move(v); }

Value parse(const std::string& text) { return Parser(text).document(); }

std::string quote(const std::string& s) {
  std::string out = "\"";
  for (unsigned char c : s) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); out += b; }
        else out += char(c);
    }
  }
  return out + "\"";
}

std::string dump(const Value& v) { std::string out; dump_to(v, out); return out; }

}  // namespace tc::json
