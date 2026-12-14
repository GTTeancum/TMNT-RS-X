#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Optional: leaves the original Xbox CPU build and nxdk checkout untouched.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd); xbox=$(cd "$here/../.." && pwd)
root=$(cd "$xbox/.." && pwd)
if [[ $# != 1 ]]; then echo "Usage: NXDK_DIR=/path/to/nxdk bash $0 /path/to/new-build-directory" >&2; exit 2; fi
: "${NXDK_DIR:?Set NXDK_DIR to the revision listed in xbox/README.md}"
mkdir "$1"; build=$(cd "$1" && pwd)
# The normal Xbox platform patch, menu/state machine and 60 shared units stay unchanged.
python3 -B "$xbox/tools/prepare.py" --root "$root" --stage "$build/stage"
python3 -B "$here/stage-platform.py" "$xbox" "$build/platform"
bash "$build/platform/tools/build.sh" "$build" "$root"
