#include "TestFramework.hpp"
#include "../common/Json.hpp"

TEST(json_round_trips) {
    json::Value root = json::Value::Object();
    root.set("name", std::string("Pla\"yer\n"));
    root.set("x", 12.5f);
    std::string text = root.dump();
    json::Value back; std::string err;
    CHECK(json::Parse(text, back, err));
    CHECK(back.find("name")->asString() == "Pla\"yer\n");
    CHECK_NEAR(back.find("x")->asFloat(), 12.5, 1e-6);
}
TEST(json_reports_parse_errors) {
    json::Value v; std::string err;
    CHECK(!json::Parse("{\"a\": [1,2,}", v, err));
    CHECK(!err.empty());
}
TEST(json_decodes_unicode_escapes) {
    json::Value v; std::string err;
    CHECK(json::Parse("\"\\u00e9\\ud83d\\ude00\"", v, err));
    CHECK(v.asString() == "\xc3\xa9\xf0\x9f\x98\x80");
}
TEST(json_keyat_matches_insertion_order) {
    json::Value o = json::Value::Object();
    o.set("b", 1); o.set("a", 2);
    CHECK(o.keyAt(0) == "b"); CHECK(o.keyAt(1) == "a");
}
