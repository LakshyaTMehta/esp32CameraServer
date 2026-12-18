#!/usr/bin/env bash
# Build the firmware and flash it to a device over WiFi (needs ota_http on the device).
# Usage: scripts/deploy.sh <ip> [--no-build]
#        BOARD=<name> scripts/deploy.sh <ip>     # build for a board other than the default
set -euo pipefail

IP="${1:?usage: $0 <ip> [--no-build]}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BUILD="$ROOT/build"

say()  { printf '\033[1;34m==>\033[0m %s\n' "$*"; }
fail() { printf '\033[1;31mFAIL:\033[0m %s\n' "$*" >&2; exit 1; }
# The device's API key (CONFIG_HTTP_API_KEY) comes from the build config; empty = none.
api_key() { sed -n 's/^CONFIG_HTTP_API_KEY="\(.*\)"$/\1/p' "$BUILD/sdkconfig" 2>/dev/null; }
# The key goes to curl in a file (-H @file), not on its command line, where `ps` shows it
HDR="$(mktemp)"; trap 'rm -f "$HDR"' EXIT
auth() { local k; k="$(api_key)"; [[ -n "$k" ]] && { printf 'X-Api-Key: %s\n' "$k" >"$HDR"; printf '%s\n' -H "@$HDR"; }; return 0; }
version() { local -a h; mapfile -t h < <(auth); curl -fsS --max-time 3 "${h[@]}" "http://$IP/version" 2>/dev/null; }

say "Checking $IP"
before="$(version)" || fail "no response from http://$IP/version (offline, or firmware without OTA? flash once over USB: idf.py flash)"
echo "    running: $before"

if [[ "${2:-}" != "--no-build" ]]; then
    say "Building${BOARD:+ for $BOARD}"
    (cd "$ROOT" && nix develop --command idf.py ${BOARD:+-DBOARD="$BOARD"} build >/dev/null) \
        || fail "build failed (run 'idf.py build' in the dev shell to see why)"
fi

# Binary names come from the project() name, so read them from the build
desc="$BUILD/project_description.json"
[[ -f "$desc" ]] || fail "no build found in $BUILD"
app="$(sed -n 's/.*"app_elf": *"\(.*\)\.elf".*/\1/p' "$desc")"
BIN="$BUILD/$app.bin"
expected="$(sha256sum "$BUILD/$app.elf" | cut -d" " -f1)"

say "Uploading $app.bin ($(du -h "$BIN" | cut -f1)) to $IP"
mapfile -t AUTH < <(auth)
reply="$(curl -fS --progress-bar --max-time 300 -X POST "${AUTH[@]}" \
    -H 'Content-Type: application/octet-stream' \
    --data-binary @"$BIN" "http://$IP/update")" || fail "upload rejected or interrupted"
echo "    device: $reply"

say "Waiting for reboot"
sleep 3
for _ in $(seq 1 30); do
    if after="$(version)"; then
        echo "    running: $after"
        got="$(sed -n 's/.*"elf_sha256":"\([0-9a-f]*\)".*/\1/p' <<<"$after")"
        [[ -n "$got" && "$expected" == "$got"* ]] && { say "Deploy OK"; exit 0; }
        fail "device came back with a different build (expected ${expected:0:16}); it may have rolled back"
    fi
    sleep 2
done
fail "device did not come back within 60s"
