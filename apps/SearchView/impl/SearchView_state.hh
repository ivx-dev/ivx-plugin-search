#pragma once
#include "lib/SearchView_netgraph.hh"
#include "system/search/search.pb.h"

#include "View.h"

namespace system_search {

struct SearchInView {
    using Ref = netgraph::SearchPluginRef;
    using State = system_search_SearchState;
    using Tell = std::function<void(const State&)>;

    static std::optional<State> read(Ref& plugin);
    static QVariantMap map(const State& s);
    static std::optional<QVariantMap> act(Ref& plugin, const ivx::ViewCall& call, const Tell& tell);
};

struct SearchViewState {
    ivx::View<SearchInView> view;
};

}  // namespace system_search
