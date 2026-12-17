#!/bin/sh
# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# Recorre la interfaz con el arnes de pruebas integrado (DOCASHH_TEST) y guarda capturas
# en docs/capturas. Corre en cualquier PC Linux sin pantalla (SDL_VIDEODRIVER=dummy).
#
#   make capturas
#
# El guion de DOCASHH_TEST es una lista separada por comas:
#   wait:MS  key:BOTON  shot:ARCHIVO.png  type:TEXTO  pill:TEXTO  vol:N  quit
set -e
RAIZ=$(cd "$(dirname "$0")/.." && pwd)
B=$RAIZ/build; D=$B/demo; R=$D/roms; OUT=$RAIZ/docs/capturas
mkdir -p "$OUT" "$R/themes"
[ -d "$B/tema/DoCashh" ] || python3 "$RAIZ/herramientas/generar_tema_es.py" >/dev/null
ln -sfn ../../../tema/DoCashh "$R/themes/DoCashh"

# estado inicial: un juego en "Seguir jugando" y cuatro favoritos
rm -f "$B/ajustes.txt" "$B/pendientes.txt"
printf 'gba\n%s/gba/Nebula Drift.gba\nNebula Drift\n%s/gba/boxart/Nebula Drift.png\n0\n' "$R" "$R" > "$B/ultimo.txt"
: > "$B/favoritos.txt"
for f in "megadrive|Neon Avenue|md" "gba|Pixel Knight|gba" "snes|Star Forge|sfc" "psx|Velvet Racer|chd"; do
    s=${f%%|*}; r=${f#*|}; n=${r%%|*}; e=${r##*|}
    printf '%s\t%s/%s/%s.%s\t%s\t%s/%s/boxart/%s.png\n' "$s" "$R" "$s" "$n" "$e" "$n" "$R" "$s" "$n" >> "$B/favoritos.txt"
done

correr() { # $1 = guion, $2 = 1 si salta la intro, $3 = ms para pausar el juego (opcional)
    ( cd "$B" && env SDL_VIDEODRIVER=dummy DOCASHH_SOFT=1 DOCASHH_WINDOWED=1 \
        ${2:+DOCASHH_SKIPINTRO=1} ${3:+DOCASHH_TEST_PAUSE=$3} \
        DOCASHH_APLAY="$RAIZ/pruebas/falso_aplay.sh" DOCASHH_ROMS="$R" DOCASHH_ESCFG="$D/es_systems.cfg" \
        DOCASHH_TEST="$1" timeout 90 ./docashh_pc >/dev/null 2>&1 )
}
D5="key:DOWN,wait:250,key:DOWN,wait:250,key:DOWN,wait:250,key:DOWN,wait:250,key:DOWN,wait:250"

echo "intro";        correr "wait:2900,shot:$OUT/01_intro.png,quit" ""
echo "inicio";       correr "wait:1500,pill:Neon Nights,wait:600,shot:$OUT/02_inicio.png,quit" 1
echo "consolas";     correr "wait:1200,key:DOWN,wait:300,key:A,wait:1200,shot:$OUT/03_consolas.png,key:A,wait:1300,key:DOWN,wait:250,key:DOWN,wait:700,shot:$OUT/04_lista.png,quit" 1
echo "favoritos";    correr "wait:1200,key:DOWN,wait:300,key:RIGHT,wait:300,key:A,wait:1300,shot:$OUT/05_favoritos.png,quit" 1
echo "musica";       correr "wait:1200,key:DOWN,wait:300,key:RIGHT,wait:250,key:RIGHT,wait:250,key:A,wait:1200,key:DOWN,wait:250,key:A,wait:6500,shot:$OUT/06_musica.png,quit" 1
echo "buscar";       correr "wait:1200,key:DOWN,wait:300,key:RIGHT,wait:250,key:RIGHT,wait:250,key:RIGHT,wait:250,key:A,wait:900,type:NE,wait:900,shot:$OUT/07_buscar.png,quit" 1
echo "ajustes";      correr "wait:1200,key:DOWN,wait:300,key:RIGHT,wait:250,key:RIGHT,wait:250,key:RIGHT,wait:250,key:RIGHT,wait:250,key:A,wait:1300,shot:$OUT/08_ajustes.png,$D5,$D5,key:DOWN,wait:250,key:A,wait:1500,shot:$OUT/09_informacion.png,quit" 1
echo "pausa";        correr "wait:1200,key:DOWN,wait:300,key:RIGHT,wait:250,key:RIGHT,wait:250,key:A,wait:1200,key:A,wait:1500,key:B,wait:900,key:UP,wait:400,key:A,wait:7000,shot:$OUT/10_pausa.png,quit" 1 2500
# GIF animado para el README (intro + navegacion). Necesita ffmpeg.
if command -v ffmpeg >/dev/null 2>&1; then
    echo "gif"; rm -f "$B/pendientes.txt"; T=$B/gif; rm -rf "$T"; mkdir -p "$T"; S=""; i=0
    f() { n=$1; while [ "$n" -gt 0 ]; do i=$((i+1)); S="$S,wait:$2,shot:$T/f$(printf %03d $i).png"; n=$((n-1)); done; }
    f 38 100; S="$S,key:DOWN"; f 4 90; S="$S,key:A"; f 10 90; S="$S,key:RIGHT"; f 4 90; S="$S,key:RIGHT"; f 4 90
    S="$S,key:LEFT,wait:200,key:LEFT"; f 4 90; S="$S,key:A"; f 14 90; S="$S,key:DOWN"; f 3 90; S="$S,key:DOWN"; f 10 100
    correr "${S#,},quit" ""
    ffmpeg -loglevel error -y -framerate 10 -i "$T/f%03d.png" \
        -vf "scale=480:360:flags=lanczos,split[a][b];[a]palettegen=max_colors=160:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle" \
        "$RAIZ/docs/demo.gif"
fi
echo "listo: $OUT"; ls "$OUT"
