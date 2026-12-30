#!/usr/bin/env bash
# Attach arm-none-eabi-gdb to a running openocd-serve.sh session.
# Usage: ./gdb-attach.sh              # interactive
#        ./gdb-attach.sh -ex '<cmd>'  # run extra commands, then drop to prompt
#        ./gdb-attach.sh --batch ...  # fully batched
#
# On connect the script halts the target, but does NOT reset it — use
# `monitor reset halt` or `monitor reset run` inside gdb to cold-restart.
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/common.sh"
require_elf

exec "$GDB" "$NIGHTCLOCK_ELF" \
    -ex "set pagination off" \
    -ex "set confirm off" \
    -ex "target extended-remote localhost:${NIGHTCLOCK_GDB_PORT}" \
    -ex "monitor halt" \
    "$@"
