#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SDK_ROOT="${ANDROID_SDK_ROOT:-/opt/android-sdk}"
BUILD_TOOLS="$SDK_ROOT/build-tools/35.0.0"
PLATFORM_JAR="$SDK_ROOT/platforms/android-35/android.jar"
NDK_VERSION="29.0.14206865"
NDK_ROOT="$SDK_ROOT/ndk/$NDK_VERSION"

if [ ! -d "$NDK_ROOT/toolchains" ]; then
    echo "[1/6] Installing Android NDK $NDK_VERSION..."
    (yes || true) | "$SDK_ROOT/cmdline-tools/latest/bin/sdkmanager" "ndk;$NDK_VERSION" >/dev/null
fi

TOOLCHAIN="$NDK_ROOT/toolchains/llvm/prebuilt/linux-x86_64/bin"
CC="$TOOLCHAIN/aarch64-linux-android26-clang"
CXX="$TOOLCHAIN/aarch64-linux-android26-clang++"
AR="$TOOLCHAIN/llvm-ar"

RAY_SRC="$ROOT_DIR/third_party/raylib/src"
GLUE_DIR="$NDK_ROOT/sources/android/native_app_glue"
RAY_OUT="$ROOT_DIR/third_party/raylib_android"
WORK_DIR="$ROOT_DIR/build-android"

mkdir -p "$RAY_OUT/obj" "$RAY_OUT/lib" "$WORK_DIR/obj" "$WORK_DIR/lib/arm64-v8a" "$WORK_DIR/res/drawable" "$WORK_DIR/compiled_res"

if [ ! -f "$RAY_OUT/lib/libraylib.a" ]; then
    echo "[2/6] Building Raylib 5.5 for Android (arm64-v8a, GLES2)..."
    RAY_CFLAGS="-O2 -fPIC -DPLATFORM_ANDROID -DGRAPHICS_API_OPENGL_ES2 -I$RAY_SRC -I$RAY_SRC/external/glfw/include -I$GLUE_DIR"
    for mod in rcore rshapes rtextures rtext rmodels utils raudio; do
        "$CC" $RAY_CFLAGS -c "$RAY_SRC/${mod}.c" -o "$RAY_OUT/obj/${mod}.o" &
    done
    "$CC" $RAY_CFLAGS -c "$GLUE_DIR/android_native_app_glue.c" -o "$RAY_OUT/obj/android_native_app_glue.o" &
    wait
    "$AR" rcs "$RAY_OUT/lib/libraylib.a" "$RAY_OUT"/obj/*.o
fi

echo "[3/6] Compiling C++17 game sources into libmain.so (arm64-v8a)..."
GAME_SRCS=(
    main.cpp
    core/app.cpp
    core/game_db.cpp
    core/crash_log.cpp
    core/input_manager.cpp
    core/save_manager.cpp
    core/ota_updater.cpp
    core/screenshot_tour.cpp
    physics/vehicle_setup.cpp
    physics/drag_physics.cpp
    physics/dyno_sim.cpp
    audio/engine_synth.cpp
    audio/engine_state.cpp
    audio/engine_voice.cpp
    render/fx_textures.cpp
    render/vinyl_art.cpp
    render/wheel_art.cpp
    render/car_renderer.cpp
    render/car_renderer_hd.cpp
    render/particle_system.cpp
    render/track_renderer.cpp
    ui/hud_renderer.cpp
    ui/ui_screens.cpp
    ui/ui_setup_screens.cpp
    ui/ui_widgets.cpp
    ui/color_picker.cpp
    ui/vinyl_editor.cpp
)

CXXFLAGS="-std=c++17 -O2 -fPIC -fexceptions -DPLATFORM_ANDROID -DGRAPHICS_API_OPENGL_ES2 -I$ROOT_DIR -I$RAY_SRC -I$ROOT_DIR/third_party/include -I$GLUE_DIR"
OBJS=()
for src in "${GAME_SRCS[@]}"; do
    obj="$WORK_DIR/obj/$(echo "$src" | tr '/' '_' | sed 's/\.cpp$/.o/')"
    OBJS+=("$obj")
    "$CXX" $CXXFLAGS -c "$ROOT_DIR/$src" -o "$obj" &
done
wait

"$CXX" -shared -static-libstdc++ -o "$WORK_DIR/lib/arm64-v8a/libmain.so" \
    "${OBJS[@]}" \
    -Wl,--whole-archive "$RAY_OUT/obj/android_native_app_glue.o" -Wl,--no-whole-archive \
    "$RAY_OUT/lib/libraylib.a" \
    -u ANativeActivity_onCreate \
    -Wl,--build-id=sha1 \
    -Wl,-z,max-page-size=16384 \
    -llog -landroid -lEGL -lGLESv2 -lOpenSLES -latomic -lm -lc

"$TOOLCHAIN/llvm-strip" --strip-unneeded "$WORK_DIR/lib/arm64-v8a/libmain.so"

echo "[4/6] Staging Android resources and data/ assets..."
python3 -c '
from PIL import Image
im = Image.open("'"$ROOT_DIR"'/icon.jpg").convert("RGBA").resize((192, 192), Image.Resampling.LANCZOS)
im.save("'"$WORK_DIR"'/res/drawable/icon.png")
'

rm -rf "$WORK_DIR/assets"
mkdir -p "$WORK_DIR/assets/data"
cp -r "$ROOT_DIR/data/"* "$WORK_DIR/assets/data/"

"$BUILD_TOOLS/aapt2" compile --dir "$WORK_DIR/res" -o "$WORK_DIR/compiled_res/res.zip"
"$BUILD_TOOLS/aapt2" link \
    -I "$PLATFORM_JAR" \
    --manifest "$ROOT_DIR/android/AndroidManifest.xml" \
    -A "$WORK_DIR/assets" \
    -0 json -0 png \
    -o "$WORK_DIR/unaligned.apk" \
    "$WORK_DIR/compiled_res/res.zip"

echo "[5/6] Injecting native arm64-v8a library & aligning APK..."
(cd "$WORK_DIR" && python3 -c '
import zipfile
with zipfile.ZipFile("unaligned.apk", "a", compression=zipfile.ZIP_STORED) as zf:
    zf.write("lib/arm64-v8a/libmain.so", "lib/arm64-v8a/libmain.so")
')

"$BUILD_TOOLS/zipalign" -f -P 16 4 "$WORK_DIR/unaligned.apk" "$WORK_DIR/aligned.apk"

KEYSTORE="$ROOT_DIR/android/debug.keystore"
if [ ! -f "$KEYSTORE" ]; then
    keytool -genkeypair -v \
        -keystore "$KEYSTORE" \
        -storepass android \
        -keypass android \
        -alias androiddebugkey \
        -keyalg RSA -keysize 2048 -validity 10000 \
        -dname "CN=Apex Drag Racing,O=Android,C=PT" >/dev/null 2>&1
fi

echo "[6/6] Signing & verifying drag_racing.apk..."
"$BUILD_TOOLS/apksigner" sign \
    --ks "$KEYSTORE" \
    --ks-pass pass:android \
    --key-pass pass:android \
    --out "$ROOT_DIR/drag_racing.apk" \
    "$WORK_DIR/aligned.apk"

"$BUILD_TOOLS/apksigner" verify --verbose "$ROOT_DIR/drag_racing.apk" | head -n 6
ls -lh "$ROOT_DIR/drag_racing.apk"
