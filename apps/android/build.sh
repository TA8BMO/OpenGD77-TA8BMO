#!/bin/bash
# Copyright (C) 2026 TA8BMO
# Original author: TA8BMO - https://github.com/TA8BMO/OpenGD77-TA8BMO
# SPDX-License-Identifier: GPL-3.0-or-later
# Additional terms under GPLv3 section 7 apply: see NOTICE. Do not remove this notice.
# Builds TA8BMO-Link.apk without Gradle: aapt2 -> javac -> d8 -> zipalign -> apksigner.
#
#   ANDROID_SDK  Android SDK with platforms;android-34 and build-tools;34.0.0
#   JAVA_HOME    JDK 17
#   KEYSTORE     signing key (made on first run; keep it - updates must be signed with the same key)
#
# Usage: ./build.sh [output.apk]
set -euo pipefail
cd "$(dirname "$0")"

: "${ANDROID_SDK:?set it to the Android SDK}"
: "${JAVA_HOME:?set it to a JDK 17}"
KEYSTORE="${KEYSTORE:-$PWD/build/own-key.jks}"
OUT="${1:-build/TA8BMO-Link.apk}"

BT="$ANDROID_SDK/build-tools/34.0.0"
JAR="$ANDROID_SDK/platforms/android-34/android.jar"
EXE=""; [ -f "$BT/aapt2.exe" ] && EXE=".exe"
BAT=""; [ -f "$BT/d8.bat" ] && BAT=".bat"
PATH="$JAVA_HOME/bin:$PATH"
export JAVA_HOME PATH

mkdir -p assets build && cp ../kaynak/web/telefon.html assets/index.html && cp ../kaynak/web/ses.js assets/ses.js # the same page as in the browser
rm -rf build/tmp && mkdir -p build/tmp/res build/tmp/gen build/tmp/classes build/tmp/dex

"$BT/aapt2$EXE" compile --dir res -o build/tmp/res/res.zip
"$BT/aapt2$EXE" link -I "$JAR" --manifest AndroidManifest.xml -A assets -o build/tmp/base.apk \
    --java build/tmp/gen build/tmp/res/res.zip

javac -source 8 -target 8 -Xlint:-options -encoding UTF-8 -classpath "$JAR" -d build/tmp/classes \
    $(find src build/tmp/gen -name '*.java')

"$BT/d8$BAT" --release --min-api 24 --lib "$JAR" --output build/tmp/dex $(find build/tmp/classes -name '*.class')

cp build/tmp/base.apk build/tmp/unaligned.apk
(cd build/tmp/dex && jar -uf ../unaligned.apk classes.dex)
"$BT/zipalign$EXE" -f -p 4 build/tmp/unaligned.apk build/tmp/aligned.apk

if [ ! -f "$KEYSTORE" ]; then
    # A random password kept beside the key (outside the repository).
    head -c 24 /dev/urandom | base64 | tr -dc 'A-Za-z0-9' > "$KEYSTORE.pass"
    keytool -genkeypair -keystore "$KEYSTORE" -storepass "$(cat "$KEYSTORE.pass")" -alias link \
        -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=TA8BMO Link" > /dev/null
fi
mkdir -p "$(dirname "$OUT")"
KS="$KEYSTORE"; command -v cygpath > /dev/null && KS="$(cygpath -w "$KEYSTORE")"  # Git Bash: apksigner wants C:\ paths
"$BT/apksigner$BAT" sign --ks "$KS" --ks-pass "file:$KS.pass" --ks-key-alias link \
    --out "$OUT" build/tmp/aligned.apk
"$BT/apksigner$BAT" verify "$OUT"
echo "APK: $OUT"
