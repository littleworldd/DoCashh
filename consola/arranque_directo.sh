#!/bin/bash
# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# DoCashh - arranque directo y pantalla de encendido
#
#   bash /roms/ports/docashh/arranque_directo.sh activar
#   bash /roms/ports/docashh/arranque_directo.sh desactivar
#   bash /roms/ports/docashh/arranque_directo.sh estado
#
# activar:
#   - la consola enciende directo en DoCashh (el boton EmulationStation sigue funcionando)
#   - logo de encendido DoCashh (se guarda el anterior)
#   - en vez de "Cargando ArkOS" se ve la misma imagen DoCashh
# desactivar: deja todo como estaba antes de activar.
#
# Salidas de emergencia:
#   - Mantener L1 presionado al encender: entra directo a EmulationStation.
#   - Crear un archivo llamado "no_arrancar" en roms/ports/docashh (desde el PC).
#   - El menu de recuperacion de ArkOS (BaRT) sigue funcionando igual.

ES=/usr/bin/emulationstation/emulationstation.sh
APP=/roms/ports/docashh
ARR="$APP/arranque"
RESPALDO="$ES.antes_docashh"
LOGO=/boot/logo.bmp
LOGO_ANTES=/boot/logo_antes_docashh.bmp
UNIT=/etc/systemd/system/docashh-splash.service
TMP=/tmp/es_docashh.sh

quitar_bloques() { sed '/# >>> DoCashh/,/# <<< DoCashh/d' "$1"; }

case "$1" in
activar)
    [ -f "$APP/docashh" ] || { echo "No encuentro $APP/docashh"; exit 1; }
    chmod +x "$APP/docashh" 2>/dev/null || sudo chmod +x "$APP/docashh"

    # 1) arranque directo (emulationstation.sh)
    [ -f "$RESPALDO" ] || sudo cp "$ES" "$RESPALDO" || { echo "No pude hacer el respaldo, no cambie nada"; exit 1; }
    quitar_bloques "$ES" > "$TMP.base"
    if ! grep -q '^  esdir="$(dirname $0)"' "$TMP.base" || ! grep -q '^  sudo /bin/plymouth hide-splash' "$TMP.base"; then
        echo "No reconozco emulationstation.sh, no cambie nada"; exit 1
    fi
    awk '
    !b1 && /^  sudo \/bin\/plymouth hide-splash/ {
        print "  # >>> DoCashh (menu de recuperacion visible)"
        print "  sudo -n /usr/local/bin/docashh-splash --kd 0 >/dev/null 2>&1"
        print "  # <<< DoCashh"
        b1 = 1
    }
    !b2 && /^  esdir="\$\(dirname \$0\)"/ {
        print "  # >>> DoCashh arranque directo (quitar con: bash /roms/ports/docashh/arranque_directo.sh desactivar)"
        print "  sudo chmod 666 /dev/tty1 /dev/fb0 2>/dev/null"
        print "  if [ -x /roms/ports/docashh/docashh ] && [ ! -f /roms/ports/docashh/no_arrancar ] && [ ! -f /tmp/docashh_arranco ]; then"
        print "    touch /tmp/docashh_arranco"
        print "    ( cd /roms/ports/docashh && ./docashh --arranque 2>>error.log )"
        print "  fi"
        print "  sudo -n /roms/ports/docashh/docashh --kd 0 >/dev/null 2>&1"
        print "  printf \"\\033c\\033[?25l\" > /dev/tty1"
        print "  # <<< DoCashh"
        b2 = 1
    }
    { print }' "$TMP.base" > "$TMP"
    if ! bash -n "$TMP"; then echo "El archivo quedo con errores, no cambie nada"; exit 1; fi
    sudo cp "$TMP" "$ES" && sudo chmod 755 "$ES"
    rm -f "$APP/no_arrancar" "$TMP" "$TMP.base"
    echo "- Arranque directo: listo"

    # 2) logo de encendido
    if [ -f "$ARR/logo_docashh.bmp" ] && [ "$(stat -c %s "$ARR/logo_docashh.bmp")" = "921654" ]; then
        [ -f "$LOGO_ANTES" ] || sudo cp "$LOGO" "$LOGO_ANTES"
        sudo cp "$ARR/logo_docashh.bmp" "$LOGO" && echo "- Logo de encendido: listo"
    else
        echo "- Logo de encendido: falta arranque/logo_docashh.bmp, lo salto"
    fi

    # 3) pantalla de carga DoCashh en vez de "Cargando ArkOS"
    if [ -f "$ARR/splash.raw" ] && [ -f "$ARR/docashh-splash.service" ]; then
        sudo mkdir -p /usr/local/share/docashh
        sudo cp "$ARR/splash.raw" /usr/local/share/docashh/splash.raw
        sudo cp "$APP/docashh" /usr/local/bin/docashh-splash && sudo chmod 755 /usr/local/bin/docashh-splash
        sudo cp "$ARR/docashh-splash.service" "$UNIT"
        if sudo systemctl daemon-reload && sudo systemctl enable docashh-splash.service >/dev/null 2>&1; then
            echo "- Pantalla de carga: lista"
        else
            echo "- Pantalla de carga: no se pudo activar"
        fi
    else
        echo "- Pantalla de carga: faltan archivos en arranque/, lo salto"
    fi
    sync
    echo "Listo. Reinicia la consola para verlo."
    echo "Para entrar directo a EmulationStation, manten L1 al encender."
    ;;
desactivar)
    quitar_bloques "$ES" > "$TMP"
    if ! bash -n "$TMP"; then echo "Algo raro paso, no cambie nada"; exit 1; fi
    sudo cp "$TMP" "$ES" && sudo chmod 755 "$ES"; rm -f "$TMP"
    echo "- Arranque directo: quitado"
    if [ -f "$LOGO_ANTES" ]; then sudo cp "$LOGO_ANTES" "$LOGO" && echo "- Logo de encendido: el de antes"; fi
    if [ -f "$UNIT" ]; then
        sudo systemctl disable docashh-splash.service >/dev/null 2>&1
        sudo rm -f "$UNIT"; sudo systemctl daemon-reload
        echo "- Pantalla de carga: la de ArkOS"
    fi
    sync
    echo "Listo: todo como antes."
    ;;
estado)
    grep -q "# >>> DoCashh" "$ES" && echo "Arranque directo: ACTIVADO" || echo "Arranque directo: desactivado"
    [ -f "$APP/no_arrancar" ] && echo "(pero existe el archivo no_arrancar, asi que no se abre)"
    cmp -s "$LOGO" "$ARR/logo_docashh.bmp" && echo "Logo de encendido: DoCashh" || echo "Logo de encendido: otro"
    systemctl is-enabled docashh-splash.service >/dev/null 2>&1 && echo "Pantalla de carga: DoCashh" || echo "Pantalla de carga: ArkOS"
    ;;
*)
    echo "Uso: bash $0 activar | desactivar | estado"
    ;;
esac
