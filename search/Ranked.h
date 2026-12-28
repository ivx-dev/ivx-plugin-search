// SPDX-License-Identifier: AGPL-3.0-only
// The pages that were found, each once, in the order a person would see them. After nina-search-plugin's search/search.go, which
// follows SearXNG's searx/results.py (NOTICE).
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace ivx::search {

struct Result {
    std::string url, title, content;
    std::string thumbnail = {};             // a picture of the page; empty: none. Only whether there is one counts
    std::vector<std::string> engines = {};  // who found it
    std::vector<int> positions = {};        // its places in their lists, from 1
    double score = 0;
};

// Each service by its name, with what it found in its own order. One page is one result: its address without its scheme;
// the longer text and title, and https before http. Its score is the sum of 1/place, times the number of places. Then the
// results with a picture are kept together, and those without: up to 8 more within 20 places.
std::vector<Result> ranked(const std::vector<std::pair<std::string, std::vector<Result>>>& found);

std::string site(const std::string& url);  // its host, without "www."

}  // namespace ivx::search
