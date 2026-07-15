#!/usr/bin/env bash
# Prueba Planificación Mediano Plazo. Scheduler CMN [FIFO,FIFO,FIFO,FIFO].
# 4 memory_stick (16/16/32/64). Levanta los 3 IO (SLEEP, STDIN, STDOUT);
# PMP usa los tres. En la ventana io_STDIN se ingresa el texto.
DIR="$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"
source "$DIR/common.sh"

SRC="$REPO_ROOT/pruebas/mediano"
PROCESO="PMP.prc"
STICKS=("memory_stick_1.config:16" "memory_stick_2.config:16" \
        "memory_stick_3.config:32" "memory_stick_4.config:64")
IO_TYPES=("SLEEP" "STDIN" "STDOUT")

parse_args "$@"
run_test
