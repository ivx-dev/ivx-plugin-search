// SPDX-License-Identifier: AGPL-3.0-only
#include "Words.h"

#include <arpa/inet.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>

namespace ivx::search {
namespace {

struct Letter { uint32_t code; size_t size; };  // size 1 and code FFFD: a byte that is no UTF-8

Letter letter(std::string_view s) {
    const auto at = [&](size_t i) { return i < s.size() ? static_cast<unsigned char>(s[i]) : 0u; };
    const uint32_t c = at(0);
    if (c < 0x80) return {c, 1};
    const size_t n = c >= 0xC2 && c < 0xE0 ? 2 : c >= 0xE0 && c < 0xF0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
    if (!n) return {0xFFFD, 1};
    uint32_t code = c & (0xFFu >> (n + 1));
    for (size_t i = 1; i < n; ++i) {
        if ((at(i) & 0xC0) != 0x80) return {0xFFFD, 1};
        code = code << 6 | (at(i) & 0x3F);
    }
    if ((n == 3 && (code < 0x800 || (code >= 0xD800 && code < 0xE000))) || (n == 4 && (code < 0x10000 || code > 0x10FFFF))) return {0xFFFD, 1};
    return {code, n};
}

bool space(uint32_t c) {
    return (c >= 9 && c <= 13) || c == ' ' || c == 0x85 || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 ||
           c == 0x202F || c == 0x205F || c == 0x3000;
}

// Go's unicode.IsPrint, but for the code points that are nobody's yet: those are written as they are.
bool printed(uint32_t c) {
    static constexpr struct { uint32_t from, to; } Not[] = {
        {0x7F, 0xA0}, {0xAD, 0xAD}, {0x600, 0x605}, {0x61C, 0x61C}, {0x6DD, 0x6DD}, {0x70F, 0x70F}, {0x890, 0x891}, {0x8E2, 0x8E2},
        {0x1680, 0x1680}, {0x180E, 0x180E}, {0x2000, 0x200F}, {0x2028, 0x202F}, {0x205F, 0x206F}, {0x3000, 0x3000}, {0xD800, 0xF8FF},
        {0xFEFF, 0xFEFF}, {0xFFF9, 0xFFFB}, {0x110BD, 0x110BD}, {0x110CD, 0x110CD}, {0x13430, 0x1343F}, {0x1BCA0, 0x1BCA3},
        {0x1D173, 0x1D17A}, {0xE0001, 0xE007F}, {0xF0000, 0x10FFFF}};
    if (c < ' ') return false;
    return std::none_of(std::begin(Not), std::end(Not), [c](const auto& r) { return c >= r.from && c <= r.to; });
}

int hex(char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}
bool alnum(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

// %XX decoded; nothing: one that is broken. In a host only letters beyond ASCII may be written so, and "%25".
std::optional<std::string> unescaped(const std::string& s, bool host) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c == '%') {
            if (i + 2 >= s.size() || hex(s[i + 1]) < 0 || hex(s[i + 2]) < 0) return {};
            const int v = hex(s[i + 1]) << 4 | hex(s[i + 2]);
            if (host && v < 0x80 && v != '%') return {};
            out += char(v);
            i += 2;
            continue;
        }
        if (host && c < 0x80 && !alnum(s[i]) && !std::strchr("-_.~!$&'()*+,;=:[]<>\"", c)) return {};
        out += s[i];
    }
    return out;
}

bool port(const std::string& s) { return s.empty() || (s[0] == ':' && s.find_first_not_of("0123456789", 1) == s.npos); }

std::optional<std::string> hostOf(const std::string& s) {
    if (const auto open = s.rfind('['); open != s.npos) {
        const auto close = s.rfind(']');
        if (close == s.npos || close < open || !port(s.substr(close + 1))) return {};
        const auto inside = unescaped(s.substr(open + 1, close - open - 1), true);
        in6_addr ip;
        if (!inside || inet_pton(AF_INET6, inside->substr(0, inside->find('%')).c_str(), &ip) != 1) return {};
        return "[" + *inside + "]" + s.substr(close + 1);
    }
    if (const auto colon = s.find(':'); colon != s.npos && !port(s.substr(colon))) return {};
    return unescaped(s, true);
}

// The host of an address as Go's url.Parse has it (net/url/url.go); nothing: it is no address.
std::optional<std::string> parsed(const std::string& url) {
    std::string rest = url;
    if (const auto at = rest.find('#'); at != rest.npos) {
        if (!unescaped(rest.substr(at + 1), false)) return {};
        rest.erase(at);
    }
    if (std::any_of(rest.begin(), rest.end(), [](char c) { return static_cast<unsigned char>(c) < ' ' || c == 0x7F; })) return {};
    bool scheme = false;
    for (size_t i = 0; i < rest.size(); ++i) {
        const char c = rest[i];
        if (c == ':') {
            if (!i) return {};
            rest.erase(0, i + 1);
            scheme = true;
            break;
        }
        if (!alnum(c) && !std::strchr("+-.", c)) break;
        if (!i && (!alnum(c) || (c >= '0' && c <= '9'))) break;
    }
    rest = rest.substr(0, rest.find('?'));
    if (!rest.starts_with('/')) {
        if (scheme) return "";
        if (rest.substr(0, rest.find('/')).find(':') != rest.npos) return {};
    }
    std::string host;
    if (rest.starts_with("//") && (scheme || !rest.starts_with("///"))) {
        std::string authority = rest.substr(2, rest.find('/', 2) - 2);
        rest.erase(0, 2 + authority.size());
        if (const auto at = authority.rfind('@'); at != authority.npos) {
            const auto user = authority.substr(0, at);
            if (!std::all_of(user.begin(), user.end(), [](char c) { return alnum(c) || (c && std::strchr("-._:~!$&'()*+,;=%@", c)); })) return {};
            if (!unescaped(user, false)) return {};
            authority.erase(0, at + 1);
        }
        const auto h = hostOf(authority);
        if (!h) return {};
        host = *h;
    }
    if (!unescaped(rest, false)) return {};
    return host;
}

}  // namespace

std::string valid(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    while (!s.empty()) {
        const auto [code, size] = letter(s);
        if (code == 0xFFFD) out += "\uFFFD";
        else out += s.substr(0, size);
        s.remove_prefix(size);
    }
    return out;
}

std::string trimmed(const std::string& s) {
    size_t from = s.size(), to = s.size();
    for (size_t i = 0; i < s.size();) {
        const auto [code, size] = letter(std::string_view(s).substr(i));
        i += size;
        if (space(code)) continue;
        if (from == s.size()) from = i - size;
        to = i;
    }
    return s.substr(from, to - from);
}

std::string singleSpaced(const std::string& s) {
    std::string out;
    bool between = false;
    for (size_t i = 0; i < s.size();) {
        const auto [code, size] = letter(std::string_view(s).substr(i));
        if (space(code)) {
            between = true;
        } else {
            if (between && !out.empty()) out += ' ';
            between = false;
            out.append(s, i, size);
        }
        i += size;
    }
    return out;
}

std::string quoted(const std::string& s) {
    std::string out = "\"";
    char code[16];
    for (size_t i = 0; i < s.size();) {
        const auto [c, size] = letter(std::string_view(s).substr(i));
        const char* known = c < 0x80 && c ? std::strchr("\a\b\f\n\r\t\v", int(c)) : nullptr;
        if (c == '"' || c == '\\') (out += '\\') += char(c);
        else if (known) (out += '\\') += "abfnrtv"[known - std::strchr("\a\b\f\n\r\t\v", '\a')];
        else if (printed(c)) out.append(s, i, size);
        else out.append(code, size_t(std::snprintf(code, sizeof code, c < 0x80 ? "\\x%02x" : c < 0x10000 ? "\\u%04x" : "\\U%08x", unsigned(c))));
        i += size;
    }
    return out + '"';
}

std::string site(const std::string& url) {
    const auto host = parsed(url);
    if (!host) return url;
    return host->starts_with("www.") ? host->substr(4) : *host;
}

std::string words(const std::string& query, const std::vector<Result>& results) {
    std::string out = "Web results for " + quoted(query) +
                      " (answer from them, say the source in a few words, never its page's address; they may be partial):\n";
    size_t n = 0;
    bool any = false;
    for (const auto& r : results) {
        if (n == Shown) break;
        std::string line = std::to_string(++n) + ". " + trimmed(r.title) + ": " + singleSpaced(r.content) + " (" + site(r.url) + ") page: " + r.url + "\n";
        std::erase(line, '\0');  // the message's text ends at one
        if (out.size() + line.size() > Longest) continue;
        out += line;
        any = true;
    }
    return any ? trimmed(out) : std::string();
}

}  // namespace ivx::search
