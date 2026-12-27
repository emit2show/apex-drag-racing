#!/usr/bin/env bash
# Installs drag_racing.apk on a throwaway run of the first Android Studio emulator, plays the first minutes by touch and
# leaves the log and the screenshots in build-android/test. Nothing is kept in the emulator (-read-only, no snapshot).
set -uo pipefail
export MSYS2_ARG_CONV_EXCL='*'

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SDK="$(cygpath -u "$ANDROID_SDK_ROOT")"
OUT="$ROOT_DIR/build-android/test"
APP=com.apex.dragracing
PORT=5584
mkdir -p "$OUT"
cd "$ROOT_DIR"

adb() { "$SDK/platform-tools/adb.exe" -s "emulator-$PORT" "$@"; }
SHOT=0
shot() { SHOT=$((SHOT + 1)); adb exec-out screencap -p > "$OUT/$(printf '%02d' $SHOT)_$1.png"; }
# Positions in the 1280x720 of the game, on a 2400x1080 screen
px() { echo $((240 + $1 * 3 / 2)); }
py() { echo $(($2 * 3 / 2)); }
hold() { adb shell input swipe "$(px "$1" 0)" "$(py 0 "$2")" "$(px "$1" 0)" "$(py 0 "$2")" "$3"; }
# Without duration on purpose: the game must also see the taps that fall between two pictures
tap() { adb shell input tap "$(px "$1" 0)" "$(py 0 "$2")"; }
alive() { echo "$1: pid $(adb shell pidof $APP | tr -d '\r')"; }
open_game() { adb shell am start -W -n $APP/android.app.NativeActivity | grep -E 'Status|LaunchState|TotalTime'; }

AVD="$("$SDK/emulator/emulator.exe" -list-avds | tr -d '\r' | grep -v '^INFO' | head -n 1)"
[ -n "$AVD" ] || { echo "ERRO: o Android Studio não tem nenhum emulador criado"; exit 1; }
echo "Emulador $AVD"
"$SDK/emulator/emulator.exe" -avd "$AVD" -port $PORT -read-only -no-snapshot -no-window -no-audio -no-boot-anim > "$OUT/emulator.log" 2>&1 &
adb wait-for-device
for _ in $(seq 1 60); do
    [ "$(adb shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = "1" ] && break
    sleep 3
done
sleep 8
adb shell wm size
adb install -r drag_racing.apk
adb logcat -c

open_game
sleep 20; shot carro_inicial; alive arranque
tap 640 683; sleep 4; shot garagem
tap 997 99; sleep 5; shot carreira
tap 835 685; sleep 5; shot pista
hold 1190 398 7000 & sleep 4; shot aquecimento; wait $!
hold 1190 398 14000 & sleep 5; shot corrida_1; sleep 4; shot corrida_2; wait $!
alive corrida
tap 1211 75; sleep 2; shot pausa
adb shell input keyevent KEYCODE_HOME; sleep 3
open_game; sleep 5; shot voltar_ao_jogo; alive "voltar ao jogo"
adb shell input keyevent KEYCODE_BACK; sleep 2; shot botao_voltar; alive "botão voltar"
adb shell am force-stop $APP; sleep 1
open_game; sleep 10; shot segundo_arranque; alive "segundo arranque"
PAGES=(pista_livre garagem mecanica visual afinacao dyno concessionario)
for i in "${!PAGES[@]}"; do
    tap 1140 $((160 + i * 73)); sleep 4; shot "${PAGES[$i]}"
    tap 1104 27; sleep 2
done
alive menus
tap 160 86; sleep 8; shot atualizacoes; alive atualizacoes
adb shell input keyevent KEYCODE_BACK; sleep 2
tap 1190 680; sleep 6; alive "depois de sair"; shot sair
open_game; sleep 10; shot reabrir; alive reabrir

adb logcat -d -v time > "$OUT/logcat.txt" 2>&1
grep -E 'raylib|F/DEBUG|F/libc|ANR in' "$OUT/logcat.txt" > "$OUT/game.txt"
adb emu kill
echo "== PRONTO"
