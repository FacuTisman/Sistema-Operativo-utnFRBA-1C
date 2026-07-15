#!/usr/bin/env bash
# Prueba Memoria. Scheduler RR. 4 memory_stick (16/32/64/128).
# Correr primero con ALLOCATION_STRATEGY=BEST (default) y luego repetir con:
#   ./deploy/start_memoria.sh --allocation WORST
DIR="$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"
source "$DIR/common.sh"

SRC="$REPO_ROOT/pruebas/memoria"
PROCESO="PLANI_MEM.prc"
STICKS=("memory_stick_1.config:16" "memory_stick_2.config:32" \
        "memory_stick_3.config:64" "memory_stick_4.config:128")
IO_TYPES=("SLEEP" "STDIN" "STDOUT")

parse_args "$@"
run_test
