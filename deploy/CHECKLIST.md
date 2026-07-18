# Checklist de entrega — deploy multi-VM

Regla de oro: **en CADA máquina hay que pasar las IPs de los módulos que corren en OTRA
máquina.** Si te olvidás, el script ahora corta con un mensaje que te dice qué flag falta
(antes los módulos se lanzaban igual y morían marcando a 127.0.0.1 — la falla de la
corrida de estabilidad del 17/07).

## Antes de cada corrida (en TODAS las VMs)

```bash
cd ~/tp-2026-1c-Pinguino-Cosmico
./deploy/kill_all.sh        # baja cualquier corrida anterior
git pull && make -C utils && for m in kernel_memory kernel_scheduler memory_stick swap cpu io; do make -C $m; done
ip addr | grep "inet "      # anotá la IP de esta VM
```

El orden entre máquinas ya NO es crítico (todos los módulos reintentan la conexión
30 veces × 1 s), pero lo cómodo sigue siendo: primero la VM con `kernel_memory`,
después el resto.

## Layout A (el que les funcionó)

VM1: kernel_memory + io · VM2: memory_stick + kernel_scheduler · VM3: swap + cpu

```bash
# VM1
./deploy/start_<prueba>.sh --modulos kernel_memory,io \
    --ip-kernel-scheduler <IP_VM2>

# VM2
./deploy/start_<prueba>.sh --modulos memory_stick,kernel_scheduler --proceso <archivo.prc> \
    --ip-kernel-memory <IP_VM1> --ip-memory-stick <IP_VM2>

# VM3
./deploy/start_<prueba>.sh --modulos swap,cpu \
    --ip-kernel-memory <IP_VM1> --ip-kernel-scheduler <IP_VM2> --ip-memory-stick <IP_VM2>
```

## Layout B (el que falló el 17/07, ahora soportado)

VM1: kernel_scheduler + kernel_memory · VM2: memory_stick + io · VM3: cpu + swap

```bash
# VM1
./deploy/start_<prueba>.sh --modulos kernel_scheduler,kernel_memory --proceso <archivo.prc>

# VM2
./deploy/start_<prueba>.sh --modulos memory_stick,io \
    --ip-kernel-memory <IP_VM1> --ip-kernel-scheduler <IP_VM1> --ip-memory-stick <IP_VM2>

# VM3
./deploy/start_<prueba>.sh --modulos cpu,swap \
    --ip-kernel-memory <IP_VM1> --ip-kernel-scheduler <IP_VM1> --ip-memory-stick <IP_VM2>
```

Notas:
- `--ip-memory-stick` es la IP de la máquina donde corren los **sticks** (es la dirección
  que el stick anuncia para que las CPUs se conecten a él). Siempre la IP de la VM de los sticks.
- `--proceso` solo hace falta en la máquina que levanta `kernel_scheduler`
  (en estabilidad es obligatorio; en las demás pruebas ya tiene default).
- `--cpu-id N` si levantan más de una CPU (una por corrida del script o a mano).

## Hot-add de memory stick (prueba estabilidad)

Cuando el ayudante pida agregar memoria en caliente, en la VM de los sticks:

```bash
# el config ya quedó copiado y con las IPs correctas por el start_*.sh
./memory_stick/bin/memory_stick ./memory_stick/memory_stick.config <tamanio>
```

Si la corrida es multi-VM, verificá que `IP_MEMORY_STICK` del config sea la IP de esa VM
(el `start_*.sh` lo deja bien si pasaste `--ip-memory-stick`).

## Ver qué está pasando

```bash
./deploy/attach.sh            # entra a la sesión tmux (Ctrl-b w lista ventanas, Ctrl-b d sale)
tail -f <modulo>/<modulo>.log # logs de cada módulo, desde la raíz del repo
```

## Si algo no conecta

- `Abortando: <X> no está disponible en <ip>:<puerto>` → esa IP/flag está mal o el módulo
  destino no está levantado. El mensaje ya dice a dónde estaba marcando.
- `bind: Address already in use` → quedó un proceso viejo: `./deploy/kill_all.sh` y reintentar.
