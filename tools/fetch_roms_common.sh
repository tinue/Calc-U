# The common part of the products' ROM fetch scripts
# (products/<product>/roms/fetch_roms.sh), sourced by them: each product's
# script is its fetch list (names, md5 and sources of its full set) and
# calls fetch_if_needed for each file. ROMs are not in this repository (the
# manufacturers' copyrighted firmware), so this is how a fresh clone (or CI)
# gets a working roms/ directory.
#
# Idempotent: a file that is there with its known md5 is skipped, so
# running again after a partial or interrupted fetch is safe and cheap. It
# names only the files it downloads; fetch_summary closes with one line.
#
# Sourced with the product's roms/ directory as the working directory; the
# files go into ROMS_DIR: that directory, or another (an absolute path) that
# the caller sets, as CI's fetch job does.

ROMS_DIR=${ROMS_DIR:-.}
mkdir -p "$ROMS_DIR"
FETCH_CHECKED=0
FETCH_FETCHED=0
# The repository's download with retries, by the same relative path the
# products' scripts source this file.
. ../../../tools/download_common.sh

log() { echo "fetch_roms.sh: $*" >&2; }
die() { log "error: $*"; exit 1; }
# md5 (BSD/macOS) vs md5sum (Linux) -- print just the hex digest.
md5_of() {
  if command -v md5 >/dev/null 2>&1; then
    md5 -q "$1"
  else
    md5sum "$1" | awk '{print $1}'
  fi
}

# fetch_if_needed DEST_PATH EXPECTED_MD5 URL... -- downloads the URLs in
# order and stores their concatenation (more than one for a ROM kept
# upstream as one file per bank).
fetch_if_needed() {
  FETCH_CHECKED=$((FETCH_CHECKED + 1))
  dest=$1
  expected_md5=$2
  shift 2

  # A file left over with different letter case (e.g. a stale ...-old.BIN)
  # would match `-f "$dest"` on a case-insensitive filesystem and never get
  # renamed to the name the lookup expects -- drop it first.
  name=$(basename "$dest")
  find "$(dirname "$dest")" -maxdepth 1 -type f -iname "$name" ! -name "$name" -exec rm -f {} +

  if [ -f "$dest" ] && [ "$(md5_of "$dest")" = "$expected_md5" ]; then
    return 0
  fi

  tmp="$dest.tmp$$"
  part="$dest.url$$"
  : > "$tmp"
  for url in "$@"; do
    log "fetching $dest <- $url"
    if ! download "$url" "$part"; then
      rm -f "$tmp"
      die "download failed: $url"
    fi
    cat "$part" >> "$tmp"
    rm -f "$part"
  done

  actual_md5=$(md5_of "$tmp")
  if [ "$actual_md5" != "$expected_md5" ]; then
    rm -f "$tmp"
    die "checksum mismatch for $dest (got $actual_md5, expected $expected_md5) -- upstream file may have changed, update the product's fetch list"
  fi
  mv "$tmp" "$dest"
  FETCH_FETCHED=$((FETCH_FETCHED + 1))
}

# fetch_summary -- the closing line: the product's ROMs up to date, or how
# many of them were downloaded.
fetch_summary() {
  product=$(basename "$(dirname "$(pwd)")")
  if [ "$FETCH_FETCHED" -eq 0 ]; then
    log "up to date: $product ROMs ($FETCH_CHECKED files)"
  else
    log "fetched $FETCH_FETCHED of $FETCH_CHECKED $product ROMs"
  fi
}
