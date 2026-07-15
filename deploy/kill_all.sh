#!/usr/bin/env bash
# Baja todos los módulos de Plug & Pray. Útil para reiniciar rápido entre pruebas.
# No usa `set -e` para no cortar si algún módulo no está corriendo.
echo "==> Bajando módulos de Plug & Pray..."
# Se bajan primero los clientes y por último kernel_memory.
for m in cpu io kernel_scheduler memory_stick swap kernel_memory; do
    if pkill -f "$m/bin/$m"; then
        echo "    $m detenido"
    else
        echo "    $m no estaba corriendo"
    fi
done
# Cierra la sesión tmux (esto ya baja los procesos que viven adentro; el pkill de
# arriba queda como red de seguridad para procesos lanzados fuera de tmux).
if tmux kill-session -t plugnpray 2>/dev/null; then
    echo "    sesión tmux plugnpray cerrada"
else
    echo "    sesión tmux plugnpray no estaba abierta"
fi
echo "==> Listo."
