#!/bin/sh
# SessionStart hook: tell the agent early if a tool the project needs is missing. Prints nothing when everything is
# installed, so a healthy session gets no extra context. `make doctor` prints one MISSING line per absent tool, with
# the command that installs it.

missing=$(make -s doctor 2>&1 | grep MISSING || true)
if [ -n "$missing" ]; then
  echo "Toolchain check (make doctor) found missing tools. Tests and lint will fail until they are installed:"
  echo "$missing"
fi
exit 0
