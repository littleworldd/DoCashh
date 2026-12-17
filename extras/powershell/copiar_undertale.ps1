# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# Copia Undertale (Steam o GOG) al port de PortMaster en la R36S.

param([string]$Consola = "192.168.1.11")   # IP de la consola R36S (Options > Enable Remote Services)

$base = "\\$Consola\roms\ports\undertale"
$destino = "$base\assets"

Write-Host ""
Write-Host "=== Undertale -> R36S ===" -ForegroundColor Cyan

if (-not (Test-Path "$base\gmloadernext.aarch64")) {
  Write-Host "No encuentro el port en la consola ($base)." -ForegroundColor Red
  Write-Host "Instala 'Undertale' desde PortMaster y activa 'Enable Remote Services'." -ForegroundColor Red
  Read-Host "Enter para salir"; exit 1
}
if ((Test-Path "$base\undertale.port") -and ((Get-Item "$base\undertale.port").Length -gt 100MB)) {
  Write-Host "El juego ya esta instalado en la consola (undertale.port). No hace falta copiar nada." -ForegroundColor Green
  Read-Host "Enter para cerrar"; exit 0
}

# Buscar Undertale en Steam (todas las bibliotecas) y GOG
$steam = (Get-ItemProperty "HKCU:\Software\Valve\Steam" -ErrorAction SilentlyContinue).SteamPath
if (-not $steam) { $steam = "C:\Program Files (x86)\Steam" }
$steam = $steam -replace '/', '\'
$libs = @($steam, "C:\Program Files (x86)\Steam", "D:\SteamLibrary", "E:\SteamLibrary")
$vdf = Join-Path $steam "steamapps\libraryfolders.vdf"
if (Test-Path $vdf) {
  Select-String -Path $vdf -Pattern '"path"\s+"([^"]+)"' | ForEach-Object { $libs += ($_.Matches[0].Groups[1].Value -replace '\\\\', '\') }
}
$cands = @()
foreach ($l in ($libs | Select-Object -Unique)) { $cands += (Join-Path $l "steamapps\common\Undertale") }
$cands += "C:\Program Files (x86)\GOG Galaxy\Games\Undertale", "C:\GOG Games\Undertale"
$origen = $null
foreach ($c in $cands) { if (Test-Path (Join-Path $c "data.win")) { $origen = $c; break } }
if (-not $origen) {
  Write-Host "No encuentro Undertale instalado (busque el archivo data.win en Steam y GOG)." -ForegroundColor Red
  Write-Host "Instalalo en Steam o GOG y vuelve a ejecutar este script." -ForegroundColor Yellow
  Read-Host "Enter para salir"; exit 1
}
Write-Host "Juego encontrado en: $origen"

$mb = (Get-ChildItem $origen -Recurse -File -Exclude *.exe,*.dll | Measure-Object Length -Sum).Sum / 1MB
Write-Host ("Copiando {0:N0} MB a la consola..." -f $mb)
robocopy "$origen" "$destino" /E /COPY:D /DCOPY:D /XF *.exe *.dll /R:2 /W:2 /NDL /NJH /NP
$rc = $LASTEXITCODE
if ($rc -ge 8 -or -not (Test-Path "$destino\data.win")) {
  Write-Host "Hubo errores al copiar (codigo $rc). Revisa la conexion y vuelve a ejecutarlo." -ForegroundColor Red
} else {
  Write-Host ""
  Write-Host "Listo. En la consola abre Consolas > Ports > Undertale." -ForegroundColor Green
  Write-Host "La primera vez tarda un poco mas: el port prepara los archivos del juego." -ForegroundColor Green
}
Read-Host "Enter para cerrar"
