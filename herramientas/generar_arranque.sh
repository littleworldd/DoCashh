#!/bin/sh
# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# Genera las imagenes de arranque a partir de la pantalla final de la intro:
#   consola/arranque/splash.raw        640x480 BGRA, la pinta docashh-splash.service en /dev/fb0
#   consola/arranque/logo_docashh.bmp  640x480 BMP 24 bits, logo de u-boot (/boot/logo.bmp)
set -e
RAIZ=$(cd "$(dirname "$0")/.." && pwd); B=$RAIZ/build; A=$RAIZ/consola/arranque
mkdir -p "$A"
( cd "$B" && SDL_VIDEODRIVER=dummy DOCASHH_SOFT=1 DOCASHH_WINDOWED=1 DOCASHH_RENDER_SPLASH="$B/splash.png" \
  DOCASHH_ROMS="$B/demo/roms" DOCASHH_ESCFG="$B/demo/es_systems.cfg" timeout 30 ./docashh_pc >/dev/null 2>&1 || true )
python3 - "$B/splash.png" "$A" <<'PY'
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("RGB").resize((640, 480))
r, g, b = im.split(); a = Image.new("L", im.size, 255)
open(sys.argv[2] + "/splash.raw", "wb").write(Image.merge("RGBA", (b, g, r, a)).tobytes())
im.save(sys.argv[2] + "/logo_docashh.bmp")
print("listo:", sys.argv[2])
PY
