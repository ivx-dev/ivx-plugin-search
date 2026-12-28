// SPDX-License-Identifier: AGPL-3.0-only
#include "Cse.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>

namespace ivx::search {
namespace {

using Json = nlohmann::json;

std::string between(const std::string& s, const std::string& from, const std::string& to) {
    auto at = s.find(from);
    if (at == s.npos) return {};
    at += from.size();
    const auto end = s.find(to, at);
    return end == s.npos ? std::string() : s.substr(at, end - at);
}

std::string text(const Json& j, const char* key) {
    if (!j.is_object()) return {};
    const auto at = j.find(key);
    return at != j.end() && at->is_string() ? at->get<std::string>() : std::string();
}

const Json& in(const Json& j, const char* key) {
    static const Json none;
    if (!j.is_object()) return none;
    const auto at = j.find(key);
    return at == j.end() ? none : *at;
}

// Its words with one space between them, and none around: a no-break space is one too.
std::string oneLine(const std::string& s) {
    std::string out;
    bool space = false;
    for (size_t i = 0; i < s.size(); ++i) {
        const auto c = static_cast<unsigned char>(s[i]);
        const bool wide = c == 0xC2 && i + 1 < s.size() && static_cast<unsigned char>(s[i + 1]) == 0xA0;
        if (c <= ' ' || wide) {
            space = true;
            i += wide;
            continue;
        }
        if (space && !out.empty()) out += ' ';
        space = false;
        out += s[i];
    }
    return out;
}

const std::string& cx(const Options& o) { return o.cx.empty() ? DefaultCx : o.cx; }

}  // namespace

std::string escaped(const std::string& s) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (const char ch : s) {
        const auto c = static_cast<unsigned char>(ch);
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~')
            out += ch;
        else if (c == ' ')
            out += '+';
        else
            (out += '%') += hex[c >> 4], out += hex[c & 15];
    }
    return out;
}

std::string scriptUrl(const std::string& from, const Options& o) { return from + "/cse/cse.js?cx=" + escaped(cx(o)); }

std::optional<Token> token(const std::string& script) {
    Token t{between(script, "\"cse_token\": \"", "\""), between(script, "\"cselibVersion\": \"", "\""), between(script, "\"exp\": [", "]")};
    if (t.token.empty()) return {};
    std::erase_if(t.experiments, [](char c) { return c == '"' || c == ' '; });
    return t;
}

std::string searchUrl(const std::string& from, const Options& o, const Token& t, const std::string& query) {
    std::string url = from + "/cse/element/v1?rsz=filtered_cse&num=20&hl=" + escaped(o.lang.empty() ? "en" : o.lang) + "&cselibv=" + escaped(t.library) +
                      "&cx=" + escaped(cx(o)) + "&q=" + escaped(query) + "&safe=" + (o.safe ? "medium" : "off") + "&cse_tok=" + escaped(t.token) +
                      "&callback=_&rurl=&searchtype=";
    if (!t.experiments.empty()) url += "&exp=" + escaped(t.experiments);
    return url;
}

Said said(const std::string& body) {
    // A script that calls `_` with the answer.
    const auto from = body.find('{'), to = body.rfind('}');
    if (from == body.npos || to == body.npos || to < from) return {{}, "not its answer"};
    const auto j = Json::parse(body.begin() + long(from), body.begin() + long(to) + 1, nullptr, false);
    if (!j.is_object()) return {{}, "not its answer"};
    // Its number and not its message, which goes into a log and could have the question in it.
    if (const auto& e = in(j, "error"); !e.is_null()) {
        const auto& code = in(e, "code");
        return {{}, code.is_number_integer() ? "its error " + std::to_string(code.get<int64_t>()) : "an error of its own"};
    }
    Said out;
    const auto& all = in(j, "results");
    if (!all.is_array()) return out;
    for (const auto& one : all) {
        Result r;
        r.url = text(one, "unescapedUrl");
        if (r.url.empty()) continue;
        r.title = oneLine(text(one, "titleNoFormatting"));
        r.content = oneLine(text(one, "contentNoFormatting"));
        r.thumbnail = text(in(in(one, "richSnippet"), "cseThumbnail"), "src");
        out.results.push_back(std::move(r));
    }
    return out;
}

}  // namespace ivx::search
