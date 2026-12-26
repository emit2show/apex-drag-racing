@echo off
rem Experimenta drag_racing.apk num emulador do Android Studio e guarda fotografias em build-android\test
set MSYSTEM=MSYS
set CHERE_INVOKING=1
set "ANDROID_SDK_ROOT=%LOCALAPPDATA%\Android\Sdk"
cd /d "%~dp0"
C:\devkitPro\msys2\usr\bin\bash.exe -lc "./android/test_apk.sh 2>&1 | tee testar_apk.log"
echo.
echo Esta janela fecha sozinha.
timeout /t 8 >nul
