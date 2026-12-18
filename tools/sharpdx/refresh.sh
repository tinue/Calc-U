#!/bin/sh
# Builds libsharpdx (Sharp-Data-Exchange's C ABI) from the commit of a
# Sharp-Data-Exchange release and vendors it in vendor/sharpdx/: the macOS static library
# (libsharpdx.a), the WebAssembly one (libsharpdx-wasm.a) and the header
# (sharpdx.h). Every product with a program loader links them (the
# calcu_sharpdx target, vendor/sharpdx/CMakeLists.txt).
#
# Usage (from anywhere):
#   tools/sharpdx/refresh.sh              # the commit in vendor/sharpdx/COMMIT, arm64
#   tools/sharpdx/refresh.sh --universal  # arm64 + x86_64, lipo'd fat archive
#   SHARPDX_TAG=v0.3.7 tools/sharpdx/refresh.sh   # another release; writes TAG, COMMIT and ASSETS
#   SHARPDX_FROM=v0.3.7-pre               # with it: the tag that release is under now (default: SHARPDX_TAG)
#   SHARPDX_COMMIT=<full hash>            # with it: refuse a tag that names another commit
#   tools/sharpdx/refresh.sh --checkout   # the checkout as it is (developing
#                                         # sde; not for a commit)
#   tools/sharpdx/refresh.sh --local PATH [--wasm]
#                                         # the sde checkout PATH as it is, with
#                                         # the cuasm its tools/pin-cuasm.sh
#                                         # --local named, into the git-ignored
#                                         # build/sharpdx-local/ (lib,
#                                         # include/sharpdx/sharpdx.h; the wasm lib
#                                         # only with --wasm). The products build
#                                         # it with CALCU_SHARPDX_DIR
#                                         # (tools/run_qt.sh N --local); ReleaseIt's
#                                         # `release train --local` runs both
#
# The commit is built in a temporary worktree of the Sharp-Data-Exchange
# checkout (SHARPDX_SRC, default the sibling ~/Development/sharp/common/…),
# so what is vendored is the release's source, whatever branch the checkout
# is on. Needs rustup's toolchain with the targets aarch64-apple-darwin
# (x86_64-apple-darwin for --universal) and wasm32-unknown-emscripten, and
# emcc on the PATH, and gh (the release's archives: their sha256 and IDs, ASSETS).
# Commit the changed vendor/sharpdx/ files after.
set -e
cd "$(dirname "$0")/../.."
REPO_ROOT=$(pwd)
DST="$REPO_ROOT/vendor/sharpdx"
SRC=${SHARPDX_SRC:-$REPO_ROOT/../../sharp/common/Sharp-Data-Exchange}
TAG=${SHARPDX_TAG:-$(cat "$DST/TAG")}
UNIVERSAL=0
CHECKOUT=0
LOCAL=0
WASM=1
while [ $# -gt 0 ]; do
  case "$1" in
    --universal) UNIVERSAL=1 ;;
    --checkout) CHECKOUT=1 ;;
    --local)
      [ $# -ge 2 ] || { echo "refresh.sh: --local needs the sde checkout's path" >&2; exit 2; }
      LOCAL=1 CHECKOUT=1 WASM=0 SRC=$(cd "$2" && pwd) DST="$REPO_ROOT/build/sharpdx-local"
      shift ;;
    --wasm) WASM=1 ;;
    *) echo "refresh.sh: unknown option $1" >&2; exit 2 ;;
  esac
  shift
done
mkdir -p "$DST"

if [ ! -d "$SRC/.git" ] && [ ! -f "$SRC/.git" ]; then
  echo "Sharp-Data-Exchange checkout not found at $SRC" >&2
  echo "(set SHARPDX_SRC=/path/to/Sharp-Data-Exchange to override)" >&2
  exit 1
fi

if [ $CHECKOUT = 1 ]; then
  BUILD="$SRC"
else
  if [ -n "${SHARPDX_TAG:-}" ]; then
    FROM=${SHARPDX_FROM:-$TAG}
    # Forced: a -pre tag moves when its pre-release is cut again.
    git -C "$SRC" fetch -q -f origin "refs/tags/$FROM:refs/tags/$FROM" || echo "refresh.sh: fetching $FROM failed; using the local one" >&2
    git -C "$SRC" rev-parse -q --verify "refs/tags/$FROM" >/dev/null || {
      echo "refresh.sh: $SRC has no tag $FROM" >&2; exit 1; }
    COMMIT=$(git -C "$SRC" rev-parse "refs/tags/$FROM^{commit}")
    [ "${SHARPDX_COMMIT:-$COMMIT}" = "$COMMIT" ] || {
      echo "refresh.sh: $FROM is at $COMMIT in $SRC, not at $SHARPDX_COMMIT" >&2; exit 1; }
  else
    # The pinned build again. TAG is only its version's name.
    COMMIT=$(cat "$DST/COMMIT")
    git -C "$SRC" cat-file -e "$COMMIT^{commit}" 2>/dev/null || git -C "$SRC" fetch -q origin "$COMMIT"
  fi
  BUILD=$(mktemp -d)/sharpdx-$TAG
  git -C "$SRC" worktree add -q --detach "$BUILD" "$COMMIT"
  trap 'git -C "$SRC" worktree remove --force "$BUILD"' EXIT
  # The keyword table is a submodule (Sharp-BASIC-Ref).
  git -C "$BUILD" submodule update -q --init --recursive
fi
cd "$BUILD"
# Copies only what changed: an unchanged library or header keeps its time, so
# the products' build has nothing to redo.
put() { cmp -s "$1" "$2" || cp "$1" "$2"; }
# Local: through sde's tools/build-local.sh, which applies the cuasm patch of its
# tools/pin-cuasm.sh --local (and leaves its Cargo.lock as it was).
CARGO=cargo
if [ $LOCAL = 1 ] && [ -x tools/build-local.sh ]; then
  CARGO=tools/build-local.sh
fi

# Calc-U's macOS minimum (the root CMakeLists.txt's CMAKE_OSX_DEPLOYMENT_TARGET),
# so `ld` doesn't warn about objects built for a newer macOS.
export MACOSX_DEPLOYMENT_TARGET=${MACOSX_DEPLOYMENT_TARGET:-15.8}

# The C library only (the workspace's sharpdx-ffi crate: no serial, audio or
# sde code), with the feature `asm` (cuasm's decoder, cuasm_decode and
# cuasm_version): the same build the release archives ship.
CARGO_FLAGS="--release -p sharpdx-ffi --features asm"

# Refuse a library whose objects claim a newer macOS than the deployment
# target. Not every Rust toolchain ships std built for rustc's default
# (11.0): one whose std was compiled on the build machine stamps every std
# object with that machine's macOS, and the app's link then warns "built
# for newer 'macOS' version". Use rustup's toolchain.
check_minos() {
  newest=$(otool -l "$1" | awk '$1 == "minos" {print $2}' | sort -uV | tail -1)
  if [ -z "$newest" ]; then
    echo "$1: no minos found (otool -l)" >&2
    exit 1
  fi
  top=$(printf '%s\n%s\n' "$MACOSX_DEPLOYMENT_TARGET" "$newest" | sort -V | tail -1)
  if [ "$top" != "$MACOSX_DEPLOYMENT_TARGET" ]; then
    echo "$1: objects built for macOS $newest, newer than $MACOSX_DEPLOYMENT_TARGET -- not vendoring it" >&2
    echo "(rustc: $(command -v rustc), $(rustc -V))" >&2
    exit 1
  fi
}

$CARGO build $CARGO_FLAGS --target aarch64-apple-darwin
check_minos target/aarch64-apple-darwin/release/libsharpdx.a
if [ $UNIVERSAL = 1 ]; then
  $CARGO build $CARGO_FLAGS --target x86_64-apple-darwin
  check_minos target/x86_64-apple-darwin/release/libsharpdx.a
  lipo -create target/aarch64-apple-darwin/release/libsharpdx.a \
               target/x86_64-apple-darwin/release/libsharpdx.a -output "$DST/libsharpdx.a"
else
  put target/aarch64-apple-darwin/release/libsharpdx.a "$DST/libsharpdx.a"
fi

# WebAssembly: only the static library (the crate's cdylib output is skipped).
if [ $WASM = 1 ]; then
  $CARGO rustc $CARGO_FLAGS --lib --target wasm32-unknown-emscripten --crate-type staticlib
  put target/wasm32-unknown-emscripten/release/libsharpdx.a "$DST/libsharpdx-wasm.a"
fi

if [ $LOCAL = 1 ]; then
  # Found before vendor/sharpdx's (vendor/sharpdx/CMakeLists.txt).
  mkdir -p "$DST/include/sharpdx"
  put include/sharpdx.h "$DST/include/sharpdx/sharpdx.h"
  echo "refresh.sh: built the checkout $SRC as it is ($(git describe --always --dirty)) into $DST" >&2
else
  put include/sharpdx.h "$DST/sharpdx.h"
fi
if [ $LOCAL = 1 ]; then
  :
elif [ $CHECKOUT = 1 ]; then
  echo "refresh.sh: built the checkout as it is ($(git describe --always --dirty)); don't commit it" >&2
elif [ -n "${SHARPDX_TAG:-}" ]; then
  echo "$TAG" > "$DST/TAG"
  echo "$COMMIT" > "$DST/COMMIT"
  # The release's Linux and Windows archives, which tools/sharpdx/fetch.sh
  # downloads: the sha256 GitHub records, name, and asset ID.
  gh release view "$FROM" -R tinue/Sharp-Data-Exchange --json assets \
    -q '.assets[] | select(.name | test("^sharpdx-(linux|windows)-")) | (.digest | ltrimstr("sha256:")) + "  " + .name + "  " + (.apiUrl | split("/") | last)' \
    > "$DST/ASSETS"
  [ "$(grep -Ec '^[0-9a-f]{64}  [^ ]+  [0-9]+$' "$DST/ASSETS")" -eq 4 ] || {
    echo "refresh.sh: the release $FROM lacks archives or their digests (gh release view)" >&2; exit 1; }
fi

echo "refreshed $DST ($TAG):"
lipo -info "$DST/libsharpdx.a"
ls -l "$DST"
