#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Reads JSON written by somebody else (the scores of other computers), and
// takes it only as the standard has it: nothing left over at the end, no name
// twice in an object, no nesting without end. Writing it is easy, and done
// where it is needed.
namespace lhw {

struct JsonMember;

struct JsonValue {
  enum class Kind { Null, Bool, Number, String, Array, Object };
  Kind kind = Kind::Null;
  bool boolean = false;
  double number = 0;
  std::string string;
  std::vector<JsonValue> items;     // of an array
  std::vector<JsonMember> members;  // of an object, as they came

  // The member with that name; null when this is no object, or has none.
  const JsonValue* find(std::string_view name) const;
  // What it holds, or what is given when it is something else.
  std::string text(std::string_view name) const;
  double value(std::string_view name, double otherwise = 0) const;
  bool flag(std::string_view name, bool otherwise = false) const;
};
struct JsonMember {
  std::string name;
  JsonValue value;
};

// Nullopt when it is not JSON; `error` (optional) then says where.
std::optional<JsonValue> parseJson(std::string_view text, std::string* error = nullptr);

}  // namespace lhw
