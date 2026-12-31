#!/bin/sh
# Runs locally in Podman, natively on arm64, what can fail on GitHub's Linux
# runners and not on the Mac, so that fewer GitHub runs fail: GCC 13 and
# Qt 6.4 on Ubuntu 24.04 as on the runners, and the web jobs' Emscripten and
# Playwright. It builds no release asset; x86_64, Windows, macOS packaging
# and the AppImages stay CI-only.
#
#   ci/linux/run.sh                 gcc
#   ci/linux/run.sh web-1600        a web job (web-59, web-1600), in the larger
#                                   web image
#
# The jobs are in ci/linux/jobs.sh. The working tree (with uncommitted
# changes and the ROMs, without .git and what .gitignore ignores) is copied
# into the volume calcu-ci; builds never write into the checkout. Build
# trees and the fetched sharpdx stay in that volume, the compiler cache in
# calcu-ccache. `podman volume rm calcu-ci` starts afresh.
#
# Podman machine: CALCU_PODMAN_MACHINE (default calcu), created once with
#   podman machine init --cpus 12 --memory 16384 --disk-size 100 calcu
# The script starts it when it is stopped; stop it with
#   podman machine stop calcu
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
HERE="$REPO/ci/linux"
MACHINE=${CALCU_PODMAN_MACHINE:-calcu}
pm() { podman --connection "$MACHINE" "$@"; }

[ $# -gt 0 ] || set -- gcc
# The web jobs run in the web image, the others in the base image: two runs
# when both are named, so a base job's build tree is never configured in the
# web image (which has node and the browsers the base image lacks).
base_jobs="" web_jobs=""
for j in "$@"; do
  case "$j" in web-*) web_jobs="$web_jobs $j" ;; *) base_jobs="$base_jobs $j" ;; esac
done

# The machine.
if ! state=$(podman machine inspect "$MACHINE" --format '{{.State}}' 2>/dev/null); then
  echo "error: no Podman machine '$MACHINE'; create it with" >&2
  echo "  podman machine init --cpus 12 --memory 16384 --disk-size 100 $MACHINE" >&2
  exit 1
fi
[ "$state" = running ] || podman machine start "$MACHINE" >/dev/null

# The image of a target, rebuilt when the Containerfile changes.
hash=$(shasum -a 256 "$HERE/Containerfile" | cut -c1-12)
image_of() {
  image="localhost/calcu-ci-$1:$hash"
  if ! pm image exists "$image"; then
    echo "::: building $image" >&2
    pm build --target "$1" -t "$image" -f "$HERE/Containerfile" "$HERE" >&2
    # The target's images of earlier Containerfiles: tagged, so prune keeps
    # them. Without -f, one that a container still uses stays.
    pm images --format '{{.Repository}}:{{.Tag}}' \
      | grep "^localhost/calcu-ci-$1:" | grep -vxF "$image" \
      | while read -r old; do pm rmi "$old" </dev/null >/dev/null || true; done
    pm image prune -f >/dev/null || true
  fi
  echo "$image"
}

# What git ignores (but the ROMs) is left out of the copy, by git's own
# rules; rsync's .gitignore reading gets `!` lines wrong. Excluded paths
# survive --delete in the volume, so its build trees stay.
ignored() {
  # .git, and what only the container makes (and the Mac may not have).
  printf '%s\n' /.git /build/ \
    /vendor/sharpdx/libsharpdx-linux.a '/vendor/sharpdx/.fetched-*' \
    '/products/*/frontends/web/dist/' '/products/*/frontends/web/node_modules/' \
    /library/web/node_modules/ test-results/
  git -C "$REPO" ls-files -oi --exclude-standard --directory \
    | grep -v '^products/[^/]*/roms/' | sed 's|^|/|'
}

# The copy compares contents (--checksum) and gives a copied file the time
# of the copy (--no-times): with the source's times a file changed after an
# earlier run's build could look older than its object, and ninja would keep
# the stale object (seen once: a link error and a crash of CalcU1600CoreTests that a
# fresh volume did not have).
# run_in <target> <job>...: the copy, then the jobs, in that target's image.
# A web job gets its own build/web per product (the volume
# calcu-ci-<job>-tree), since the two jobs may run at once and build.sh
# always uses build/web; both use the image's one Emscripten (/opt/emsdk).
run_in() {
  target=$1; shift
  image=$(image_of "$target")
  web_mounts=""
  for j in "$@"; do
    case "$j" in web-*) web_mounts="$web_mounts -v calcu-ci-$j-tree:/work/build/web" ;; esac
  done
  # label=disable: SELinux in the Podman machine gave files a container
  # made in a web volume a private category, so the next container could
  # not read them (EACCES); these volumes are build caches of this tool only.
  # shellcheck disable=SC2086
  ignored | pm run --rm -i --security-opt label=disable \
    -v "$REPO":/src:ro -v calcu-ci:/work -v calcu-ccache:/ccache $web_mounts \
    "$image" bash -c '
      set -e
      cat > /tmp/ignored
      rsync -a --no-times --checksum --delete --exclude-from=/tmp/ignored /src/ /work/
      exec /work/ci/linux/jobs.sh "$@"
    ' jobs "$@"
}

status=0
# shellcheck disable=SC2086
[ -z "$base_jobs" ] || run_in base $base_jobs || status=1
# shellcheck disable=SC2086
[ -z "$web_jobs" ] || run_in web $web_jobs || status=1
exit $status
