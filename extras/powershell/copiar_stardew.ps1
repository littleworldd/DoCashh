# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# Copia Stardew Valley (version "compatibility" de Steam) al port de PortMaster en la R36S.

param([string]$Consola = "192.168.1.11")   # IP de la consola R36S (Options > Enable Remote Services)

$base = "\\$Consola\roms\ports\stardewvalley"
$destino = "$base\gamedata"

Write-Host ""
Write-Host "=== Stardew Valley -> R36S ===" -ForegroundColor Cyan

if (-not (Test-Path "$base\SVLoader.exe")) {
  Write-Host "No encuentro el port en la consola (\\$Consola\roms\ports\stardewvalley)." -ForegroundColor Red
  Write-Host "Revisa que la consola este encendida con 'Enable Remote Services' y que el port este instalado." -ForegroundColor Red
  Read-Host "Enter para salir"; exit 1
}

# Buscar el juego en todas las bibliotecas de Steam (app 413150)
$steam = (Get-ItemProperty "HKCU:\Software\Valve\Steam" -ErrorAction SilentlyContinue).SteamPath
if (-not $steam) { $steam = "C:\Program Files (x86)\Steam" }
$steam = $steam -replace '/', '\'
$libs = @($steam)
$vdf = Join-Path $steam "steamapps\libraryfolders.vdf"
if (Test-Path $vdf) {
  Select-String -Path $vdf -Pattern '"path"\s+"([^"]+)"' | ForEach-Object { $libs += ($_.Matches[0].Groups[1].Value -replace '\\\\', '\') }
}
$origen = $null; $manifest = $null
foreach ($l in ($libs | Select-Object -Unique)) {
  $m = Join-Path $l "steamapps\appmanifest_413150.acf"
  if (Test-Path $m) {
    $manifest = $m
    $dir = (Select-String -Path $m -Pattern '"installdir"\s+"([^"]+)"').Matches[0].Groups[1].Value
    $origen = Join-Path $l ("steamapps\common\" + $dir)
    break
  }
}
if (-not $origen -or -not (Test-Path $origen)) {
  foreach ($l in (@($libs) + @("C:\Program Files (x86)\Steam", "C:\Program Files\Steam", "D:\SteamLibrary", "E:\SteamLibrary") | Select-Object -Unique)) {
    $c = Join-Path $l "steamapps\common\Stardew Valley"
    if ((Test-Path (Join-Path $c "Stardew Valley.exe")) -or (Test-Path (Join-Path $c "StardewValley.exe"))) {
      $origen = $c
      $m = Join-Path $l "steamapps\appmanifest_413150.acf"
      if (Test-Path $m) { $manifest = $m }
      break
    }
  }
}
if (-not $origen -or -not (Test-Path $origen)) {
  Write-Host "No encuentro Stardew Valley instalado en Steam." -ForegroundColor Red
  Read-Host "Enter para salir"; exit 1
}
Write-Host "Juego encontrado en: $origen"

# Comprobar que sea la version compatibility
$betaKey = "?"
if ($manifest) {
  $beta = (Select-String -Path $manifest -Pattern '"BetaKey"\s+"([^"]*)"' | Select-Object -First 1)
  $betaKey = if ($beta) { $beta.Matches[0].Groups[1].Value } else { "" }
}
if ($betaKey -eq "?") {
  Write-Host "No pude confirmar la version en Steam; asegurate de haber elegido 'compatibility'." -ForegroundColor DarkYellow
} elseif ($betaKey -ne "compatibility") {
  Write-Host "Steam no tiene seleccionada la version 'compatibility' (ahora: '$betaKey')." -ForegroundColor Yellow
  Write-Host "Steam > Stardew Valley > Propiedades > Versiones beta > compatibility, espera la descarga y repite." -ForegroundColor Yellow
  $r = Read-Host "Escribe SEGUIR para copiar igual, o Enter para salir"
  if ($r -ne "SEGUIR") { exit 1 }
}
if (-not ((Test-Path (Join-Path $origen "Stardew Valley.exe")) -or (Test-Path (Join-Path $origen "StardewValley.exe")))) {
  Write-Host "Falta 'Stardew Valley.exe' en la carpeta del juego. Puede que Steam aun este descargando." -ForegroundColor Red
  Read-Host "Enter para salir"; exit 1
}

$mb = (Get-ChildItem $origen -Recurse -File | Measure-Object Length -Sum).Sum / 1MB
Write-Host ("Copiando {0:N0} MB a la consola, puede tardar varios minutos..." -f $mb)
robocopy "$origen" "$destino" /E /COPY:D /DCOPY:D /R:2 /W:2 /NDL /NJH /NP
$rc = $LASTEXITCODE
$ok = (Test-Path (Join-Path $destino "Stardew Valley.exe")) -or (Test-Path (Join-Path $destino "StardewValley.exe"))
if ($rc -ge 8 -or -not $ok) {
  Write-Host "Hubo errores al copiar (codigo $rc). Revisa la conexion y vuelve a ejecutarlo." -ForegroundColor Red
} else {
  Write-Host ""
  Write-Host "Listo. En la consola abre Consolas > Ports > Stardew Valley." -ForegroundColor Green
}
Read-Host "Enter para cerrar"
