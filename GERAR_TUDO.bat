@echo off
rem Gera drag_racing.nro (Switch) e drag_racing.apk (Android) de seguida
set MSYSTEM=MSYS
set CHERE_INVOKING=1
set "ANDROID_SDK_ROOT=%LOCALAPPDATA%\Android\Sdk"
set "JAVA_HOME=%ProgramFiles%\Android\Android Studio\jbr"
cd /d "%~dp0"
C:\devkitPro\msys2\usr\bin\bash.exe -lc "./compilar.sh 2>&1 | tee compilar.log"
C:\devkitPro\msys2\usr\bin\bash.exe -lc "./android/build_apk.sh 2>&1 | tee gerar_apk.log"
echo.
echo Esta janela fecha sozinha.
timeout /t 8 >nul
