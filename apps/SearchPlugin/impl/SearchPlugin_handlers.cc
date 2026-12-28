// The process: messages in, messages out. No handler waits for the network.
#include "lib/SearchPlugin.hh"

#include "lib/ivx_plugin_codecs.hh"
#include "model.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iterator>
#include <string_view>

namespace system_search {
namespace {

namespace rt = ::theia::runtime;
using namespace ivx::search;

int64_t steady() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
std::string today() {
    const std::time_t now = std::time(nullptr);
    std::tm t{};
    localtime_r(&now, &t);
    char out[16];
    return {out, std::strftime(out, sizeof out, "%Y-%m-%d", &t)};
}

// How many searches today has had, over a restart: "2026-12-29 17". Nothing of what was asked.
std::string dayFile() { return ivx::plugin::folder(ivx::plugin::Folder::State, "search") + "/searches"; }
Day readDay() {
    Day d;
    std::ifstream in(dayFile());
    if (!(in >> d.date >> d.count) || d.count < 0) return {};
    return d;
}
bool writeDay(const Day& d) {
    const std::string file = dayFile(), part = file + ".part";
    {
        std::ofstream out(part);
        out << d.date << ' ' << d.count << '\n';
        if (!out.flush()) return false;
    }
    return std::rename(part.c_str(), file.c_str()) == 0;
}

template <size_t N> void put(char (&to)[N], const std::string& from) {
    size_t n = std::min(from.size(), N - 1);
    while (n && n < from.size() && (from[n] & 0xC0) == 0x80) --n;  // never half a character
    to[from.copy(to, n)] = '\0';
}

system_ivx_plugin::PluginLink link(Reached r) {
    using namespace system_ivx_plugin;
    switch (r) {
    case Reached::NotAsked: return PLUGIN_LINK_UNKNOWN;
    case Reached::Well: return PLUGIN_LINK_WELL;
    case Reached::Unreachable: return PLUGIN_LINK_UNREACHABLE;
    case Reached::Refused: return PLUGIN_LINK_REFUSED;
    }
    return PLUGIN_LINK_UNKNOWN;
}

template <class M> void stamp(M& m, const SearchPluginState& s) {
    m.has_stamp = true;
    put(m.stamp.start, s.start);
    m.stamp.revision = s.revision;
    m.stamp.link = link(s.search->reached());
}

SearchState whole(const SearchPluginState& s) {
    SearchState m{};
    stamp(m, s);
    return m;
}

SearchSettingsNow set(const SearchPluginState& s) {
    SearchSettingsNow m{};
    stamp(m, s);
    s.settings->tell(m);
    return m;
}

Options chosen(const SearchPluginState& s) {
    const auto& now = s.settings->now();
    Options o;
    o.lang = now.lang;
    o.cx = now.cx;
    o.safe = now.safe;
    return o;
}

}  // namespace

void SearchPlugin::init(SearchPluginState& s) {
    s.start = ivx::plugin::newStart();
    s.settings = std::make_unique<ivx::plugin::Settings<SearchSettings>>("search");
    for (const auto& line : s.settings->said()) rt::process_logger().warn(line);
    // For tests: their own server in Google's place, "http://127.0.0.1:PORT".
    const char* stand_in = std::getenv("IVX_SEARCH_FROM");
    const std::string from = stand_in ? stand_in : "https://" + Host;
    if (stand_in) rt::process_logger().warn("a stand-in in Google's place: " + from);
    Search::Hooks hooks;
    hooks.ms = steady;
    hooks.today = today;
    hooks.send = [this, &s](uint64_t question, std::string url, ivx::net::Headers headers) {
        s.get->ask(std::move(url), std::move(headers), [this, &s, question](ivx::net::Answer a) {
            {
                const std::lock_guard lock(s.mutex);
                s.came.emplace_back(question, std::move(a));
            }
            rt::post_info(*this, "came");
        });
    };
    hooks.problem = [](const std::string& why) { rt::process_logger().warn("search: " + why); };
    hooks.counted = [](const Day& d) {
        if (!writeDay(d)) rt::process_logger().warn("today's searches could not be written down");
    };
    hooks.changed = [this, &s] {
        ++s.revision;
        broadcast_events_search_state(whole(s));
        if (s.nina) s.nina->changed(s.revision);
    };
    s.search = std::make_unique<Search>(std::move(hooks), readDay(), from);
    s.search->choose(chosen(s));
    const bool tls = !stand_in;
    s.get = std::make_unique<ivx::net::Get>(UserAgent, std::vector<std::string>{from.substr(from.find("://") + 3)}, tls ? "https" : "http");
    // Whoever begins to listen is told what is: a change while it joined was told to nobody.
    pg_watch<SearchState>([this] { rt::post_info(*this, "listeners"); });
    const ivx::plugin::Identity me{tipc_instance(), "search", s.start, "0.1.0", ivx::plugin::Model};
    s.core = std::make_unique<ivx::plugin::Attach>(ivx::plugin::Peer::Core, me);
    s.nina = std::make_unique<ivx::plugin::Attach>(ivx::plugin::Peer::Nina, me);
}

void SearchPlugin::handle_info(const char* info, SearchPluginState& s) {
    const std::string_view what = info;
    if (what == "came") {
        std::pair<uint64_t, ivx::net::Answer> one;
        {
            const std::lock_guard lock(s.mutex);
            if (s.came.empty()) return;
            one = std::move(s.came.front());
            s.came.pop_front();
        }
        s.search->got(one.first, one.second);
    } else if (what == "listeners") {
        broadcast_events_search_state(whole(s));
    }
}

SearchState SearchPlugin::handle_call(const SearchNow&, SearchPluginState& s) { return whole(s); }

SearchResults SearchPlugin::handle_call(const SearchAsk& m, SearchPluginState& s) {
    SearchResults out{};
    const auto o = s.search->ask(m.query);
    out.phase = o.phase == Phase::Found ? SEARCH_FOUND : o.phase == Phase::Failed ? SEARCH_FAILED : SEARCH_ASKING;
    for (const auto& r : o.results) {
        if (out.results_count == std::size(out.results)) break;
        auto& to = out.results[out.results_count++];
        put(to.title, r.title);
        put(to.content, r.content);
        put(to.site, site(r.url));
        if (r.url.size() < sizeof to.page) put(to.page, r.url);
    }
    return out;
}

SearchSettingsNow SearchPlugin::handle_call(const SearchSettingsGet&, SearchPluginState& s) { return set(s); }

SearchSettingsAnswer SearchPlugin::handle_call(const SearchSettingsSet& m, SearchPluginState& s) {
    using Set = ivx::plugin::Settings<SearchSettings>::Set;
    SearchSettingsAnswer out{};
    const auto done = m.has_settings ? s.settings->set(m.settings) : Set::Wrong;  // nothing said is not "all empty"
    out.reason = done == Set::Done ? system_ivx_plugin::PLUGIN_OK : done == Set::Wrong ? system_ivx_plugin::PLUGIN_INVALID : system_ivx_plugin::PLUGIN_REFUSED;
    put(out.wrong, s.settings->wrong());
    if (done == Set::Done) {
        s.search->choose(chosen(s));
        ++s.revision;
        broadcast_events_search_state(whole(s));
        if (s.nina) s.nina->changed(s.revision);
    }
    out.has_now = true;
    out.now = set(s);
    return out;
}

}  // namespace system_search
