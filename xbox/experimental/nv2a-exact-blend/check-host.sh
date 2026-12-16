#!/bin/sh
set -eu
here=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT INT TERM
${CC:-cc} -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined "$here/host-test.c" -o "$tmp/test"
"$tmp/test"
${CC:-cc} -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined "$here/ramp-test.c" -o "$tmp/ramp"
"$tmp/ramp"
${CC:-cc} -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined "$here/profile-test.c" -o "$tmp/profile"
"$tmp/profile"
${CC:-cc} -std=c11 -O2 -Wall -Wextra -Werror -fsanitize=undefined "$here/retire-test.c" -o "$tmp/lease"
"$tmp/lease"
