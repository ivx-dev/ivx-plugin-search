// SPDX-License-Identifier: AGPL-3.0-only
#include "Search.h"

#include <algorithm>
#include <utility>

namespace ivx::search {
namespace {

const std::string Engine = "google cse";

// The same question, though she writes it a little differently the second time: small letters, single spaces, no last "?".
std::string same(const std::string& query) {
    std::string out;
    for (const char c : query) {
        if (static_cast<unsigned char>(c) <= ' ') {
            if (!out.empty() && out.back() != ' ') out += ' ';
        } else {
            out += c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
        }
    }
    while (!out.empty() && std::string(" .?!").find(out.back()) != std::string::npos) out.pop_back();
    return out;
}

std::string trimmed(const std::string& s) {
    const auto from = s.find_first_not_of(" \t\r\n");
    return from == s.npos ? std::string() : s.substr(from, s.find_last_not_of(" \t\r\n") - from + 1);
}

Reached reachedOf(const net::Answer& a) {
    if (a.what != net::Answer::Answered || a.status >= 500 || a.status == 408) return Reached::Unreachable;
    return Reached::Refused;
}

std::string why(const net::Answer& a) { return a.what == net::Answer::Answered ? "HTTP " + std::to_string(a.status) : a.problem; }

}  // namespace

Search::Search(Hooks hooks, Day day, std::string from) : hooks_(std::move(hooks)), from_(std::move(from)), day_(std::move(day)) {}

void Search::choose(Options o) { options_ = std::move(o); }

void Search::reach(Reached r) {
    if (std::exchange(reached_, r) != r) hooks_.changed();
}

void Search::newDay() {
    if (const auto today = hooks_.today(); today != day_.date) day_ = {today, 0};
}

void Search::failed(Question& q, const std::string& problem, Reached r) {
    q.outcome = {Phase::Failed};
    hooks_.problem(Engine + ": " + problem);
    reach(r);
}

Outcome Search::ask(const std::string& query) {
    const auto text = trimmed(query);
    const auto key = same(text);
    if (key.empty()) return {Phase::Failed};
    const int64_t now = hooks_.ms();
    const auto at = std::find_if(questions_.begin(), questions_.end(), [&](const Question& q) { return q.key == key; });
    if (at != questions_.end()) {
        if (at->outcome.phase == Phase::Asking && now - at->asked >= Within) failed(*at, "no answer in time", Reached::Unreachable);
        if (at->outcome.phase == Phase::Asking) return {};
        const bool old = now - at->asked > Kept;
        Outcome out = std::move(at->outcome);
        questions_.erase(at);
        if (!old) return out;
    }
    questions_.remove_if([&](const Question& q) { return now - q.asked > Kept; });
    newDay();
    if (day_.count >= Daily) {
        hooks_.problem("today's web searches are used up (" + std::to_string(Daily) + "): tomorrow again");
        return {Phase::Failed};
    }
    if (questions_.size() >= Most) questions_.pop_front();
    questions_.push_back({++last_, key, text, options_, now});
    next(questions_.back());
    return {};
}

void Search::next(Question& q) {
    const std::string box = q.options.cx.empty() ? DefaultCx : q.options.cx;
    q.script = !token_ || tokenOf_ != box || hooks_.ms() >= until_;
    if (q.script)
        hooks_.send(q.id, scriptUrl(from_, q.options), {});
    else
        hooks_.send(q.id, searchUrl(from_, q.options, *token_, q.query), {{"Accept", "*/*"}, {"Referer", "https://" + Host + "/"}});
}

void Search::got(uint64_t question, const net::Answer& a) {
    const auto at = std::find_if(questions_.begin(), questions_.end(), [&](const Question& q) { return q.id == question; });
    if (at == questions_.end() || at->outcome.phase != Phase::Asking) return;
    Question& q = *at;
    if (hooks_.ms() - q.asked >= Within) return failed(q, "no answer in time", Reached::Unreachable);
    const bool well = a.what == net::Answer::Answered && a.status == 200;
    if (q.script) {
        if (!well) return failed(q, "its script: " + why(a), reachedOf(a));
        token_ = token(a.body);
        if (!token_) return failed(q, "its script has no token", Reached::Refused);
        tokenOf_ = q.options.cx.empty() ? DefaultCx : q.options.cx;
        until_ = hooks_.ms() + TokenFor;
        return next(q);
    }
    if (!well) {
        token_.reset();  // a new one next time
        return failed(q, why(a), reachedOf(a));
    }
    auto s = said(a.body);
    if (!s.problem.empty()) {
        token_.reset();
        return failed(q, s.problem, Reached::Refused);
    }
    auto found = ranked({{Engine, std::move(s.results)}});
    if (found.empty()) return failed(q, "no results", Reached::Well);
    if (found.size() > Top) found.resize(Top);
    q.outcome = {Phase::Found, std::move(found)};
    newDay();
    ++day_.count;
    hooks_.counted(day_);
    reach(Reached::Well);
}

}  // namespace ivx::search
