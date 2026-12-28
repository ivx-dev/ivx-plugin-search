// SPDX-License-Identifier: AGPL-3.0-only
// Her web search: a question goes out, and what came of it waits to be fetched. After nina-live's websearch and
// nina-search-plugin's plugin.go (NOTICE). No Theia, and no network of its own: `Send` has it.
#pragma once

#include "Cse.h"
#include "Get.h"
#include "Words.h"

#include <cstdint>
#include <functional>
#include <list>
#include <string>
#include <vector>

namespace ivx::search {

enum class Phase { Asking, Found, Failed };
enum class Reached { NotAsked, Well, Unreachable, Refused };

struct Outcome {
    Phase phase = Phase::Asking;
    std::string text = {};  // what her model is given
};

// How many searches a day has had, "2026-12-29", by the car's clock.
struct Day {
    std::string date;
    int count = 0;
};

class Search {
public:
    static constexpr int Daily = 150;               // Nina Live's
    static constexpr int64_t Within = 20'000;       // ms: longer is no answer
    static constexpr size_t MaxAnswer = 512 << 10;  // bytes: a longer one is none
    static constexpr int64_t TokenFor = 3'600'000;  // ms
    static constexpr int64_t Kept = 120'000;        // ms: an answer that nobody fetched
    static constexpr size_t Most = 4;               // questions at a time; the oldest goes

    struct Hooks {
        std::function<int64_t()> ms;                                              // goes on, whatever the car's clock does
        std::function<std::string()> today;                                       // "2026-12-29"
        std::function<void(uint64_t question, std::string url, net::Headers)> send;
        std::function<void(const std::string&)> problem = [](const std::string&) {};  // for the log: never what was asked
        std::function<void(const Day&)> counted = [](const Day&) {};              // to be kept
        std::function<void()> changed = [] {};                                    // `reached`
    };
    Search(Hooks hooks, Day day, std::string from = "https://" + Host);

    void choose(Options o);  // for what is asked from now on

    // At once. The first time the question goes out, and it is Asking; asked the same again (Nina's core does it), what
    // came. What was fetched is gone here: asked once more, it goes out anew.
    Outcome ask(const std::string& query);

    void got(uint64_t question, const net::Answer& a);  // what came of a `send`

    Reached reached() const { return reached_; }
    const Day& day() const { return day_; }

private:
    struct Question {
        uint64_t id;
        std::string query;
        Options options;
        int64_t asked;
        bool script = false;  // the token is what it waits for
        Outcome outcome = {};
    };
    void next(Question& q);
    void failed(Question& q, const std::string& why, Reached reached);
    void reach(Reached r);
    void newDay();

    const Hooks hooks_;
    const std::string from_;
    Options options_;
    Day day_;
    std::list<Question> questions_;
    uint64_t last_ = 0;
    std::optional<Token> token_;
    std::string tokenOf_;  // the box's id
    int64_t until_ = 0;
    Reached reached_ = Reached::NotAsked;
};

}  // namespace ivx::search
