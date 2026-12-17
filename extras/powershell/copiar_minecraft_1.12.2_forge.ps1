# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# Copia Minecraft Java 1.12.2 + Forge 14.23.5.2860 (de tu launcher oficial) al port de PortMaster en la R36S.
# Copia solo lo necesario y NUNCA reemplaza archivos que ya estan en la consola.

param([string]$Consola = "192.168.1.11")   # IP de la consola R36S (Options > Enable Remote Services)

$origen  = Join-Path $env:APPDATA ".minecraft"
$destino = "\\$Consola\roms\ports\minecraftjava\.minecraft"

$script:copiados = 0; $script:saltados = 0; $script:faltan = @(); $script:bytes = 0; $script:sustituidos = @()

function CopiarA($src, $rel) {
  $dst = Join-Path $destino $rel
  if (Test-Path -LiteralPath $dst) { $script:saltados++; return }
  $dir = Split-Path $dst -Parent
  if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
  Copy-Item -LiteralPath $src -Destination $dst
  $script:copiados++; $script:bytes += (Get-Item -LiteralPath $src).Length
}

function Copiar($rel) {
  $src = Join-Path $origen $rel
  if (Test-Path -LiteralPath $src) { CopiarA $src $rel; return }
  # Si en tu PC hay otra version de la misma libreria, se usa esa con el nombre que espera el port
  $verDir = Split-Path $rel -Parent
  $artDir = Join-Path $origen (Split-Path $verDir -Parent)
  $nombre = Split-Path (Split-Path $verDir -Parent) -Leaf
  if (Test-Path -LiteralPath $artDir) {
    $alt = Get-ChildItem -LiteralPath $artDir -Directory | Sort-Object { try { [version]($_.Name -replace '[^0-9.]','') } catch { [version]"0.0" } } -Descending |
           ForEach-Object { Get-ChildItem -LiteralPath $_.FullName -Filter "$nombre-*.jar" | Where-Object { $_.Name -notmatch 'natives|sources' } } | Select-Object -First 1
    if ($alt) { CopiarA $alt.FullName $rel; $script:sustituidos += "$rel <- $($alt.Name)"; return }
  }
  $script:faltan += $rel
}

Write-Host ""
Write-Host "=== Minecraft 1.12.2 Forge -> R36S ===" -ForegroundColor Cyan

if (-not (Test-Path "\\$Consola\roms\ports\minecraftjava\1.12.2-Forge.start")) {
  Write-Host "No encuentro el port en la consola (\\$Consola\roms\ports\minecraftjava)." -ForegroundColor Red
  Write-Host "Revisa que la consola este encendida, con 'Enable Remote Services' activado." -ForegroundColor Red
  Read-Host "Enter para salir"; exit 1
}
$jar = Join-Path $origen "versions\1.12.2\1.12.2.jar"
if (-not (Test-Path $jar)) {
  Write-Host "Falta la version 1.12.2 normal en tu PC." -ForegroundColor Red
  Write-Host "En el launcher oficial crea una instalacion 'release 1.12.2', dale a Jugar una vez y cierra el juego." -ForegroundColor Yellow
  Read-Host "Enter para salir"; exit 1
}
if (-not (Test-Path (Join-Path $origen "libraries\net\minecraftforge\forge\1.12.2-14.23.5.2860"))) {
  Write-Host "Falta Forge 1.12.2-14.23.5.2860 en tu PC." -ForegroundColor Red
  Write-Host "Instalalo con el instalador oficial (Install client), abre el perfil 'forge' una vez y cierra el juego." -ForegroundColor Yellow
  Read-Host "Enter para salir"; exit 1
}

# 1) El juego: el port usa el jar normal de la 1.12.2 con el nombre 1.12.2-Forge
Write-Host "Copiando el juego..."
CopiarA $jar "versions\1.12.2-Forge\1.12.2-Forge.jar"
$logcfg = Join-Path $origen "assets\log_configs\client-1.12.xml"
if (Test-Path $logcfg) { CopiarA $logcfg "versions\1.12.2-Forge\log4j2.xml" }

# 2) Librerias de Minecraft y Forge (las de LWJGL para ARM ya las trae el port, no se tocan)
Write-Host "Copiando librerias..."
$libs = @(
    "libraries\com\google\code\gson\gson\2.8.0\gson-2.8.0.jar",
    "libraries\com\google\guava\guava\21.0\guava-21.0.jar",
    "libraries\com\ibm\icu\icu4j-core-mojang\51.2\icu4j-core-mojang-51.2.jar",
    "libraries\com\mojang\authlib\1.5.25\authlib-1.5.25.jar",
    "libraries\com\mojang\patchy\1.3.9\patchy-1.3.9.jar",
    "libraries\com\mojang\realms\1.10.22\realms-1.10.22.jar",
    "libraries\com\mojang\text2speech\1.10.3\text2speech-1.10.3.jar",
    "libraries\com\paulscode\codecjorbis\20101023\codecjorbis-20101023.jar",
    "libraries\com\paulscode\codecwav\20101023\codecwav-20101023.jar",
    "libraries\com\paulscode\libraryjavasound\20101123\libraryjavasound-20101123.jar",
    "libraries\com\paulscode\librarylwjglopenal\20100824\librarylwjglopenal-20100824.jar",
    "libraries\com\paulscode\soundsystem\20120107\soundsystem-20120107.jar",
    "libraries\com\typesafe\akka\akka-actor_2.11\2.3.3\akka-actor_2.11-2.3.3.jar",
    "libraries\com\typesafe\config\1.2.1\config-1.2.1.jar",
    "libraries\commons-codec\commons-codec\1.10\commons-codec-1.10.jar",
    "libraries\commons-io\commons-io\2.5\commons-io-2.5.jar",
    "libraries\commons-logging\commons-logging\1.1.3\commons-logging-1.1.3.jar",
    "libraries\io\netty\netty-all\4.1.9.Final\netty-all-4.1.9.Final.jar",
    "libraries\it\unimi\dsi\fastutil\7.1.0\fastutil-7.1.0.jar",
    "libraries\java3d\vecmath\1.5.2\vecmath-1.5.2.jar",
    "libraries\lzma\lzma\0.0.1\lzma-0.0.1.jar",
    "libraries\net\java\dev\jna\jna\4.4.0\jna-4.4.0.jar",
    "libraries\net\java\dev\jna\platform\3.4.0\platform-3.4.0.jar",
    "libraries\net\java\jinput\jinput\2.0.5\jinput-2.0.5.jar",
    "libraries\net\java\jutils\jutils\1.0.0\jutils-1.0.0.jar",
    "libraries\net\minecraft\launchwrapper\1.12\launchwrapper-1.12.jar",
    "libraries\net\minecraftforge\forge\1.12.2-14.23.5.2860\forge-1.12.2-14.23.5.2860.jar",
    "libraries\net\sf\jopt-simple\jopt-simple\5.0.3\jopt-simple-5.0.3.jar",
    "libraries\net\sf\trove4j\trove4j\3.0.3\trove4j-3.0.3.jar",
    "libraries\org\apache\commons\commons-compress\1.8.1\commons-compress-1.8.1.jar",
    "libraries\org\apache\commons\commons-lang3\3.5\commons-lang3-3.5.jar",
    "libraries\org\apache\httpcomponents\httpclient\4.3.3\httpclient-4.3.3.jar",
    "libraries\org\apache\httpcomponents\httpcore\4.3.2\httpcore-4.3.2.jar",
    "libraries\org\apache\logging\log4j\log4j-api\2.15.0\log4j-api-2.15.0.jar",
    "libraries\org\apache\logging\log4j\log4j-core\2.15.0\log4j-core-2.15.0.jar",
    "libraries\org\apache\maven\maven-artifact\3.5.3\maven-artifact-3.5.3.jar",
    "libraries\org\scala-lang\plugins\scala-continuations-library_2.11\1.0.2_mc\scala-continuations-library_2.11-1.0.2_mc.jar",
    "libraries\org\scala-lang\plugins\scala-continuations-plugin_2.11.1\1.0.2_mc\scala-continuations-plugin_2.11.1-1.0.2_mc.jar",
    "libraries\org\scala-lang\scala-actors-migration_2.11\1.1.0\scala-actors-migration_2.11-1.1.0.jar",
    "libraries\org\scala-lang\scala-compiler\2.11.1\scala-compiler-2.11.1.jar",
    "libraries\org\scala-lang\scala-library\2.11.1\scala-library-2.11.1.jar",
    "libraries\org\scala-lang\scala-parser-combinators_2.11\1.0.1\scala-parser-combinators_2.11-1.0.1.jar",
    "libraries\org\scala-lang\scala-reflect\2.11.1\scala-reflect-2.11.1.jar",
    "libraries\org\scala-lang\scala-swing_2.11\1.0.1\scala-swing_2.11-1.0.1.jar",
    "libraries\org\scala-lang\scala-xml_2.11\1.0.2\scala-xml_2.11-1.0.2.jar",
    "libraries\oshi-project\oshi-core\1.1\oshi-core-1.1.jar"
)
foreach ($l in $libs) { Copiar $l }

# 3) Sonidos, idiomas y texturas (assets) de la 1.12
Write-Host "Copiando sonidos e idiomas (puede tardar unos minutos)..."
$idxRel = "assets\indexes\1.12.json"
$idxSrc = Join-Path $origen $idxRel
if (Test-Path $idxSrc) {
  CopiarA $idxSrc $idxRel
  $idx = Get-Content -Raw -LiteralPath $idxSrc | ConvertFrom-Json
  $objs = @($idx.objects.PSObject.Properties)
  $i = 0
  foreach ($o in $objs) {
    $i++
    $h = $o.Value.hash
    $orel = "assets\objects\" + $h.Substring(0,2) + "\" + $h
    $osrc = Join-Path $origen $orel
    if (Test-Path -LiteralPath $osrc) { CopiarA $osrc $orel } else { $script:faltan += $orel }
    if ($i % 100 -eq 0) { Write-Progress -Activity "Assets" -Status "$i de $($objs.Count)" -PercentComplete (100*$i/$objs.Count) }
  }
  Write-Progress -Activity "Assets" -Completed
} else { $script:faltan += $idxRel }

# 4) Carpeta de mods y ajustes livianos para la R36S (solo si aun no existen)
New-Item -ItemType Directory -Path (Join-Path $destino "mods") -Force | Out-Null
$opt = Join-Path $destino "options.txt"
if (-not (Test-Path -LiteralPath $opt)) {
  @(
    "renderDistance:2", "fancyGraphics:false", "ao:0", "particles:2", "renderClouds:false",
    "maxFps:30", "enableVsync:false", "mipmapLevels:0", "useVbo:false", "entityShadows:false",
    "guiScale:2", "lang:es_es", "tutorialStep:none"
  ) | Set-Content -LiteralPath $opt -Encoding ASCII
  Write-Host "Ajustes livianos creados (distancia 2, graficos rapidos, 30 FPS, espanol)."
}

Write-Host ""
Write-Host ("Listo: {0} archivos copiados ({1:N1} MB), {2} ya estaban." -f $script:copiados, ($script:bytes/1MB), $script:saltados) -ForegroundColor Green
if ($script:sustituidos.Count -gt 0) {
  Write-Host "Librerias con otra version (deberia funcionar igual):" -ForegroundColor DarkYellow
  $script:sustituidos | ForEach-Object { Write-Host "  $_" }
}
if ($script:faltan.Count -gt 0) {
  Write-Host ("Faltan {0} archivos en tu PC:" -f $script:faltan.Count) -ForegroundColor Yellow
  $script:faltan | Select-Object -First 10 | ForEach-Object { Write-Host "  $_" }
  Write-Host "Abre el perfil forge 1.12.2 una vez en el launcher oficial y vuelve a ejecutar este script." -ForegroundColor Yellow
}
Read-Host "Enter para cerrar"
