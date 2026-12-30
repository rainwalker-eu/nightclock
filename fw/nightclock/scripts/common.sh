#!/usr/bin/env bash
# Shared paths for NightClock dev scripts. Source, do not execute.
# Override any of these via env vars if the tools move.

: "${NIGHTCLOCK_TOOLCHAIN_BIN:=/c/SysGCC/arm-eabi/bin}"
# The defaults below are where VisualGDB installs its tools on Windows.
_localappdata="$(cygpath -u "${LOCALAPPDATA:-}" 2>/dev/null || true)"
: "${NIGHTCLOCK_CMAKE_BIN:=${_localappdata}/VisualGDB/CMake/bin}"
: "${NIGHTCLOCK_OPENOCD_ROOT:=${_localappdata}/VisualGDB/EmbeddedDebugPackages/com.sysprogs.arm.openocd}"
: "${NIGHTCLOCK_CUBEPROG:=/c/Program Files/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/STM32_Programmer_CLI.exe}"

: "${NIGHTCLOCK_PRESET:=Debug}"
: "${NIGHTCLOCK_GDB_PORT:=3333}"

NIGHTCLOCK_FW_ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
NIGHTCLOCK_ELF="${NIGHTCLOCK_FW_ROOT}/build/${NIGHTCLOCK_PRESET}/nightclock.elf"

GDB="${NIGHTCLOCK_TOOLCHAIN_BIN}/arm-none-eabi-gdb.exe"
OPENOCD="${NIGHTCLOCK_OPENOCD_ROOT}/bin/openocd.exe"
OPENOCD_SCRIPTS="${NIGHTCLOCK_OPENOCD_ROOT}/share/openocd/scripts"

die() { echo "error: $*" >&2; exit 1; }

require_elf() {
    [[ -f "$NIGHTCLOCK_ELF" ]] || die "elf not found: $NIGHTCLOCK_ELF (build ${NIGHTCLOCK_PRESET} first?)"
}
