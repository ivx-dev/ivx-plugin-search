// SPDX-License-Identifier: AGPL-3.0-only

// The reference of the port: Nina Live's own web search, unchanged (nina-live's websearch with nina-search-plugin's
// plugin, joined as nina-live's app/skills.go joins them), over the cases of a file, with what Google's box answers
// taken from the case. It writes what her model is given, and what Google was asked. Built and run by ../run.sh.
package main

import (
	"bytes"
	"context"
	"encoding/base64"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/http"
	"os"
	"sort"
	"strings"
	"time"

	"github.com/nina-ai-dev/nina-live/websearch"
	"github.com/nina-ai-dev/nina-search-plugin/plugin"
	"github.com/nina-ai-dev/nina-search-plugin/search"
)

type reply struct {
	Status int    `json:"status"` // 0: 200
	Body   string `json:"body"`
	Body64 string `json:"body64"` // one that is no text
	Fill   int    `json:"fill"`   // that many letters in place of the body's %FILL%
	Down   bool   `json:"down"`   // no answer at all
}

type page struct{ URL, Title, Content, Thumbnail string }

type kase struct {
	Name string `json:"name"`
	Lang string `json:"lang"`
	Safe bool   `json:"safe"`
	CX   string `json:"cx"`
	Left *int   `json:"left"` // of today's searches
	// Script and answer stay as they are until a later step has others.
	Steps []struct {
		At     int64  `json:"at"` // seconds from the first
		Query  string `json:"query"`
		Script *reply `json:"script"`
		Answer *reply `json:"answer"`
	} `json:"steps"`
	// Or what several services found, by their names: the merging and the order alone.
	Query string            `json:"query"`
	Lists map[string][]page `json:"lists"`
}

type said struct {
	Status string   `json:"status"`
	Text   string   `json:"text"`
	Asked  []string `json:"asked,omitempty"`
}

type outcome struct {
	Name  string `json:"name"`
	Steps []said `json:"steps"`
}

type box struct {
	script, answer reply
	asked          []string
}

func (b *box) RoundTrip(r *http.Request) (*http.Response, error) {
	b.asked = append(b.asked, r.URL.String())
	what := b.answer
	if strings.HasPrefix(r.URL.Path, "/cse/cse.js") {
		what = b.script
	}
	if what.Down {
		return nil, errors.New("connection refused")
	}
	if what.Status == 0 {
		what.Status = 200
	}
	body := []byte(strings.Replace(what.Body, "%FILL%", strings.Repeat("y", what.Fill), 1))
	if what.Body64 != "" {
		body, _ = base64.StdEncoding.DecodeString(what.Body64)
	}
	return &http.Response{StatusCode: what.Status, Header: http.Header{}, Body: io.NopCloser(bytes.NewReader(body)), Request: r}, nil
}

type host struct {
	search.NativeHost
	settings []byte
	now      *time.Time
}

func (h host) ConfigGet(o []byte) (int, error) { return copy(o, h.settings), nil }
func (h host) Log(string)                      {}
func (h host) Now() time.Time                  { return *h.now }

type fixed struct {
	name string
	list []page
}

func (f fixed) Name() string { return f.name }
func (f fixed) Search(search.Host, string, search.Options, []byte) (out []search.Result, err error) {
	for _, p := range f.list {
		out = append(out, search.Result{URL: p.URL, Title: p.Title, Content: p.Content, Thumbnail: p.Thumbnail})
	}
	return out, nil
}

func run(c kase) (out outcome) {
	out.Name = c.Name
	now := time.Unix(1_800_000_000, 0)
	s := &websearch.Searcher{Now: func() float64 { return float64(now.Unix()) }, Daily: 150}
	if c.Left != nil {
		s.Daily = *c.Left
	}
	call := func(q string) (string, string) { return s.Tool().Call(context.Background(), map[string]any{"query": q}) }
	if c.Lists != nil {
		s.Engine = func(_ context.Context, q string) ([]byte, error) {
			var engines []search.Engine
			for name, l := range c.Lists {
				engines = append(engines, fixed{name, l})
			}
			sort.Slice(engines, func(a, b int) bool { return engines[a].Name() < engines[b].Name() })
			o, err := search.Search(nil, engines, q, search.Options{}, nil)
			if err != nil {
				return nil, err
			}
			return search.AppendJSON(nil, q, o, 10), nil
		}
		status, text := call(c.Query)
		out.Steps = []said{{Status: status, Text: text}}
		return out
	}
	b := &box{}
	settings, _ := json.Marshal(map[string]any{"lang": c.Lang, "safe": c.Safe, "cx": c.CX})
	p := &plugin.Plugin{H: host{search.NativeHost{Client: &http.Client{Transport: b}}, settings, &now}}
	if err := p.Start(); err != nil {
		panic(err)
	}
	s.Engine = func(_ context.Context, q string) ([]byte, error) {
		args, _ := json.Marshal(map[string]any{"query": q, "top": 10}) // app/skills.go
		answer, err := p.Tool("nina_web_search", args)
		return []byte(answer), err
	}
	began := now
	for _, x := range c.Steps {
		now = began.Add(time.Duration(x.At) * time.Second)
		if x.Script != nil {
			b.script = *x.Script
		}
		if x.Answer != nil {
			b.answer = *x.Answer
		}
		b.asked = nil
		status, text := call(x.Query)
		out.Steps = append(out.Steps, said{status, text, b.asked})
	}
	return out
}

func main() {
	var cases []kase
	raw, err := os.ReadFile(os.Args[1])
	if err == nil {
		d := json.NewDecoder(bytes.NewReader(raw))
		d.DisallowUnknownFields()
		err = d.Decode(&cases)
	}
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
	var out []outcome
	for _, c := range cases {
		out = append(out, run(c))
	}
	e := json.NewEncoder(os.Stdout)
	e.SetEscapeHTML(false)
	e.SetIndent("", " ")
	if err := e.Encode(out); err != nil {
		os.Exit(1)
	}
}
