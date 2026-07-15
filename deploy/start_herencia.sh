#!/usr/bin/env bash
# Prueba Herencia de Prioridades. Scheduler CMN [FIFO x6], SUSPENSION_TIMEOUT alto.
# 2 memory_stick (16/16).
DIR="$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"
source "$DIR/common.sh"

SRC="$REPO_ROOT/pruebas/herencia"
PROCESO="PHP.prc"
STICKS=("memory_stick_1.config:16" "memory_stick_2.config:16")
IO_TYPES=("SLEEP" "STDIN" "STDOUT")

parse_args "$@"
run_test
