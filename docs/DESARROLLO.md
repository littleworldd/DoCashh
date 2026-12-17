# Desarrollo

## Dependencias

En un PC con Debian o Ubuntu (x86_64):

```sh
sudo apt install build-essential libsdl2-dev libsdl2-image-dev libsdl2-ttf-dev libsdl2-mixer-dev ffmpeg zip
pip install ziglang cairosvg cairocffi pillow
```

`ffmpeg` solo hace falta para generar las canciones de demostración y el GIF del README.

## Objetivos de `make`

| Comando | Resultado |
|---|---|
| `make` | `build/docashh_pc`: la misma interfaz compilada para el PC |
| `make consola` | `build/consola/docashh`: binario aarch64 para la R36S |
| `make demo` | `build/demo/`: carpeta `roms` de demostración con juegos, carátulas y canciones inventados |
| `make capturas` | Recorre la interfaz y regenera `docs/capturas/*.png` y `docs/demo.gif` |
| `make tema` | `build/tema/DoCashh`: tema de EmulationStation (lo genera `herramientas/generar_tema_es.py`) |
| `make arranque` | Regenera `consola/arranque/splash.raw` y `logo_docashh.bmp` desde la intro |
| `make paquete` | `build/DoCashh-v1.zip`, con la estructura de la carpeta `roms` |

## Compilación cruzada

`herramientas/compilar_aarch64.sh` compila para la consola sin necesitar su sistema de archivos:

1. Compila `src/docashh.c` a un objeto aarch64 con `zig cc -target aarch64-linux-gnu.2.27`. La glibc 2.27 es la de ArkOS, así que el binario no pide versiones más nuevas.
2. Lista los símbolos externos que usa el programa (`nm -u`) y genera cuatro bibliotecas *stub*: `libSDL2-2.0.so.0`, `libSDL2_image-2.0.so.0`, `libSDL2_ttf-2.0.so.0` y `libSDL2_mixer-2.0.so.0`. Solo declaran esos símbolos.
3. Enlaza contra esos stubs. En la consola, el cargador dinámico usa las SDL2 reales del sistema, que tienen el mismo SONAME.

El resultado depende solo de `libSDL2*`, `libc`, `libm` y `libdl`, con GLIBC_2.27 como versión máxima.

**Ojo con SDL_mixer 2.0.2**: es la versión de ArkOS, y en ella `Mix_LoadWAV` y `Mix_PlayChannel` son macros. En su lugar se usan `Mix_LoadWAV_RW` y `Mix_PlayChannelTimed`.

## Probar en el PC

```sh
make demo
cd build
DOCASHH_WINDOWED=1 DOCASHH_ROMS=$PWD/demo/roms DOCASHH_ESCFG=$PWD/demo/es_systems.cfg ./docashh_pc
```

Teclado: flechas, `Z` = A, `X` = B, `A` = X, `S` = Y, `Q`/`W` = L/R, `Enter` = Start, `Retroceso` = Select y `Esc` para salir. Si tienes un control USB, también funciona.

## Modo de prueba (sin pantalla)

`DOCASHH_TEST` recibe un guion separado por comas:

| Paso | Acción |
|---|---|
| `wait:MS` | Espera MS milisegundos |
| `key:BOTON` | Presiona un botón: `UP DOWN LEFT RIGHT A B X Y L R START SELECT R3` |
| `type:TEXTO` | Escribe en el buscador y busca |
| `shot:archivo.png` | Guarda una captura del siguiente cuadro |
| `pill:TEXTO` | Muestra el aviso "Ahora suena" |
| `vol:N` | Muestra la burbuja de volumen |
| `quit` | Sale |

Ejemplo, el buscador:

```sh
SDL_VIDEODRIVER=dummy DOCASHH_SOFT=1 DOCASHH_SKIPINTRO=1 \
DOCASHH_ROMS=$PWD/demo/roms DOCASHH_ESCFG=$PWD/demo/es_systems.cfg \
DOCASHH_TEST="wait:1200,key:DOWN,key:RIGHT,key:RIGHT,key:RIGHT,key:A,wait:800,type:NE,wait:800,shot:buscar.png,quit" \
./docashh_pc
```

Simuladores en `pruebas/`:

- `bin/retroarch` se comporta como RetroArch: espera y sale ordenadamente con `SIGTERM`. Así se prueban el lanzamiento y el menú de pausa (`DOCASHH_TEST_PAUSE=2500`).
- `falso_aplay.sh` consume el audio a velocidad real. Así funciona el motor de audio sin tarjeta de sonido (`DOCASHH_APLAY=...`).

`pruebas/capturas.sh` usa todo esto para recorrer las diez pantallas principales en cada `make capturas`.

## Gráficos

Ningún gráfico se dibuja a mano. Todos salen de código:

- `herramientas/generar_iconos.py`: íconos, botones redondos, disco del reproductor y título, a partir de SVG (`assets/ui/`).
- `herramientas/generar_fondo.py`: fondo de la intro, con lirios vectoriales dibujados con cairo.
- `herramientas/generar_tema_es.py`: tema de EmulationStation para más de 120 sistemas, con colores y siluetas por tipo de consola.
- `herramientas/generar_arranque.sh`: imágenes de encendido, a partir del primer cuadro de la intro.
