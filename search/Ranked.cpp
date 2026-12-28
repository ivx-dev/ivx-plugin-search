// SPDX-License-Identifier: AGPL-3.0-only
#include "Ranked.h"

#include <algorithm>
#include <map>

namespace ivx::search {
namespace {

constexpr size_t GroupMore = 8, GroupDistance = 20;

std::string key(const std::string& url) {
    const auto at = url.find("://");
    return at == url.npos ? url : url.substr(at + 3);
}

void add(Result& have, const std::string& engine, int place, const Result& r) {
    have.positions.push_back(place);
    if (std::find(have.engines.begin(), have.engines.end(), engine) == have.engines.end()) have.engines.push_back(engine);
    if (r.content.size() > have.content.size()) have.content = r.content;
    if (r.title.size() > have.title.size()) have.title = r.title;
    if (have.thumbnail.empty()) have.thumbnail = r.thumbnail;
    if (r.url.starts_with("https://") && have.url.starts_with("http://")) have.url = r.url;
}

// A result goes behind the others of its kind, if they are not far, and not too many.
std::vector<Result> grouped(std::vector<Result> in) {
    struct At { size_t index, left; };
    std::vector<Result> out;
    std::map<bool, At> groups;  // with a picture or without
    for (auto& r : in) {
        const bool kind = !r.thumbnail.empty();
        const auto g = groups.find(kind);
        if (g == groups.end() || !g->second.left || out.size() - g->second.index >= GroupDistance) {
            out.push_back(std::move(r));
            groups[kind] = {out.size(), GroupMore};
            continue;
        }
        const size_t index = g->second.index;
        out.insert(out.begin() + long(index), std::move(r));
        for (auto& [_, other] : groups)
            if (other.index >= index) ++other.index;
        --g->second.left;
    }
    return out;
}

}  // namespace

std::vector<Result> ranked(const std::vector<std::pair<std::string, std::vector<Result>>>& found) {
    std::vector<Result> all;
    std::map<std::string, size_t> by;
    for (const auto& [engine, results] : found) {
        int place = 0;
        for (const auto& r : results) {
            ++place;
            if (r.url.empty()) continue;
            const auto [at, fresh] = by.emplace(key(r.url), all.size());
            if (fresh) {
                all.push_back(r);
                all.back().engines = {engine};
                all.back().positions = {place};
            } else {
                add(all[at->second], engine, place, r);
            }
        }
    }
    for (auto& r : all) {
        r.score = 0;
        for (const int p : r.positions) r.score += 1.0 / p;
        r.score *= double(r.positions.size());
    }
    std::stable_sort(all.begin(), all.end(), [](const Result& a, const Result& b) { return a.score > b.score; });
    return grouped(std::move(all));
}

std::string site(const std::string& url) {
    std::string host = key(url);
    host = host.substr(0, host.find_first_of("/?#"));
    if (const auto at = host.rfind('@'); at != host.npos) host.erase(0, at + 1);
    return host.starts_with("www.") ? host.substr(4) : host;
}

}  // namespace ivx::search
