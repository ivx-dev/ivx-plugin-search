// SPDX-License-Identifier: AGPL-3.0-only
#include "Cse.h"
#include "Words.h"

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

const Json& in(const Json& j, const char* key) {
    static const Json none;
    if (!j.is_object()) return none;
    const auto at = j.find(key);
    return at == j.end() ? none : *at;
}

// A value as Nina Live's plugin reads it: a text, or any other's JSON; one longer than its buffer is none.
std::string text(const Json& j, const char* key) {
    if (!j.is_object()) return {};
    const auto at = j.find(key);
    if (at == j.end()) return {};
    auto s = at->is_string() ? at->get<std::string>() : at->dump();
    return s.size() > 4096 ? std::string() : s;
}

// The first JSON object of a script, as Go reads it: bytes that are no UTF-8, and one half of a pair of escapes, are U+FFFD.
std::string object(const std::string& body) {
    const auto from = body.find('{');
    if (from == body.npos) return {};
    const std::string s = valid(std::string_view(body).substr(from));
    const auto unit = [&](size_t i) {  // of the escape \uXXXX there; -1: it is none
        if (i + 6 > s.size() || s[i] != '\\' || s[i + 1] != 'u' || s.find_first_not_of("0123456789abcdefABCDEF", i + 2) < i + 6) return -1;
        return std::stoi(s.substr(i + 2, 4), nullptr, 16);
    };
    std::string out;
    int depth = 0;
    bool text = false;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (text && c == '\\') {
            const int u = unit(i), next = u >= 0xD800 && u < 0xDC00 ? unit(i + 6) : -1;
            const bool pair = next >= 0xDC00 && next < 0xE000;
            const size_t n = pair ? 12 : u >= 0 ? 6 : 2;
            out += u >= 0xD800 && u < 0xE000 && !pair ? "\\ufffd" : s.substr(i, n);
            i += n - 1;
            continue;
        }
        out += c;
        if (c == '"') text = !text;
        if (text) continue;
        if (c == '{') ++depth;
        if (c == '}' && !--depth) return out;
    }
    return {};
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
    const auto j = Json::parse(object(body), nullptr, false);
    if (!j.is_object()) return {{}, "not its answer", false};
    // Its number and not its message, which goes into a log and could have the question in it.
    if (const auto& e = in(j, "error"); !text(e, "message").empty()) {
        const auto& code = in(e, "code");
        return {{}, code.is_number_integer() ? "its error " + std::to_string(code.get<int64_t>()) : "an error of its own", true};
    }
    Said out;
    const auto& all = in(j, "results");
    if (!all.is_array()) return out;
    for (const auto& one : all) {
        Result r;
        r.url = text(one, "unescapedUrl");
        if (r.url.empty()) continue;
        r.title = trimmed(text(one, "titleNoFormatting"));
        r.content = singleSpaced(text(one, "contentNoFormatting"));
        r.thumbnail = text(in(in(one, "richSnippet"), "cseThumbnail"), "src");
        out.results.push_back(std::move(r));
    }
    return out;
}

}  // namespace ivx::search
