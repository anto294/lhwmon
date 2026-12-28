#include "Json.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <system_error>
#include <utility>

namespace lhw {

namespace {

constexpr int kDeepest = 16;

void putUtf8(std::string& out, uint32_t c) {
  if (c < 0x80) {
    out += static_cast<char>(c);
  } else if (c < 0x800) {
    out += static_cast<char>(0xC0 | c >> 6);
    out += static_cast<char>(0x80 | (c & 63));
  } else if (c < 0x10000) {
    out += static_cast<char>(0xE0 | c >> 12);
    out += static_cast<char>(0x80 | (c >> 6 & 63));
    out += static_cast<char>(0x80 | (c & 63));
  } else {
    out += static_cast<char>(0xF0 | c >> 18);
    out += static_cast<char>(0x80 | (c >> 12 & 63));
    out += static_cast<char>(0x80 | (c >> 6 & 63));
    out += static_cast<char>(0x80 | (c & 63));
  }
}

class Reader {
 public:
  explicit Reader(std::string_view text) : text_(text) {}

  bool document(JsonValue& out) {
    if (!value(out, 0)) return false;
    skip();
    return at_ == text_.size() || fail("something after the end");
  }
  const std::string& error() const { return error_; }

 private:
  bool fail(const char* what) {
    if (error_.empty()) error_ = std::string(what) + " at byte " + std::to_string(at_);
    return false;
  }
  void skip() {
    while (at_ < text_.size() && (text_[at_] == ' ' || text_[at_] == '\n' || text_[at_] == '\t' || text_[at_] == '\r'))
      at_++;
  }
  bool take(char c) {
    skip();
    if (at_ >= text_.size() || text_[at_] != c) return false;
    at_++;
    return true;
  }
  bool word(std::string_view w) {
    if (text_.substr(at_, w.size()) != w) return fail("not a value");
    at_ += w.size();
    return true;
  }

  // NOLINTNEXTLINE(misc-no-recursion): no deeper than kDeepest
  bool value(JsonValue& out, int depth) {
    if (depth > kDeepest) return fail("too deep");
    skip();
    if (at_ >= text_.size()) return fail("nothing where a value should be");
    switch (text_[at_]) {
      case '{':
        return object(out, depth);
      case '[':
        return array(out, depth);
      case '"':
        out.kind = JsonValue::Kind::String;
        return string(out.string);
      case 't':
      case 'f':
        out.kind = JsonValue::Kind::Bool;
        out.boolean = text_[at_] == 't';
        return word(out.boolean ? "true" : "false");
      case 'n':
        return word("null");
      default:
        return number(out);
    }
  }

  // NOLINTNEXTLINE(misc-no-recursion)
  bool object(JsonValue& out, int depth) {
    out.kind = JsonValue::Kind::Object;
    at_++;
    if (take('}')) return true;
    do {
      skip();
      JsonMember m;
      if (at_ >= text_.size() || text_[at_] != '"') return fail("a name is missing");
      if (!string(m.name)) return false;
      if (out.find(m.name)) return fail("a name twice");
      if (!take(':')) return fail("':' is missing");
      if (!value(m.value, depth + 1)) return false;
      out.members.push_back(std::move(m));
    } while (take(','));
    return take('}') || fail("'}' is missing");
  }

  // NOLINTNEXTLINE(misc-no-recursion)
  bool array(JsonValue& out, int depth) {
    out.kind = JsonValue::Kind::Array;
    at_++;
    if (take(']')) return true;
    do {
      out.items.emplace_back();
      if (!value(out.items.back(), depth + 1)) return false;
    } while (take(','));
    return take(']') || fail("']' is missing");
  }

  bool hex4(uint32_t& c) {
    c = 0;
    if (text_.size() - at_ < 4) return fail("half a character");
    for (int i = 0; i < 4; i++) {
      const char x = text_[at_++];
      const int digit = x >= '0' && x <= '9'   ? x - '0'
                        : x >= 'a' && x <= 'f' ? x - 'a' + 10
                        : x >= 'A' && x <= 'F' ? x - 'A' + 10
                                               : -1;
      if (digit < 0) return fail("not a character");
      c = c << 4 | static_cast<uint32_t>(digit);
    }
    return true;
  }

  bool string(std::string& out) {
    at_++;
    while (at_ < text_.size()) {
      const char c = text_[at_++];
      if (c == '"') return true;
      if (static_cast<unsigned char>(c) < 0x20) return fail("a control character");
      if (c != '\\') {
        out += c;
        continue;
      }
      if (at_ >= text_.size()) break;
      static constexpr std::string_view kShort = "\"\\/bfnrt", kMeaning = "\"\\/\b\f\n\r\t";
      const char e = text_[at_++];
      if (const size_t i = kShort.find(e); i != std::string_view::npos) {
        out += kMeaning[i];
        continue;
      }
      uint32_t u = 0;
      if (e != 'u') return fail("not an escape");
      if (!hex4(u)) return false;
      if (u >= 0xD800 && u < 0xDC00) {  // the first half of a pair
        uint32_t low = 0;
        if (text_.substr(at_, 2) != "\\u") return fail("half a character");
        at_ += 2;
        if (!hex4(low)) return false;
        if (low < 0xDC00 || low > 0xDFFF) return fail("half a character");
        u = 0x10000 + ((u - 0xD800) << 10) + (low - 0xDC00);
      } else if (u >= 0xDC00 && u < 0xE000) {
        return fail("half a character");
      }
      putUtf8(out, u);
    }
    return fail("a string without end");
  }

  bool number(JsonValue& out) {
    // What from_chars takes and JSON does not: "01", ".5", "5.", "inf".
    size_t i = at_;
    const auto digits = [&] {
      const size_t from = i;
      while (i < text_.size() && text_[i] >= '0' && text_[i] <= '9') i++;
      return i - from;
    };
    if (i < text_.size() && text_[i] == '-') i++;
    const bool zero = i < text_.size() && text_[i] == '0';
    const size_t whole = digits();
    if (whole == 0 || (zero && whole > 1)) return fail("not a value");
    if (i < text_.size() && text_[i] == '.') {
      i++;
      if (digits() == 0) return fail("not a number");
    }
    if (i < text_.size() && (text_[i] == 'e' || text_[i] == 'E')) {
      i++;
      if (i < text_.size() && (text_[i] == '+' || text_[i] == '-')) i++;
      if (digits() == 0) return fail("not a number");
    }
    const auto [end, error] = std::from_chars(text_.data() + at_, text_.data() + i, out.number);
    if (error != std::errc() || end != text_.data() + i || !std::isfinite(out.number)) return fail("not a number");
    out.kind = JsonValue::Kind::Number;
    at_ = i;
    return true;
  }

  std::string_view text_;
  size_t at_ = 0;
  std::string error_;
};

}  // namespace

const JsonValue* JsonValue::find(std::string_view name) const {
  const auto it = std::find_if(members.begin(), members.end(), [name](const JsonMember& m) { return m.name == name; });
  return it == members.end() ? nullptr : &it->value;
}

std::string JsonValue::text(std::string_view name) const {
  const JsonValue* v = find(name);
  return v && v->kind == Kind::String ? v->string : std::string();
}

double JsonValue::value(std::string_view name, double otherwise) const {
  const JsonValue* v = find(name);
  return v && v->kind == Kind::Number ? v->number : otherwise;
}

bool JsonValue::flag(std::string_view name, bool otherwise) const {
  const JsonValue* v = find(name);
  return v && v->kind == Kind::Bool ? v->boolean : otherwise;
}

std::optional<JsonValue> parseJson(std::string_view text, std::string* error) {
  Reader reader(text);
  JsonValue v;
  if (reader.document(v)) return v;
  if (error) *error = reader.error();
  return std::nullopt;
}

}  // namespace lhw
