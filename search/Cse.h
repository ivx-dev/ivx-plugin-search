// SPDX-License-Identifier: AGPL-3.0-only
// Google's Programmable Search, asked as its search box on a web page asks it: no key, the box's own token, read from its
// script and kept for an hour. After nina-search-plugin's search/cse.go (NOTICE).
#pragma once

#include "Ranked.h"

#include <optional>
#include <string>
#include <vector>

namespace ivx::search {

inline const std::string Host = "cse.google.com";  // plugin.yaml's `hosts:`
inline const std::string DefaultCx = "partner-pub-8993703457585266:4862972284";  // a public site's search box, Nina Live's default
inline const std::string UserAgent = "Nina/0.1.0 (+https://github.com/nina-ai-dev)";  // who asks, said plainly: never a browser's name

struct Options {
    std::string lang = "en", cx;  // empty: en, DefaultCx
    bool safe = false;
};

struct Token {
    std::string token, library, experiments;
};

std::string escaped(const std::string& s);  // a form value, a space as +

// `from` is "https://cse.google.com", and a test's own server in its place.
std::string scriptUrl(const std::string& from, const Options& o);
std::optional<Token> token(const std::string& script);
std::string searchUrl(const std::string& from, const Options& o, const Token& t, const std::string& query);

struct Said {
    std::vector<Result> results;  // in Google's order
    std::string problem = {};     // what it says went wrong; empty: nothing
    bool refused = false;         // it says so itself: the token is no good any more
};
Said said(const std::string& body);

}  // namespace ivx::search
