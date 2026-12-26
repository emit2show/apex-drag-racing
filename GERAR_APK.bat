@echo off
rem Gera drag_racing.apk (Android) com o SDK e o NDK do Android Studio
set MSYSTEM=MSYS
set CHERE_INVOKING=1
set "ANDROID_SDK_ROOT=%LOCALAPPDATA%\Android\Sdk"
set "JAVA_HOME=%ProgramFiles%\Android\Android Studio\jbr"
cd /d "%~dp0"
C:\devkitPro\msys2\usr\bin\bash.exe -lc "./android/build_apk.sh 2>&1 | tee gerar_apk.log"
echo.
echo Podes fechar esta janela.
pause
