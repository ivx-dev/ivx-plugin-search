// SPDX-License-Identifier: AGPL-3.0-only
// One result for a page, and their order. The cases are nina-search-plugin's (search_test.go), worked by hand and invented.
#include "Ranked.h"

#include <cmath>
#include <cstdio>

using namespace ivx::search;
namespace {
int failed = 0;
#define CHECK(x) ((x) ? void() : (void)(++failed, std::printf("%s:%d: %s\n", __FILE__, __LINE__, #x)))

std::string titles(const std::vector<Result>& rs) {
    std::string out;
    for (const auto& r : rs) out += (out.empty() ? "" : "|") + r.title;
    return out;
}

void merged() {
    const std::vector<Result> a{{"http://example.org/one", "One", "short"},
                                {"https://example.org/two", "Two", ""},
                                {"https://example.org/three", "Three", "", "p"},
                                {"https://www.example.org/three/", "Another three", ""}};
    const std::vector<Result> b{{"https://example.org/three", "Three, in full", "three's longer text"},
                                {"https://example.org/one", "One", "a longer description"},
                                {"https://example.org/four", "Four", "", "p"}};
    const auto got = ranked({{"a", a}, {"b", b}});
    // By score: one (1/1 + 1/2) * 2 = 3; three (1/3 + 1/1) * 2 = 2.67; two 1/2; four 1/3; another three 1/4.
    CHECK(titles(got) == "One|Two|Another three|Three, in full|Four");
    const auto& one = got.at(0);
    CHECK(one.url == "https://example.org/one" && one.content == "a longer description" && one.score == 3);
    CHECK(one.engines == std::vector<std::string>({"a", "b"}) && one.positions == std::vector<int>({1, 2}));
}

void together() {
    const std::vector<Result> in{{"p1", "p1", "", "x"}, {"a", "a", ""}, {"b", "b", ""}, {"p2", "p2", "", "x"}, {"p3", "p3", "", "x"}, {"c", "c", ""}};
    CHECK(titles(ranked({{"e", in}})) == "p1|p2|p3|a|b|c");
    // Eight more of a kind, and the next begins anew where it is.
    std::vector<Result> many{{"p0", "p0", "", "x"}, {"a", "a", ""}};
    for (int i = 1; i <= 9; ++i) many.push_back({"p" + std::to_string(i), "p" + std::to_string(i), "", "x"});
    CHECK(titles(ranked({{"e", many}})) == "p0|p1|p2|p3|p4|p5|p6|p7|p8|a|p9");
}

void sites() {
    CHECK(site("https://www.wiki.example/Heat_pump") == "wiki.example" && site("http://a.example?x=1") == "a.example");
    CHECK(site("https://me@b.example:8443/#x") == "b.example:8443" && site("") == "");
}
}  // namespace

int main() {
    merged();
    together();
    sites();
    return failed ? 1 : 0;
}
