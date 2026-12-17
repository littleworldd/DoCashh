#!/bin/bash
# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# Devuelve a tu retroarch.cfg normal los valores que DoCashh v1 (por error) dejo guardados.
# Uso: bash /roms/ports/docashh/restaurar_retroarch.sh
for CFG in /home/ark/.config/retroarch/retroarch.cfg /home/ark/.config/retroarch32/retroarch.cfg; do
    [ -f "$CFG" ] || continue
    cp "$CFG" "$CFG.antes_restaurar"
    poner() { # clave valor
        if grep -q "^$1 = " "$CFG"; then sed -i "s|^$1 = .*|$1 = \"$2\"|" "$CFG"; else echo "$1 = \"$2\"" >> "$CFG"; fi
    }
    poner audio_driver alsathread
    poner audio_device ""
    poner network_cmd_enable false
    poner input_screenshot_btn 3
    poner savestate_auto_save false
    poner savestate_auto_load false
    poner log_to_file false
    poner log_verbosity false
    poner frontend_log_level 1
    poner libretro_log_level 1
    echo "Listo: $CFG (copia del anterior en $CFG.antes_restaurar)"
done
