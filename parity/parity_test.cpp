// SPDX-License-Identifier: AGPL-3.0-only
// This port over the cases Nina Live's search was run over (run.sh): what her model is given, and what Google is asked,
// byte for byte: parity_test cases.json expected.json [differences.json]
// differences.json has the cases where the two differ, why, and what is given here: one that no longer differs fails too.
#include "Search.h"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <deque>
#include <fstream>

using namespace ivx::search;
using Json = nlohmann::json;
namespace {
int failed = 0;
#define CHECK(x) ((x) ? void() : (void)(++failed, std::printf("%s:%d: %s\n", __FILE__, __LINE__, #x)))

std::string decoded(const std::string& in) {  // base64
    static const std::string letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    unsigned bits = 0;
    int have = 0;
    for (const char c : in) {
        const auto at = letters.find(c);
        if (at == letters.npos) break;
        bits = bits << 6 | unsigned(at);
        if ((have += 6) >= 8) out += char(bits >> (have -= 8) & 0xFF);
    }
    return out;
}

ivx::net::Answer answer(const Json& j) {
    ivx::net::Answer a;
    a.what = j.value("down", false) ? ivx::net::Answer::NoAnswer : ivx::net::Answer::Answered;
    a.status = j.value("status", 200);
    a.body = j.contains("body64") ? decoded(j["body64"]) : j.value("body", "");
    if (const auto at = a.body.find("%FILL%"); at != a.body.npos) a.body.replace(at, 6, std::string(j.at("fill").get<size_t>(), 'y'));
    return a;
}

Json said(const Outcome& o, Json asked) {
    CHECK(o.phase != Phase::Asking && !o.text.empty() && o.text.size() <= Longest);
    Json out = {{"status", o.phase == Phase::Found ? "done" : "error"}, {"text", o.text}};
    if (!asked.empty()) out["asked"] = std::move(asked);
    return out;
}

Json run(const Json& c) {
    Json steps = Json::array();
    if (c.contains("lists")) {
        std::vector<std::pair<std::string, std::vector<Result>>> found;
        for (const auto& [name, list] : c["lists"].items()) {
            auto& rs = found.emplace_back(name, std::vector<Result>()).second;
            for (const auto& r : list) rs.push_back({r.value("url", ""), r.value("title", ""), r.value("content", ""), r.value("thumbnail", "")});
        }
        steps.push_back(said({Phase::Found, words(c.at("query"), ranked(found))}, Json::array()));
        return steps;
    }
    int64_t at = 0;
    std::deque<std::pair<uint64_t, std::string>> out;
    Search::Hooks hooks;
    hooks.ms = [&] { return 1000 + at * 1000; };
    hooks.today = [&] { return "day " + std::to_string(at / 86400); };
    hooks.send = [&](uint64_t id, std::string url, ivx::net::Headers) { out.emplace_back(id, std::move(url)); };
    Search search(hooks, {"day 0", c.contains("left") ? Search::Daily - c["left"].get<int>() : 0});
    search.choose({c.value("lang", ""), c.value("cx", ""), c.value("safe", false)});
    Json script, results;
    for (const auto& s : c.at("steps")) {
        at = s.value("at", 0);
        if (s.contains("script")) script = s["script"];
        if (s.contains("answer")) results = s["answer"];
        const std::string query = s.at("query");
        Json asked = Json::array();
        auto o = search.ask(query);
        while (!out.empty()) {
            const auto [id, url] = std::move(out.front());
            out.pop_front();
            asked.push_back(url);
            search.got(id, answer(url.find("/cse/cse.js?") != url.npos ? script : results));
        }
        if (o.phase == Phase::Asking) o = search.ask(query);
        CHECK(out.empty());
        steps.push_back(said(o, std::move(asked)));
    }
    return steps;
}

Json read(const char* file) {
    std::ifstream in(file);
    return Json::parse(in);
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const Json cases = read(argv[1]), live = read(argv[2]), known = argc > 3 ? read(argv[3]) : Json::object();
    CHECK(cases.size() == live.size() && !cases.empty());
    size_t same = 0, other = 0;
    for (size_t i = 0; i < cases.size() && i < live.size(); ++i) {
        const std::string name = cases[i].at("name");
        CHECK(live[i].at("name").get<std::string>() == name);
        const Json here = run(cases[i]);
        if (const auto k = known.find(name); k != known.end()) {
            ++other;
            CHECK(!k->at("why").get<std::string>().empty() && here != live[i].at("steps"));
            if (here == k->at("steps")) continue;
        } else if (here == live[i].at("steps")) {
            ++same;
            continue;
        }
        ++failed;
        std::printf("%s\n  here %s\n  Live %s\n", name.c_str(), here.dump().c_str(), live[i].at("steps").dump().c_str());
    }
    CHECK(other == known.size());
    std::printf("%zu cases the same, %zu known to differ\n", same, other);
    return failed ? 1 : 0;
}
