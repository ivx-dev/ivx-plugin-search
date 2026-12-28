#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""The cases that Nina Live's search and this port are run over: parity/cases.py NINA-SEARCH-PLUGIN [--real] > parity/cases.json

Google's answers in them are nina-search-plugin's own test data and variants, all invented. Its searxng-order.json has the
pages of real searches: here its lists keep their order, their services and their pictures, and the pages get invented names.
--real leaves them as they are, for a comparison that is not kept.
"""
import base64, json, pathlib, sys

data = pathlib.Path(sys.argv[1]) / "search/testdata"
real = "--real" in sys.argv
script, element, error = ((data / f).read_text() for f in ("cse.js", "cse-element.js", "cse-error.js"))
second = script.replace("TOKEN-ONE", "TOKEN-TWO").replace("lib0123", "lib0456")
out = []


def body(results, **more):
    return "/*O_o*/\n_(" + json.dumps({"cursor": {}, "results": results, **more}, ensure_ascii=False) + ");"


def one(url="https://www.a.example/page", title="A title", content="Its words.", picture=None):
    r = {"unescapedUrl": url, "titleNoFormatting": title, "contentNoFormatting": content}
    if picture:
        r["richSnippet"] = {"cseThumbnail": {"src": picture}}
    return r


def case(name, answer, query="heat pump", **more):
    out.append({"name": name, **more, "steps": [{"query": query, "script": {"body": script}, "answer": answer if isinstance(answer, dict) else {"body": answer}}]})


def steps(name, *all, **more):
    out.append({"name": name, **more, "steps": list(all)})


# nina-search-plugin's tests, by their inputs
case("its answer, its box's id", element, "heat pump & you", cx="partner-pub-0000000000000000:test")
steps("the token is kept for an hour",
      {"query": "heat pump & you", "script": {"body": script}, "answer": {"body": element}},
      {"at": 10, "query": "again", "script": {"body": second}}, {"at": 3599, "query": "nearly"}, {"at": 3600, "query": "later"})
steps("its error, and a new token after it",
      {"query": "q", "script": {"body": script}, "answer": {"body": error}},
      {"at": 1, "query": "q", "script": {"body": second}, "answer": {"body": element}})
out.append({"name": "two services merged", "query": "q", "lists": {
    "a": [{"url": "http://example.org/one", "title": "One", "content": "short"}, {"url": "https://example.org/two", "title": "Two"},
          {"url": "https://example.org/three", "title": "Three", "thumbnail": "p"}, {"url": "https://www.example.org/three/", "title": "Another three"}],
    "b": [{"url": "https://example.org/three", "title": "Three, in full", "content": "three's longer text"},
          {"url": "https://example.org/one", "title": "One", "content": "a longer description"},
          {"url": "https://example.org/four", "title": "Four", "thumbnail": "p"}]}})
out.append({"name": "a page of results, grouped", "query": "q", "lists": {"e": [
    {"url": u, "title": u, "thumbnail": "x" if u[0] == "p" else ""} for u in ("p1", "a", "b", "p2", "p3", "c")]}})
case("quotes and brackets", body([one("https://a.example/?x=1&y=<2>", '"Quoted" \\ title', "line\none ")]), 'q "x"')
case("the query's letters", element, "ă b&c/~ 100% +1 #x")
for n, c in enumerate(json.loads((data / "searxng-order.json").read_text())):
    lists, names = {}, {}
    for i, r in enumerate(c["results"]):
        url, title = r["url"], r["title"]
        if not real:
            scheme, rest = url.split("://", 1)
            url, title = f"{scheme}://{'www.' if rest.startswith('www.') else ''}site{i}.example/page/{i}", f"Page {i}"
        for e, p in zip(r["engines"], r["positions"]):
            lists.setdefault(e, []).append((p, {"url": url, "title": title, "thumbnail": "x" if r["thumbnail"] else ""}))
    out.append({"name": f"in SearXNG's order, {n + 1}", "query": c["query"] if real else f"question {n + 1}",
                "lists": {e: [r for _, r in sorted(l, key=lambda x: x[0])] for e, l in lists.items()}})

# nothing, and what is no answer
case("no results", body([]))
case("no list of results", "_({});")
case("results that are no list", '_({"results": 3});')
case("results without an address", body([{"titleNoFormatting": "no address"}, one(url="")]))
case("an empty answer", "")
case("a page and no answer", "<!DOCTYPE html><html><body>Sorry...</body></html>")
case("a page with a script", "<html><script>x = {a: 1};</script></html>")
case("cut short", element[:300])
case("something after the answer", '_({"results": [{"unescapedUrl": "https://a.example/", "titleNoFormatting": "T"}]}); done({});')
case("an error without a message", '_({"error": {"code": 500, "message": ""}, "results": [{"unescapedUrl": "https://a.example/", "titleNoFormatting": "T"}]});')
case("an error with results", '_({"error": {"code": 500, "message": "No"}, "results": [{"unescapedUrl": "https://a.example/", "titleNoFormatting": "T"}]});')
for q in ("", "   ", "\n\t"):
    case(f"an empty question {q!r}", element, q)

# refused, unreachable, and the token's renewal
for status in (400, 403, 429, 500, 503):
    steps(f"HTTP {status}, then well", {"query": "q", "script": {"body": script}, "answer": {"status": status, "body": "Sorry"}},
          {"at": 1, "query": "q", "script": {"body": second}, "answer": {"body": element}})
steps("no answer, then well with the same token", {"query": "q", "script": {"body": script}, "answer": {"down": True}},
      {"at": 1, "query": "q", "script": {"body": second}, "answer": {"body": element}})
steps("no answer after what is no answer", {"query": "q", "script": {"body": script}, "answer": {"body": "Sorry"}},
      {"at": 1, "query": "q", "script": {"body": second}, "answer": {"body": element}})
steps("the script refused, down, without a token, then well", {"query": "q", "script": {"status": 403, "body": "x"}, "answer": {"body": element}},
      {"at": 1, "query": "q", "script": {"down": True}}, {"at": 2, "query": "q", "script": {"body": "a page"}}, {"at": 3, "query": "q", "script": {"body": script}})
steps("a token that ran out", {"query": "q", "script": {"body": script}, "answer": {"body": element}},
      {"at": 1800, "query": "q", "script": {"body": second}, "answer": {"status": 403, "body": "expired"}},
      {"at": 1801, "query": "q", "answer": {"body": element}})
case("larger than 512 KiB", {"body": body([one(), {"filler": "%FILL%"}]), "fill": 512 << 10})
case("nearly 512 KiB", {"body": body([one(), {"filler": "%FILL%"}]), "fill": 511 << 10})
steps("today's searches used up", {"query": "one", "script": {"body": script}, "answer": {"body": body([])}}, {"at": 1, "query": "two", "answer": {"body": element}},
      {"at": 2, "query": "three"}, {"at": 3, "query": "four"}, {"at": 86400 * 2, "query": "five"}, left=2)

# the person's settings
case("another language, safe", element, lang="de", safe=True)
case("a box's id with spaces around", element, cx="  other:box ")

# letters
case("entities stay as they came", body([one(title="Q&amp;A &#8212; &lt;b&gt; &nbsp;x", content="Tom &amp; Jerry&#39;s &hellip;")]))
case("other letters", body([one("https://пример.example/страница?q=б", "Тепловой насос — что это?", "Тепловой насос\nпереносит  тепло."),
                            one("https://例え.example/ヒートポンプ", "ヒートポンプとは", "熱を　運ぶ。"), one("https://a.example/ar", "المضخة الحرارية", "تنقل الحرارة"),
                            one("https://a.example/smile", "😀 Pumps 🇷🇴", "👩‍👩‍👧 é")]), "Что такое тепловой насос?")
case("a question with marks that are not seen", element, "می‌خواهم\u00a0\u00ad\u200d\u2028\ufeff 👩‍👧 \x01\x7f \\ \"it\"\t—　end")
case("spaces of every kind", body([one(title="\u00a0\u2003 A\u00a0  title\n on two lines \u3000", content="\u0085a\u00a0b\u1680c\u2000\u200ad\u2028e\u2029f\u202fg\u205fh\u3000i\u200bj\v\f k\u001f l ")]))
case("a question with spaces around", element, "  heat   pump \u00a0")
raw = body([one(title="B\u00e4d A half: \u20ac.", content="x")]).encode().replace("ä".encode(), b"\xe4").replace("€".encode(), b"\xe2\x82")
case("letters that are broken", {"body64": base64.b64encode(raw).decode()})
case("half a pair", '_({"results": [{"unescapedUrl": "https://a.example/", "titleNoFormatting": "a\\ud83d b\\ude00 \\ud83d\\ude00 \\\\ud83d \\u0041", "contentNoFormatting": "\\ud83dx\\ud83d"}]});')
case("values that are no text", '_({"results": [{"unescapedUrl": "https://a.example/", "titleNoFormatting": 7, "contentNoFormatting": null}, {"unescapedUrl": null}, {"unescapedUrl": "https://b.example/", "titleNoFormatting": true}, 7, null]});')

# long, many, the same
case("long texts", body([one(title="T" * 300, content="word " * 200, url="https://a.example/" + "p/" * 300), one("https://b.example/", "B", "ж" * 700)]))
case("a text longer than 4096 bytes is none", body([one(title="T" * 4097, content="c" * 4096), one("https://b.example/" + "x" * 4090, "gone"), one("https://c.example/", "C", "ж" * 2049)]))
case("more than five, more than ten", body([one(f"https://s{i}.example/{i}", f"Title {i}", f"Words {i}.") for i in range(12)]))
case("exactly five", body([one(f"https://s{i}.example/{i}", f"Title {i}") for i in range(5)]))
case("one page twice", body([one("http://a.example/x", "Short", "less"), one("https://b.example/", "B"), one("https://a.example/x", "The longer title", "the fuller words")]))
case("nearly the same page", body([one("https://a.example/x"), one("https://www.a.example/x"), one("https://a.example/x/"), one("https://a.example/x#part"), one("https://a.example/x?")]))
case("with pictures", body([one(f"https://s{i}.example/", f"T{i}", picture="https://p.example/" if i in (0, 3, 4, 11) else None) for i in range(12)]))
case("ten with pictures", body([one("https://p.example/", "P", picture="x"), one("https://plain.example/", "Plain")] +
                               [one(f"https://p{i}.example/", f"P{i}", picture="x") for i in range(10)]))

# where the two are known to differ (differences.json)
case("longer than the message", body([one(f"https://s{i}.example/", f"T{i}", "w" * 3000) for i in range(3)]))
case("a letter that is none", body([one(title="a\0b")]).replace("\0", "\\u0000"))
case("a code point that is nobody's", element, "a\u0378b")
case("a number with an end of its own", '_({"results": [{"unescapedUrl": "https://a.example/", "titleNoFormatting": 1.50}]});')

# whose page it is
urls = ["https://www.a.example:8443/x", "https://me:pw@b.example/x", "http://www.www.example", "https://WWW.A.example/", "HTTPS://Www.b.example/", "//c.example/x",
        "d.example/x", "/only/a/path", "mailto:me@e.example", "https:///nohost", "https://[2001:db8::1]:80/x", "https://a.example/100%-wool", "https://a.example/ok%20x?bad=%zz",
        "https://a.example/#50%", "https://a.example/a b", "https://a b.example/", "https://a.example:port/", "https://a.example:/", "https://a.example\\x/", "a:b:c",
        "1a:b", ":x", "https://a%41.example/", "https://a%c3%a9.example/", "https://a.example?x=/y@z", "https://a@b@c.example/", "https://a.example/\x7f", "https://a.example/ü",
        "https://[::1/", "https://::1/", "https://a\"b.example/", "https://a<b>.example/", "https://a|b.example/", "https://a^b.example/", "https://m e@a.example/", "x y/z:1", "?a:b", "#", "*",
        "https://a.example:80:90/", "https://[fe80::1%25en0]/", "https://[::1]x/", "http+x.y-z://q.example/", "h_t://q.example/", "https://user%zz@a.example/"]
for i in range(0, len(urls), 5):
    case(f"whose page it is, {i // 5 + 1}", body([one(u, f"T{i + k}") for k, u in enumerate(urls[i:i + 5])]))

json.dump(out, sys.stdout, ensure_ascii=False, indent=0)
print()
