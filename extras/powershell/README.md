# Scripts de Windows para ports de PC

Estos scripts de PowerShell copian a la R36S, por la red, los archivos de juegos de PC **que compraste y tienes instalados** en tu cuenta de Steam o GOG. Los usan los ports de [PortMaster](https://portmaster.games). No descargan ni incluyen ningún juego.

| Script | Qué hace |
|---|---|
| `copiar_minecraft_1.7.10.ps1` | Copia Minecraft Java 1.7.10, normal y Forge, desde tu launcher oficial (`%APPDATA%\.minecraft`). Solo copia lo necesario, nunca reemplaza archivos del port y deja una configuración liviana para 384 MB de memoria |
| `copiar_minecraft_1.12.2_forge.ps1` | Lo mismo para Forge 1.12.2 (14.23.5.2860). Si a tu PC le falta alguna librería, usa la versión que tengas |
| `limpiar_minecraft_1.12.2.ps1` | Borra de la consola solo lo que usaba la 1.12.2 y conserva lo que comparte con la 1.7.10. Pide confirmación |
| `copiar_stardew.ps1` | Busca Stardew Valley en todas tus bibliotecas de Steam (versión `compatibility`) y lo copia con `robocopy` |
| `copiar_undertale.ps1` | Busca Undertale en Steam o GOG y copia sus archivos, sin los `.exe` ni `.dll` |
| `copiar_meatboy.ps1` | Copia la versión Linux de Super Meat Boy, bajada con `download_depot` de Steam |

Uso, desde PowerShell, con la consola encendida y **Enable Remote Services** activado:

```powershell
powershell -ExecutionPolicy Bypass -File .\copiar_stardew.ps1 -Consola 192.168.1.11
```

Detalles técnicos que resuelven:

- **Atributos de carpeta**: la tarjeta de la consola, compartida por Samba, no acepta los atributos de carpeta de Windows. Por eso `robocopy` se usa con `/COPY:D /DCOPY:D`.
- **Bibliotecas de Steam en otros discos**: se encuentran leyendo `libraryfolders.vdf`.
- **Comprobación al final**: el script verifica que el archivo principal del juego haya llegado antes de decir "Listo".
