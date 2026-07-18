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

# Sesión tmux donde vive cada módulo (una ventana por módulo). Headless: funciona
# sobre SSH/PowerShell sin entorno gráfico. Mismo nombre usado por kill_all.sh y attach.sh.
TMUX_SESSION="${TMUX_SESSION:-plugnpray}"

# Módulos que levanta ESTA máquina. Por defecto todos (deploy en una sola compu).
# Para repartir en varias máquinas, elegí en cada una con --modulos.
MODULOS_TODOS="kernel_memory memory_stick swap kernel_scheduler io cpu"
MODULOS="$MODULOS_TODOS"

usage() {
    cat >&2 <<EOF
Uso: $(basename "${0}") [opciones]
  --ip-kernel-memory     <ip>          IP de kernel_memory     (default 127.0.0.1)
  --ip-kernel-scheduler  <ip>          IP de kernel_scheduler  (default 127.0.0.1)
  --ip-memory-stick      <ip>          IP de memory_stick      (default 127.0.0.1)
  --proceso              <archivo.prc> proceso inicial del scheduler
  --allocation           <BEST|WORST>  pisa ALLOCATION_STRATEGY de kernel_memory
  --cpu-id               <n>           identificador de la CPU (default 1)
  --modulos              <lista>       módulos a levantar en ESTA máquina, separados
                                       por coma. Default: todos. Válidos:
                                       kernel_memory,memory_stick,swap,
                                       kernel_scheduler,io,cpu  (o 'todos')
  -h | --help                          muestra esta ayuda

Ejemplos multi-máquina (misma prueba, distinta IP y distintos módulos por compu):
  # Máquina A (memoria): kernel_memory + memory_stick + swap
  $(basename "${0}") --ip-kernel-memory 10.0.0.1 --modulos kernel_memory,memory_stick,swap
  # Máquina B (kernel): kernel_scheduler + io + cpu, apuntando a la memoria de A
  $(basename "${0}") --ip-kernel-memory 10.0.0.1 --ip-memory-stick 10.0.0.1 --modulos kernel_scheduler,io,cpu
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
            --modulos)
                MODULOS="${2:?falta valor para --modulos}"
                MODULOS="${MODULOS//,/ }"                       # comas -> espacios
                [[ "$MODULOS" == "todos" || "$MODULOS" == "todo" ]] && MODULOS="$MODULOS_TODOS"
                shift 2;;
            -h|--help)             usage; exit 0;;
            *) echo "ERROR: opción desconocida: $1" >&2; usage; exit 1;;
        esac
    done
}

# ¿Está el módulo $1 en la lista MODULOS a levantar en esta máquina?
_is_selected() { [[ " $MODULOS " == *" $1 "* ]]; }

# Valida que todos los nombres de --modulos sean válidos.
_validate_modulos() {
    local m
    for m in $MODULOS; do
        case "$m" in
            kernel_memory|memory_stick|swap|kernel_scheduler|io|cpu) ;;
            *) echo "ERROR: módulo desconocido en --modulos: '$m'" >&2
               echo "       válidos: $MODULOS_TODOS" >&2; exit 1;;
        esac
    done
}

# Corta ANTES de levantar nada si un módulo local depende de un módulo que no corre
# en esta máquina y su IP sigue en el default 127.0.0.1 (los clientes marcarían a
# localhost, donde no hay nadie: exactamente la falla clásica del deploy multi-VM).
_validate_ips() {
    local errores=0
    if ! _is_selected kernel_memory && [[ "$IP_KM" == "127.0.0.1" ]]; then
        local m
        for m in memory_stick swap kernel_scheduler cpu; do
            if _is_selected "$m"; then
                echo "ERROR: '$m' se levanta acá pero kernel_memory NO, y su IP es 127.0.0.1." >&2
                echo "       Pasá --ip-kernel-memory <IP de la máquina donde corre kernel_memory>." >&2
                errores=1
                break
            fi
        done
    fi
    if ! _is_selected kernel_scheduler && [[ "$IP_KS" == "127.0.0.1" ]]; then
        local m
        for m in io cpu; do
            if _is_selected "$m"; then
                echo "ERROR: '$m' se levanta acá pero kernel_scheduler NO, y su IP es 127.0.0.1." >&2
                echo "       Pasá --ip-kernel-scheduler <IP de la máquina donde corre kernel_scheduler>." >&2
                errores=1
                break
            fi
        done
    fi
    # El stick anuncia IP_MEMORY_STICK a las CPUs. Si acá corren sticks pero la CPU
    # está en otra máquina, esa IP tiene que ser la de ESTA máquina, no localhost.
    if _is_selected memory_stick && ! _is_selected cpu && [[ "$IP_MS" == "127.0.0.1" ]]; then
        echo "ERROR: 'memory_stick' se levanta acá pero 'cpu' NO, y --ip-memory-stick es 127.0.0.1." >&2
        echo "       Pasá --ip-memory-stick <IP de ESTA máquina> (es la IP que el stick anuncia a las CPUs)." >&2
        errores=1
    fi
    [[ $errores -eq 0 ]] || exit 1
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

# Aborta si algún puerto de escucha de los módulos seleccionados ya está ocupado
# (proceso viejo colgado): mejor un error claro acá que un bind fallido en el módulo.
_check_puertos_libres() {
    local ocupados="" f puerto
    local configs=""
    _is_selected kernel_memory    && configs+=" kernel_memory/kernel_memory.config"
    _is_selected kernel_scheduler && configs+=" kernel_scheduler/kernel_scheduler.config"
    _is_selected memory_stick     && configs+=" $(echo memory_stick/memory_stick*.config)"
    for f in $configs; do
        puerto=$(grep -E '^PUERTO_ESCUCHA' "$f" | sed -E 's/.*=[[:space:]]*//')
        if [[ -n "$puerto" ]] && fuser -n tcp "$puerto" >/dev/null 2>&1; then
            ocupados+=" $(basename "$f"):$puerto"
        fi
    done
    if [[ -n "$ocupados" ]]; then
        echo "ERROR: hay procesos viejos escuchando en puertos que esta prueba necesita:$ocupados" >&2
        echo "       Corré ./deploy/kill_all.sh y volvé a intentar." >&2
        exit 1
    fi
}

chmod_bins() {
    echo "==> Dando permisos de ejecución a los binarios seleccionados..."
    local m b
    for m in $MODULOS; do
        b="$m/bin/$m"
        [[ -f "$b" ]] || { echo "ERROR: falta el binario $b (¿compilaste el módulo?)" >&2; exit 1; }
        chmod +x "$b"
    done
}

# Aborta si tmux no está instalado (imprescindible para levantar los módulos).
_check_tmux() {
    command -v tmux >/dev/null 2>&1 || {
        echo "ERROR: falta tmux. Instalalo con: sudo apt-get install -y tmux" >&2
        exit 1
    }
}

# launch <titulo> <comando...>  -> abre una ventana tmux nueva en $TMUX_SESSION y espera 2s.
# La primera llamada crea la sesión (detached); las siguientes agregan ventanas.
# El `; exec bash` deja la ventana abierta aunque el módulo termine/crashee (para ver logs).
launch() {
    local titulo="$1"; shift
    local cmd="$*"
    echo "==> Levantando $titulo"
    echo "    $cmd"
    if tmux has-session -t "$TMUX_SESSION" 2>/dev/null; then
        tmux new-window -t "$TMUX_SESSION" -n "$titulo" "bash -lc '$cmd ; exec bash'"
    else
        tmux new-session -d -s "$TMUX_SESSION" -n "$titulo" "bash -lc '$cmd ; exec bash'"
    fi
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
    _validate_modulos
    _validate_ips
    _check_tmux
    # Arrancar limpio: si quedó una sesión de una corrida anterior en esta máquina,
    # la matamos (esto también baja los procesos que vivían adentro).
    tmux kill-session -t "$TMUX_SESSION" 2>/dev/null || true
    setup_configs "$SRC"
    chmod_bins
    _check_puertos_libres
    echo "==> Módulos a levantar en esta máquina: $MODULOS"
    echo "==> Iniciando en orden estricto (sleep 2 entre cada uno)..."
    # El orden se respeta siempre; solo se lanzan los módulos seleccionados.
    if _is_selected kernel_memory; then
        launch "kernel_memory" "./kernel_memory/bin/kernel_memory ./kernel_memory/kernel_memory.config"
    fi
    if _is_selected memory_stick; then
        launch_sticks
    fi
    if _is_selected swap; then
        launch "swap" "./swap/bin/swap ./swap/swap.config"
    fi
    if _is_selected kernel_scheduler; then
        launch "kernel_scheduler" "./kernel_scheduler/bin/kernel_scheduler ./kernel_scheduler/kernel_scheduler.config $PROCESO"
    fi
    if _is_selected io; then
        local tipo
        for tipo in "${IO_TYPES[@]}"; do
            launch "io_$tipo" "./io/bin/io ./io/io.config $tipo"
        done
    fi
    if _is_selected cpu; then
        launch "cpu_${CPU_ID}" "./cpu/bin/cpu ./cpu/cpu.config ${CPU_ID}"
    fi
    echo "==> Módulos lanzados en la sesión tmux '$TMUX_SESSION'."
    echo "    Ver logs / tipear en el IO STDIN:  ./deploy/attach.sh   (o: tmux attach -t $TMUX_SESSION)"
    echo "      Ctrl-b w  lista ventanas   |   Ctrl-b n/p  cambia de módulo   |   Ctrl-b d  desasocia sin cortar"
    echo "    Bajar todo:  ./deploy/kill_all.sh"
}
