// Made by plugins/generate from system/search/package.art.
// keys: lang safe cx
#pragma once

#include "SettingsFields.h"
#include "system/search/search.pb.h"

namespace ivx::plugin {

template <> struct SettingsOf<system_search_SearchSettings> {
    template <class M, class F> static void each(M& m, F&& f) {
        f("lang", m.lang, Text{"en", false});
        f("safe", m.safe, Toggle{false});
        f("cx", m.cx, Text{"", false});
    }
};

}  // namespace ivx::plugin
