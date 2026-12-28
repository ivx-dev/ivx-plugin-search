// SPDX-License-Identifier: AGPL-3.0-only
// What is sent to Google's box and what is read of it. The cases are nina-search-plugin's (engines_test.go), all invented.
#include "Cse.h"

#include <cstdio>

using namespace ivx::search;
namespace {
int failed = 0;
#define CHECK(x) ((x) ? void() : (void)(++failed, std::printf("%s:%d: %s\n", __FILE__, __LINE__, #x)))

void sent() {
    CHECK(escaped("ă b&c/~") == "%C4%83+b%26c%2F~");
    CHECK(scriptUrl("https://cse.google.com", {}) == "https://cse.google.com/cse/cse.js?cx=partner-pub-8993703457585266%3A4862972284");
    const auto t = token("x({\n  \"cse_token\": \"TOKEN-ONE\",\n  \"cselibVersion\": \"lib0123\",\n  \"exp\": [\"cc\", \"apo\"]\n});");
    CHECK(t && t->token == "TOKEN-ONE" && t->library == "lib0123" && t->experiments == "cc,apo");
    CHECK(!token("a page that is no script"));
    Options o;
    o.cx = "partner-pub-0000000000000000:test";
    CHECK(t && searchUrl("https://cse.google.com", o, *t, "heat pump & you") ==
                   "https://cse.google.com/cse/element/v1?rsz=filtered_cse&num=20&hl=en&cselibv=lib0123&cx=partner-pub-0000000000000000%3Atest"
                   "&q=heat+pump+%26+you&safe=off&cse_tok=TOKEN-ONE&callback=_&rurl=&searchtype=&exp=cc%2Capo");
    o.lang = "de";
    o.safe = true;
    CHECK(t && searchUrl("", o, *t, "x").find("&hl=de&") != std::string::npos && searchUrl("", o, *t, "x").find("&safe=medium&") != std::string::npos);
}

void read() {
    const auto s = said(R"(/*O_o*/
_({"cursor": {}, "results": [
  {"unescapedUrl": "https://wiki.example.org/Heat_pump", "titleNoFormatting": " Heat pump - Example Wiki ",
   "contentNoFormatting": "A heat pump moves heat\nfrom a\u00a0cold place to a warm one.",
   "richSnippet": {"cseThumbnail": {"src": "https://img.example.org/t.jpg"}}},
  {"titleNoFormatting": "no address: left out"}, 7,
  {"unescapedUrl": "https://energy.example.gov/heat-pumps?x=1&y=2", "titleNoFormatting": "Heat pumps & you", "contentNoFormatting": null}
]});)");
    CHECK(s.problem.empty() && s.results.size() == 2);
    if (s.results.size() != 2) return;
    CHECK(s.results[0].url == "https://wiki.example.org/Heat_pump" && s.results[0].title == "Heat pump - Example Wiki");
    CHECK(s.results[0].content == "A heat pump moves heat from a cold place to a warm one." && s.results[0].thumbnail == "https://img.example.org/t.jpg");
    CHECK(s.results[1].url == "https://energy.example.gov/heat-pumps?x=1&y=2" && s.results[1].content == "null" && s.results[1].thumbnail.empty());

    const auto no = said(R"(_({"error": {"code": 429, "message": "Too many requests for my question"}});)");
    CHECK(no.results.empty() && no.problem == "its error 429");  // the message could have the question in it
    for (const char* bad : {"", "sign in", "}{", "_({\"results\": [)", "_([1])"}) CHECK(!said(bad).problem.empty());
    CHECK(said("_({})").problem.empty() && said("_({\"results\": 3})").results.empty());
}
}  // namespace

int main() {
    sent();
    read();
    return failed ? 1 : 0;
}
