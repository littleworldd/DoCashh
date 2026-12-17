# Instalación en la R36S

## Requisitos

- Una R36S, o un clon con el mismo hardware (RK3326), con **ArkOS**.
- Acceso a la carpeta `roms` de la consola, de alguna de estas formas:
  - **Por red**: con un adaptador USB-C a LAN (o un adaptador Wi-Fi compatible), activa **Options → Enable Remote Services**. Después abre `\\IP-DE-LA-CONSOLA\roms` en el Explorador de Windows.
  - **Con la tarjeta SD** conectada al PC.
- Para el arranque directo, acceso por SSH (`ssh ark@IP-DE-LA-CONSOLA`, contraseña por defecto `ark`).

## 1. Copiar los archivos

Descarga `DoCashh-v1.zip` desde la sección **Releases** del repositorio, o genéralo con `make paquete`. Copia el **contenido** de su carpeta `roms` dentro de la carpeta `roms` de la consola:

```
roms/
├── ports/
│   ├── DoCashh.sh
│   └── docashh/          (programa, assets y scripts)
└── themes/
    └── DoCashh/          (tema; también da el arte de cada consola)
```

## 2. Abrir DoCashh

En EmulationStation, actualiza la lista de juegos si hace falta y abre **Ports → DoCashh**.

La primera vez, DoCashh crea sus archivos (`ajustes.txt`, `log.txt`…) dentro de `roms/ports/docashh/`.

## 3. (Opcional) Encender directo en DoCashh

Por SSH:

```sh
bash /roms/ports/docashh/arranque_directo.sh activar
```

Esto hace tres cosas, y respalda todo lo que cambia:

1. Agrega un bloque marcado (`# >>> DoCashh` … `# <<< DoCashh`) a `/usr/bin/emulationstation/emulationstation.sh`, para que DoCashh se abra antes que EmulationStation. El original queda guardado como `emulationstation.sh.antes_docashh`.
2. Reemplaza el logo de encendido (`/boot/logo.bmp`). El anterior queda como `/boot/logo_antes_docashh.bmp`.
3. Instala `docashh-splash.service`. Este servicio cambia la pantalla de "Cargando ArkOS" por la imagen de DoCashh.

Para ver si está activo o volver a dejar todo como estaba:

```sh
bash /roms/ports/docashh/arranque_directo.sh estado
bash /roms/ports/docashh/arranque_directo.sh desactivar
```

### Salidas de emergencia

Si algo falla y quieres entrar a EmulationStation:

- **Mantén L1 presionado al encender.**
- O crea un archivo vacío llamado `no_arrancar` en `roms/ports/docashh/`, desde el PC.
- El menú de recuperación de ArkOS (BaRT) sigue funcionando igual.

Desde DoCashh también puedes ir a **Ajustes → Volver a ES**.

## 4. Música

Copia tus archivos MP3 a `roms/music/`. Si el nombre del archivo tiene la forma `Artista - Título.mp3`, DoCashh muestra el artista y el título por separado.

## Si algo no funciona

| Problema | Qué revisar |
|---|---|
| DoCashh se cierra al abrir | `roms/ports/docashh/log.txt` y `error.log` |
| No suenan la música y el juego a la vez | Que EmulationStation no esté abierto detrás. Con el arranque directo activo, `DoCashh.sh` reinicia la interfaz para evitarlo |
| RetroArch quedó con ajustes raros | `bash /roms/ports/docashh/restaurar_retroarch.sh` devuelve el audio, la red, el atajo de captura y los guardados automáticos a sus valores de ArkOS |
| Faltan carátulas | La consola necesita internet para descargarlas. También puedes copiar imágenes a `roms/<sistema>/boxart/<nombre del juego>.png` |
