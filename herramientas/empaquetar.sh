#!/bin/sh
# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# Arma build/DoCashh-v1.zip con la misma estructura que la carpeta "roms" de la consola:
#   roms/ports/DoCashh.sh
#   roms/ports/docashh/          (programa, assets, scripts y archivos de arranque)
#   roms/themes/DoCashh/         (tema de EmulationStation, tambien da el arte de cada consola)
set -e
RAIZ=$(cd "$(dirname "$0")/.." && pwd); B=$RAIZ/build; P=$B/paquete
[ -f "$B/consola/docashh" ] || "$RAIZ/herramientas/compilar_aarch64.sh"
[ -d "$B/tema/DoCashh" ] || python3 "$RAIZ/herramientas/generar_tema_es.py"
rm -rf "$P"; mkdir -p "$P/roms/ports/docashh" "$P/roms/themes"
cp "$RAIZ/consola/DoCashh.sh" "$P/roms/ports/"
cp "$B/consola/docashh" "$RAIZ/consola/arranque_directo.sh" "$RAIZ/consola/restaurar_retroarch.sh" "$P/roms/ports/docashh/"
cp -r "$RAIZ/consola/arranque" "$RAIZ/assets" "$P/roms/ports/docashh/"
cp -r "$B/tema/DoCashh" "$P/roms/themes/"
chmod +x "$P/roms/ports/DoCashh.sh" "$P/roms/ports/docashh/"*.sh "$P/roms/ports/docashh/docashh"
( cd "$P" && rm -f "$B/DoCashh-v1.zip" && zip -qr "$B/DoCashh-v1.zip" roms )
echo "listo: $B/DoCashh-v1.zip"; du -h "$B/DoCashh-v1.zip"
