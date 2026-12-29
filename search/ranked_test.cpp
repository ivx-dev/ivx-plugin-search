// SPDX-License-Identifier: AGPL-3.0-only
// One result for a page, and their order. The cases are nina-search-plugin's (search_test.go), worked by hand and invented.
#include "Ranked.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>

#include <nlohmann/json.hpp>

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
// SearXNG's own answers (testdata/searxng-order.json, nina-search-plugin's, their questions, sites and titles invented here; each result with the
// services that found it and its places in their lists). The same lists given to ranked() come out in SearXNG's order.
void asSearXNG(const char* file) {
    std::ifstream in(file);
    const auto cases = nlohmann::json::parse(in, nullptr, false);
    CHECK(cases.is_array() && cases.size() == 7);
    if (!cases.is_array()) return;
    for (const auto& c : cases) {
        std::map<std::string, std::vector<std::pair<int, Result>>> per;  // each service's own list, as it answered
        for (const auto& r : c["results"]) {
            Result one{r["url"], r["title"], ""};
            if (r["thumbnail"].get<bool>()) one.thumbnail = "x";
            for (size_t i = 0; i < r["engines"].size(); ++i) per[r["engines"][i]].push_back({r["positions"][i].get<int>(), one});
        }
        std::vector<std::pair<std::string, std::vector<Result>>> found;
        for (auto& [engine, placed] : per) {
            std::sort(placed.begin(), placed.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
            std::vector<Result> list;
            for (const auto& [_, r] : placed) list.push_back(r);
            found.push_back({engine, list});
        }
        std::string want, have;
        for (const auto& r : c["results"]) want += r["url"].get<std::string>() + "\n";
        for (const auto& r : ranked(found)) have += r.url + "\n";
        if (have != want) std::printf("%s: the order\n got  %s\n want %s\n", c["query"].get<std::string>().c_str(), have.c_str(), want.c_str());
        CHECK(have == want);
    }
}
}  // namespace

int main(int argc, char** argv) {
    CHECK(argc == 2);
    if (argc != 2) return 1;
    merged();
    together();
    asSearXNG(argv[1]);
    return failed ? 1 : 0;
}
