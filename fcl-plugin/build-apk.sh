#!/usr/bin/env bash
set -eux
ROOT="$(cd "$(dirname "$0")" && pwd)"
STAGE_LIB="${1:?usage: build-apk.sh <mesa-stage-lib-dir> <out-dir> [glxshim.so]}"
OUT_DIR="${2:?usage: build-apk.sh <mesa-stage-lib-dir> <out-dir> [glxshim.so]}"
GLXSHIM="${3:-}"
NDK="${ANDROID_NDK:-/opt/android-ndk-r27c}"
TC="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin"
WORK="$(mktemp -d)"
OUT_APK="$OUT_DIR/fcl-mesa-freedreno-plugin.apk"

# Locate Android SDK; fall back to a user-local command-line-tools install.
SDK="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"
if [ -z "$SDK" ] || [ ! -d "$SDK" ]; then
  SDK="/usr/local/lib/android/sdk"
  [ -d "$SDK" ] || SDK="$HOME/android-sdk"
fi

pick_sdk_tools() {
  BT="$(ls -d "$SDK"/build-tools/* 2>/dev/null | sort -V | tail -1 || true)"
  JAR="$(ls "$SDK"/platforms/android-*/android.jar 2>/dev/null | sort -V | tail -1 || true)"
}

pick_sdk_tools
if [ -z "$BT" ] || [ ! -x "$BT/aapt2" ] || [ ! -x "$BT/apksigner" ] || [ -z "$JAR" ]; then
  echo "Android SDK build-tools/platform missing under $SDK, installing command-line tools..."
  curl -fsSL --retry 5 --retry-all-errors "https://dl.google.com/android/repository/commandlinetools-linux-11076708_latest.zip" -o "$WORK/cmdtools.zip"
  unzip -q "$WORK/cmdtools.zip" -d "$WORK/cmdtools"
  mkdir -p "$SDK/cmdline-tools"
  rm -rf "$SDK/cmdline-tools/latest"
  mv "$WORK/cmdtools/cmdline-tools" "$SDK/cmdline-tools/latest"
  SDKM="$SDK/cmdline-tools/latest/bin/sdkmanager"
  yes | "$SDKM" --sdk_root="$SDK" --licenses >/dev/null || true
  "$SDKM" --sdk_root="$SDK" "build-tools;34.0.0" "platforms;android-34"
  pick_sdk_tools
fi

echo "Using build-tools: $BT"
echo "Using android.jar: $JAR"
command -v keytool || { sudo apt-get update; sudo apt-get install -y --no-install-recommends openjdk-17-jre-headless; }

mkdir -p "$WORK/res" "$WORK/pkg/lib/arm64-v8a" "$OUT_DIR"
"$BT/aapt2" compile --dir "$ROOT/res" -o "$WORK/res.zip"
"$BT/aapt2" link \
  -o "$WORK/unsigned.apk" \
  -I "$JAR" \
  --manifest "$ROOT/AndroidManifest.xml" \
  -R "$WORK/res.zip" \
  --auto-add-overlay

for lib in libEGL.so libGLESv2.so libgallium_dri.so; do
  cp "$STAGE_LIB/$lib" "$WORK/pkg/lib/arm64-v8a/$lib"
done
# API 29+ bionic export needed by some libraries in the FCL launch path on Android 8.1
"$TC/aarch64-linux-android27-clang" -shared -fPIC -O2 -Wl,-soname,libkgslcompat.so \
  -o "$WORK/pkg/lib/arm64-v8a/libkgslcompat.so" "$ROOT/android_compat.c"
if [ -n "$GLXSHIM" ]; then
  cp "$GLXSHIM" "$WORK/pkg/lib/arm64-v8a/libglxshim.so"
else
  cp "$ROOT/libglxshim.so" "$WORK/pkg/lib/arm64-v8a/libglxshim.so"
fi

for lib in "$WORK"/pkg/lib/arm64-v8a/*.so; do
  "$TC/llvm-strip" --strip-unneeded "$lib"
done

(cd "$WORK/pkg" && zip -0 -q "$WORK/unsigned.apk" lib/arm64-v8a/*.so)
"$BT/zipalign" -f -p 4 "$WORK/unsigned.apk" "$WORK/aligned.apk"

keytool -genkeypair -keystore "$WORK/debug.jks" -storepass android -keypass android \
  -alias androiddebugkey -keyalg RSA -keysize 2048 -validity 10000 \
  -dname "CN=Android Debug,O=Android,C=US" >/dev/null 2>&1

"$BT/apksigner" sign --ks "$WORK/debug.jks" --ks-pass pass:android --key-pass pass:android \
  --out "$OUT_APK" "$WORK/aligned.apk"

"$BT/apksigner" verify --verbose --print-certs "$OUT_APK"
echo "=== APK contents ==="
unzip -l "$OUT_APK"
echo "=== manifest xmltree (plugin metadata) ==="
"$BT/aapt2" dump xmltree "$OUT_APK" --file AndroidManifest.xml | sed -n '1,120p'
echo "=== resource strings (config JSON) ==="
"$BT/aapt2" dump resources "$OUT_APK" | sed -n '1,160p'
ls -lh "$OUT_APK"
