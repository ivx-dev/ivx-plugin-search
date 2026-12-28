// SPDX-License-Identifier: AGPL-3.0-only
// What her model is given of a search: Nina Live's words, byte for byte (nina-live's websearch/websearch.go, NOTICE;
// //parity compares them). Below it the few things of Go's library that those words come from.
#pragma once

#include "Ranked.h"

#include <string>
#include <string_view>
#include <vector>

namespace ivx::search {

inline const std::string NotDone = "I couldn't complete the web search.";
inline const std::string NoQuestion = "a question is needed";

constexpr size_t Shown = 5;       // results
constexpr size_t Longest = 8000;  // bytes: the model's text (package.art). Live has no such end; a line that does not fit is left out

// Empty: not one line fits.
std::string words(const std::string& query, const std::vector<Result>& results);

std::string site(const std::string& url);        // its host, without "www."; an address that is none: as it is
std::string quoted(const std::string& s);        // Go's %q
std::string valid(std::string_view s);           // each byte that is no UTF-8 as U+FFFD
std::string trimmed(const std::string& s);       // no white space around, Unicode's
std::string singleSpaced(const std::string& s);  // its words with one space between them

}  // namespace ivx::search
