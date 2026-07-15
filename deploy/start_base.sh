#!/usr/bin/env bash
# Prueba Base. Scheduler CMN [FIFO,RR,FIFO,RR]. 1 memory_stick (256).
# Correr primero con PLANI_PRE_0.prc y luego repetir con:
#   ./deploy/start_base.sh --proceso MEMORIA_PRE_0.prc
DIR="$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"
source "$DIR/common.sh"

SRC="$REPO_ROOT/pruebas/base"
PROCESO="PLANI_PRE_0.prc"
STICKS=("memory_stick.config:256")
IO_TYPES=("SLEEP" "STDIN" "STDOUT")

parse_args "$@"
run_test
