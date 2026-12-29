@echo off
rem Confirma que esta tudo pronto, pergunta, e so depois envia para o GitHub
cd /d "%~dp0"
powershell -NoProfile -ExecutionPolicy Bypass -File "tools\publicar.ps1" -Ensaio > publicar.log 2>&1
set FALHOU=%ERRORLEVEL%
type publicar.log
echo.
if not "%FALHOU%"=="0" goto fim
choice /c SN /t 60 /d N /m "Publicar mesmo"
if errorlevel 2 goto fim
powershell -NoProfile -ExecutionPolicy Bypass -File "tools\publicar.ps1"
echo.
:fim
echo Podes fechar esta janela.
timeout /t 120
