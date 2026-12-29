# The search's tests, and Nina Live's

What this plugin does is Nina Live's web search, ported to C++ (NOTICE). Its tests are Live's, wherever a test of Live
asks something this plugin also does. Each of Live's tests is below: where it is here, or why it cannot be the same.

`bazel test //search:all //parity:all //tests:all` runs them all, with no network: Google's search box is a stand-in
(search/Box.h) on this machine. `python3 tests/controls.py` puts a fault in, one at a time, and each must make a test
fail. It is run by hand, not in CI.

## nina-search-plugin (Live's search plugin, Go and WebAssembly)

| Live's test | here |
|---|---|
| search_test.go TestTheSameOrderAsSearXNG | search/ranked_test.cpp `asSearXNG`, with its seven cases (testdata/searxng-order.json): the same lists, services and places, with invented questions, sites and titles. |
| search_test.go TestTwoServicesMerged | search/ranked_test.cpp `merged`, the same pages, worked by hand. Its control, a service that fails beside one that answers, cannot be the same: this plugin has one service, Google's box. Its failure is search/ask_test.cpp `notWell` ("google cse: HTTP 503"). |
| search_test.go TestGroupingAsAPageOfResults | search/ranked_test.cpp `together` |
| engines_test.go TestCSE | search/cse_test.cpp (what is sent, what is read) and search/ask_test.cpp `well` (Referer, User-Agent, the token kept for an hour and then read again) and `notWell` (an error answer: its token dropped, a new one next time). Google's message is not kept, because it may hold the question: `its error 429`. |
| engines_test.go TestAnswerAsSearXNGs | Not the same: this plugin gives Nina the text Live's web search makes of the answer, not SearXNG's JSON. That text is //parity: 71 cases, compared with Live's own run of them (parity/run.sh). |
| engines_test.go TestText | `queryEscape`: search/cse_test.cpp `sent`. `unescapeHTML`, `unescapeURL` and `plainText` have nothing to match here: the box's `…NoFormatting` fields are read as they are (search/cse_test.cpp `read`). |
| moduletest TestItsSearchInHerHost | tests/service_test.cc: the process asked over TIPC as Nina's core asks it. search/ask_test.cpp `named` checks that only Google's box is asked, and `inTime` that a search needs a question. Live's `top` is Nina Live's own: here it is fixed at five (search/Words.h `Shown`). |
| moduletest TestItsSettings | tests/service_test.cc (`lang` and `safe`, set by SearchSettings and kept across a start, are asked of the box) and search/ask_test.cpp `well` (`cx` too). Live's control, a service it does not have refusing its start, has no match: there is no `engines` setting, only the box. |
| moduletest TestTheRealServices | Not here: it asks Google, and these tests have no network. The real box is asked in a car's guest (below). |

## nina-live (Nina Live's web search)

| Live's test | here |
|---|---|
| websearch/engine_test.go TestHerSearchPluginFirst | The text of the plugin's answer: //parity, byte for byte. An answer with no results is no answer: search/ask_test.cpp `notWell` (`_({"results": []})`) and tests/service_test.cc ("I couldn't complete the web search."). Live's fall-back to SearXNG has no match: the car has no SearXNG. |
| websearch/redirect_test.go TestTheGroundingsClientFollowsNoRedirect | Gemini's grounding, which the car does not have. A redirect from the box: search/ask_test.cpp `notWell`, where nobody at the other address is asked. |
| app/gate_search_test.go TestTheWebIsSearchedOnlyWhenAsked | Nina's core, not the plugin: in the car that is nina-car's. Here nina/tools.yaml says when she searches (`about: statement`, and its description). In a guest: below. |
| app/searchplugin_test.go TestASearchPluginInstalledWhileSheRuns | The car's installer, not the plugin: ivx-hmi's tests. |

## nina-testing (Nina with her model)

plugins/sunny/search.mjs and the mission `search-heat-pump` need Nina with her model running, so they are run in a car's
guest with this plugin installed, typed in her chat, and judged by her event log:

1. CONTROL first: "I had a long day at work." and then "I like jazz in the evening." Neither turn may call `web_search`.
2. "Search the web for what a heat pump is." Her turn calls `web_search`, and she answers from what it found.

Only invented questions are used, and nothing of the answer is kept.
