#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Nina Live's search over the cases of a file: parity/run.sh NINA-LIVE NINA-SEARCH-PLUGIN [CASES] > EXPECTED
# The two are checkouts (their commits are what is run, not what is changed in them); neither is written to. No network:
# Google's answers are the cases', and Go's modules are those already on this machine.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
cases=$(realpath "${3:-$here/cases.json}")
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/live" "$work/plugin"
git -C "$1" archive HEAD | tar x -C "$work/live"
git -C "$2" archive HEAD | tar x -C "$work/plugin"
mkdir "$work/live/cmd/search-parity"
cp "$here/reference/main.go" "$work/live/cmd/search-parity/"
cd "$work/live"
export GOPROXY=off GOWORK=off GOFLAGS=-mod=mod GONOSUMDB="*" CGO_ENABLED=0
go mod edit -require github.com/nina-ai-dev/nina-search-plugin@v0.0.0 -replace "github.com/nina-ai-dev/nina-search-plugin=$work/plugin"
go run ./cmd/search-parity "$cases"
