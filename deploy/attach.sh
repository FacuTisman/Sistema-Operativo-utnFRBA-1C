#!/usr/bin/env bash
# Se asocia a la sesión tmux donde corren los módulos de Plug & Pray.
# Ctrl-b w = lista ventanas | Ctrl-b n/p = cambia de módulo | Ctrl-b d = desasocia sin cortar.
exec tmux attach -t plugnpray
