#!/bin/sh
# Downloads a prebuilt libsharpdx (+ header) from a Sharp-Data-Exchange
# GitHub release and vendors it in vendor/sharpdx/, so the products' program
# loaders (the calcu_sharpdx target, vendor/sharpdx/CMakeLists.txt) build on
# Linux and Windows without a Rust toolchain.
#
# Counterpart to tools/sharpdx/refresh.sh, which builds the committed macOS
# and WebAssembly libraries from a release's source. The files this writes
# are NOT meant to be committed (.gitignore): a local/CI-only build
# artifact, fetched again when vendor/sharpdx/ASSETS names another archive.
#
# Usage: tools/sharpdx/fetch.sh   (from anywhere)
#        tools/sharpdx/fetch.sh --download
#          only downloads the archives of every platform in ASSETS, into
#          build/fetched/sharpdx/ (CI's fetch job). A fetch takes its archive
#          from there if it is there, with its sha256.
# Env vars:
#   SHARPDX_TAG       another release's tag to fetch, unchecked (default: the
#                     archives in vendor/sharpdx/ASSETS, of the build the
#                     committed libraries are from)
#   GITHUB_TOKEN      sent if set (tools/download_common.sh)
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
# archive's header is the same as the committed one, unless SHARPDX_TAG names
# another release; then don't commit the changed header
# (`git checkout -- vendor/sharpdx/sharpdx.h` reverts it).
set -eu
cd "$(dirname "$0")/../.."
REPO_ROOT=$(pwd)
DST="$REPO_ROOT/vendor/sharpdx"
TAG=${SHARPDX_TAG:-$(cat "$DST/TAG")}
REPO=tinue/Sharp-Data-Exchange
FETCHED="$REPO_ROOT/build/fetched/sharpdx"
. "$REPO_ROOT/tools/download_common.sh"

# in_fetched ARCHIVE SHA256: the archive is in build/fetched/sharpdx/, whole.
in_fetched() {
  [ -f "$FETCHED/$1" ] && [ "$(download_sha256_of "$FETCHED/$1")" = "$2" ]
}

if [ "${1:-}" = --download ]; then
  mkdir -p "$FETCHED"
  while read -r sha archive id; do
    if in_fetched "$archive" "$sha"; then
      echo "fetch.sh: already there: $archive"
    else
      echo "fetch.sh: downloading $archive (asset $id)"
      download_asset "$REPO" "$id" "$FETCHED/$archive" "$sha"
    fi
  done < "$DST/ASSETS"
  exit 0
fi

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
case "$PLATFORM" in
  windows-*) LIB="$DST/sharpdx.lib" ;;
  linux-*)   LIB="$DST/libsharpdx-linux.a" ;;
esac

# The archive is pinned by its ID and sha256 (refresh.sh writes them). TAG is
# only its version's name: a pre-release is not under that tag yet. Another
# SHARPDX_TAG is fetched by tag, unchecked.
SHA= ID=
if [ "$TAG" = "$(cat "$DST/TAG")" ]; then
  SHA=$(awk -v a="$ARCHIVE" '$2 == a {print $1}' "$DST/ASSETS")
  ID=$(awk -v a="$ARCHIVE" '$2 == a {print $3}' "$DST/ASSETS")
  [ -n "$SHA" ] && [ -n "$ID" ] || { echo "fetch.sh: no $ARCHIVE in $DST/ASSETS" >&2; exit 1; }
fi

# The stamp names the archive the vendored library came from: the library of
# another one (a CI cache, ci/linux's volume) is fetched again.
WANT=${SHA:-$TAG}
STAMP="$DST/.fetched-$PLATFORM"
if [ -f "$LIB" ] && [ "$(cat "$STAMP" 2>/dev/null)" = "$WANT" ]; then
  echo "fetch.sh: up to date: $PLATFORM sharpdx ($TAG)"
  exit 0
fi

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

if [ -n "$SHA" ] && in_fetched "$ARCHIVE" "$SHA"; then
  echo "fetch.sh: $ARCHIVE ($TAG) from build/fetched/sharpdx"
  cp "$FETCHED/$ARCHIVE" "$WORK/$ARCHIVE"
elif [ -n "$ID" ]; then
  echo "fetch.sh: downloading $ARCHIVE ($TAG, asset $ID)"
  download_asset "$REPO" "$ID" "$WORK/$ARCHIVE" "$SHA"
else
  echo "fetch.sh: downloading $ARCHIVE ($TAG)"
  download "https://github.com/$REPO/releases/download/$TAG/$ARCHIVE" "$WORK/$ARCHIVE"
fi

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

echo "$WANT" > "$STAMP"
echo "fetch.sh: vendored $PLATFORM sharpdx ($TAG) into $DST"
ls -l "$DST"
