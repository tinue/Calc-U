# The repository's one download, sourced by the scripts that fetch what is
# not in the repository (tools/fetch_roms_common.sh, tools/sharpdx/fetch.sh,
# the Linux packaging in .github/workflows/qt-desktop.yml). A CI job cannot
# be restarted step by step, so every download retries the errors a server
# or CDN gives for a moment (HTTP 5xx, GitHub's 618, a reset connection).
# Without --retry-delay curl waits 1, 2, 4, ... s: its 7 retries outlast an
# outage of about two minutes. A transfer that stalls for 30 s is one more
# failed try.
#
# download URL DEST [SHA256]: DEST is written only once the whole file is
# there (and matches SHA256, when given); a failure leaves DEST untouched
# and returns non-zero. curl writes to a file, never to a pipe, so a retry
# starts that file afresh.
#
# download_asset OWNER/REPO ID DEST [SHA256]: the same for an asset of a GitHub
# release, by its ID, which stays when a pre-release is released (its URL by
# tag does not). It needs no login, but GitHub allows 60 such requests an hour
# per address, and CI runners share theirs: GITHUB_TOKEN (or GH_TOKEN) is sent
# if set.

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
  if [ $# -gt 3 ]; then shift 3; else shift $#; fi   # what is left: more curl options
  if ! curl -fsSL --retry 7 --retry-all-errors \
      --connect-timeout 30 --speed-limit 100 --speed-time 30 "$@" -o "$_dl_tmp" "$_dl_url"; then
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

download_asset() {
  _da_url="https://api.github.com/repos/$1/releases/assets/$2"
  _da_token=${GITHUB_TOKEN:-${GH_TOKEN:-}}
  # curl does not pass the token on to the storage it is redirected to.
  download "$_da_url" "$3" "${4:-}" -H 'Accept: application/octet-stream' \
    ${_da_token:+-H "Authorization: Bearer $_da_token"}
}
