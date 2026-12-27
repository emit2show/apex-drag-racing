#!/bin/bash
# Compila drag_racing.nro com o devkitPro do Windows (raylib para a Switch + jogo).
set -eo pipefail
cd "$(dirname "$0")"
export DEVKITPRO=/opt/devkitpro
export PATH=/usr/bin:$DEVKITPRO/tools/bin:$DEVKITPRO/devkitA64/bin:$PATH
P=$DEVKITPRO/portlibs/switch
echo "== 1/3 a verificar o devkitPro"
aarch64-none-elf-g++ --version | head -1
falta=0
for f in lib/libSDL2.a lib/libcurl.a lib/libz.a lib/libEGL.a lib/libGLESv2.a lib/libglapi.a lib/libdrm_nouveau.a include/SDL2/SDL.h; do
  [ -f "$P/$f" ] || { echo "FALTA $f"; falta=1; }
done
if [ $falta = 1 ]; then echo "== ERRO: faltam bibliotecas do devkitPro"; exit 1; fi
R=third_party/raylib/src
O=third_party/raylib_switch
if [ ! -f $O/lib/libraylib.a ]; then
  echo "== 2/3 raylib para a Switch"
  mkdir -p $O/obj $O/lib $O/include
  for m in rcore rshapes rtextures rtext rmodels utils; do
    aarch64-none-elf-gcc -O2 -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE -ffunction-sections -fdata-sections \
      -D__SWITCH__ -DPLATFORM_DESKTOP_SDL -DGRAPHICS_API_OPENGL_ES2 -I$R -I$P/include -I$P/include/SDL2 -I$DEVKITPRO/libnx/include \
      -c $R/$m.c -o $O/obj/$m.o
  done
  aarch64-none-elf-ar rcs $O/lib/libraylib.a $O/obj/*.o
  cp $R/raylib.h $R/raymath.h $R/rlgl.h $O/include/
else
  echo "== 2/3 raylib ja estava feito"
fi
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools/vinis_customizados.ps1 || echo "AVISO: os vinis customizados nao foram preparados"
echo "== 3/3 drag_racing.nro"
rm -f drag_racing.nro drag_racing.nacp   # a versao e os dados vao dentro do .nro
make -j4
ls -l drag_racing.nro
echo "== PRONTO"
