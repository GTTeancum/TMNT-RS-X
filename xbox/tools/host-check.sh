#!/usr/bin/env bash
# Synthetic fixtures only. No game data, SDK or emulator required.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cc=${CC:-cc}
"$cc" -std=gnu11 -O2 -Wall -Wextra -Werror render/presenter-test.c -o "$tmp/presenter"
"$tmp/presenter"
"$cc" -std=gnu11 -O2 -Wall -Wextra -Werror render/presenter-cache-test.c -o "$tmp/presenter-cache"
"$tmp/presenter-cache"
"$cc" -std=gnu11 -O2 -Wall -Wextra -Werror -Iinclude sound/test_ndsp.c -o "$tmp/audio"
"$tmp/audio"
"$cc" -std=gnu11 -O2 -Wall -Wextra -Werror sound/aci-tests/ring-test.c -o "$tmp/ring"
"$tmp/ring"
