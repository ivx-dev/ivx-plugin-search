# ivx-plugin-search

Nina's web search in the car (IVX plugin 30, `system.search`): she looks something up on the internet as she does at home. A port of
Nina Live's `web_search` and of nina-search-plugin. It has no account and **needs no key**.

What does the search is Google's Programmable Search box, asked as a web page's search box asks it, with the box's own token. The
one host is `cse.google.com`. She calls herself `Nina/0.1.0 (+https://github.com/nina-ai-dev)` there, never a browser. None of the
pages it finds is opened.

| Written by hand | What |
|---|---|
| `search/` | what it does, plain C++ with its tests: `Cse` is the box, `Ranked` the order of the results, `Search` the questions |
| `system/search/package.art` | the model |
| `apps/SearchPlugin/impl/` | the process: messages in, messages out |
| `apps/SearchView/impl/`, `qml/` | the page: whether it works, and the settings. Nina Live has no card for it, and neither has the car |
| `nina/` | her tool `web_search`, a read, and her part of the prompt |
| `tests/service_test.cc` | the process over TIPC, with a stand-in of Google's box (`search/Box.h`) |

```sh
scripts/bazel test --lockfile_mode=error //...
python3 tests/controls.py        # by hand: each fault put in must make a test fail
```

`IVX_SEARCH_FROM=http://127.0.0.1:PORT` puts a test's own server in Google's place, and the log says so.

## As at home

Her tool's name, its one argument `query` and when she may use it; the five first results, each with its title, the page's words, its
site and its address (which she never says); one page once, their order; the answer from them in a few sentences; 150 searches a day,
20 seconds for one; the settings `lang`, `safe` and `cx` (another programmable search engine).

## Other than at home

- **Two calls.** Nothing in a plugin's process waits for the network, and Nina waits 3 seconds for a plugin at most. So the first call
  sends the question and says `SEARCH_ASKING`, and the same call again has what came. An answer is given once, and one that nobody
  fetches in two minutes is dropped.
- Google's box is the one engine, so there is no setting `engines`. Live can also ask a SearXNG server and Gemini's own Google search
  when they are set up; those are Nina's and no plugin's, and not here.
- Live's core refuses the call when the person asked for nothing. The car's has no such check on a plugin's read: her tool's words
  alone say it.
- A question is at most 403 bytes, a page's words 603. An address longer than 503 bytes is left out.

## What leaves the car

The question as she words it, the language, and the box's id, to Google. No cookie, and nothing else of the car or the person. The
question is in no log of this process and in no file. The log has why a search failed, and `searches` in its folder how many today has had.

## The model

`apps/*/lib`, `main`, `library`, `proto/` and `config/` are generated. After a change of the model, put this folder at `plugins/search`
in a checkout of ivx-hmi with `system/ivx_plugin` linked to `plugins/common/system/ivx_plugin`, and run `plugins/generate plugins/search`.

## Licence

AGPL-3.0, as nina-search-plugin and SearXNG, which it follows: see `NOTICE`.
