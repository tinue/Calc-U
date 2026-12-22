#!/bin/sh
# The two families of the product stay apart: no file of sc61860/ (core/,
# app/, port11/) includes a header of the PC-1500/1600 code (core/, app/),
# and no file of core/ includes one of sc61860/. Only app/ knows both. An
# include is told by its path as the two trees' include folders give it
# (core/ and the product's folder; sc61860/core, sc61860/app, sc61860/port11).
# Run from products/calc-u-1600 (CTest CalcU1600FamilySeam, Frequent).
set -eu
cd "$(dirname "$0")/.."
status=0

# The includes of the C++ files under the folders: "<file>:<line>:<path>".
includes() {
  grep -rnE '^[[:space:]]*#[[:space:]]*include[[:space:]]*"' --include='*.cpp' --include='*.hpp' --include='*.h' --include='*.inc' "$@" \
    | sed -E 's/^([^:]+:[0-9]+:)[^"]*"([^"]+)".*/\1\2/'
}
# check <what> <own folders> <other include roots>: a path that is in none of
# the own roots but in one of the others.
report() {
  while IFS= read -r hit; do
    path=${hit##*:}
    file=${hit%%:*}
    [ -f "$(dirname "$file")/$path" ] && continue
    for own in $1; do [ -f "$own/$path" ] && continue 2; done
    for other in $2; do
      if [ -f "$other/$path" ]; then echo "$hit is $other/$path"; break; fi
    done
  done
}
sc=$(includes sc61860/core sc61860/app sc61860/port11 | report "sc61860/core sc61860/app sc61860/port11 ../../library" "core .")
if [ -n "$sc" ]; then
  echo "sc61860/ includes the PC-1500/1600 code:"; echo "$sc"; status=1
fi
core=$(includes core | report "core ../../library" "sc61860/core sc61860/app sc61860/port11")
if [ -n "$core" ]; then
  echo "core/ includes the SC61860 family's code:"; echo "$core"; status=1
fi
[ $status -eq 0 ] && echo "family seam: ok"
exit $status
