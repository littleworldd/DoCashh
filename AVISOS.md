# Avisos y licencias de terceros

## Código y recursos incluidos

| Componente | Ubicación | Autor | Licencia |
|---|---|---|---|
| dr_mp3 v0.7.5 | `src/dr_mp3.h` | David Reid ([mackron/dr_libs](https://github.com/mackron/dr_libs)), basado en minimp3 de lieff | Dominio público (Unlicense) o MIT-0, a elección |
| Nunito (Bold, ExtraBold, Black) | `assets/fonts/` | The Nunito Project Authors ([googlefonts/nunito](https://github.com/googlefonts/nunito)) | SIL Open Font License 1.1 (`assets/fonts/OFL-Nunito.txt`) |

Todo lo demás (código, íconos, fondos, efectos de sonido, tema de EmulationStation, imágenes de arranque y datos de demostración) es obra original de Juan Pablo Caro Carrasco y está protegido por el aviso de [LICENSE](LICENSE): todos los derechos reservados. Los gráficos se generan con los scripts de `herramientas/`.

## Software que DoCashh usa pero no incluye

- **SDL2, SDL2_image, SDL2_ttf, SDL2_mixer** (licencia zlib): se enlazan de forma dinámica con las bibliotecas que ya trae ArkOS.
- **ArkOS**, **EmulationStation**, **RetroArch** y **PortMaster**: proyectos independientes. DoCashh lee su configuración y los ejecuta, sin modificarlos. La única excepción es un bloque marcado que `arranque_directo.sh` agrega a `emulationstation.sh` y quita de nuevo con `desactivar`.
- **Carátulas**: si no hay imágenes locales, DoCashh descarga en la consola las carátulas del repositorio público de [libretro-thumbnails](https://github.com/libretro-thumbnails/libretro-thumbnails), igual que RetroArch. No se incluyen en este repositorio.

## Contenido que no se incluye

Este repositorio **no contiene juegos (ROMs), BIOS ni archivos de juegos comerciales**. Los scripts de `extras/powershell/` copian a la consola juegos de PC que el usuario compró y tiene instalados en su propia cuenta de Steam o GOG; no descargan ni distribuyen juegos.

Los nombres de consolas y empresas (Nintendo, Sega, Sony, SNK, etc.) aparecen solo para identificar cada sistema. Son marcas registradas de sus respectivos dueños y este proyecto no tiene relación con ellos.
