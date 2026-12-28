@echo off
title Instalador BugfixedHL para Xash3D
echo.
echo  Instalador de BugfixedHL para Xash3D
echo  Pon este archivo en tu carpeta de Xash3D (donde esta la carpeta valve) y ejecutalo.
echo.
powershell -NoProfile -ExecutionPolicy Bypass -Command "$f='%~f0'; $c=[IO.File]::ReadAllText($f); $i=$c.IndexOf('#'+'PS#'); iex $c.Substring($i+4)"
echo.
pause
exit /b
#PS#
$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$repo = 'tujefeoficial-oss/BugfixedHL-Rebased-xash3d'
$dir = Split-Path -Parent $f
try {
    if (-not (Test-Path (Join-Path $dir 'valve'))) {
        Write-Host 'AVISO: no veo la carpeta valve aqui. Debes copiar tu carpeta valve (de tu Half-Life) a esta carpeta.' -ForegroundColor Yellow
    }
    $tmp = Join-Path $env:TEMP ('bhl_' + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $tmp | Out-Null
    $zip = Join-Path $tmp 'pkg.zip'
    $local = Get-ChildItem $dir -Filter 'BugfixedHL*.zip' -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($local) {
        Write-Host ('Usando el zip local: ' + $local.Name)
        Copy-Item $local.FullName $zip
        $relname = $local.Name
    } else {
        Write-Host 'Buscando la ultima version...'
        try {
            $rel = Invoke-RestMethod "https://api.github.com/repos/$repo/releases/latest" -Headers @{ 'User-Agent' = 'bhl-installer' }
            $asset = $rel.assets | Where-Object { $_.name -like '*.zip' } | Select-Object -First 1
            if (-not $asset) { throw 'No encontre el archivo zip en la ultima version.' }
            Write-Host ('Descargando ' + $asset.name + ' ...')
            Invoke-WebRequest $asset.browser_download_url -OutFile $zip -UseBasicParsing
            $relname = $rel.name
        } catch {
            throw ('No pude descargar (' + $_.Exception.Message + '). En Windows 10 1607 esto pasa si faltan certificados o TLS 1.2: baja el zip a mano desde https://github.com/' + $repo + '/releases/latest , ponlo junto a este .bat y ejecuta de nuevo.')
        }
    }
    Expand-Archive -Path $zip -DestinationPath (Join-Path $tmp 'x') -Force
    $src = Get-ChildItem (Join-Path $tmp 'x') -Directory | Select-Object -First 1
    if (-not $src) { throw 'El zip esta vacio.' }
    Write-Host 'Instalando (tu carpeta valve y platform no se tocan)...'
    robocopy $src.FullName $dir /E /XD valve platform /XF 'Instalar-BugfixedHL.bat' /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -ge 8) { throw 'Error al copiar los archivos.' }
    if (Test-Path (Join-Path $src.FullName 'valve')) {
        # solo agrega lo que falte, no pisa tus archivos
        robocopy (Join-Path $src.FullName 'valve') (Join-Path $dir 'valve') /E /XC /XN /XO /NFL /NDL /NJH /NJS /NP | Out-Null
    }
    Remove-Item $tmp -Recurse -Force -ErrorAction SilentlyContinue
    Write-Host ''
    Write-Host ('Listo: ' + $relname + ' instalado. Mira LEEME.txt para saber como iniciarlo.') -ForegroundColor Green
} catch {
    Write-Host ''
    Write-Host ('Error: ' + $_.Exception.Message) -ForegroundColor Red
}
