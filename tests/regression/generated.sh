#!/bin/sh
# The scheduled repository can check out a specific development commit and
# invoke the same script. Each batch records its randomly chosen seed.
set -eu
[ "$#" -eq 3 ] || { echo "usage: generated.sh INSTALLED_BINARY RUN_PY EVIDENCE" >&2; exit 2; }
result=0
for batch in 1 2 3 4 5 6 7 8; do
    python3 "$2" "$1" "$3/$batch" --case generated --operations 256 || result=1
done
exit "$result"
