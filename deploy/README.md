# Deploy — Plug & Pray

Scripts para levantar el sistema distribuido para cada prueba final. Cada `start_*.sh`
copia los `.config` desde `pruebas/<prueba>/` a cada módulo, reemplaza las IPs por parámetro,
da permisos a los binarios y levanta los módulos en **orden estricto** (con `sleep 2` entre
cada uno), cada uno en una ventana `gnome-terminal`:

```
kernel_memory -> memory_stick(s) -> swap -> kernel_scheduler -> io -> cpu
```

> Requiere tener los módulos **compilados** (binarios en `*/bin/`) y `gnome-terminal`.
> Los procesos iniciales (`.prc`) deben estar en `SCRIPTS_BASEPATH` (`/home/utnso/plug-n-pray-pruebas/`).

## Parámetros (todos opcionales, default `127.0.0.1`)

| Flag | Reemplaza | Módulo |
|------|-----------|--------|
| `--ip-kernel-memory <ip>`    | `IP_MEMORY`       | kernel_memory |
| `--ip-kernel-scheduler <ip>` | `IP_SCHEDULER`    | kernel_scheduler |
| `--ip-memory-stick <ip>`     | `IP_MEMORY_STICK` | memory_stick |
| `--proceso <archivo.prc>`    | proceso inicial del scheduler | — |
| `--allocation <BEST\|WORST>` | `ALLOCATION_STRATEGY` de kernel_memory | — |
| `--cpu-id <n>`               | identificador de la CPU (default 1) | cpu |

## Pruebas

| Script | Proceso inicial | Sticks | Notas |
|--------|-----------------|--------|-------|
| `start_base.sh`          | `PLANI_PRE_0.prc` | 1× 256 | 2º run: `--proceso MEMORIA_PRE_0.prc` |
| `start_planificacion.sh` | `PCP.prc`         | 1× 256 | Corto plazo |
| `start_memoria.sh`       | `PLANI_MEM.prc`   | 4× (16/32/64/128) | 2º run: `--allocation WORST` |
| `start_mediano.sh`       | `PMP.prc`         | 4× (16/16/32/64)  | Levanta IO `STDIN` + `STDOUT` |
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
