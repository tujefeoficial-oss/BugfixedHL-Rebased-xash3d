@echo off
cd /d "%~dp0"
rem Arranca el broker de Steam (usa su propio steam_api.dll en su carpeta) y luego el juego.
rem Steam debe estar abierto con la cuenta que tiene Half-Life.
start "" /min /d "%~dp0steam-broker" steam-broker.exe
timeout /t 2 /nobreak >nul
xash3d.exe -game bugfixedhl +set cl_ticket_generator steam %*
taskkill /im steam-broker.exe /f >nul 2>&1
