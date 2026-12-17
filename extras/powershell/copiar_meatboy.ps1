# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# Copia Super Meat Boy (version Linux, descargada con download_depot de Steam) al port de PortMaster en la R36S.

param([string]$Consola = "192.168.1.11")   # IP de la consola R36S (Options > Enable Remote Services)

$base = "\\$Consola\roms\ports\supermeatboy"
$destino = "$base\gamedata"

Write-Host ""
Write-Host "=== Super Meat Boy -> R36S ===" -ForegroundColor Cyan

if (-not (Test-Path "$base\box86")) {
  Write-Host "No encuentro el port en la consola ($base)." -ForegroundColor Red
  Write-Host "Instala 'Super Meat Boy' desde PortMaster y activa 'Enable Remote Services'." -ForegroundColor Red
  Read-Host "Enter para salir"; exit 1
}

# Buscar la descarga del depot Linux (app 40800, depot 40802) en las bibliotecas de Steam
$steam = (Get-ItemProperty "HKCU:\Software\Valve\Steam" -ErrorAction SilentlyContinue).SteamPath
if (-not $steam) { $steam = "C:\Program Files (x86)\Steam" }
$steam = $steam -replace '/', '\'
$cands = @("$steam\steamapps\content\app_40800\depot_40802", "C:\Program Files (x86)\Steam\steamapps\content\app_40800\depot_40802")
$origen = $null
foreach ($c in ($cands | Select-Object -Unique)) { if (Test-Path "$c\x86\SuperMeatBoy") { $origen = $c; break } }
if (-not $origen) {
  Write-Host "No encuentro la version Linux descargada." -ForegroundColor Red
  Write-Host "En Steam abre la consola (Win+R: steam://open/console) y escribe:" -ForegroundColor Yellow
  Write-Host "  download_depot 40800 40802 6556596646716197166" -ForegroundColor Yellow
  Write-Host "Espera el mensaje 'Depot download complete' y vuelve a ejecutar este script." -ForegroundColor Yellow
  Read-Host "Enter para salir"; exit 1
}
Write-Host "Version Linux encontrada en: $origen"

$mb = (Get-ChildItem $origen -Recurse -File | Measure-Object Length -Sum).Sum / 1MB
Write-Host ("Copiando {0:N0} MB a la consola..." -f $mb)
robocopy "$origen" "$destino" /E /COPY:D /DCOPY:D /R:2 /W:2 /NDL /NJH /NP
$rc = $LASTEXITCODE
if ($rc -ge 8 -or -not (Test-Path "$destino\x86\SuperMeatBoy")) {
  Write-Host "Hubo errores al copiar (codigo $rc). Revisa la conexion y vuelve a ejecutarlo." -ForegroundColor Red
} else {
  Write-Host ""
  Write-Host "Listo. En la consola abre Consolas > Ports > Super Meat Boy." -ForegroundColor Green
}
Read-Host "Enter para cerrar"
