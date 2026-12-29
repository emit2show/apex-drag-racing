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
# Positions in the 1280x720 of the pages, on a 2400x1080 screen. A race goes from side to side: 160 more at the right
px() { echo $((240 + $1 * 3 / 2)); }
py() { echo $(($2 * 3 / 2)); }
hold() { adb shell input swipe "$(px "$1" 0)" "$(py 0 "$2")" "$(px "$1" 0)" "$(py 0 "$2")" "$3"; }
# Without duration on purpose: the game must also see the taps that fall between two pictures
tap() { adb shell input tap "$(px "$1" 0)" "$(py 0 "$2")"; }
alive() { echo "$1: pid $(adb shell pidof $APP | tr -d '\r')"; }
open_game() { adb shell am start -W -n $APP/android.app.NativeActivity | grep -E 'Status|LaunchState|TotalTime'; }

# Any touch leaves the first page
start() { tap 640 610; sleep 3; }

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
# The Chrome of the emulator crashes by itself on some computers and its warning covers the game
adb shell pm disable-user --user 0 com.android.chrome
adb install -r drag_racing.apk
adb logcat -c

open_game
sleep 20; shot entrada; start; shot carro_inicial; alive arranque
tap 640 683; sleep 4; shot oferta_guiada
tap 816 432; sleep 2; shot garagem
hold 759 250 5000 & sleep 4; shot motor_ligado; wait $!
tap 599 250; sleep 1; shot motor_desligado
tap 755 83; sleep 2; shot lets_race
tap 574 384; sleep 5; shot carreira
tap 835 685; sleep 5; shot pista
hold 1350 398 7000 & sleep 4; shot aquecimento; wait $!
# Without the clutch the car leaves before the green, and the race stops to ask
hold 1350 398 14000 & sleep 5; shot corrida_1; sleep 4; shot falsa_partida; wait $!
tap 640 404; sleep 1; shot outra_vez_na_linha
# The thumb goes to the throttle, slides to the left and comes back, and slides up, without ever being lifted
finger() { adb shell input motionevent "$1" "$(px "$2" 0)" "$(py 0 "$3")"; }
sleep 6; finger DOWN 1350 398; sleep 3; for x in 1320 1290 1260; do finger MOVE $x 398; done; shot deslizar_mudanca
for x in 1300 1350; do finger MOVE $x 398; done; for y in 370 340 310; do finger MOVE 1350 $y; done; shot deslizar_nitro; finger UP 1350 310
alive corrida
tap 1371 75; sleep 2; shot pausa
adb shell input keyevent KEYCODE_HOME; sleep 3
open_game; sleep 5; shot voltar_ao_jogo; alive "voltar ao jogo"
adb shell input keyevent KEYCODE_BACK; sleep 2; shot botao_voltar; alive "botão voltar"
adb shell am force-stop $APP; sleep 1
open_game; sleep 10; start; shot segundo_arranque; alive "segundo arranque"
# The tiles of the main menu, one page at a time. "back" is the button of the header
back() { tap 1104 27; sleep 2; }
key_back() { adb shell input keyevent KEYCODE_BACK; sleep 2; }
page() { tap "$1" "$2"; sleep 4; shot "$3"; }
page 574 384 garagem; back
page 162 520 pintura; page 792 80 vinis; tap 1118 175; sleep 3; shot pinturas_completas; key_back; tap 856 175; sleep 3; shot catalogo; tap 829 610; sleep 3; shot colocar; tap 896 683; sleep 2; key_back; back
page 1050 250 dyno; back
page 1050 516 fotografia
tap 220 672; sleep 3; shot fotografia_guardada; tap 1174 672; sleep 2
adb shell 'ls -l /sdcard/Pictures/*/ 2>/dev/null' | tail -n 3
page 1050 609 trofeus; back
page 162 250 melhorias
page 1050 200 afinacao; back
page 162 250 melhoria_automatica; tap 640 520; sleep 2
page 574 384 loja
page 100 190 loja_motor
page 100 140 loja_admissao
page 286 160 loja_peca; back; back; back; sleep 1; shot loja_carrinho
tap 640 598; sleep 2; shot depois_da_loja; back; back
tap 755 83; sleep 2
page 162 250 desafio
page 800 623 desafio_pista
tap 1371 75; sleep 2; shot desafio_pausa
adb shell input keyevent KEYCODE_BACK; sleep 2
alive desafio
adb shell am force-stop $APP; sleep 1
open_game; sleep 10; start
tap 755 83; sleep 2
# Online: a name, the page with the open races, and a code given by the real server
page 1050 287 online_nome; tap 493 304; sleep 1; tap 781 304; sleep 1; tap 877 304; sleep 1; tap 640 539; sleep 8; tap 1148 105; sleep 4; shot online
tap 310 288; sleep 8; shot online_codigo; alive online; key_back; key_back
page 1050 354 dois_jogadores; tap 934 413; sleep 1; shot modo_kid
tap 954 620; sleep 4; shot dois_aquecimento
# The child only keeps a finger on his half
hold 420 600 34000 & sleep 14; shot dois_corrida; sleep 9; shot dois_corrida_2; wait $!
alive "dois jogadores"
tap 1366 30; sleep 1; shot dois_pausa; tap 640 460; sleep 2; tap 755 83; sleep 2
page 1050 423 torneio; back
page 1050 490 clandestinas; back
page 1050 555 arranque_lancado
tap 1012 621; sleep 6; shot buzinas
hold 1350 398 9000 & sleep 6; shot lancado; wait $!
alive "arranque lançado"
adb shell am force-stop $APP; sleep 1
open_game; sleep 10; start
tap 755 83; sleep 2
page 162 520 pista_livre
tap 1110 555; sleep 4; shot guiada
hold 1350 398 9000 & sleep 5; shot guiada_2; wait $!
alive guiada
adb shell am force-stop $APP; sleep 1
open_game; sleep 10; start
tap 283 83; sleep 2; shot comprar
page 574 384 concessionario; back
page 1050 148 usados
tap 240 660; sleep 2; shot estragado; back
tap 991 83; sleep 2; shot opcoes
alive menus
page 1050 375 passar_o_jogo; tap 400 375; sleep 3; shot codigo; alive codigo; key_back; key_back
page 1050 487 definicoes
page 303 629 botoes_do_ecra; tap 800 154; sleep 2
page 977 629 luzes; tap 240 283; sleep 2; shot posicao; key_back
shot velocimetro; key_back
alive velocimetro
page 1050 250 atualizacoes; alive atualizacoes
adb shell input keyevent KEYCODE_BACK; sleep 2
tap 1050 600; sleep 6; alive "depois de sair"; shot sair
open_game; sleep 10; start; shot reabrir; alive reabrir

adb logcat -d -v time > "$OUT/logcat.txt" 2>&1
grep -E 'raylib|F/DEBUG|F/libc|ANR in' "$OUT/logcat.txt" > "$OUT/game.txt"
adb emu kill
echo "== PRONTO"
