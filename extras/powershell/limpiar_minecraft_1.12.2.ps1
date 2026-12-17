# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
# Borra de la R36S lo que solo usaba Minecraft 1.12.2 (Forge).
# Deja intacto todo lo que usan 1.7.10 y 1.7.10 Forge, tus mundos, mods y ajustes.

param([string]$Consola = "192.168.1.11")   # IP de la consola R36S (Options > Enable Remote Services)

$destino = "\\$Consola\roms\ports\minecraftjava\.minecraft"

Write-Host ""
Write-Host "=== Limpiar Minecraft 1.12.2 de la R36S ===" -ForegroundColor Cyan
if (-not (Test-Path "\\$Consola\roms\ports\minecraftjava\1.7.10.start")) {
  Write-Host "No encuentro el port en la consola. Revisa que este encendida con 'Enable Remote Services'." -ForegroundColor Red
  Read-Host "Enter para salir"; exit 1
}

$borrar = New-Object System.Collections.Generic.List[string]

# 1) La version 1.12.2 Forge (y la 1.12.2 normal si estuviera)
foreach ($v in @("versions\1.12.2-Forge", "versions\1.12.2")) {
  $p = Join-Path $destino $v
  if (Test-Path -LiteralPath $p) { $borrar.Add($p) }
}

# 2) Librerias que solo usa la 1.12.2
$libs = @(
  "libraries\com\google\code\gson\gson\2.8.0\gson-2.8.0.jar",
  "libraries\com\google\guava\guava\21.0\guava-21.0.jar",
  "libraries\com\mojang\authlib\1.5.25\authlib-1.5.25.jar",
  "libraries\com\mojang\patchy\1.3.9\patchy-1.3.9.jar",
  "libraries\com\mojang\realms\1.10.22\realms-1.10.22.jar",
  "libraries\com\mojang\text2speech\1.10.3\text2speech-1.10.3.jar",
  "libraries\commons-codec\commons-codec\1.10\commons-codec-1.10.jar",
  "libraries\commons-io\commons-io\2.5\commons-io-2.5.jar",
  "libraries\io\netty\netty-all\4.1.9.Final\netty-all-4.1.9.Final.jar",
  "libraries\it\unimi\dsi\fastutil\7.1.0\fastutil-7.1.0.jar",
  "libraries\java3d\vecmath\1.5.2\vecmath-1.5.2.jar",
  "libraries\net\java\dev\jna\jna\4.4.0\jna-4.4.0.jar",
  "libraries\net\java\dev\jna\platform\3.4.0\platform-3.4.0.jar",
  "libraries\net\minecraftforge\forge\1.12.2-14.23.5.2860\forge-1.12.2-14.23.5.2860.jar",
  "libraries\net\sf\jopt-simple\jopt-simple\5.0.3\jopt-simple-5.0.3.jar",
  "libraries\org\apache\commons\commons-lang3\3.5\commons-lang3-3.5.jar",
  "libraries\org\apache\logging\log4j\log4j-api\2.15.0\log4j-api-2.15.0.jar",
  "libraries\org\apache\logging\log4j\log4j-core\2.15.0\log4j-core-2.15.0.jar",
  "libraries\org\apache\maven\maven-artifact\3.5.3\maven-artifact-3.5.3.jar",
  "libraries\org\scala-lang\plugins\scala-continuations-library_2.11\1.0.2_mc\scala-continuations-library_2.11-1.0.2_mc.jar",
  "libraries\org\scala-lang\plugins\scala-continuations-plugin_2.11.1\1.0.2_mc\scala-continuations-plugin_2.11.1-1.0.2_mc.jar",
  "libraries\oshi-project\oshi-core\1.1\oshi-core-1.1.jar"
)
foreach ($l in $libs) {
  $p = Join-Path $destino $l
  if (Test-Path -LiteralPath $p) { $borrar.Add($p) }
}

# 3) Sonidos/idiomas que solo usa la 1.12 (los compartidos con la 1.7.10 se quedan)
$i12  = Join-Path $destino "assets\indexes\1.12.json"
$i710 = Join-Path $destino "assets\indexes\1.7.10.json"
if ((Test-Path $i12) -and (Test-Path $i710)) {
  $keep = New-Object System.Collections.Generic.HashSet[string]
  foreach ($o in (Get-Content -Raw $i710 | ConvertFrom-Json).objects.PSObject.Properties) { [void]$keep.Add($o.Value.hash) }
  foreach ($o in (Get-Content -Raw $i12 | ConvertFrom-Json).objects.PSObject.Properties) {
    $h = $o.Value.hash
    if (-not $keep.Contains($h)) {
      $p = Join-Path $destino ("assets\objects\" + $h.Substring(0,2) + "\" + $h)
      if (Test-Path -LiteralPath $p) { $borrar.Add($p) }
    }
  }
  $borrar.Add($i12)
} elseif (Test-Path $i12) {
  Write-Host "No encuentro el indice de la 1.7.10; por seguridad no toco los sonidos." -ForegroundColor Yellow
}

if ($borrar.Count -eq 0) { Write-Host "No hay nada de la 1.12.2 para borrar." -ForegroundColor Green; Read-Host "Enter para cerrar"; exit 0 }

# Tamano total
$total = 0
foreach ($p in $borrar) {
  $it = Get-Item -LiteralPath $p
  if ($it.PSIsContainer) { $total += (Get-ChildItem -LiteralPath $p -Recurse -File | Measure-Object Length -Sum).Sum }
  else { $total += $it.Length }
}
Write-Host ("Se van a borrar {0} elementos ({1:N1} MB) de la consola:" -f $borrar.Count, ($total/1MB))
Write-Host "  - versions\1.12.2-Forge"
Write-Host ("  - {0} librerias que solo usa la 1.12.2" -f ($borrar | Where-Object { $_ -like "*\libraries\*" }).Count)
Write-Host ("  - {0} sonidos/idiomas que solo usa la 1.12" -f ($borrar | Where-Object { $_ -like "*\assets\objects\*" }).Count)
Write-Host "Se mantienen: 1.7.10, 1.7.10 Forge, mundos, mods y ajustes." -ForegroundColor Green
Write-Host "Ojo: en la consola no hay papelera, lo borrado no se puede recuperar." -ForegroundColor Yellow
$r = Read-Host "Escribe SI para borrar"
if ($r -ne "SI") { Write-Host "Cancelado, no se borro nada."; Read-Host "Enter para cerrar"; exit 0 }

foreach ($p in $borrar) { Remove-Item -LiteralPath $p -Recurse -Force -ErrorAction SilentlyContinue }

# Carpetas vacias que quedan en libraries
$libDir = Join-Path $destino "libraries"
Get-ChildItem -LiteralPath $libDir -Recurse -Directory | Sort-Object { $_.FullName.Length } -Descending |
  Where-Object { -not (Get-ChildItem -LiteralPath $_.FullName -Force) } | Remove-Item -Force -ErrorAction SilentlyContinue

Write-Host ("Listo, se liberaron {0:N1} MB." -f ($total/1MB)) -ForegroundColor Green
Read-Host "Enter para cerrar"
