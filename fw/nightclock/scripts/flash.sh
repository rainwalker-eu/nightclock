#!/usr/bin/env bash
# Flash the current Debug (or $NIGHTCLOCK_PRESET) elf via ST-Link / STM32CubeProgrammer.
# Usage: ./flash.sh                  # flash, verify, reset, run
#        ./flash.sh --no-run         # flash, verify, leave halted
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/common.sh"
require_elf

run_flag="--start"
for arg in "$@"; do
    case "$arg" in
        --no-run) run_flag="" ;;
        *) die "unknown arg: $arg" ;;
    esac
done

"$NIGHTCLOCK_CUBEPROG" -c port=SWD mode=UR -w "$NIGHTCLOCK_ELF" -v $run_flag
