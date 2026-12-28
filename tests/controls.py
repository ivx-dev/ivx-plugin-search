#!/usr/bin/env python3
"""Puts faults into the search, one at a time: each must make a test fail. By hand, not in CI. The source is restored afterwards.

    python3 tests/controls.py [PART-OF-A-NAME]        # BAZEL: another command than scripts/bazel
"""
import os, pathlib, shlex, subprocess, sys

root = pathlib.Path(__file__).resolve().parents[1]
CSE, RANKED, SEARCH, WORDS = "search/Cse.cpp", "search/Ranked.cpp", "search/Search.cpp", "search/Words.cpp"
NODE = "apps/SearchPlugin/impl/SearchPlugin_handlers.cc"
M = [
 (CSE, "the question is sent as it is", '"&q=" + escaped(query)', '"&q=" + query'),
 (CSE, "safe search is not asked for", 'o.safe ? "medium" : "off"', '"off"'),
 (CSE, "Google's message is in the log", '"its error " + std::to_string(code.get<int64_t>())', 'text(e, "message")'),
 (RANKED, "a page twice", "all.size());\n            if (fresh)", "all.size());\n            if (fresh || true)"),
 (RANKED, "places do not count", "r.score *= double(r.positions.size());", ""),
 (RANKED, "pictures are not kept together", "return grouped(std::move(all));", "return all;"),
 (SEARCH, "the same question goes out again", "if (at->outcome.phase == Phase::Asking) return {};", ""),
 (SEARCH, "a question that never ends", "now - at->asked >= Within", "false"),
 (SEARCH, "a bad token is kept", "        if (a.what == net::Answer::Answered) token_.reset();  // a new one next time\n", ""),
 (SEARCH, "a good token is dropped", "if (a.what == net::Answer::Answered) token_.reset();", "token_.reset();"),
 (SEARCH, "a token for ever", "|| hooks_.ms() >= until_", ""),
 (SEARCH, "another box with the first one's token", "|| tokenOf_ != box", ""),
 (SEARCH, "no end to a day's searches", "if (day_.count >= Daily) {", "if (false) {"),
 (SEARCH, "an old answer is given out", "if (!old) return out;", "return out;"),
 (SEARCH, "a failure is no news", "    reach(r);\n}\n\nOutcome", "}\n\nOutcome"),
 (NODE, "the settings are forgotten at a start", "    s.search->choose(chosen(s));\n    const bool tls", "    const bool tls"),
 (NODE, "today's count is not kept", "if (!writeDay(d))", "if (false && !writeDay(d))"),
 (NODE, "her words do not arrive", "put(out.text, o.text);", ""),
 (WORDS, "six results", "if (n == Shown) break;", "if (n == Shown + 1) break;"),
 (WORDS, "half a result", "if (out.size() + line.size() > Longest) continue;", "line.resize(std::min(line.size(), Longest - out.size()));"),
 (WORDS, "a mark that is not seen", "else if (printed(c))", "else if (c >= ' ' && c != 0x7F)"),
 (WORDS, "a broken address has a host", "if (!unescaped(rest, false)) return {};", ""),
 (CSE, "half a pair ends it all", 'pair ? "\\\\ufffd" : s.substr(i, n)', 'pair ? s.substr(i, n) : s.substr(i, n)'),
 ("plugin.yaml", "another host than the one it asks", "hosts: [cse.google.com]", "hosts: [www.google.com]"),
]
part = sys.argv[1] if len(sys.argv) > 1 else ""
bazel = shlex.split(os.environ.get("BAZEL", "scripts/bazel"))
def test():
    return subprocess.run([*bazel, "test", "//search:all", "//parity:all", "//tests:all"], cwd=root, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
left = 0
if test().returncode:
    sys.exit("the tests fail with no fault in")
for name, what, old, new in M:
    if part not in what:
        continue
    path = root / name
    text = path.read_text()
    if text.count(old) != 1:
        sys.exit(f"{what}: {text.count(old)} times in {name}")
    path.write_text(text.replace(old, new))
    try:
        ran = test()
    finally:
        path.write_text(text)
    # 3: built, and a test failed. Anything else proves nothing.
    seen = ran.returncode == 3
    left += not seen
    print(f"{'found' if seen else 'NOT FOUND'}: {what}" + ("" if ran.returncode in (0, 3) else f" (bazel said {ran.returncode})"), flush=True)
sys.exit(f"{left} not found" if left else "")
