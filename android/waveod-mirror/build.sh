#!/usr/bin/env bash
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"
OUT_APK="$(dirname "$DIR")/WaveOD_Mirror.apk"

export JAVA_HOME="/opt/homebrew/opt/openjdk@17/libexec/openjdk.jdk/Contents/Home"
SDK="/opt/homebrew/share/android-commandlinetools"
BT="$SDK/build-tools/34.0.0"
PLATFORM="$SDK/platforms/android-34/android.jar"

BUILD="$DIR/build"
rm -rf "$BUILD"
mkdir -p "$BUILD/res_flat" "$BUILD/gen" "$BUILD/obj" "$BUILD/dex"

# 1. Compile resources with aapt2
"$BT/aapt2" compile --dir "$DIR/res" -o "$BUILD/res.zip"
"$BT/aapt2" link \
  -o "$BUILD/app.unaligned.apk" \
  -I "$PLATFORM" \
  --manifest "$DIR/AndroidManifest.xml" \
  --java "$BUILD/gen" \
  --min-sdk-version 23 \
  --target-sdk-version 34 \
  "$BUILD/res.zip"

# 2. Compile Java sources (relative paths to avoid space splitting)
cd "$DIR"
JAVA_FILES=()
while IFS= read -r -d '' f; do JAVA_FILES+=("$f"); done < <(find src build/gen -name '*.java' -print0)
"$JAVA_HOME/bin/javac" \
  --release 11 \
  -classpath "$PLATFORM" \
  -d "$BUILD/obj" \
  "${JAVA_FILES[@]}"

# 3. Convert bytecode to Dalvik DEX with d8
CLASS_FILES=()
while IFS= read -r -d '' f; do CLASS_FILES+=("$f"); done < <(find build/obj -name '*.class' -print0)
"$BT/d8" \
  --min-api 23 \
  --lib "$PLATFORM" \
  --output "$BUILD/dex" \
  "${CLASS_FILES[@]}"

# 4. Pack classes.dex into APK
(cd "$BUILD/dex" && "$JAVA_HOME/bin/jar" uf "$BUILD/app.unaligned.apk" classes.dex)

# 5. Zipalign
"$BT/zipalign" -f -p 4 "$BUILD/app.unaligned.apk" "$BUILD/app.aligned.apk"

# 6. Create persistent release/debug signing keystore if missing
KEYSTORE="$DIR/waveod_mirror.keystore"
if [ ! -f "$KEYSTORE" ]; then
  "$JAVA_HOME/bin/keytool" -genkeypair -v \
    -keystore "$KEYSTORE" \
    -alias waveod \
    -keyalg RSA -keysize 2048 -validity 10000 \
    -storepass waveodmirror -keypass waveodmirror \
    -dname "CN=WaveOD Mirror, O=WaveOD MOD, C=BR"
fi

# 7. Sign APK (v1 + v2 + v3 signatures for Android 6..15 compatibility)
"$BT/apksigner" sign \
  --ks "$KEYSTORE" \
  --ks-key-alias waveod \
  --ks-pass pass:waveodmirror \
  --key-pass pass:waveodmirror \
  --out "$OUT_APK" \
  "$BUILD/app.aligned.apk"

"$BT/apksigner" verify --verbose "$OUT_APK"
ls -lh "$OUT_APK"
