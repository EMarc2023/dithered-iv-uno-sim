#!/bin/sh
# Run make targets quietly. On success print one line. On failure print the tail of the output to stderr and exit 1,
# which is how a Kiro hook reports a problem (stderr is shown as a warning, or as the reason on a Stop hook).
#
#   Usage (from the repository root): .kiro/scripts/run-checks.sh TARGET [TARGET...]
#   Used by the hooks in .kiro/hooks/. Hooks run commands in the project root.

if [ "$#" -eq 0 ]; then
  echo "usage: run-checks.sh TARGET [TARGET...]" >&2
  exit 64
fi

log=$(mktemp) || exit 70
trap 'rm -f "$log"' EXIT

if make "$@" >"$log" 2>&1; then
  echo "make $*: ok"
  exit 0
fi

{
  echo "make $* FAILED. Last lines of output:"
  tail -n 60 "$log"
} >&2
exit 1
