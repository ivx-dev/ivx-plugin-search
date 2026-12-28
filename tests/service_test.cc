// SPDX-License-Identifier: AGPL-3.0-only
// The search's process, asked over TIPC: service_test PROCESS. What a search is, is search/*_test.cpp's.
#include "Box.h"
#include "NodeRef.hh"
#include "TipcMux.hh"
#include "lib/SearchPlugin.hh"
#include "lib/ivx_plugin_codecs.hh"

#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>

namespace rt = ::theia::runtime;
using namespace system_search;
using namespace system_ivx_plugin;

namespace {
pid_t child = 0;
std::string root;

void end() {
    if (child > 0) kill(child, SIGKILL), waitpid(child, nullptr, 0);
    child = 0;
}
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "Failed at %d: %s\n", __LINE__, #c); end(); std::_Exit(1); } } while (false)

void start(const char* process, const std::string& from) {
    end();
    child = fork();
    if (!child) {
        setenv("IVX_PLUGIN_STATE", (root + "/state").c_str(), 1);
        setenv("IVX_PLUGIN_RUN", (root + "/run").c_str(), 1);
        setenv("IVX_SEARCH_FROM", from.c_str(), 1);
        setenv("THEIA_CONFIG", (root + "/search.json").c_str(), 1);
        FILE* log = std::freopen((root + "/log").c_str(), "a", stderr);
        if (log) dup2(fileno(log), 1);
        execl(process, process, nullptr);
        std::_Exit(127);
    }
    CHECK(child > 0);
}

struct Node { static constexpr const char* kNodeName = "search_plugin"; };
template <class Answer, class Request> Answer ask(const Request& m) {
    rt::RemoteRef<Node, 0xD0495301u, 30u> ref;
    for (int i = 0; i < 100 && !ref.connect(100); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(50));
    const auto r = rt::call<Answer>(ref, m, 0, 5000);
    CHECK(r.tag == rt::CallTag::Reply);
    return r.reply;
}

// As Nina's core does it (nina/tools.yaml, `again:`): again with the same query until it is another phase.
SearchResults search(const char* query, int* times = nullptr) {
    SearchAsk m{};
    std::strcpy(m.query, query);
    for (int i = 0; i < 200; ++i) {
        const auto began = std::chrono::steady_clock::now();
        const auto r = ask<SearchResults>(m);
        CHECK(std::chrono::steady_clock::now() - began < std::chrono::milliseconds(1000));  // tools.yaml's deadline_ms
        if (times) *times = i + 1;
        if (r.phase != SEARCH_ASKING) return r;
        CHECK(!r.text[0]);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    CHECK(!"an answer came");
    return {};
}

std::string read(const std::string& file) {
    std::ifstream in(file);
    return {std::istreambuf_iterator<char>(in), {}};
}
}  // namespace

int main(int argc, char** argv) {
    CHECK(argc == 2);
    char real[4096];
    CHECK(realpath(argv[1], real));
    const char* tmp = std::getenv("TEST_TMPDIR");
    root = std::string(tmp ? tmp : "/tmp") + "/search-XXXXXX";
    CHECK(mkdtemp(root.data()));
    for (const char* d : {"/state", "/run", "/state/search", "/run/search"}) CHECK(!mkdir((root + d).c_str(), 0700));
    std::ofstream(root + "/search.json") << "{\"package\": \"system.search\", \"nodes\": {}}\n";
    rt::TipcMux mux;  // the replies to our calls come in here
    rt::set_process_mux(&mux);
    mux.start();

    {
        ivx::search::Box box;
        // As long as it gets: two lines that fit the message, and between them one that does not.
        const auto page = [](const char* site, size_t n) {
            return ", {\"unescapedUrl\": \"https://" + std::string(site) + ".example/\", \"contentNoFormatting\": \"" + std::string(n, 'x') + "\"}";
        };
        box.answer.insert(box.answer.rfind("]"), page("one", 4000) + page("two", 4000) + page("three", 3000));
        start(real, box.url());
        auto now = ask<SearchState>(SearchNow{});
        CHECK(now.has_stamp && now.stamp.link == PLUGIN_LINK_UNKNOWN && box.asked().empty());  // it asks nobody by itself
        int times = 0;
        const auto r = search("how does a MARKED WORD work", &times);
        const std::string text = r.text;
        CHECK(times > 1 && r.phase == SEARCH_FOUND);
        CHECK(text.rfind("Web results for \"how does a MARKED WORD work\" (answer from them, ", 0) == 0);
        CHECK(text.find("\n1. Heat pump - Example Wiki: A heat pump moves heat from a cold place to a warm one. (wiki.example) page: https://www.wiki.example/Heat_pump\n") != text.npos);
        CHECK(text.find("\n3. : xxx") != text.npos && text.find("two.example") == text.npos && text.size() > 7000);
        CHECK(text.ends_with("x (three.example) page: https://three.example/"));  // never half a line
        const auto after = ask<SearchState>(SearchNow{});
        CHECK(after.stamp.link == PLUGIN_LINK_WELL && after.stamp.revision > now.stamp.revision);
        std::puts("PASS SE-01 a search over TIPC: asking at once, then what was found");

        SearchSettingsSet set{};
        set.has_settings = true;
        std::strcpy(set.settings.lang, "de");
        set.settings.safe = true;
        CHECK(ask<SearchSettingsAnswer>(set).reason == PLUGIN_OK);
        start(real, box.url());
        CHECK(search("anew").phase == SEARCH_FOUND);
        CHECK(box.asked().back().find("&hl=de&") != std::string::npos && box.asked().back().find("&safe=medium&") != std::string::npos);
        const auto day = read(root + "/state/search/searches");
        CHECK(day.size() == 13 && day.substr(10) == " 2\n");
        std::puts("PASS SE-02 the settings, and how many searches today has had, are there after a crash");
    }
    {
        ivx::search::Box box;
        box.status = "429 Too Many Requests";
        start(real, box.url());
        const auto no = search("another MARKED WORD");
        CHECK(no.phase == SEARCH_FAILED && std::string(no.text) == "I couldn't complete the web search.");
        CHECK(ask<SearchState>(SearchNow{}).stamp.link == PLUGIN_LINK_REFUSED);
        const auto day = read(root + "/state/search/searches");
        std::ofstream(root + "/state/search/searches") << day.substr(0, 11) << "150\n";
        const int before = int(box.asked().size());
        start(real, box.url());
        CHECK(search("one too many").phase == SEARCH_FAILED && int(box.asked().size()) == before);
        std::puts("PASS SE-03 refused, and used up for today: it says that it failed");
    }
    end();
    const auto log = read(root + "/log");
    CHECK(log.find("google cse: HTTP 429") != std::string::npos && log.find("used up (150)") != std::string::npos);
    CHECK(log.find("MARKED") == std::string::npos && log.find("too many") == std::string::npos);
    for (const char* f : {"/state/search/searches", "/state/search/settings"}) CHECK(read(root + f).find("MARKED") == std::string::npos);
    std::puts("PASS SE-04 the log says why it failed and has nothing of what was asked");
    std::_Exit(0);
}
