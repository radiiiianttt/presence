#!/bin/bash
set -euo pipefail

if [[ $# -gt 1 || ( $# -eq 1 && "$1" != "--self-test" ) ]]; then
  echo "Usage: $0 [--self-test]" >&2
  exit 2
fi

source_dir="$(cd -- "$(dirname -- "$0")" && pwd)"
build_dir="$(mktemp -d "${TMPDIR:-/tmp}/presence-reactive.XXXXXXXX")"
trap 'rm -r -- "$build_dir"' EXIT

xcrun swiftc -O -swift-version 6 \
  -Xlinker -sectcreate -Xlinker __TEXT -Xlinker __info_plist \
  -Xlinker "$source_dir/voice_meter_info.plist" \
  "$source_dir/voice_meter.swift" -o "$build_dir/voice_meter"

xcrun swiftc -swift-version 6 "$source_dir/watch_voice.swift" -o "$build_dir/watch_voice"

if [[ "${1:-}" == "--self-test" ]]; then
  "$build_dir/voice_meter" --self-test
  exit 0
fi

"$build_dir/watch_voice" --meter "$build_dir/voice_meter"
