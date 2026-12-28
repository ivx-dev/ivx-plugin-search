// SPDX-License-Identifier: AGPL-3.0-only
// A stand-in of Google's search box for the tests, on this machine: its script and its answer, all invented.
#pragma once

#include "Server.h"

#include <atomic>
#include <mutex>
#include <string>
#include <vector>

namespace ivx::search {

class Box {
public:
    std::string script = "(function(o){})({\n  \"cx\": \"test\",\n  \"cse_token\": \"TOKEN-ONE\",\n  \"cselibVersion\": \"lib0123\",\n"
                         "  \"exp\": [\"cc\", \"apo\"]\n});\n";
    std::string answer = R"(/*O_o*/
_({"results": [
  {"unescapedUrl": "https://www.wiki.example/Heat_pump", "titleNoFormatting": "Heat pump - Example Wiki",
   "contentNoFormatting": "A heat pump moves heat\nfrom a cold place to a warm one."},
  {"titleNoFormatting": "no address: left out"},
  {"unescapedUrl": "https://energy.example/pumps?x=1&y=2", "titleNoFormatting": "Heat pumps & you", "contentNoFormatting": "How they work."}
]});)";
    std::string status = "200 OK", scriptStatus = "200 OK", more;  // more: headers of the answer, each with its end

    std::string url() const { return "http://" + server_.host(); }
    std::string host() const { return server_.host(); }
    std::vector<std::string> asked() {  // the requests, whole
        const std::lock_guard lock(mutex_);
        return asked_;
    }
    int scripts() { return count("GET /cse/cse.js"); }
    int searches() { return count("GET /cse/element/v1"); }

private:
    int count(const std::string& start) {
        const std::lock_guard lock(mutex_);
        int n = 0;
        for (const auto& a : asked_) n += a.rfind(start, 0) == 0;
        return n;
    }
    std::mutex mutex_;
    std::vector<std::string> asked_;
    net::Server server_{[this](const std::string& in) {
        {
            const std::lock_guard lock(mutex_);
            asked_.push_back(in);
        }
        if (in.rfind("GET /cse/cse.js?", 0) == 0) return net::reply(scriptStatus, "", script);
        if (in.rfind("GET /cse/element/v1?", 0) == 0) return net::reply(status, more, answer);
        return net::reply("404 Not Found", "", "");
    }};
};

}  // namespace ivx::search
