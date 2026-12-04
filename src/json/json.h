// A small JSON reader and writer, enough for budgets and API responses.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace tc::json {

struct ParseError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

class Value {
 public:
  enum class Type { Null, Bool, Number, String, Array, Object };
  Value() = default;
  static Value boolean(bool b) { Value v; v.type_ = Type::Bool; v.b_ = b; return v; }
  static Value number(double d) { Value v; v.type_ = Type::Number; v.n_ = d; return v; }
  static Value string(std::string s) { Value v; v.type_ = Type::String; v.s_ = std::move(s); return v; }
  static Value array() { Value v; v.type_ = Type::Array; return v; }
  static Value object() { Value v; v.type_ = Type::Object; return v; }

  Type type() const { return type_; }
  bool is_null() const { return type_ == Type::Null; }
  bool as_bool() const;
  double as_number() const;
  const std::string& as_string() const;
  const std::vector<Value>& items() const;
  const std::map<std::string, Value>& fields() const;
  bool has(const std::string& k) const;
  const Value& operator[](const std::string& k) const;

  void push(Value v);
  void set(const std::string& k, Value v);

 private:
  Type type_ = Type::Null;
  bool b_ = false;
  double n_ = 0;
  std::string s_;
  std::vector<Value> a_;
  std::map<std::string, Value> o_;
};

Value parse(const std::string& text);
std::string quote(const std::string& s);
std::string dump(const Value& v);

}  // namespace tc::json
