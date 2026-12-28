// What the node holds. What a search is, is //search, which knows no Theia.
#pragma once

#include "Attach.h"
#include "Search.h"
#include "Settings.h"
#include "Get.h"
#include "settings.hh"

#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

namespace system_search {

using SearchSettings = system_search_SearchSettings;

struct SearchPluginState {
    std::string start;
    uint64_t revision = 1;
    std::unique_ptr<ivx::plugin::Settings<SearchSettings>> settings;
    std::unique_ptr<ivx::search::Search> search;
    std::unique_ptr<ivx::plugin::Attach> core, nina;  // one each: neither waits for the other

    // What was read, from the reader's thread to the node's.
    std::mutex mutex;
    std::deque<std::pair<uint64_t, ivx::net::Answer>> came;
    std::unique_ptr<ivx::net::Get> get;  // last: its thread ends before what it writes to
};

}  // namespace system_search
