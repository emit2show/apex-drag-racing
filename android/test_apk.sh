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
# Stage rev pads (Concept B top-right kStagePads = {948, 92, 298, 44})
tap 1097 114; sleep 1
hold 1172 114 4000 & sleep 3; shot motor_ligado; wait $!
tap 1022 114; sleep 1; shot motor_desligado
# Top nav tab: CORRER (x=401, y=40) -> Hero blade CARREIRA (x=1091, y=610)
tap 401 40; sleep 2; shot lets_race
tap 1091 610; sleep 5; shot carreira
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
# Concept B main menu blades, one tab at a time. "back" is the header < VOLTAR blade (x=1050, y=28)
back() { tap 1050 28; sleep 2; }
key_back() { adb shell input keyevent KEYCODE_BACK; sleep 2; }
page() { tap "$1" "$2"; sleep 4; shot "$3"; }
# Tab GARAGEM: OS MEUS CARROS (792, 610)
page 792 610 garagem; back
# Tab GARAGEM: DESIGN & VINIS (356, 610) -> Vinis tab (639, 80)
page 356 610 pintura; page 639 80 vinis; tap 1118 175; sleep 3; shot pinturas_completas; key_back; tap 856 175; sleep 3; shot catalogo; tap 829 610; sleep 3; shot colocar; tap 896 683; sleep 2; key_back; back
# Tab GARAGEM: DYNO (574, 610), FOTOGRAFIA (793, 546), TROFÉUS (1098, 546)
page 574 610 dyno; back
page 793 546 fotografia
tap 220 672; sleep 3; shot fotografia_guardada; tap 1174 672; sleep 2
adb shell 'ls -l /sdcard/Pictures/*/ 2>/dev/null' | tail -n 3
page 1098 546 trofeus; back
# Tab GARAGEM -> OFICINA (138, 610) -> AFINAÇÃO (171, 610), MELHORIA AUTOMÁTICA (233, 546), LOJA MECÂNICA (1066, 610)
page 138 610 melhorias
page 171 610 afinacao; back
page 233 546 melhoria_automatica; tap 640 520; sleep 2
page 1066 610 loja
# Opens directly on MOTOR slots on the right (2-col grid): ADMISSÃO is top-left slot (842, 215)
page 842 215 loja_admissao
# Tier 2 blade in bottom horizontal carousel (385, 596) + CTA install button (978, 500)
tap 385 596; sleep 1; page 978 500 loja_peca; back; back; sleep 1; shot loja_carrinho
tap 640 598; sleep 2; shot depois_da_loja; back
# Top nav tab: CORRER (401, 40)
tap 401 40; sleep 2
page 151 546 desafio
page 800 623 desafio_pista
tap 1371 75; sleep 2; shot desafio_pausa
adb shell input keyevent KEYCODE_BACK; sleep 2
alive desafio
adb shell am force-stop $APP; sleep 1
open_game; sleep 10; start
tap 401 40; sleep 2
# Online (480, 610): a name, the page with the open races, and a code given by the real server
page 480 610 online_nome; tap 493 304; sleep 1; tap 781 304; sleep 1; tap 877 304; sleep 1; tap 640 539; sleep 8; tap 1148 105; sleep 4; shot online
tap 310 288; sleep 8; shot online_codigo; alive online; key_back; key_back
# 2 Jogadores (660, 610)
page 660 610 dois_jogadores; tap 934 413; sleep 1; shot modo_kid
tap 954 620; sleep 4; shot dois_aquecimento
# The child only keeps a finger on his half
hold 420 600 34000 & sleep 14; shot dois_corrida; sleep 9; shot dois_corrida_2; wait $!
alive "dois jogadores"
tap 1366 30; sleep 1; shot dois_pausa; tap 640 460; sleep 2; tap 401 40; sleep 2
# Torneio (396, 546), Clandestinas (640, 546), Arranque Lançado (884, 546)
page 396 546 torneio; back
page 640 546 clandestinas; back
page 884 546 arranque_lancado
tap 1012 621; sleep 6; shot buzinas
hold 1350 398 9000 & sleep 6; shot lancado; wait $!
alive "arranque lançado"
adb shell am force-stop $APP; sleep 1
open_game; sleep 10; start
tap 401 40; sleep 2
# Pista Livre (841, 610)
page 841 610 pista_livre
tap 1110 555; sleep 4; shot guiada
hold 1350 398 9000 & sleep 5; shot guiada_2; wait $!
alive guiada
adb shell am force-stop $APP; sleep 1
open_game; sleep 10; start
# Top nav tab: LOJA (103, 40) -> CONCESSIONÁRIO (1071, 610), CARROS USADOS (460, 610)
tap 103 40; sleep 2; shot comprar
page 1071 610 concessionario; back
page 460 610 usados
tap 240 660; sleep 2; shot estragado; back
# Top nav tab: OPÇÕES (543, 40) -> PASSAR O JOGO (233, 546), DEFINIÇÕES (756, 610), ATUALIZAÇÕES (465, 610), SAIR (1047, 546)
tap 543 40; sleep 2; shot opcoes
alive menus
page 233 546 passar_o_jogo; tap 400 375; sleep 3; shot codigo; alive codigo; key_back; key_back
page 756 610 definicoes
page 303 629 botoes_do_ecra; tap 800 154; sleep 2
page 977 629 luzes; tap 240 283; sleep 2; shot posicao; key_back
shot velocimetro; key_back
alive velocimetro
page 465 610 atualizacoes; alive atualizacoes
adb shell input keyevent KEYCODE_BACK; sleep 2
tap 1047 546; sleep 6; alive "depois de sair"; shot sair
open_game; sleep 10; start; shot reabrir; alive reabrir

adb logcat -d -v time > "$OUT/logcat.txt" 2>&1
grep -E 'raylib|F/DEBUG|F/libc|ANR in' "$OUT/logcat.txt" > "$OUT/game.txt"
adb emu kill
echo "== PRONTO"
