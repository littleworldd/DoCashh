#!/bin/sh
# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# Compila DoCashh para la R36S (aarch64, glibc 2.27 de ArkOS) desde un PC Linux x86_64.
#
# No hace falta un sysroot de ArkOS: se compila con zig (clang + glibc 2.27 incluidas)
# y se enlaza contra bibliotecas "stub" que solo declaran los simbolos de SDL2 que usa
# el programa. En la consola se cargan las SDL2 reales del sistema (mismo SONAME).
#
# Requisitos: zig (o "pip install ziglang"), sdl2-config (headers de SDL2), nm y,
# opcional, llvm-strip.
set -e
cd "$(dirname "$0")/.."
OUT=build/consola; ST=$OUT/stubs
mkdir -p "$ST"

if command -v zig >/dev/null 2>&1; then ZIG="zig"; else ZIG="python3 -m ziglang"; fi
TARGET="-target aarch64-linux-gnu.2.27"
# Headers de SDL2 del PC. En Debian/Ubuntu SDL_config.h es un envoltorio multiarquitectura:
# se reemplaza por la configuracion real (Linux 64 bits, valida tambien para aarch64).
SDLINC=$(sdl2-config --cflags | tr ' ' '\n' | sed -n 's/^-I//p' | head -1)
rm -rf $OUT/include; mkdir -p $OUT/include; cp -r "$SDLINC" $OUT/include/SDL2
REAL=$(ls /usr/include/*/SDL2/_real_SDL_config.h 2>/dev/null | head -1)
if grep -q _real_SDL_config.h $OUT/include/SDL2/SDL_config.h && [ -n "$REAL" ]; then
    cp "$REAL" $OUT/include/SDL2/SDL_config.h
fi
CF="-I$OUT/include/SDL2 -D_REENTRANT -Isrc -O2 -w -DSDL_DISABLE_IMMINTRIN_H"

echo "== compilando objeto aarch64"
$ZIG cc $TARGET $CF -c src/docashh.c -o $OUT/docashh.o

echo "== generando stubs de SDL2 desde los simbolos usados"
NM=nm; command -v llvm-nm >/dev/null 2>&1 && NM=llvm-nm
$NM -u $OUT/docashh.o | awk '{print $NF}' | sort -u > $OUT/simbolos.txt
gen() { # $1 = soname sin "lib" ni ".so.0", $2 = prefijo de simbolos
    grep -E "^$2" $OUT/simbolos.txt | sed 's/.*/void &(void){}/' > $ST/$1.c
    $ZIG cc $TARGET -shared -nostdlib -Wl,-soname,lib$1.so.0 -o $ST/lib$1.so.0 $ST/$1.c
}
gen SDL2-2.0       'SDL_'
gen SDL2_image-2.0 'IMG_'
gen SDL2_ttf-2.0   'TTF_'
gen SDL2_mixer-2.0 'Mix_'

echo "== enlazando"
$ZIG cc $TARGET -o $OUT/docashh.full $OUT/docashh.o \
    $ST/libSDL2-2.0.so.0 $ST/libSDL2_image-2.0.so.0 $ST/libSDL2_ttf-2.0.so.0 $ST/libSDL2_mixer-2.0.so.0 \
    -ldl -lm -lpthread
if command -v llvm-strip >/dev/null 2>&1; then llvm-strip -o $OUT/docashh $OUT/docashh.full
else cp $OUT/docashh.full $OUT/docashh; fi
echo "== listo: $OUT/docashh"
file $OUT/docashh 2>/dev/null || true
