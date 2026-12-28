#include "Json.h"
#include "TestSupport.h"

using namespace lhw;

TEST(json_reads_what_it_should) {
  const auto v = parseJson(R"( {"a": [1, -2.5, 3e2, 0.125], "b": {"c": "x", "d": true, "e": null}, "": {}} )");
  CHECK(v);
  const JsonValue* a = v->find("a");
  CHECK(a && a->kind == JsonValue::Kind::Array && a->items.size() == 4);
  CHECK_NEAR(a->items[1].number, -2.5, 0);
  CHECK_NEAR(a->items[2].number, 300, 0);
  const JsonValue* b = v->find("b");
  CHECK(b);
  CHECK_EQ(b->text("c"), "x");
  CHECK(b->flag("d"));
  CHECK(b->find("e") && b->find("e")->kind == JsonValue::Kind::Null);
  CHECK(v->find("") && v->find("")->members.empty());
  // What is not there, or is something else, gives what was asked for instead.
  CHECK(!v->find("z") && !a->find("a"));
  CHECK_EQ(b->text("d"), "");
  CHECK_NEAR(b->value("c", 7), 7, 0);
  CHECK(b->flag("c", true));
}

TEST(json_reads_strings) {
  const auto v = parseJson(R"(["\"\\\/\b\f\n\r\t", "\u00e8\u20AC", "\ud83d\ude00", "è"])");
  CHECK(v && v->items.size() == 4);
  CHECK_EQ(v->items[0].string, "\"\\/\b\f\n\r\t");
  CHECK_EQ(v->items[1].string, "\xC3\xA8\xE2\x82\xAC");
  CHECK_EQ(v->items[2].string, "\xF0\x9F\x98\x80");
  CHECK_EQ(v->items[3].string, "è");
}

TEST(json_refuses_the_rest) {
  for (const char* bad : {"",
                          " ",
                          "{",
                          "}",
                          "[",
                          "[1",
                          "[1,]",
                          "[,1]",
                          "{\"a\"}",
                          "{\"a\":}",
                          "{\"a\":1,}",
                          "{a:1}",
                          "{\"a\":1 \"b\":2}",
                          "{\"a\":1,\"a\":2}",
                          "01",
                          "-",
                          "+1",
                          ".5",
                          "5.",
                          "1e",
                          "1e+",
                          "0x10",
                          "inf",
                          "nan",
                          "NaN",
                          "1e999",
                          "tru",
                          "True",
                          "nul",
                          "\"",
                          "\"\\",
                          "\"\\x\"",
                          "\"\\u12\"",
                          "\"\\u12g4\"",
                          "\"\\ud83d\"",
                          "\"\\ud83dx\"",
                          "\"\\ud83d\\u0041\"",
                          "\"\\ude00\"",
                          "\"a\nb\"",
                          "1 2",
                          "[] []",
                          "'a'",
                          "[1]x"}) {
    std::string error;
    if (parseJson(bad, &error)) std::cerr << "taken: " << bad << "\n";
    CHECK(!parseJson(bad, &error));
    CHECK(!error.empty());
  }
  CHECK(!parseJson(std::string("[\"a\0b\"]", 7)));
  // Not without end.
  CHECK(parseJson(std::string(10, '[') + std::string(10, ']')));
  CHECK(!parseJson(std::string(100000, '[')));
  CHECK(!parseJson(std::string(40, '[') + std::string(40, ']')));
}
