#!/bin/sh
# Stop-hook gate. When code, build or CI files differ from the last commit, run the full check before the agent
# ends its turn. Exit 0 when nothing relevant changed or the checks pass; exit 1 (with the failure on stderr) when
# they fail, which makes Kiro keep working so the agent can fix the problem.
#
#   KIRO_GATE_TARGETS overrides the make targets (default: test lint format-check). Tests use it to stay fast.

targets=${KIRO_GATE_TARGETS:-"test lint format-check"}

changed=$(git status --porcelain -uall 2>/dev/null | cut -c4- |
  grep -E '(\.(cpp|h|S|inc|py|toml|yml)$|^Makefile$)' || true)

if [ -z "$changed" ]; then
  exit 0
fi

# $targets is deliberately unquoted: it is a list of words.
# shellcheck disable=SC2086
exec "$(dirname "$0")/run-checks.sh" $targets
