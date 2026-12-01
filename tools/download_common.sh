# The repository's one download, sourced by the scripts that fetch what is
# not in the repository (tools/fetch_roms_common.sh, tools/sharpdx/fetch.sh,
# the Linux packaging in .github/workflows/qt-desktop.yml). A CI job cannot
# be restarted step by step, so every download retries the errors a server
# or CDN gives for a moment (HTTP 5xx, GitHub's 618, a reset connection).
#
# download URL DEST [SHA256]: DEST is written only once the whole file is
# there (and matches SHA256, when given); a failure leaves DEST untouched
# and returns non-zero. curl writes to a file, never to a pipe, so a retry
# starts that file afresh.

download_sha256_of() {
  if command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$1" | awk '{print $1}'
  else
    shasum -a 256 "$1" | awk '{print $1}'
  fi
}

download() {
  _dl_url=$1
  _dl_dest=$2
  _dl_sha=${3:-}
  _dl_tmp="$_dl_dest.part$$"
  if ! curl -fsSL --retry 5 --retry-all-errors --retry-delay 5 \
      --connect-timeout 30 -o "$_dl_tmp" "$_dl_url"; then
    rm -f "$_dl_tmp"
    echo "download: failed: $_dl_url" >&2
    return 1
  fi
  if [ -n "$_dl_sha" ]; then
    _dl_got=$(download_sha256_of "$_dl_tmp")
    if [ "$_dl_got" != "$_dl_sha" ]; then
      rm -f "$_dl_tmp"
      echo "download: sha256 mismatch for $_dl_url (got $_dl_got, expected $_dl_sha)" >&2
      return 1
    fi
  fi
  mv "$_dl_tmp" "$_dl_dest"
}
