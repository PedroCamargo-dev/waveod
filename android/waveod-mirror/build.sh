#!/usr/bin/env bash
# Builds WaveOD Mirror with the Android command line tools. Works on Linux and macOS.
# Override JAVA_HOME, ANDROID_HOME/ANDROID_SDK_ROOT, ANDROID_BUILD_TOOLS or ANDROID_PLATFORM if needed.
set -euo pipefail

DIR="$(cd "$(dirname "$0")" && pwd)"
OUT_APK="$(dirname "$DIR")/WaveOD_Mirror.apk"

if [ -z "${JAVA_HOME:-}" ]; then
    if command -v javac >/dev/null 2>&1; then
        JAVA_HOME="$(cd "$(dirname "$(command -v javac)")/.." && pwd)"
    elif [ -x /usr/libexec/java_home ]; then
        JAVA_HOME="$(/usr/libexec/java_home)"
    else
        echo "JAVA_HOME is not set and javac was not found (JDK 17 or later)" >&2
        exit 1
    fi
fi

SDK="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"
if [ -z "$SDK" ]; then
    for candidate in "$HOME/.local/android-sdk" "$HOME/Library/Android/sdk" "$HOME/Android/Sdk"; do
        if [ -d "$candidate" ]; then SDK="$candidate"; break; fi
    done
fi
if [ -z "$SDK" ] || [ ! -d "$SDK" ]; then
    echo "Android SDK not found; set ANDROID_HOME" >&2
    exit 1
fi

BT="${ANDROID_BUILD_TOOLS:-$(ls -d "$SDK"/build-tools/* 2>/dev/null | sort | tail -1)}"
PLATFORM="${ANDROID_PLATFORM:-$(ls -d "$SDK"/platforms/android-* 2>/dev/null | sort | tail -1)}"
PLATFORM_JAR="$PLATFORM/android.jar"
MIN_SDK=23
TARGET_SDK=34

for tool in aapt2 d8 apksigner zipalign; do
    if [ ! -x "$BT/$tool" ]; then
        echo "$BT/$tool not found (build-tools)" >&2
        exit 1
    fi
done
if [ ! -f "$PLATFORM_JAR" ]; then
    echo "$PLATFORM_JAR not found (platforms)" >&2
    exit 1
fi

BUILD="$DIR/build"
rm -rf "$BUILD"
mkdir -p "$BUILD/res_flat" "$BUILD/gen" "$BUILD/obj" "$BUILD/dex"

# 1. Compile resources with aapt2
"$BT/aapt2" compile --dir "$DIR/res" -o "$BUILD/res.zip"
"$BT/aapt2" link \
    -o "$BUILD/app.unaligned.apk" \
    -I "$PLATFORM_JAR" \
    --manifest "$DIR/AndroidManifest.xml" \
    --java "$BUILD/gen" \
    --min-sdk-version "$MIN_SDK" \
    --target-sdk-version "$TARGET_SDK" \
    "$BUILD/res.zip"

# 2. Compile Java sources (relative paths to avoid space splitting)
cd "$DIR"
JAVA_FILES=()
while IFS= read -r -d '' f; do JAVA_FILES+=("$f"); done < <(find src "$BUILD/gen" -name '*.java' -print0)
"$JAVA_HOME/bin/javac" \
    --release 11 \
    -classpath "$PLATFORM_JAR" \
    -d "$BUILD/obj" \
    "${JAVA_FILES[@]}"

# 3. Convert bytecode to Dalvik DEX with d8
CLASS_FILES=()
while IFS= read -r -d '' f; do CLASS_FILES+=("$f"); done < <(find "$BUILD/obj" -name '*.class' -print0)
"$BT/d8" \
    --min-api "$MIN_SDK" \
    --lib "$PLATFORM_JAR" \
    --output "$BUILD/dex" \
    "${CLASS_FILES[@]}"

# 4. Pack classes.dex into APK
(cd "$BUILD/dex" && "$JAVA_HOME/bin/jar" uf "$BUILD/app.unaligned.apk" classes.dex)

# 5. Zipalign
"$BT/zipalign" -f -p 4 "$BUILD/app.unaligned.apk" "$BUILD/app.aligned.apk"

# 6. Create the release keystore if it is missing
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
