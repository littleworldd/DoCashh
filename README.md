<div align="center">

# DoCashh

**Interfaz propia para la consola portátil R36S, escrita desde cero en C con SDL2.**

Reemplaza el menú de EmulationStation de ArkOS por una interfaz moderna, animada y pensada para jugar con un control en una pantalla de 640x480.

![Lenguaje C](https://img.shields.io/badge/C99-SDL2-A8B9CC?logo=c&logoColor=white)
![Plataforma](https://img.shields.io/badge/R36S-ArkOS%20·%20aarch64-EC4899)
![Shell](https://img.shields.io/badge/Bash-systemd-4EAA25?logo=gnubash&logoColor=white)
![Python](https://img.shields.io/badge/Python-herramientas-3776AB?logo=python&logoColor=white)
[![Licencia: Todos los derechos reservados](https://img.shields.io/badge/licencia-todos%20los%20derechos%20reservados-red)](LICENSE)

<img src="docs/demo.gif" alt="Demostración de DoCashh: intro animada, inicio, consolas y lista de juegos" width="560">

</div>

---

## Índice

- [¿Qué es DoCashh?](#qué-es-docashh)
- [Características](#características)
- [Capturas](#capturas)
- [Tecnologías y lenguajes](#tecnologías-y-lenguajes)
- [Arquitectura](#arquitectura)
- [Desafíos técnicos resueltos](#desafíos-técnicos-resueltos)
- [Estructura del repositorio](#estructura-del-repositorio)
- [Instalación en la consola](#instalación-en-la-consola)
- [Compilación](#compilación)
- [Pruebas automatizadas](#pruebas-automatizadas)
- [Controles](#controles)
- [Créditos de terceros](#créditos-de-terceros)
- [Autor](#autor)
- [Licencia](#licencia)

## ¿Qué es DoCashh?

La **R36S** es una consola portátil de bajo costo (procesador Rockchip RK3326, 1 GB de RAM, pantalla de 640x480) que usa **ArkOS**, una distribución Linux para emulación. Su menú, EmulationStation, funciona, pero es lento de recorrer, poco personalizable y muestra pantallas de carga y texto de consola entre una acción y otra.

**DoCashh** es un menú completo que se ejecuta en lugar de EmulationStation. Lee la misma configuración del sistema (`es_systems.cfg`), así que abre exactamente los mismos juegos y emuladores, pero con una interfaz inspirada en las consolas actuales:

- Al encender, la consola entra directo a DoCashh con una pantalla de arranque propia.
- Tiene un reproductor de música que **sigue sonando dentro de los juegos**.
- Tiene un **menú de pausa propio** que guarda el estado del juego y permite volver justo donde quedaste.
- Todas las transiciones son limpias: no aparece texto de consola ni imágenes del firmware entre pantallas.

Es un proyecto personal desarrollado de principio a fin: diseño de la interfaz, programación en C, integración con el sistema operativo de la consola, compilación cruzada y pruebas automatizadas.

## Características

**Interfaz**
- Pantalla de inicio con **"Seguir jugando"** (el último juego) y hasta 10 favoritos.
- Carrusel de consolas con arte y colores propios para cada sistema.
- Listas de juegos con carátulas.
- Animaciones suaves de zoom y deslizamiento, y fondos animados.
- Intro animada al encender, cinco temas de color y sonidos de menú.

**Juegos**
- Abre cualquier sistema configurado en ArkOS: RetroArch, emuladores independientes y ports de PC de PortMaster.
- Carátulas: primero las busca en las carpetas locales y, si no hay, las descarga de la base pública de libretro. Los ports de PortMaster usan su propio `gameinfo.xml`.
- **Favoritos** y **buscador** con teclado QWERTY en español. Mantener B borra rápido.

**Música**
- Reproductor MP3 con lista, pausa y cambio de canción.
- La música sigue sonando dentro de los juegos, con avisos tipo burbuja de "Ahora suena".
- Dos volúmenes independientes: el del juego y el de la música.

**Menú de pausa (SELECT + Y)**
- Guarda el estado del juego y muestra un menú propio con las opciones Continuar, Música, Guardar y salir, y Salir sin guardar.
- Tiene barras de volumen para el juego y la música.
- En los ports de PC, que no permiten guardar el estado, usa atajos: SELECT + X para la música, SELECT + arriba/abajo para el volumen y mantener SELECT + Y para salir.

**Sistema**
- Arranque directo con logo de encendido propio, que se activa o desactiva con un script.
- Tiene salidas de emergencia para volver a EmulationStation.
- Pantalla de ajustes:
  - volúmenes, brillo, color del tema y fondos animados;
  - apagado automático con un desvanecimiento lento;
  - reiniciar y apagar.
- Pantalla de información: almacenamiento, IP, temperatura, batería y juegos por sistema.

## Capturas

<table>
<tr>
<td><img src="docs/capturas/01_intro.png" alt="Intro animada"><br><sub><b>Intro</b>: animación al encender</sub></td>
<td><img src="docs/capturas/02_inicio.png" alt="Pantalla de inicio"><br><sub><b>Inicio</b>: seguir jugando, favoritos y aviso de canción</sub></td>
</tr>
<tr>
<td><img src="docs/capturas/03_consolas.png" alt="Carrusel de consolas"><br><sub><b>Consolas</b>: carrusel con arte propio</sub></td>
<td><img src="docs/capturas/04_lista.png" alt="Lista de juegos"><br><sub><b>Lista de juegos</b>: con carátula</sub></td>
</tr>
<tr>
<td><img src="docs/capturas/06_musica.png" alt="Reproductor de música"><br><sub><b>Música</b>: reproductor MP3</sub></td>
<td><img src="docs/capturas/07_buscar.png" alt="Buscador"><br><sub><b>Buscador</b>: teclado QWERTY en español</sub></td>
</tr>
<tr>
<td><img src="docs/capturas/10_pausa.png" alt="Menú de pausa"><br><sub><b>Pausa</b>: guarda el estado del juego</sub></td>
<td><img src="docs/capturas/08_ajustes.png" alt="Ajustes"><br><sub><b>Ajustes</b></sub></td>
</tr>
<tr>
<td><img src="docs/capturas/05_favoritos.png" alt="Favoritos"><br><sub><b>Favoritos</b></sub></td>
<td><img src="docs/capturas/09_informacion.png" alt="Información del sistema"><br><sub><b>Información</b> del sistema</sub></td>
</tr>
</table>

> Las capturas se generan automáticamente con `make capturas`, con juegos, carátulas y canciones de demostración inventados para este repositorio.

## Tecnologías y lenguajes

| Lenguaje / tecnología | Uso en el proyecto |
|---|---|
| **C (C99)** | Todo el programa: interfaz, lógica, motor de audio y control de procesos (`src/docashh.c`, unas 2.900 líneas). |
| **SDL2** (+ SDL2_image, SDL2_ttf, SDL2_mixer) | Video acelerado, texto, imágenes y lectura de los controles. |
| **ALSA / aplay** | Salida de audio compartida con RetroArch a través de `dmix`. |
| **Linux: DRM/KMS, framebuffer, ioctl de TTY** | Transiciones sin parpadeo: modo gráfico de la consola y escritura directa en `/dev/fb0`. |
| **Bash** | Lanzador, instalador del arranque directo y scripts de mantenimiento en la consola. |
| **systemd** | Servicio que muestra la pantalla de encendido de DoCashh. |
| **Python** (cairo, Pillow) | Generación de los gráficos desde SVG, del tema de EmulationStation, de los datos de demostración y de las imágenes de arranque. |
| **PowerShell** | Scripts de Windows para copiar a la consola, por red, juegos de PC comprados (`extras/`). |
| **Zig (como compilador cruzado)** | Compilación para aarch64 con glibc 2.27 desde un PC x86_64, sin el sistema de archivos de la consola. |
| **Make** | Orquestación de la compilación, pruebas, capturas y empaquetado. |

## Arquitectura

```mermaid
flowchart LR
    subgraph consola ["Consola R36S · ArkOS"]
        BOOT[u-boot + systemd<br/>logo y splash DoCashh] --> ESsh[emulationstation.sh<br/>bloque de arranque directo]
        ESsh --> DC[DoCashh<br/>C + SDL2]
        DC -- lee --> CFG[(es_systems.cfg<br/>es_input.cfg)]
        DC -- lanza --> RA[RetroArch / emuladores]
        DC -- lanza --> PM[Ports de PortMaster]
        DC -- PCM por tubería --> APLAY[aplay] --> DMIX[ALSA dmix] --> HW[(Tarjeta de sonido)]
        RA --> DMIX
        DC -- comandos UDP 55355 --> RA
        DC -- guarda --> DATA[(favoritos, ajustes,<br/>último juego, carátulas)]
    end
```

El programa es un solo archivo C organizado por secciones (rutas, texto, imágenes, sistemas, juegos, carátulas, música, entrada, pantallas, transiciones, pausa, buscador, ajustes, información y modo de prueba). La interfaz es una **máquina de estados** de pantallas (`SC_INTRO`, `SC_HOME`, `SC_CONSOLES`, `SC_LIST`, `SC_MUSIC`, `SC_SEARCH`, `SC_SETTINGS`, `SC_INFO`, `SC_PAUSE`…), con una transición animada entre cada una.

El detalle está en [docs/ARQUITECTURA.md](docs/ARQUITECTURA.md).

## Desafíos técnicos resueltos

**1. Música y juego sonando al mismo tiempo.**
SDL abre la tarjeta de sonido de forma exclusiva y se salta el mezclador `dmix` de ALSA. Por eso, cuando DoCashh tocaba música, RetroArch quedaba sin audio y el juego corría acelerado, sin sincronizarse con el sonido. La solución fue escribir un **motor de audio propio**:
- un hilo decodifica el MP3 con `dr_mp3`;
- el mismo hilo mezcla los efectos de sonido;
- y escribe PCM de 16 bits por una tubería bloqueante a `aplay`, que sí pasa por `dmix`.

El motor reinicia `aplay` si se cae y, si `aplay` no existe, vuelve a SDL_mixer como respaldo.

**2. Transiciones limpias, sin firmware ni texto.**
Al soltar la pantalla entre DoCashh y un juego aparecían la imagen de "cargando" del firmware y el cursor de la consola. La solución:
- DoCashh pone la TTY en modo gráfico (`KD_GRAPHICS`) con un pequeño ayudante que corre con sudo;
- pinta en `/dev/fb0` el último cuadro de la animación mientras el juego arranca;
- quita del comando de lanzamiento el script `perfmax` del firmware y ajusta él mismo el modo de rendimiento del procesador.

**3. Menú de pausa encima de cualquier emulador.**
Con SELECT + Y, DoCashh le pide a RetroArch que termine (SIGTERM). RetroArch guarda el estado automáticamente porque DoCashh le agrega una configuración extra con `--appendconfig`. Después se muestra el menú de pausa, y "Continuar" vuelve a lanzar el juego cargando ese estado. Se desactivaron los atajos del firmware que chocaban, como el aviso de batería por voz.

**4. Compilación cruzada sin el sistema de la consola.**
ArkOS usa glibc 2.27 y no hay un *sysroot* disponible. `herramientas/compilar_aarch64.sh` compila con `zig cc -target aarch64-linux-gnu.2.27` y enlaza contra bibliotecas **stub** que genera a partir de los símbolos que el programa usa (`nm -u`). En la consola se cargan las SDL2 reales, que tienen el mismo SONAME.

**5. Cerrar ports de PC sin dejar procesos colgados.**
Los ports corren dentro de su propio grupo de procesos (`setpgid`). Al salir, DoCashh recorre `/proc` y termina solo los procesos del juego (Java, Mono, Weston…), pero deja vivos los scripts. Así cada port alcanza a hacer su limpieza, como desmontar sus imágenes o restaurar los controles.

**6. Pruebas sin la consola.**
El programa tiene un **modo de prueba**: un guion (`DOCASHH_TEST`) que simula botones, escribe en el buscador y guarda capturas, todo sin pantalla (`SDL_VIDEODRIVER=dummy`). Con eso se generan todas las capturas de este README y se prueba la interfaz en un PC antes de copiarla a la consola.

## Estructura del repositorio

```
DoCashh/
├── src/
│   ├── docashh.c            # programa completo (C99 + SDL2)
│   └── dr_mp3.h             # decodificador MP3 de un solo archivo (tercero, dominio público / MIT-0)
├── assets/                  # fuentes (Nunito, OFL), íconos y efectos de sonido
├── consola/                 # scripts que se instalan en la R36S
│   ├── DoCashh.sh           # lanzador (aparece en Ports)
│   ├── arranque_directo.sh  # activar / desactivar / estado del arranque directo
│   ├── restaurar_retroarch.sh
│   └── arranque/            # logo de u-boot, imagen de encendido y servicio systemd
├── herramientas/            # compilación cruzada, empaquetado y generadores de gráficos
├── pruebas/                 # datos de demostración, simuladores y script de capturas
├── extras/powershell/       # copiar a la consola juegos de PC comprados (Windows)
├── docs/                    # arquitectura, instalación, desarrollo y capturas
└── Makefile
```

## Instalación en la consola

> ⚠️ **Solo para uso autorizado.** Estas instrucciones documentan cómo se instala y compila el proyecto, pero no otorgan permiso para hacerlo. Instalar, compilar o usar DoCashh requiere autorización escrita del autor (ver [LICENSE](LICENSE)).

> Requisitos: R36S (o un clon con el mismo hardware) con **ArkOS**, y acceso a la carpeta `roms` por red (Samba) o con la tarjeta SD en el PC.

1. Descarga `DoCashh-v1.zip` desde **Releases**, o genéralo con `make paquete`.
2. Copia el contenido de la carpeta `roms` del zip dentro de la carpeta `roms` de la consola.
3. En EmulationStation, abre **Ports → DoCashh**.
4. Para que la consola encienda directo en DoCashh, opcional, por SSH:
   ```sh
   bash /roms/ports/docashh/arranque_directo.sh activar
   ```
   Para volver a EmulationStation: mantén **L1** al encender, o ejecuta el mismo script con `desactivar`.

La guía completa, con las salidas de emergencia, está en [docs/INSTALACION.md](docs/INSTALACION.md).

## Compilación

> ⚠️ **Solo para uso autorizado.** Estas instrucciones documentan cómo se instala y compila el proyecto, pero no otorgan permiso para hacerlo. Instalar, compilar o usar DoCashh requiere autorización escrita del autor (ver [LICENSE](LICENSE)).

```sh
# dependencias (Debian/Ubuntu)
sudo apt install build-essential libsdl2-dev libsdl2-image-dev libsdl2-ttf-dev libsdl2-mixer-dev
pip install ziglang cairosvg cairocffi pillow

make            # versión de PC para probar (build/docashh_pc)
make consola    # binario aarch64 para la R36S (build/consola/docashh)
make paquete    # build/DoCashh-v1.zip listo para copiar a la consola
```

Más detalles en [docs/DESARROLLO.md](docs/DESARROLLO.md).

## Pruebas automatizadas

```sh
make capturas   # crea datos de demostración, recorre todas las pantallas y guarda docs/capturas/*.png
```

El guion de prueba simula al usuario, por ejemplo:

```
DOCASHH_TEST="wait:1200,key:DOWN,key:A,wait:1000,type:NE,shot:buscar.png,quit"
```

Con `pruebas/bin/retroarch` y `pruebas/falso_aplay.sh` también se prueban el lanzamiento de juegos, el menú de pausa y el motor de audio, sin emuladores ni tarjeta de sonido.

## Controles

| Botón | En el menú | En el juego |
|---|---|---|
| **A** | Abrir / jugar | — |
| **B** | Volver (mantener en el buscador: borrar rápido) | — |
| **Y** | Agregar o quitar de favoritos | — |
| **L / R** | Saltar de a varios en las listas, cambiar de canción | — |
| **SELECT + Y** | — | Menú de pausa de DoCashh (en ports de PC: mantener para salir) |
| **SELECT + izq / der** | — | Canción anterior / siguiente |
| **SELECT + X** | — | Pausar o reanudar la música (ports de PC) |
| **SELECT + arriba / abajo** | — | Volumen de la música (ports de PC) |

## Créditos de terceros

- **dr_mp3**, de David Reid (mackron/dr_libs), basado en minimp3: dominio público o MIT-0.
- **Nunito**, de The Nunito Project Authors: SIL Open Font License 1.1 (`assets/fonts/OFL-Nunito.txt`).
- SDL2, ArkOS, EmulationStation, RetroArch y PortMaster son proyectos independientes. DoCashh los usa, pero **no** los incluye.

Este repositorio **no incluye juegos ni BIOS, ni contenido con derechos de terceros**. Los nombres de las consolas se usan solo para identificar cada sistema y son marcas de sus respectivos dueños.

Detalle completo en [AVISOS.md](AVISOS.md).

## Autor

**Juan Pablo Caro**: diseño, programación y pruebas.
GitHub: [@littleworldd](https://github.com/littleworldd)

## Licencia

© 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados.

Este repositorio es público solo como portafolio: puedes ver el código, pero no copiarlo, modificarlo ni usarlo sin autorización escrita. Los componentes de terceros (dr_mp3 y la fuente Nunito) conservan su propia licencia. Detalles en [LICENSE](LICENSE) y [AVISOS.md](AVISOS.md).

Contacto: [@littleworldd](https://github.com/littleworldd)
