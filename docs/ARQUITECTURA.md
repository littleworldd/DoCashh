# Arquitectura de DoCashh

DoCashh es un solo programa en C99 (`src/docashh.c`) que usa SDL2 para video, texto, imágenes y controles. Se ejecuta en la R36S como usuario `ark`, dentro de ArkOS (Ubuntu 19.10 aarch64, glibc 2.27). Este documento describe cómo está organizado por dentro y cómo se relaciona con el sistema de la consola.

## Organización del código

El archivo está dividido en secciones, en este orden:

| Sección | Responsabilidad |
|---|---|
| rutas / utilidades | Rutas de la app y de `roms`, lectura de archivos y listas de texto, registro (`log.txt`). |
| texto / imágenes | Caché de fuentes TTF por tamaño, caché de texturas con carga diferida y dibujo con escala y tinte. |
| sistemas / juegos | Lectura de `es_systems.cfg` (sistemas, extensiones y comandos) y búsqueda de juegos en cada carpeta. Nombres desde `gamelist.xml` o `gameinfo.xml`. |
| carátulas | Búsqueda local (`images/`, `boxart/`, `media/`…), carátulas de PortMaster y cola de descargas desde libretro-thumbnails en segundo plano. |
| favoritos | Lista persistente en `favoritos.txt`. |
| música / motor de audio | Lista de MP3 de `roms/music`, decodificación con dr_mp3, mezcla de efectos y salida por `aplay`. |
| entrada | Lectura de los botones desde `es_input.cfg`, con valores por defecto de la R36S, y repetición al mantener presionado. |
| burbuja / volumen | Avisos estilo iPhone ("Ahora suena", batería baja) y burbuja de volumen. |
| pantallas | Dibujo y lógica de cada pantalla. |
| video / transiciones | Liberar y recuperar la pantalla al abrir un juego sin parpadeos. |
| RetroArch / pausa | Comandos UDP a RetroArch, menú de pausa y atajos de los ports de PC. |
| buscador / ajustes / información | Pantallas secundarias. |
| apagado automático | Atenúa lentamente la pantalla y apaga la consola tras un tiempo sin uso. |
| modo de prueba | Guion `DOCASHH_TEST` para recorrer la interfaz sin pantalla. |

## Máquina de estados de la interfaz

Cada pantalla es un estado. `go(pantalla)` cambia de estado y reinicia el reloj de la animación de entrada. Todas las pantallas se dibujan cuadro a cuadro a unos 60 FPS. Las posiciones se interpolan con funciones de suavizado (`approach`, `ease_out`), lo que da las animaciones de zoom y deslizamiento.

```mermaid
stateDiagram-v2
    [*] --> SC_INTRO
    SC_INTRO --> SC_HOME: precarga terminada
    SC_HOME --> SC_CONSOLES: Consolas
    SC_HOME --> SC_LIST: Favoritos
    SC_HOME --> SC_MUSIC: Música
    SC_HOME --> SC_SEARCH: Buscar
    SC_HOME --> SC_SETTINGS: Ajustes
    SC_CONSOLES --> SC_LIST: A
    SC_SETTINGS --> SC_INFO: Información
    SC_SETTINGS --> SC_CONFIRM: reiniciar / apagar / ES
    SC_LIST --> Juego: A
    SC_HOME --> Juego: Seguir jugando
    SC_SEARCH --> Juego: A
    Juego --> SC_PAUSE: SELECT + Y
    Juego --> SC_HOME: el juego termina
    SC_PAUSE --> Juego: Continuar
    SC_PAUSE --> SC_MUSIC: Música
    SC_HOME --> SC_RESUMEQ: juego con partida en pausa
```

La intro **precarga** durante la animación todo lo que necesita la pantalla de inicio (íconos, fondos de consola y carátulas de favoritos). Así el menú nunca aparece a medio cargar.

## Flujo al abrir un juego

```mermaid
sequenceDiagram
    participant U as Usuario
    participant D as DoCashh
    participant K as Kernel (TTY / fb0)
    participant J as Juego (RetroArch / port)
    U->>D: A sobre un juego
    D->>D: arma el comando de es_systems.cfg<br/>(quita "sudo perfmax", agrega --appendconfig)
    D->>K: CPU y GPU en modo rendimiento (sudo)
    D->>K: TTY en KD_GRAPHICS y último cuadro en /dev/fb0
    D->>D: libera video y audio de SDL
    D->>J: fork + exec (sh -c comando)
    loop mientras el juego corre
        D->>D: lee el control (SELECT+Y, SELECT+izq/der…)
        D-->>J: SHOW_MSG por UDP 55355 (aviso de canción)
    end
    alt SELECT + Y en RetroArch
        D->>J: SIGTERM → RetroArch guarda el estado y sale
        D->>U: menú de pausa
    else mantener SELECT + Y en un port
        D->>J: SIGTERM solo al juego (los scripts hacen su limpieza)
    end
    J-->>D: termina
    D->>K: recupera la pantalla sin mostrar la consola de texto
```

Detalles importantes:

- **`--appendconfig`**: DoCashh genera `ra_docashh.cfg` y `ra_continuar.cfg`. Activan el guardado automático del estado al salir, los comandos de red y el volumen del juego en dB, y desactivan los atajos que chocan con los de DoCashh. Con `config_save_on_exit = false`, RetroArch no copia esos valores a su configuración principal.
- **Ports de PC**: se lanzan en su propio grupo de procesos (`setpgid`). Al salir, `port_signal()` recorre `/proc`, identifica los procesos del grupo por su `cmdline` y termina solo los programas, no los scripts `sh`/`bash`/`*.sh`. A los 5 s manda `SIGKILL`, y a los 15 s cierra el grupo completo.
- **Herramientas de ArkOS** (Opciones / Tools): se abren en modo texto y con la TTY como entrada. No cuentan como "último juego" ni como favoritos.

## Motor de audio

```mermaid
flowchart LR
    MP3[roms/music/*.mp3] --> DEC[dr_mp3<br/>decodifica y remuestrea]
    SFX[assets/sfx/*.wav] --> MIX
    DEC --> MIX[mezcla 512 cuadros<br/>volumen + efectos]
    MIX -- PCM S16LE 44.1 kHz estéreo<br/>tubería bloqueante --> AP[aplay -D default]
    AP --> DMIX[ALSA dmix]
    RA[RetroArch] --> DMIX
    DMIX --> HW[(hw:0,0)]
```

- Un hilo dedicado (`eng_thread`) mezcla y escribe en la tubería. Como la escritura es bloqueante, el ritmo lo marca la tarjeta de sonido, sin temporizadores.
- Si `aplay` se cierra, el motor lo vuelve a lanzar: espera 500 ms y, si falla seguido, 3 s. Los procesos hijos cierran los descriptores heredados.
- Si `/usr/bin/aplay` no existe, DoCashh usa SDL_mixer como respaldo.
- **Por qué no SDL**: el SDL2 de ArkOS abre la tarjeta directamente y se salta `dmix`. Entonces la música y el juego no pueden sonar juntos, y RetroArch sin audio corre acelerado.

## Pantalla de la consola

- ArkOS usa KMS/DRM. Cuando DoCashh suelta la pantalla, lo que se ve es el framebuffer `/dev/fb0` (640x480, 32 bits).
- DoCashh se llama a sí mismo con `sudo -n docashh --kd N` para cambiar la TTY entre `KD_TEXT` y `KD_GRAPHICS`. En modo gráfico no se dibuja texto ni cursor encima.
- Al encender, `docashh-splash.service` termina Plymouth y pinta `splash.raw` en `fb0`. Esa imagen es idéntica al primer cuadro de la intro, así que el paso del encendido a DoCashh no se nota.

## Archivos que usa

Todos están en `roms/ports/docashh/`.

| Archivo | Formato |
|---|---|
| `favoritos.txt` | Una línea por favorito: `tema \t ruta \t nombre \t imagen` |
| `ultimo.txt` | 5 líneas: sistema, ruta, nombre, imagen y si está oculto en el inicio |
| `ajustes.txt` | `clave=valor` (`musica_en_juego`, `volumen_en_juego`, `volumen_juegos`, `tema`, `sonidos`, `fondos_animados`, `apagado_auto`, `seguir_jugando`) |
| `pendientes.txt` | Juegos con una partida en pausa (estado guardado) |
| `caratulas/<sistema>/*.png` | Carátulas descargadas. `*.none` marca las que no existen en libretro |
| `log.txt`, `error.log`, `retroarch.log` | Registros para diagnosticar problemas |

## Variables de entorno (desarrollo)

| Variable | Efecto |
|---|---|
| `DOCASHH_ROMS`, `DOCASHH_ESCFG`, `DOCASHH_ESINPUT` | Otra carpeta de juegos u otra configuración (para probar en el PC) |
| `DOCASHH_SOFT`, `DOCASHH_WINDOWED` | Render por software y ventana |
| `DOCASHH_SKIPINTRO` | Entra directo al inicio |
| `DOCASHH_TEST` | Guion de prueba (ver [DESARROLLO.md](DESARROLLO.md)) |
| `DOCASHH_TEST_PAUSE` | Pide la pausa N ms después de abrir un juego |
| `DOCASHH_APLAY` | Otro programa en lugar de `aplay` (simulador en las pruebas) |
| `DOCASHH_RENDER_SPLASH` | Guarda la imagen de encendido en un PNG y sale |
