#!/bin/sh
# Pins vendor/sharpdx/ to the Sharp-Data-Exchange release TAG at COMMIT and checks it. ReleaseIt's
# `release pin sharpdx` runs it (the products' release.yaml, pins).
#
# refresh.sh builds the macOS and WebAssembly libraries and the header from the tag's source and
# writes TAG, COMMIT and SHA256SUMS (the digests GitHub records for the Linux and Windows archives).
# Then each of those archives is downloaded by fetch.sh, which checks it against SHA256SUMS,
# and its header must be the one built here. What the fetches leave beside the committed files
# is removed again.
#
# Usage: tools/sharpdx/pin.sh TAG COMMIT
#   COMMIT: the commit TAG names on GitHub; refused if the tag fetched is another one's (a -pre tag moves)
set -eu
tag=${1:?usage: tools/sharpdx/pin.sh TAG COMMIT}
commit=${2:?usage: tools/sharpdx/pin.sh TAG COMMIT}
cd "$(dirname "$0")/../.."
dst=vendor/sharpdx
fail() { echo "pin.sh: $*" >&2; exit 1; }

before=$(ls -A "$dst")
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

SHARPDX_TAG=$tag SHARPDX_COMMIT=$commit tools/sharpdx/refresh.sh
[ "$(cat "$dst/TAG")" = "$tag" ] || fail "refresh.sh did not write $tag to $dst/TAG"
[ "$(cat "$dst/COMMIT")" = "$commit" ] || fail "refresh.sh did not write $commit to $dst/COMMIT"
cp "$dst/sharpdx.h" "$tmp/built.h"

for p in linux-x86_64 linux-aarch64 windows-x86_64 windows-aarch64; do
    rm -f "$dst/.fetched-$p"
    SHARPDX_PLATFORM=$p tools/sharpdx/fetch.sh >/dev/null
    cmp -s "$tmp/built.h" "$dst/sharpdx.h" || fail "$p: the release's sharpdx.h is not the one built from $tag"
    echo "pin.sh: $p archive matches SHA256SUMS and the header"
done
echo "pin.sh: vendor/sharpdx is $tag at $commit"
