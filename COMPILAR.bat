@echo off
set MSYSTEM=MSYS
set CHERE_INVOKING=1
cd /d "%~dp0"
C:\devkitPro\msys2\usr\bin\bash.exe -lc "./compilar.sh 2>&1 | tee compilar.log"
echo.
echo Podes fechar esta janela.
pause
