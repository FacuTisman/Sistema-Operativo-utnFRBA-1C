# Deploy — Plug & Pray

Scripts para levantar el sistema distribuido para cada prueba final. Cada `start_*.sh`
copia los `.config` desde `pruebas/<prueba>/` a cada módulo, reemplaza las IPs por parámetro,
da permisos a los binarios y levanta los módulos en **orden estricto** (con `sleep 2` entre
cada uno), cada uno en su propia ventana dentro de una sesión `tmux` llamada `plugnpray`:

```
kernel_memory -> memory_stick(s) -> swap -> kernel_scheduler -> io -> cpu
```

Se usa `tmux` (no `gnome-terminal`) para que funcione **headless** sobre SSH/PowerShell, sin
entorno gráfico, como en las VMs Ubuntu Server de la evaluación.

> Requiere tener los módulos **compilados** (binarios en `*/bin/`) y `tmux` instalado.
> Si la VM no lo trae: `sudo apt-get install -y tmux`.
> Los procesos iniciales (`.prc`) deben estar en `SCRIPTS_BASEPATH` (`/home/utnso/plug-n-pray-pruebas/`).

## Ver / bajar los módulos

```bash
./deploy/attach.sh          # asociarse a la sesión (o: tmux attach -t plugnpray)
./deploy/kill_all.sh        # bajar todos los módulos y cerrar la sesión tmux
```

Dentro de tmux: `Ctrl-b w` lista las ventanas, `Ctrl-b n`/`Ctrl-b p` cambian de módulo y
`Ctrl-b d` te desasocia **sin cortar** nada (los módulos siguen corriendo). Para la prueba
Mediano Plazo, entrá a la ventana `io_STDIN` y tipeá el texto ahí.

## Parámetros (todos opcionales, default `127.0.0.1`)

| Flag | Reemplaza | Módulo |
|------|-----------|--------|
| `--ip-kernel-memory <ip>`    | `IP_MEMORY`       | kernel_memory |
| `--ip-kernel-scheduler <ip>` | `IP_SCHEDULER`    | kernel_scheduler |
| `--ip-memory-stick <ip>`     | `IP_MEMORY_STICK` | memory_stick |
| `--proceso <archivo.prc>`    | proceso inicial del scheduler | — |
| `--allocation <BEST\|WORST>` | `ALLOCATION_STRATEGY` de kernel_memory | — |
| `--cpu-id <n>`               | identificador de la CPU (default 1) | cpu |
| `--modulos <lista>`          | qué módulos levanta **esta** máquina (coma). Default: todos | — |

Módulos válidos para `--modulos`: `kernel_memory`, `memory_stick`, `swap`,
`kernel_scheduler`, `io`, `cpu` (o `todos`). El orden de arranque se respeta siempre;
solo se lanzan los módulos elegidos.

## Pruebas

| Script | Proceso inicial | Sticks | Notas |
|--------|-----------------|--------|-------|
| `start_base.sh`          | `PLANI_PRE_0.prc` | 1× 256 | 2º run: `--proceso MEMORIA_PRE_0.prc` |
| `start_planificacion.sh` | `PCP.prc`         | 1× 256 | Corto plazo |
| `start_memoria.sh`       | `PLANI_MEM.prc`   | 4× (16/32/64/128) | 2º run: `--allocation WORST` |
| `start_mediano.sh`       | `PMP.prc`         | 4× (16/16/32/64)  | Ingresá texto en la ventana `io_STDIN` |
| `start_herencia.sh`      | `PHP.prc`         | 2× (16/16) | Herencia de prioridades |
| `start_estabilidad.sh`   | (obligatorio `--proceso`) | 1× 256 | Config la indica el ayudante |

## Ejemplos

```bash
# Todo en localhost
./deploy/start_planificacion.sh

# Distribuido: memoria en una VM, kernel en otra
./deploy/start_planificacion.sh --ip-kernel-memory 192.168.1.10 \
                                --ip-memory-stick   192.168.1.10 \
                                --ip-kernel-scheduler 192.168.1.20

# Prueba Memoria, segunda corrida con WORST
./deploy/start_memoria.sh --allocation WORST

# Bajar todo entre pruebas
./deploy/kill_all.sh
```

## Deploy en 2 (o más) máquinas

La idea: **la misma prueba** corre en las dos VMs, con las **mismas IPs**, pero cada una
levanta **distintos módulos** con `--modulos`. Las IPs le dicen a cada módulo dónde están
los demás.

### 1. Preparar cada VM (una sola vez): compilar con so-deploy
Primero asegurate de haber hecho `git push` de tu código (para que incluya `deploy/` y
`pruebas/`). Luego, en **cada** VM:

```bash
git clone https://github.com/sisoputnfrba/so-deploy.git
cd so-deploy
./deploy.sh -r=main -p=utils -p=kernel_memory -p=memory_stick -p=swap \
            -p=kernel_scheduler -p=cpu -p=io  tp-2026-1c-Pinguino-Cosmico
```

Eso instala las Commons, clona tu repo y compila todos los módulos en esa VM.
(`-r=main` = la branch donde está tu código.)

### 2. Levantar los módulos, repartidos por máquina
Supongamos memoria en `10.0.0.1` y kernel en `10.0.0.2`. Entrá al repo clonado
(`cd ~/so-deploy/tp-2026-1c-Pinguino-Cosmico`) en cada VM.

```bash
# --- Máquina A (10.0.0.1): lado memoria. ARRANCAR PRIMERO ---
./deploy/start_planificacion.sh \
    --ip-kernel-memory 10.0.0.1 --ip-memory-stick 10.0.0.1 \
    --modulos kernel_memory,memory_stick,swap

# --- Máquina B (10.0.0.2): lado kernel. Arrancar DESPUÉS de que A esté levantada ---
./deploy/start_planificacion.sh \
    --ip-kernel-memory 10.0.0.1 --ip-memory-stick 10.0.0.1 --ip-kernel-scheduler 10.0.0.2 \
    --modulos kernel_scheduler,io,cpu
```

> **Importante:** arrancá siempre la máquina de **memoria primero** (kernel_memory tiene que
> estar escuchando) y recién después la de **kernel**. El reparto de módulos es libre: podés
> poner, por ejemplo, una CPU extra en una tercera máquina con `--modulos cpu --cpu-id 2`.

El `.prc` inicial (`PCP.prc`, etc.) solo hace falta en la máquina que corre **kernel_memory**
(lo resuelve vía `SCRIPTS_BASEPATH`), no en las demás.
