@echo off
rem Copia a chave que assina o apk para a area de transferencia e abre a pagina do GitHub onde ela se guarda.
rem So e preciso uma vez: com ela, o GitHub assina o jogo como este computador e o telemovel aceita as atualizacoes.
cd /d "%~dp0"
if not exist android\debug.keystore (
    echo Falta android\debug.keystore. Corre primeiro o GERAR_APK.bat.
    pause
    exit /b 1
)
powershell -NoProfile -Command "Set-Clipboard ([Convert]::ToBase64String([IO.File]::ReadAllBytes('android\debug.keystore')))"
if errorlevel 1 (
    echo Nao consegui copiar a chave.
    pause
    exit /b 1
)
start "" "https://github.com/emit2show/apex-drag-racing/settings/secrets/actions/new"
echo A chave esta copiada. Na pagina que abriu:
echo.
echo   Name:   ANDROID_KEYSTORE
echo   Secret: carrega em Ctrl+V
echo.
echo Depois carrega em Add secret. Nao mostres a chave a ninguem.
pause
