#!/bin/bash
# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# Abre el menu DoCashh (version ya compilada para la R36S)
DIR="$(cd "$(dirname "$0")" && pwd)/docashh"
ES=/usr/bin/emulationstation/emulationstation.sh
# Si el arranque directo esta activado, se abre DoCashh "como al encender": se reinicia la interfaz
# y DoCashh arranca antes que EmulationStation. Asi EmulationStation no queda detras ocupando el audio
# (si lo ocupa, la musica y los juegos no pueden sonar juntos).
if grep -q "# >>> DoCashh arranque directo" "$ES" 2>/dev/null && [ ! -f "$DIR/no_arrancar" ]; then
    printf "\033c\033[?25l" > /dev/tty1 2>/dev/null
    rm -f /tmp/docashh_arranco
    sudo systemctl --no-block restart emulationstation
    sleep 10
    exit 0
fi
cd "$DIR" || exit 1
sudo chmod 666 /dev/tty1 /dev/fb0 2>/dev/null
sudo chmod +x ./docashh 2>/dev/null || chmod +x ./docashh
./docashh 2>> error.log
rc=$?
sudo -n ./docashh --kd 0 >/dev/null 2>&1   # por si acaso: la consola vuelve a modo texto
if [ $rc -ne 0 ]; then
    printf "\033c" > /dev/tty1
    echo "" > /dev/tty1
    echo "  DoCashh se cerro con un error." > /dev/tty1
    echo "  Detalle en ports/docashh/log.txt y error.log" > /dev/tty1
    sleep 6
fi
printf "\033c\033[?25l" > /dev/tty1
