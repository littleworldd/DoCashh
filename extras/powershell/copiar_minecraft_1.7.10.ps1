# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# Copia Minecraft Java 1.7.10 (de tu launcher oficial) al port de PortMaster en la R36S.
# Copia solo lo que la 1.7.10 necesita y NUNCA reemplaza archivos que ya estan en la consola.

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
Write-Host "=== Minecraft 1.7.10 -> R36S ===" -ForegroundColor Cyan

if (-not (Test-Path "\\$Consola\roms\ports\minecraftjava\1.7.10.start")) {
  Write-Host "No encuentro el port en la consola (\\$Consola\roms\ports\minecraftjava)." -ForegroundColor Red
  Write-Host "Revisa que la consola este encendida, con 'Enable Remote Services' activado." -ForegroundColor Red
  Read-Host "Enter para salir"; exit 1
}
if (-not (Test-Path (Join-Path $origen "versions\1.7.10\1.7.10.jar"))) {
  Write-Host "Falta la version 1.7.10 en tu PC." -ForegroundColor Red
  Write-Host "Abre el Minecraft Launcher oficial, crea una instalacion 'release 1.7.10', dale a Jugar una vez y cierra el juego." -ForegroundColor Yellow
  Read-Host "Enter para salir"; exit 1
}

# 1) La version
Write-Host "Copiando la version 1.7.10..."
Copiar "versions\1.7.10\1.7.10.jar"
Copiar "versions\1.7.10\1.7.10.json"

# 2) Librerias (las de LWJGL para ARM ya las trae el port, no se tocan)
Write-Host "Copiando librerias..."
$libs = @(
    "libraries\com\mojang\netty\1.8.8\netty-1.8.8.jar",
    "libraries\com\mojang\realms\1.3.5\realms-1.3.5.jar",
    "libraries\org\apache\commons\commons-compress\1.8.1\commons-compress-1.8.1.jar",
    "libraries\org\apache\httpcomponents\httpclient\4.3.3\httpclient-4.3.3.jar",
    "libraries\commons-logging\commons-logging\1.1.3\commons-logging-1.1.3.jar",
    "libraries\org\apache\httpcomponents\httpcore\4.3.2\httpcore-4.3.2.jar",
    "libraries\java3d\vecmath\1.3.1\vecmath-1.3.1.jar",
    "libraries\net\sf\trove4j\trove4j\3.0.3\trove4j-3.0.3.jar",
    "libraries\com\ibm\icu\icu4j-core-mojang\51.2\icu4j-core-mojang-51.2.jar",
    "libraries\net\sf\jopt-simple\jopt-simple\4.5\jopt-simple-4.5.jar",
    "libraries\com\paulscode\codecjorbis\20101023\codecjorbis-20101023.jar",
    "libraries\com\paulscode\codecwav\20101023\codecwav-20101023.jar",
    "libraries\com\paulscode\libraryjavasound\20101123\libraryjavasound-20101123.jar",
    "libraries\com\paulscode\librarylwjglopenal\20100824\librarylwjglopenal-20100824.jar",
    "libraries\com\paulscode\soundsystem\20120107\soundsystem-20120107.jar",
    "libraries\io\netty\netty-all\4.0.10.Final\netty-all-4.0.10.Final.jar",
    "libraries\com\google\guava\guava\15.0\guava-15.0.jar",
    "libraries\org\apache\commons\commons-lang3\3.1\commons-lang3-3.1.jar",
    "libraries\commons-io\commons-io\2.4\commons-io-2.4.jar",
    "libraries\commons-codec\commons-codec\1.9\commons-codec-1.9.jar",
    "libraries\net\java\jinput\jinput\2.0.5\jinput-2.0.5.jar",
    "libraries\net\java\jutils\jutils\1.0.0\jutils-1.0.0.jar",
    "libraries\com\google\code\gson\gson\2.2.4\gson-2.2.4.jar",
    "libraries\com\mojang\authlib\1.5.21\authlib-1.5.21.jar",
    "libraries\org\apache\logging\log4j\log4j-api\2.0-beta9\log4j-api-2.0-beta9.jar",
    "libraries\org\apache\logging\log4j\log4j-core\2.0-beta9\log4j-core-2.0-beta9.jar",
    "libraries\tv\twitch\twitch\5.16\twitch-5.16.jar"
)
foreach ($l in $libs) { Copiar $l }

# 2b) Forge 1.7.10 (solo si lo instalaste en el PC)
$forgeVer = "versions\1.7.10-Forge10.13.4.1614-1.7.10"
if (Test-Path (Join-Path $origen $forgeVer)) {
  Write-Host "Forge 1.7.10 encontrado, copiando..."
  $antesFaltan = $script:faltan.Count
  $flibs = @(
      "libraries\com\google\guava\guava\17.0\guava-17.0.jar",
      "libraries\com\typesafe\akka\akka-actor_2.11\2.3.3\akka-actor_2.11-2.3.3.jar",
      "libraries\com\typesafe\config\1.2.1\config-1.2.1.jar",
      "libraries\lzma\lzma\0.0.1\lzma-0.0.1.jar",
      "libraries\net\minecraft\launchwrapper\1.12\launchwrapper-1.12.jar",
      "libraries\net\minecraftforge\forge\1.7.10-10.13.4.1614-1.7.10\forge-1.7.10-10.13.4.1614-1.7.10.jar",
      "libraries\org\apache\commons\commons-lang3\3.3.2\commons-lang3-3.3.2.jar",
      "libraries\org\ow2\asm\asm-all\5.0.3\asm-all-5.0.3.jar",
      "libraries\org\scala-lang\plugins\scala-continuations-library_2.11\1.0.2\scala-continuations-library_2.11-1.0.2.jar",
      "libraries\org\scala-lang\plugins\scala-continuations-plugin_2.11.1\1.0.2\scala-continuations-plugin_2.11.1-1.0.2.jar",
      "libraries\org\scala-lang\scala-actors-migration_2.11\1.1.0\scala-actors-migration_2.11-1.1.0.jar",
      "libraries\org\scala-lang\scala-compiler\2.11.1\scala-compiler-2.11.1.jar",
      "libraries\org\scala-lang\scala-library\2.11.1\scala-library-2.11.1.jar",
      "libraries\org\scala-lang\scala-parser-combinators_2.11\1.0.1\scala-parser-combinators_2.11-1.0.1.jar",
      "libraries\org\scala-lang\scala-reflect\2.11.1\scala-reflect-2.11.1.jar",
      "libraries\org\scala-lang\scala-swing_2.11\1.0.1\scala-swing_2.11-1.0.1.jar",
      "libraries\org\scala-lang\scala-xml_2.11\1.0.2\scala-xml_2.11-1.0.2.jar"
  )
  foreach ($l in $flibs) { Copiar $l }
  # El port usa el jar normal de la 1.7.10 con el nombre 1.7.10-Forge
  $fdst = Join-Path $destino "versions\1.7.10-Forge\1.7.10-Forge.jar"
  if (-not (Test-Path -LiteralPath $fdst)) {
    New-Item -ItemType Directory -Path (Split-Path $fdst -Parent) -Force | Out-Null
    Copy-Item -LiteralPath (Join-Path $origen "versions\1.7.10\1.7.10.jar") -Destination $fdst
    $script:copiados++
  }
  New-Item -ItemType Directory -Path (Join-Path $destino "mods") -Force | Out-Null
  if ($script:faltan.Count -gt $antesFaltan) {
    Write-Host "Faltan librerias de Forge: abre el perfil 'forge 1.7.10' una vez en el launcher oficial y repite." -ForegroundColor Yellow
  }
} else {
  Write-Host "(Forge 1.7.10 no esta instalado en el PC; se copia solo la version normal)"
}

# 3) Sonidos, idiomas y texturas (assets) de la 1.7.10
Write-Host "Copiando sonidos e idiomas (puede tardar unos minutos)..."
$idxRel = "assets\indexes\1.7.10.json"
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

# 4) Ajustes livianos para la R36S (solo si aun no existen)
$opt = Join-Path $destino "options.txt"
if ((Test-Path -LiteralPath $opt) -and (Select-String -LiteralPath $opt -Pattern '^lang:es_es$' -CaseSensitive -Quiet)) {
  Remove-Item -LiteralPath $opt
}
if (-not (Test-Path -LiteralPath $opt)) {
  @(
    "renderDistance:2", "fancyGraphics:false", "ao:0", "particles:2", "clouds:false",
    "maxFps:30", "enableVsync:false", "mipmapLevels:0", "anisotropicFiltering:1",
    "useVbo:false", "guiScale:2", "lang:es_ES", "showInventoryAchievementHint:false"
  ) | Set-Content -LiteralPath $opt -Encoding ASCII
  Write-Host "Ajustes livianos creados (distancia 2, graficos rapidos, 30 FPS, espanol)."
}

Write-Host ""
Write-Host ("Listo: {0} archivos copiados ({1:N1} MB), {2} ya estaban." -f $script:copiados, ($script:bytes/1MB), $script:saltados) -ForegroundColor Green
if ($script:sustituidos.Count -gt 0) {
  Write-Host "Librerias con otra version (deberia funcionar igual):" -ForegroundColor DarkYellow
  $script:sustituidos | ForEach-Object { Write-Host "  $_" }
}
# Mods de otras versiones hacen que Forge 1.7.10 se cierre
$modsDir = Join-Path $destino "mods"
if (Test-Path $modsDir) {
  $malos = Get-ChildItem $modsDir -Filter *.jar | Where-Object { $_.Name -match '1\.1[2-9]|1\.2[0-9]' }
  if ($malos) {
    Write-Host "OJO: estos mods no son para 1.7.10, sacalos de la carpeta mods:" -ForegroundColor Red
    $malos | ForEach-Object { Write-Host "  $($_.Name)" }
  }
}
if ($script:faltan.Count -gt 0) {
  Write-Host ("Faltan {0} archivos en tu PC:" -f $script:faltan.Count) -ForegroundColor Yellow
  $script:faltan | Select-Object -First 10 | ForEach-Object { Write-Host "  $_" }
  Write-Host "Abre la 1.7.10 una vez en el launcher oficial y vuelve a ejecutar este script." -ForegroundColor Yellow
}
Read-Host "Enter para cerrar"
