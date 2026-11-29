#!/bin/sh
# A ROM-Dev pass on the PC-1403H, headless (docs/developer/ROM-Dev-Runs.md):
# cold boot, MEMORY ALL CLEAR O.K.?, ENTER (ALL RESET), the prompt 0.;
# meanwhile the instruction trace, the coverage with read/write marks and
# a log watch on the BASIC pointers FF01-FF04 (BAS_START, BAS_END).
#
#   examples/rom-dev/all-reset.sh <output folder>
#
# Writes all-reset.trace, all-reset.cov and all-reset.watch there. CALCU
# names the harness program (default: calcu on the PATH), built with
# -DCALCU_PRODUCT_1403=ON; it finds the ROMs in the roms/ folder of its build.
set -eu
[ $# -eq 1 ] || { echo "usage: $0 <output folder>" >&2; exit 2; }
# The model first: a new machine would end the trace and the watch log.
# The watch log runs before the keys, so no hit of ALL RESET is lost.
exec "${CALCU:-calcu}" --product c1403 --output-folder "$1" \
    model PC-1403H \
    then trace all-reset.trace \
    then coverage on marks \
    then watch-log all-reset.watch \
    then watch SC61860 memory 0xff01 4 write log \
    then cold-boot \
    then wait \
    then expect 'MEMORY ALL CLEAR O.K.?' \
    then key enter \
    then wait \
    then expect 0. \
    then trace off \
    then coverage save all-reset.cov \
    then watch-log off
