#!/usr/bin/env bash
# Builds and signs drag_racing.apk. Runs on Linux (GitHub Actions) and on Windows inside the msys2 of
# devkitPro (GERAR_APK.bat), with the SDK and the NDK that Android Studio installs.
set -euo pipefail

fail() { echo "ERRO: $*" >&2; exit 1; }

case "$(uname -s)" in
    Linux) HOST_TAG="linux-x86_64"; EXE=""; native() { printf '%s' "$1"; } ;;
    *) HOST_TAG="windows-x86_64"; EXE=".exe"; native() { cygpath -m "$1"; } ;;
esac

ROOT_DIR="$(native "$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)")"
SDK_ROOT="$(native "${ANDROID_SDK_ROOT:-/opt/android-sdk}")"

newest() { ls -d "$1"/*/ 2>/dev/null | sort -V | tail -n 1 | sed 's:/*$::'; }
NDK_ROOT="$(newest "$SDK_ROOT/ndk")"
BUILD_TOOLS="$(newest "$SDK_ROOT/build-tools")"
PLATFORM_JAR="$SDK_ROOT/platforms/android-35/android.jar"
[ -n "$NDK_ROOT" ] || fail "falta o NDK em $SDK_ROOT/ndk"
[ -n "$BUILD_TOOLS" ] || fail "faltam as build-tools em $SDK_ROOT/build-tools"
[ -f "$PLATFORM_JAR" ] || fail "falta a plataforma android-35 em $SDK_ROOT/platforms"

JAVA_BIN=""
[ -n "${JAVA_HOME:-}" ] && JAVA_BIN="$(native "$JAVA_HOME")/bin/"
"${JAVA_BIN}java" -version >/dev/null 2>&1 || fail "não encontrei o Java (define JAVA_HOME)"

TOOLCHAIN="$NDK_ROOT/toolchains/llvm/prebuilt/$HOST_TAG/bin"
TARGET="--target=aarch64-linux-android26"
RAY_SRC="$ROOT_DIR/third_party/raylib/src"
GLUE_DIR="$NDK_ROOT/sources/android/native_app_glue"
RAY_OUT="$ROOT_DIR/third_party/raylib_android"
WORK_DIR="$ROOT_DIR/build-android"
JOBS="$(nproc 2>/dev/null || echo 4)"

echo "NDK $(basename "$NDK_ROOT"), build-tools $(basename "$BUILD_TOOLS")"
mkdir -p "$RAY_OUT/obj" "$RAY_OUT/lib" "$WORK_DIR/obj" "$WORK_DIR/lib/arm64-v8a" "$WORK_DIR/res/drawable" "$WORK_DIR/compiled_res" "$WORK_DIR/assets"

# Runs up to $JOBS compilers at the same time and stops at the first one that fails
PIDS=()
finish_jobs() {
    local pid
    for pid in ${PIDS[@]+"${PIDS[@]}"}; do wait "$pid" || fail "a compilação falhou"; done
    PIDS=()
}
run_job() {
    "$@" &
    PIDS+=("$!")
    if [ "${#PIDS[@]}" -ge "$JOBS" ]; then finish_jobs; fi
}

if [ ! -f "$RAY_OUT/lib/libraylib.a" ] || [ -n "$(find "$RAY_SRC" -name '*.[ch]' -newer "$RAY_OUT/lib/libraylib.a" | head -n 1)" ]; then
    echo "[1/5] Raylib para Android (arm64-v8a, GLES2)..."
    RAY_CFLAGS=("$TARGET" -O2 -fPIC -w -DPLATFORM_ANDROID -DGRAPHICS_API_OPENGL_ES2 "-I$RAY_SRC" "-I$RAY_SRC/external/glfw/include" "-I$GLUE_DIR")
    RAY_OBJS=()
    for mod in rcore rshapes rtextures rtext rmodels utils raudio; do
        RAY_OBJS+=("$RAY_OUT/obj/$mod.o")
        run_job "$TOOLCHAIN/clang$EXE" "${RAY_CFLAGS[@]}" -c "$RAY_SRC/$mod.c" -o "$RAY_OUT/obj/$mod.o"
    done
    run_job "$TOOLCHAIN/clang$EXE" "${RAY_CFLAGS[@]}" -c "$GLUE_DIR/android_native_app_glue.c" -o "$RAY_OUT/obj/android_native_app_glue.o"
    finish_jobs
    "$TOOLCHAIN/llvm-ar$EXE" rcs "$RAY_OUT/lib/libraylib.a" "${RAY_OBJS[@]}"
fi

echo "[2/5] Código do jogo (libmain.so)..."
CXXFLAGS=("$TARGET" -std=c++17 -O2 -fPIC -fexceptions -Wall -Wextra -DPLATFORM_ANDROID -DGRAPHICS_API_OPENGL_ES2
    "-I$ROOT_DIR" "-I$ROOT_DIR/core" "-I$ROOT_DIR/physics" "-I$ROOT_DIR/audio" "-I$ROOT_DIR/render" "-I$ROOT_DIR/ui"
    "-I$RAY_SRC" "-isystem" "$ROOT_DIR/third_party/include" "-I$GLUE_DIR")
OBJS=()
cd "$ROOT_DIR"
for src in main.cpp core/*.cpp physics/*.cpp audio/*.cpp render/*.cpp ui/*.cpp; do
    obj="$WORK_DIR/obj/$(echo "${src%.cpp}" | tr '/' '_').o"
    OBJS+=("$obj")
    run_job "$TOOLCHAIN/clang++$EXE" "${CXXFLAGS[@]}" -c "$ROOT_DIR/$src" -o "$obj"
done
finish_jobs

"$TOOLCHAIN/clang++$EXE" "$TARGET" -shared -static-libstdc++ -o "$WORK_DIR/lib/arm64-v8a/libmain.so" \
    "${OBJS[@]}" \
    -Wl,--whole-archive "$RAY_OUT/obj/android_native_app_glue.o" -Wl,--no-whole-archive \
    "$RAY_OUT/lib/libraylib.a" \
    -u ANativeActivity_onCreate \
    -Wl,--build-id=sha1 \
    -Wl,-z,max-page-size=16384 \
    -llog -landroid -lEGL -lGLESv2 -lOpenSLES -latomic -lm -lc
"$TOOLCHAIN/llvm-strip$EXE" --strip-unneeded "$WORK_DIR/lib/arm64-v8a/libmain.so"

echo "[3/5] Dados e ícone..."
rm -rf "$WORK_DIR/res"
cp -r "$ROOT_DIR/android/res" "$WORK_DIR/res"
rm -rf "$WORK_DIR/assets/data"
if [ -n "$EXE" ]; then
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$ROOT_DIR/tools/vinis_customizados.ps1" || echo "AVISO: os vinis customizados não foram preparados"
fi
cp -r "$ROOT_DIR/data" "$WORK_DIR/assets/"
"$BUILD_TOOLS/aapt2$EXE" compile --dir "$WORK_DIR/res" -o "$WORK_DIR/compiled_res/res.zip"
# Android refuses an update with a lower number than the installed one: V1.2.3 is 10203
VERSION="$(sed -n 's/.*kAppVersion = "V\(.*\)";.*/\1/p' "$ROOT_DIR/core/ota_updater.h" | tr -d '\r')"
IFS=. read -r V_MAJOR V_MINOR V_PATCH <<< "$VERSION"
VERSION_CODE=$((V_MAJOR * 10000 + V_MINOR * 100 + ${V_PATCH:-0}))
echo "Versão $VERSION ($VERSION_CODE)"
"$BUILD_TOOLS/aapt2$EXE" link \
    --version-code "$VERSION_CODE" --version-name "$VERSION" \
    -I "$PLATFORM_JAR" \
    --manifest "$ROOT_DIR/android/AndroidManifest.xml" \
    -o "$WORK_DIR/unaligned.apk" \
    "$WORK_DIR/compiled_res/res.zip"
# Added by relative path, which becomes the name inside the apk: aapt2 on Windows names the data files with backslashes
# and Android does not find them. Some hundreds at a time, because Windows limits the length of a command
(cd "$WORK_DIR" && find assets -type f -print0 | xargs -0 -n 250 "$BUILD_TOOLS/aapt$EXE" add -0 json -0 png -0 ttf unaligned.apk >/dev/null)
(cd "$WORK_DIR" && "$BUILD_TOOLS/aapt$EXE" add -0 so unaligned.apk lib/arm64-v8a/libmain.so >/dev/null)
"$BUILD_TOOLS/aapt$EXE" list "$WORK_DIR/unaligned.apk" | grep -c '^assets/data/cars.json' >/dev/null || fail "os dados não entraram no apk"

echo "[4/5] Alinhar..."
"$BUILD_TOOLS/zipalign$EXE" -f -P 16 4 "$WORK_DIR/unaligned.apk" "$WORK_DIR/aligned.apk"

echo "[5/5] Assinar..."
KEYSTORE="$ROOT_DIR/android/debug.keystore"
if [ ! -f "$KEYSTORE" ]; then
    # MSYS would turn "/O=" style text into a path; this one has no slash, but keep it out of the way
    MSYS2_ARG_CONV_EXCL="CN=" "${JAVA_BIN}keytool" -genkeypair \
        -keystore "$KEYSTORE" -storepass android -keypass android -alias androiddebugkey \
        -keyalg RSA -keysize 2048 -validity 10000 \
        -dname "CN=Apex Drag Racing,O=Android,C=PT" >/dev/null 2>&1 || fail "não consegui criar a chave de assinatura"
fi
SIGNER=("${JAVA_BIN}java" -jar "$BUILD_TOOLS/lib/apksigner.jar")
"${SIGNER[@]}" sign --ks "$KEYSTORE" --ks-pass pass:android --key-pass pass:android \
    --out "$ROOT_DIR/drag_racing.apk" "$WORK_DIR/aligned.apk"
"${SIGNER[@]}" verify --verbose "$ROOT_DIR/drag_racing.apk" | head -n 6 || true
ls -lh "$ROOT_DIR/drag_racing.apk"
echo "== PRONTO"
