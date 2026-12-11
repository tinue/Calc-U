#!/bin/sh
# Downloads a prebuilt libsharpdx (+ header) from a Sharp-Data-Exchange
# GitHub release and vendors it in vendor/sharpdx/, so the products' program
# loaders (the calcu_sharpdx target, vendor/sharpdx/CMakeLists.txt) build on
# Linux and Windows without a Rust toolchain.
#
# Counterpart to tools/sharpdx/refresh.sh, which builds the committed macOS
# and WebAssembly libraries from a release's source. The files this writes
# are NOT meant to be committed (.gitignore): a local/CI-only build
# artifact, fetched again when vendor/sharpdx/TAG names another release.
#
# Usage: tools/sharpdx/fetch.sh   (from anywhere)
# Env vars:
#   SHARPDX_TAG       release tag to fetch (default: vendor/sharpdx/TAG, the
#                     release the committed libraries are built from)
#   SHARPDX_PLATFORM  override auto-detected platform: linux-x86_64,
#                     linux-aarch64, windows-x86_64, or windows-aarch64
#                     (the release archive names' spelling); macos-<arch>
#                     fetches nothing (the committed binary)
#
# Writes:
#   vendor/sharpdx/sharpdx.h                 (header)
#   vendor/sharpdx/libsharpdx-linux.a        (Linux)
#   vendor/sharpdx/sharpdx.lib               (Windows)
#   vendor/sharpdx/native-libs-windows.txt   (Windows -- see
#     vendor/sharpdx/CMakeLists.txt: the Windows system import libs (ws2_32, etc)
#     Rust's std needs, straight from rustc's own --print=native-static-libs
#     for that build, not a hand-maintained guess.)
#
# The release libs are sharpdx-ffi with the feature `asm` (the same build
# as refresh.sh's): no serial transport, so there's no libudev (Linux) or
# crate-vendored Windows import lib to link or vendor.
#
# The two library filenames are platform-specific on purpose, so a fetch
# here can never collide with -- or dirty the git status of -- the
# committed macOS libsharpdx.a. sharpdx.h is the tracked header: the fetched
# release's header is the same as the committed one when SHARPDX_TAG is the
# TAG's release; with another tag, don't commit the changed header
# (`git checkout -- vendor/sharpdx/sharpdx.h` reverts it).
set -eu
cd "$(dirname "$0")/../.."
REPO_ROOT=$(pwd)
DST="$REPO_ROOT/vendor/sharpdx"
TAG=${SHARPDX_TAG:-$(cat "$DST/TAG")}

detect_platform() {
  os=$(uname -s)
  arch=$(uname -m)
  case "$os" in
    Linux)
      case "$arch" in
        x86_64) echo linux-x86_64 ;;
        aarch64|arm64) echo linux-aarch64 ;;
        *) echo "fetch.sh: unsupported Linux arch '$arch'" >&2; exit 1 ;;
      esac
      ;;
    MINGW*|MSYS*|CYGWIN*)
      # Git Bash / MSYS on a Windows CI runner (`shell: bash` in Actions).
      # PROCESSOR_ARCHITECTURE is what the *shell process* sees, not the
      # build target: an x64 Git Bash under emulation on Windows ARM64
      # (as on GitHub's windows-11-arm image) reports AMD64. So the
      # desktop jobs (.github/workflows/qt-desktop.yml) set
      # SHARPDX_PLATFORM to the platform they build for; do the same when
      # cross-compiling.
      case "${PROCESSOR_ARCHITECTURE:-}${PROCESSOR_ARCHITEW6432:-}" in
        *ARM64*) echo windows-aarch64 ;;
        *)       echo windows-x86_64 ;;
      esac
      ;;
    Darwin)
      echo "fetch.sh: macOS already has a committed binary -- use tools/sharpdx/refresh.sh instead" >&2
      exit 1
      ;;
    *)
      echo "fetch.sh: unsupported OS '$os'" >&2; exit 1 ;;
  esac
}

PLATFORM=${SHARPDX_PLATFORM:-$(detect_platform)}
case "$PLATFORM" in
  linux-x86_64|linux-aarch64)     EXT=tar.gz ;;
  windows-x86_64|windows-aarch64) EXT=zip ;;
  macos-*) echo "fetch.sh: macOS links the committed libsharpdx.a; nothing to fetch"; exit 0 ;;
  *) echo "fetch.sh: unknown platform '$PLATFORM'" >&2; exit 1 ;;
esac

ARCHIVE="sharpdx-${PLATFORM}.${EXT}"
URL="https://github.com/tinue/Sharp-Data-Exchange/releases/download/${TAG}/${ARCHIVE}"
case "$PLATFORM" in
  windows-*) LIB="$DST/sharpdx.lib" ;;
  linux-*)   LIB="$DST/libsharpdx-linux.a" ;;
esac

# The stamp names the release the vendored library came from: a library of
# an earlier TAG (a CI cache, ci/linux's volume) is fetched again.
STAMP="$DST/.fetched-$PLATFORM"
if [ -f "$LIB" ] && [ "$(cat "$STAMP" 2>/dev/null)" = "$TAG" ]; then
  echo "fetch.sh: up to date: $PLATFORM sharpdx ($TAG)"
  exit 0
fi

# The archives' sha256 are pinned for the TAG's release only (refresh.sh
# writes them); another SHARPDX_TAG is fetched unchecked.
SHA=
if [ "$TAG" = "$(cat "$DST/TAG")" ]; then
  SHA=$(awk -v a="$ARCHIVE" '$2 == a {print $1}' "$DST/SHA256SUMS")
  [ -n "$SHA" ] || { echo "fetch.sh: no sha256 for $ARCHIVE in $DST/SHA256SUMS" >&2; exit 1; }
fi

. "$REPO_ROOT/tools/download_common.sh"

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

echo "fetch.sh: downloading $URL"
download "$URL" "$WORK/$ARCHIVE" "$SHA"

cd "$WORK"
case "$EXT" in
  tar.gz) tar xzf "$ARCHIVE" ;;
  zip)
    # Without unzip, Windows' own tar.exe (bsdtar) reads zip; the tar first
    # on Git Bash's PATH is GNU tar, which does not.
    wintar=
    [ -n "${SYSTEMROOT:-}" ] && command -v cygpath >/dev/null 2>&1 &&
      wintar="$(cygpath -u "$SYSTEMROOT")/System32/tar.exe"
    if command -v unzip >/dev/null 2>&1; then unzip -q "$ARCHIVE"
    elif [ -n "$wintar" ] && [ -x "$wintar" ]; then "$wintar" xf "$ARCHIVE"
    else echo "fetch.sh: no unzip, and no Windows tar.exe, to unpack $ARCHIVE" >&2; exit 1
    fi
    ;;
esac

STAGE="$WORK/sharpdx-${PLATFORM}"
mkdir -p "$DST"
cp "$STAGE/include/sharpdx.h" "$DST/sharpdx.h"

case "$PLATFORM" in
  windows-*)
    cp "$STAGE/lib/sharpdx.lib" "$DST/sharpdx.lib"
    cp "$STAGE/lib/native-libs-windows.txt" "$DST/native-libs-windows.txt"
    ;;
  linux-*)
    cp "$STAGE/lib/libsharpdx.a" "$DST/libsharpdx-linux.a"
    ;;
esac

echo "$TAG" > "$STAMP"
echo "fetch.sh: vendored $PLATFORM sharpdx ($TAG) into $DST"
ls -l "$DST"
