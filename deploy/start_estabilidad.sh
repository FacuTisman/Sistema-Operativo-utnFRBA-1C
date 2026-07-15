#!/usr/bin/env bash
# Prueba Estabilidad General. La configuración y el proceso inicial los indica el
# ayudante evaluador en el momento. Usa los .config de pruebas/estabilidad (defaults
# tipo base): ajustalos según lo pedido antes de correr, y pasá el proceso con --proceso.
#   ./deploy/start_estabilidad.sh --proceso <archivo.prc>
DIR="$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")"
source "$DIR/common.sh"

SRC="$REPO_ROOT/pruebas/estabilidad"
PROCESO=""
STICKS=("memory_stick.config:256")
IO_TYPES=("SLEEP" "STDIN" "STDOUT")

parse_args "$@"
if [[ -z "$PROCESO" ]]; then
    echo "ERROR: la prueba de estabilidad requiere --proceso <archivo.prc>" >&2
    usage
    exit 1
fi
run_test
