# ivx-plugin-search

Nina's web search in the car (IVX plugin 30, `system.search`): she looks something up on the internet as she does at home. A port of
Nina Live's `web_search` and of nina-search-plugin. It has no account and **needs no key**.

What does the search is Google's Programmable Search box, asked as a web page's search box asks it, with the box's own token. The
one host is `cse.google.com`. She calls herself `Nina/0.1.0 (+https://github.com/nina-ai-dev)` there, never a browser. None of the
pages it finds is opened.

| Written by hand | What |
|---|---|
| `search/` | what it does, plain C++ with its tests: `Cse` is the box, `Ranked` the order of the results, `Words` what her model is given, `Search` the questions |
| `system/search/package.art` | the model |
| `apps/SearchPlugin/impl/` | the process: messages in, messages out |
| `apps/SearchView/impl/`, `qml/` | the page: whether it works, and the settings. Nina Live has no card for it, and neither has the car |
| `nina/` | her tool `web_search`, a read, and her part of the prompt |
| `tests/service_test.cc` | the process over TIPC, with a stand-in of Google's box (`search/Box.h`) |
| `parity/` | this port and Nina Live's own search over the same inputs |
| `packaging/` | the package for each machine |

```sh
scripts/bazel test --lockfile_mode=error //...
python3 tests/controls.py        # by hand: each fault put in must make a test fail
```

On every push and pull request GitHub runs `//...` against one commit of ivx-hmi, `plugin.yaml`, what Nina reads, and whether the generated files are as made ([the check](.github/workflows/check.yml); each run's summary names what did not run).

`IVX_SEARCH_FROM=http://127.0.0.1:PORT` puts a test's own server in Google's place, and the log says so.

## As at home

Her tool's name, its one argument `query` and when she may use it; the five first results, each with its title, the page's words, its
site and its address (which she never says), in Live's own words; one page once, their order; 150 searches a day,
20 seconds for one; the settings `lang`, `safe` and `cx` (another programmable search engine).

`//parity:parity_test` holds this to Live's search: what her model is given and what Google is asked, byte for byte, over the cases in
`parity/cases.json`. What Live gives is recorded; to record it anew, with checkouts of nina-live and nina-search-plugin and Go:

```sh
python3 parity/cases.py NINA-SEARCH-PLUGIN > parity/cases.json
parity/run.sh NINA-LIVE NINA-SEARCH-PLUGIN > parity/expected.json
```

## Other than at home

- `parity/differences.json` has each case where the text differs, with its reason. The one that could be met: the text ends at 8000
  bytes, and a result whose line does not fit is left out whole. Live has no such end.
- The tool's answer is `{"phase": "SEARCH_FOUND", "text": Live's text}` with the status `ok`, a failure `SEARCH_FAILED` with Live's sentence.
  Live has the text alone, with the status `done` or `error`.
- Nothing in a plugin's process waits for the network. The first call sends the question and says `SEARCH_ASKING`, and Nina's core asks
  the same again until the answer is there, 21 seconds at most (`again:` in `nina/tools.yaml`): her model calls once. **It needs a Nina that
  reads form 3 of a plugin's tools**; an older one refuses the plugin and says so. An answer that nobody fetches in two minutes is dropped.
- A redirect to another host is not followed.
- Google's box is the one engine, so there is no setting `engines`. Live can also ask a SearXNG server and Gemini's own Google search
  when they are set up; those are Nina's and no plugin's, and not here.
- Live's core refuses the call when the person asked for nothing. The car's has no such check on a plugin's read: her tool's words
  alone say it.
- A question is at most 403 bytes.

## What leaves the car

The question as she words it, the language, and the box's id, to Google. No cookie, and nothing else of the car or the person. The
question is in no log of this process and in no file. The log has why a search failed, and `searches` in its folder how many today has had.

## The model

`apps/*/lib`, `main`, `library`, `proto/` and `config/` are generated. After a change of the model, put this folder at `plugins/search`
in a checkout of ivx-hmi with `system/ivx_plugin` linked to `plugins/common/system/ivx_plugin`, and run `plugins/generate plugins/search`.

## Its package

This repository holds the source. A fleet builds the plugin itself and publishes it to its own depot, the store on its ground station
from which its cars take plugins: [theia-depot, `docs/depot.md`](https://github.com/perotheia/theia-depot/blob/main/docs/depot.md).

`packaging/package.sh` builds and packs it for one machine, with the [ivx-sdk](https://github.com/ivx-dev/ivx-sdk) that belongs to the
car's software and a checkout of ivx-hmi at the commit that `MODULE.bazel` names. All folders are whole paths:

```sh
packaging/package.sh SDK/environment-setup-corei7-64-agl-linux "$PWD" /path/to/ivx-hmi /path/to/build \
    search VERSION corei7_64 x86_64 "ca-certificates" /path/to/out
```

That is for the emulator. For the Raspberry Pi 4 it is `environment-setup-aarch64-agl-linux` and `aarch64 aarch64`. `VERSION` is
`plugin.yaml`'s, and the process says the same. What comes out is not signed: the fleet's release key signs it when it is published.

## Licence

AGPL-3.0, as nina-search-plugin and SearXNG, which it follows: see `NOTICE`.
