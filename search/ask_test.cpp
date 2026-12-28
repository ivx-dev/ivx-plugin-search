// SPDX-License-Identifier: AGPL-3.0-only
// A question, from her asking to its answer, with the real reader and a stand-in of the box: ask_test plugin.yaml
#include "Box.h"
#include "Search.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <fstream>

using namespace ivx::search;
namespace net = ivx::net;
namespace {
int failures = 0;
#define CHECK(x) ((x) ? void() : (void)(++failures, std::printf("%s:%d: %s\n", __FILE__, __LINE__, #x)))

// As the node has it: what was read comes back on the one thread that asks.
struct One {
    int64_t now = 1000;
    std::string today = "2026-12-29";
    std::vector<std::string> problems;
    Day kept;
    int changes = 0;
    std::mutex mutex;
    std::condition_variable wake;
    std::deque<std::pair<uint64_t, net::Answer>> came;
    Search search;
    net::Get get;

    explicit One(Box& box, Day day = {})
        : search({[this] { return now; }, [this] { return today; },
                  [this](uint64_t id, std::string url, net::Headers headers) {
                      get.ask(std::move(url), std::move(headers), [this, id](net::Answer a) {
                          const std::lock_guard lock(mutex);
                          came.emplace_back(id, std::move(a));
                          wake.notify_all();
                      });
                  },
                  [this](const std::string& p) { problems.push_back(p); }, [this](const Day& d) { kept = d; }, [this] { ++changes; }},
                 std::move(day), box.url()),
          get(UserAgent, {box.host()}, "http") {}

    void one() {  // the next that comes, given to the search
        std::unique_lock lock(mutex);
        if (!wake.wait_until(lock, std::chrono::system_clock::now() + std::chrono::seconds(30), [this] { return !came.empty(); })) {
            CHECK(!"nothing came");
            return;
        }
        auto [id, a] = std::move(came.front());
        came.pop_front();
        lock.unlock();
        search.got(id, a);
    }
    Outcome whole(const std::string& query, int reads) {
        CHECK(search.ask(query).phase == Phase::Asking);
        while (reads--) one();
        return search.ask(query);
    }
};

bool has(const std::string& s, const std::string& what) { return s.find(what) != s.npos; }

void well() {
    Box box;
    One one(box);
    CHECK(one.search.reached() == Reached::NotAsked);
    CHECK(one.search.ask("Heat pump, & you?").phase == Phase::Asking);
    CHECK(one.search.ask("Heat pump, & you?").phase == Phase::Asking);  // the same question: not sent twice
    one.one();
    one.one();
    const auto found = one.search.ask("Heat pump, & you?");
    CHECK(found.phase == Phase::Found && box.scripts() == 1 && box.searches() == 1);
    CHECK(found.text ==
          "Web results for \"Heat pump, & you?\" (answer from them, say the source in a few words, never its page's address; they may be partial):\n"
          "1. Heat pump - Example Wiki: A heat pump moves heat from a cold place to a warm one. (wiki.example) page: https://www.wiki.example/Heat_pump\n"
          "2. Heat pumps & you: How they work. (energy.example) page: https://energy.example/pumps?x=1&y=2");
    CHECK(one.search.reached() == Reached::Well && one.changes == 1 && one.kept.count == 1 && one.kept.date == "2026-12-29");
    const auto sent = box.asked().at(1);
    CHECK(has(sent, "q=Heat+pump%2C+%26+you%3F&") && has(sent, "cse_tok=TOKEN-ONE") && has(sent, "\r\nReferer: https://cse.google.com/\r\n"));
    CHECK(has(sent, "\r\nUser-Agent: Nina/") && !has(sent, "Mozilla") && !has(sent, "Cookie"));
    // Fetched, it is gone: asked again it goes out anew, with the token it has. After an hour, a new one.
    CHECK(one.whole("Heat pump, & you?", 1).phase == Phase::Found && box.scripts() == 1 && box.searches() == 2);
    one.now += Search::TokenFor;
    CHECK(one.whole("another", 2).phase == Phase::Found && box.scripts() == 2 && one.kept.count == 3);
    // Another box has a token of its own.
    one.search.choose({.lang = "de", .cx = "other", .safe = true});
    CHECK(one.whole("a third", 2).phase == Phase::Found && box.scripts() == 3);
    CHECK(has(box.asked().back(), "&cx=other&") && has(box.asked().back(), "&hl=de&") && has(box.asked().back(), "&safe=medium&"));
    CHECK(one.problems.empty());
}

void notWell() {
    {
        Box box;
        box.status = "503 Busy";
        One one(box);
        CHECK(one.whole("x", 2).phase == Phase::Failed && one.search.reached() == Reached::Unreachable);
        CHECK(one.problems == std::vector<std::string>{"google cse: HTTP 503"} && one.kept.count == 0);
        box.status = "200 OK";
        CHECK(one.whole("x", 2).phase == Phase::Found && box.scripts() == 2);  // with a new token
    }
    {
        Box box;
        box.scriptStatus = "403 Forbidden";
        One one(box);
        CHECK(one.whole("x", 1).phase == Phase::Failed && one.search.reached() == Reached::Refused && box.searches() == 0);
    }
    {
        Box box;
        box.answer = R"(_({"error": {"code": 429, "message": "Too many requests"}});)";
        One one(box);
        CHECK(one.whole("a street of mine", 2).phase == Phase::Failed && one.search.reached() == Reached::Refused);
        for (const auto& p : one.problems) CHECK(!has(p, "street"));
    }
    {
        Box box;
        box.answer = "_({\"results\": []});";
        One one(box);
        CHECK(one.whole("x", 2).phase == Phase::Failed && one.search.reached() == Reached::Well && one.kept.count == 0);
    }
    {   // It sends us elsewhere: nobody there is asked.
        Box box, elsewhere;
        box.status = "302 Found";
        box.more = "Location: " + elsewhere.url() + "/cse/element/v1?x\r\n";
        One one(box);
        CHECK(one.whole("x", 2).phase == Phase::Failed && elsewhere.asked().empty());
    }
}

void inTime() {
    Box box;
    One one(box);
    CHECK(one.search.ask("x").phase == Phase::Asking);
    one.now += Search::Within;
    CHECK(one.search.ask("x").phase == Phase::Failed && one.search.reached() == Reached::Unreachable);
    one.one();  // too late: of nobody's question
    CHECK(box.searches() == 0);
    // An answer that nobody fetched is not given out later.
    CHECK(one.search.ask("y").phase == Phase::Asking);
    one.one();
    one.one();
    one.now += Search::Kept + 1;
    CHECK(one.search.ask("y").phase == Phase::Asking);
    one.one();
    CHECK(one.search.ask("  \n ").text == "a question is needed");
}

void aDay() {
    Box box;
    One one(box, {"2026-12-29", Search::Daily - 1});
    CHECK(one.whole("x", 2).phase == Phase::Found && one.kept.count == Search::Daily);
    CHECK(one.search.ask("x").phase == Phase::Failed && box.searches() == 1);
    CHECK(one.problems.size() == 1 && has(one.problems[0], "used up"));
    one.today = "2026-12-30";
    CHECK(one.whole("x", 1).phase == Phase::Found && one.kept.date == "2026-12-30" && one.kept.count == 1);
}

// The host in plugin.yaml is the one we ask, and no other.
void named(const char* yaml) {
    std::ifstream in(yaml);
    std::string line, found;
    while (std::getline(in, line))
        if (line.rfind("hosts:", 0) == 0) found = line.substr(0, line.find(']') + 1);
    CHECK(found == "hosts: [" + Host + "]");
}
}  // namespace

int main(int argc, char** argv) {
    well();
    notWell();
    inTime();
    aDay();
    if (argc == 2) named(argv[1]);
    else CHECK(!"plugin.yaml");
    return failures ? 1 : 0;
}
