#!/bin/sh
# Pins vendor/sharpdx/ to the build of the Sharp-Data-Exchange release TAG at COMMIT and checks it.
# ReleaseIt's `release pin sharpdx` runs it (the products' release.yaml, pins).
#
# TAG is the final one from the start, and only a label: a pre-release is under the tag FROM
# (vX.Y.Z-pre) until it is released. That changes neither its archives nor their IDs, so the pin is
# right before and after it.
#
# refresh.sh builds the macOS and WebAssembly libraries and the header from the commit's source and
# writes TAG, COMMIT and ASSETS (sha256, name and ID of the Linux and Windows archives on GitHub).
# Then each of those archives is downloaded by fetch.sh, which checks it against ASSETS,
# and its header must be the one built here. What the fetches leave beside the committed files
# is removed again.
#
# Usage: tools/sharpdx/pin.sh TAG COMMIT [FROM]
#   COMMIT: the commit FROM names on GitHub; refused if the tag fetched is another one's (a -pre tag moves)
#   FROM: default TAG
set -eu
tag=${1:?usage: tools/sharpdx/pin.sh TAG COMMIT [FROM]}
commit=${2:?usage: tools/sharpdx/pin.sh TAG COMMIT [FROM]}
from=${3:-$tag}
cd "$(dirname "$0")/../.."
dst=vendor/sharpdx
fail() { echo "pin.sh: $*" >&2; exit 1; }

before=$(ls -A "$dst"; echo ASSETS)
tmp=$(mktemp -d)
cleanup() {
    for f in "$dst"/* "$dst"/.[!.]*; do
        [ -e "$f" ] || continue
        printf '%s\n' "$before" | grep -qx "${f##*/}" || rm -f "$f"
    done
    [ ! -f "$tmp/built.h" ] || cp "$tmp/built.h" "$dst/sharpdx.h"
    rm -rf "$tmp"
}
trap cleanup EXIT

SHARPDX_TAG=$tag SHARPDX_COMMIT=$commit SHARPDX_FROM=$from tools/sharpdx/refresh.sh
[ "$(cat "$dst/TAG")" = "$tag" ] || fail "refresh.sh did not write $tag to $dst/TAG"
[ "$(cat "$dst/COMMIT")" = "$commit" ] || fail "refresh.sh did not write $commit to $dst/COMMIT"
cp "$dst/sharpdx.h" "$tmp/built.h"

for p in linux-x86_64 linux-aarch64 windows-x86_64 windows-aarch64; do
    rm -f "$dst/.fetched-$p"
    SHARPDX_PLATFORM=$p tools/sharpdx/fetch.sh >/dev/null
    cmp -s "$tmp/built.h" "$dst/sharpdx.h" || fail "$p: the release's sharpdx.h is not the one built from $from"
    echo "pin.sh: $p archive matches ASSETS and the header"
done
echo "pin.sh: vendor/sharpdx is $tag at $commit"
