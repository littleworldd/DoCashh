# Historial de cambios

## v1 (diciembre de 2026)

**Ports de PC**
- Atajos dentro del juego: SELECT + X para pausar la música, SELECT + arriba/abajo para el volumen y mantener SELECT + Y para salir.
- Al salir de un port, solo se termina el juego. Los scripts siguen vivos y alcanzan a hacer su limpieza.
- Carátulas y nombres reales tomados de su `gameinfo.xml`.

**Audio**
- Dos volúmenes separados, el del juego y el de la música, con barras horizontales en Ajustes y en el menú de pausa.
- Motor de audio propio (versión 9): dr_mp3, mezcla de efectos y salida por `aplay` a `dmix`. Por fin la música y el juego suenan juntos sin que el juego se acelere.

**Lanzamiento**
- Si el arranque directo está activo, `DoCashh.sh` reinicia la interfaz al abrir DoCashh desde Ports. Así EmulationStation no queda ocupando la tarjeta de sonido.

## v0.6

**Pantallas**
- Inicio reorganizado: "Seguir jugando" y hasta 10 favoritos, más secciones para Consolas, Favoritos, Música, Buscar y Ajustes.
- Ajustes: apagado automático con un desvanecimiento lento de 15 segundos, fondos animados, sonidos de menú, color del tema y brillo.
- Pantalla de información: almacenamiento, IP, temperatura, batería y juegos por sistema.

**Buscador y diálogos**
- Buscador con teclado QWERTY en español.
- Mantener B borra rápido sin salir del buscador.
- Desde el teclado, arriba vuelve a los resultados.
- Diálogos de confirmación que se eligen con las flechas.

**Herramientas de ArkOS**
- Se abren en modo texto y ya no cuentan como último juego ni como favoritos.

## v0.5

**Arranque**
- Arranque directo en DoCashh, con logo de encendido propio y servicio `docashh-splash`.
- Salidas de emergencia: L1 al encender, archivo `no_arrancar` o BaRT.

**Transiciones**
- Sin la imagen de "cargando" del firmware ni texto de consola: modo `KD_GRAPHICS`, cuadro final pintado en `/dev/fb0` y sin `perfmax`.
- La intro ya no se puede saltar, y precarga todo lo que necesita el inicio.

## v0.4

**Menú de pausa**
- Se abre con SELECT + Y: guarda el estado de RetroArch y permite continuar, cambiar la música, guardar y salir, o salir sin guardar.
- Pausa en un solo paso, sin la doble confirmación de RetroArch.

**RetroArch**
- Atajos del firmware que chocaban (como el aviso de batería por voz) desactivados mediante `--appendconfig`.
- `config_save_on_exit = false`, para no tocar la configuración principal de RetroArch.

## v0.3

**Interfaz**
- Interfaz al estilo de las consolas actuales, con arte y degradados por consola.
- Favoritos y carátulas, con descarga desde libretro-thumbnails.

**Música**
- Reproductor de MP3 que sigue sonando dentro de los juegos.
- Burbujas de aviso tipo iPhone y burbuja de volumen.

## v0.1 – v0.2

- Primer menú en SDL2 para la R36S: lista de sistemas y juegos leída desde `es_systems.cfg`.
- Compilación cruzada con zig y bibliotecas stub (glibc 2.27).
