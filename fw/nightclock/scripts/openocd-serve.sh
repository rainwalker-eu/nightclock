#!/usr/bin/env bash
# Start OpenOCD as a GDB server for STM32U073 via ST-Link. Foreground.
# Leave running in a terminal; attach with ./gdb-attach.sh from another.
# Ctrl-C to stop.
set -euo pipefail
source "$(dirname -- "${BASH_SOURCE[0]}")/common.sh"

exec "$OPENOCD" \
    -s "$OPENOCD_SCRIPTS" \
    -f interface/stlink.cfg \
    -f target/stm32u0x.cfg \
    -c "gdb_port $NIGHTCLOCK_GDB_PORT"
