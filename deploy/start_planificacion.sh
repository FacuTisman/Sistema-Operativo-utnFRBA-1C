#!/usr/bin/env bash
# Prueba Planificación Corto Plazo. Scheduler CMN [FIFO,RR,RR,RR]. 1 memory_stick (256).
DIR="$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"
source "$DIR/common.sh"

SRC="$REPO_ROOT/pruebas/planificacion"
PROCESO="PCP.prc"
STICKS=("memory_stick.config:256")
IO_TYPES=("SLEEP" "STDIN" "STDOUT")

parse_args "$@"
run_test
