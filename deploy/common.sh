#!/usr/bin/env bash
# =============================================================================
# common.sh - Librería compartida para los scripts de deploy de Plug & Pray.
#
# NO ejecutar directamente. Se usa con `source` desde cada start_<prueba>.sh.
# Cada wrapper define, antes de llamar a run_test:
#   SRC       -> carpeta pruebas/<prueba> con los .config de esa prueba
#   PROCESO   -> proceso inicial que recibe el kernel_scheduler (ej. PCP.prc)
#   STICKS    -> array de "archivoConfig:tamanio" (uno por memory_stick)
#   IO_TYPES  -> array de tipos de IO a levantar (STDOUT, STDIN, SLEEP)
#   CPU_ID    -> identificador de la CPU (default 1)
# =============================================================================

set -euo pipefail

# Raíz del repo = carpeta padre de deploy/. Permite usar rutas relativas
# ./modulo/bin/... sin importar desde dónde se invoque el script.
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"

# ---- Defaults (se sobreescriben por parámetro) ------------------------------
IP_KM="127.0.0.1"   # IP donde corre kernel_memory  -> reemplaza IP_MEMORY
IP_KS="127.0.0.1"   # IP donde corre kernel_scheduler -> reemplaza IP_SCHEDULER
IP_MS="127.0.0.1"   # IP donde corre memory_stick    -> reemplaza IP_MEMORY_STICK
ALLOCATION=""       # si se setea, pisa ALLOCATION_STRATEGY de kernel_memory
CPU_ID="${CPU_ID:-1}"

usage() {
    cat >&2 <<EOF
Uso: $(basename "${0}") [opciones]
  --ip-kernel-memory     <ip>          IP de kernel_memory     (default 127.0.0.1)
  --ip-kernel-scheduler  <ip>          IP de kernel_scheduler  (default 127.0.0.1)
  --ip-memory-stick      <ip>          IP de memory_stick      (default 127.0.0.1)
  --proceso              <archivo.prc> proceso inicial del scheduler
  --allocation           <BEST|WORST>  pisa ALLOCATION_STRATEGY de kernel_memory
  --cpu-id               <n>           identificador de la CPU (default 1)
  -h | --help                          muestra esta ayuda
EOF
}

parse_args() {
    while [[ $# -gt 0 ]]; do
        case "$1" in
            --ip-kernel-memory)    IP_KM="${2:?falta valor para --ip-kernel-memory}"; shift 2;;
            --ip-kernel-scheduler) IP_KS="${2:?falta valor para --ip-kernel-scheduler}"; shift 2;;
            --ip-memory-stick)     IP_MS="${2:?falta valor para --ip-memory-stick}"; shift 2;;
            --proceso)             PROCESO="${2:?falta valor para --proceso}"; shift 2;;
            --allocation)          ALLOCATION="${2:?falta valor para --allocation}"; shift 2;;
            --cpu-id)              CPU_ID="${2:?falta valor para --cpu-id}"; shift 2;;
            -h|--help)             usage; exit 0;;
            *) echo "ERROR: opción desconocida: $1" >&2; usage; exit 1;;
        esac
    done
}

# Reemplaza el valor de una clave IP solo si la clave existe en el archivo.
# Tolera espacios alrededor del '=' (io.config y swap.config usan 'IP = ...').
#   _sed_ip <clave> <valor> <archivo>
_sed_ip() {
    if grep -qE "^${1}[[:space:]]*=" "$3"; then
        sed -i -E "s|^(${1}[[:space:]]*=[[:space:]]*).*|\1${2}|" "$3"
    fi
}

setup_configs() {
    local src="$1"
    [[ -d "$src" ]] || { echo "ERROR: no existe la carpeta de configs: $src" >&2; exit 1; }

    echo "==> Copiando configs desde $src a cada módulo..."
    local mod
    for mod in cpu io kernel_memory kernel_scheduler swap; do
        cp "$src/$mod.config" "$mod/$mod.config"
        echo "    $mod.config"
    done
    # memory_stick puede tener 1 (memory_stick.config) o N (memory_stick_N.config).
    rm -f memory_stick/memory_stick*.config
    local f
    for f in "$src"/memory_stick*.config; do
        cp "$f" "memory_stick/$(basename "$f")"
        echo "    $(basename "$f")"
    done

    echo "==> Reemplazando IPs (kernel_memory=$IP_KM  kernel_scheduler=$IP_KS  memory_stick=$IP_MS)..."
    for f in cpu/cpu.config io/io.config kernel_scheduler/kernel_scheduler.config \
             swap/swap.config memory_stick/memory_stick*.config; do
        _sed_ip "IP_MEMORY"       "$IP_KM" "$f"
        _sed_ip "IP_SCHEDULER"    "$IP_KS" "$f"
        _sed_ip "IP_MEMORY_STICK" "$IP_MS" "$f"
    done

    # Override opcional de la estrategia de asignación (prueba Memoria: BEST vs WORST).
    if [[ -n "$ALLOCATION" ]]; then
        sed -i -E "s|^(ALLOCATION_STRATEGY[[:space:]]*=[[:space:]]*).*|\1${ALLOCATION}|" \
            kernel_memory/kernel_memory.config
        echo "    ALLOCATION_STRATEGY -> $ALLOCATION"
    fi
}

chmod_bins() {
    echo "==> Dando permisos de ejecución a los binarios..."
    local bins=(kernel_memory/bin/kernel_memory memory_stick/bin/memory_stick \
                swap/bin/swap kernel_scheduler/bin/kernel_scheduler \
                cpu/bin/cpu io/bin/io)
    local b
    for b in "${bins[@]}"; do
        [[ -f "$b" ]] || { echo "ERROR: falta el binario $b (¿compilaste el módulo?)" >&2; exit 1; }
        chmod +x "$b"
    done
}

# launch <titulo> <comando...>  -> abre una ventana nueva y espera 2s.
launch() {
    local titulo="$1"; shift
    local cmd="$*"
    echo "==> Levantando $titulo"
    echo "    $cmd"
    gnome-terminal --title="$titulo" -- bash -c "$cmd ; exec bash"
    sleep 2
}

launch_sticks() {
    local i=0 entry cfg size
    for entry in "${STICKS[@]}"; do
        i=$((i + 1))
        cfg="${entry%%:*}"
        size="${entry##*:}"
        launch "memory_stick_$i ($size)" "./memory_stick/bin/memory_stick ./memory_stick/$cfg $size"
    done
}

# Orquesta toda la prueba usando las variables definidas por el wrapper.
# Orden ESTRICTO (memoria escucha; stick/swap/scheduler se conectan a ella;
# io y cpu al scheduler). La CPU se levanta ÚLTIMA, detrás de IO.
run_test() {
    setup_configs "$SRC"
    chmod_bins
    echo "==> Iniciando módulos en orden estricto (sleep 2 entre cada uno)..."
    launch "kernel_memory" "./kernel_memory/bin/kernel_memory ./kernel_memory/kernel_memory.config"
    launch_sticks
    launch "swap" "./swap/bin/swap ./swap/swap.config"
    launch "kernel_scheduler" "./kernel_scheduler/bin/kernel_scheduler ./kernel_scheduler/kernel_scheduler.config $PROCESO"
    local tipo
    for tipo in "${IO_TYPES[@]}"; do
        launch "io_$tipo" "./io/bin/io ./io/io.config $tipo"
    done
    launch "cpu_${CPU_ID}" "./cpu/bin/cpu ./cpu/cpu.config ${CPU_ID}"
    echo "==> Todos los módulos fueron lanzados. Revisá cada ventana para ver los logs."
}
