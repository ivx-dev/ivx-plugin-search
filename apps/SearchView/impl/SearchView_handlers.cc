#include "lib/SearchView.hh"

#include "SettingsView.h"
#include "settings.hh"

namespace system_search {

namespace rt = ::theia::runtime;

std::optional<SearchState> SearchInView::read(Ref& plugin) {
    const auto r = rt::call<SearchState>(plugin, SearchNow{}, 0, 1000);
    if (r.tag != rt::CallTag::Reply) return std::nullopt;
    return r.reply;
}

// All it shows is whether the search is reached, the stamp's `link`, which View.h puts to it.
QVariantMap SearchInView::map(const State&) { return {}; }

// It only shows, and has the settings: she searches, by a person's word to her.
std::optional<QVariantMap> SearchInView::act(Ref& plugin, const ivx::ViewCall& call, const Tell&) {
    if (ivx::isSettings(call))
        return ivx::settings<SearchSettingsGet, SearchSettingsSet, SearchSettingsNow, SearchSettingsAnswer>(plugin, call);
    return QVariantMap{{"done", false}};
}

void SearchView::init(SearchViewState& s) { s.view.init(*this); }
void SearchView::handle_cast(const SearchState& m, SearchViewState& s) { s.view.event(m); }
void SearchView::handle_info(const char* info, SearchViewState& s) { s.view.info(*this, info); }

}  // namespace system_search
