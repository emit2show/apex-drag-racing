@echo off
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File "tools\publicar.ps1" > publicar.log 2>&1
type publicar.log
echo.
echo Podes fechar esta janela.
pause
