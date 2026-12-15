#!/bin/bash
# Relink kit for a release (codec2 is LGPL-2.1: the licence file offers the object files for 3 years).
# Usage (Git Bash):  bash tools/baglama_kiti.sh <kit folder> [published firmware folder]
# For every model and menu language it keeps the object files (debug info stripped: it is not in the
# firmware), objects.list and the firmware they link to, then relinks each set from the kit alone and
# checks that the result is byte for byte that firmware. The set already in the build folders (the
# last language the release script built) is kept first, untouched, and compared with the published
# file. The kit is private: give it only to someone who asks under the written offer.
set -u
KIT="${1:?kit folder}"; PUB="${2:-}"
P=/c/ST/STM32CubeIDE_2.2.0/STM32CubeIDE/plugins
export PATH="$(dirname $P/*/tools/bin/arm-none-eabi-gcc.exe):$(dirname $P/*/tools/bin/make.exe):$PATH"
cd "$(dirname "$0")/.."
H=application/include/user_interface/languageBuild.h
L=application/include/user_interface/uiLocalisation.h
mkdir -p "$KIT"
fail=0
LANGS="0:EN 1:TR 2:ES 3:RU 4:DE 5:FR 6:PT"

save() {   # $1 build folder, $2 model, $3 language code
  local d=$1 dest="$KIT/$2_$3"
  rm -rf "$dest"; mkdir -p "$dest/obj"
  (cd $d && find . -name '*.o') | while read -r o; do
    mkdir -p "$dest/obj/$(dirname "$o")"
    arm-none-eabi-strip --strip-debug -o "$dest/obj/$o" "$d/$o"
  done
  cp $d/objects.list "$dest/obj/"
  cp $d/OpenMDUV380.bin "$dest/OpenMDUV380.bin"
}

relink() { # $1 set folder: link from the kit alone and compare
  local s=$1
  (cd "$s/obj" && arm-none-eabi-gcc -o relink.elf @objects.list -mcpu=cortex-m4 -T../../STM32F405VGTX_FLASH.ld \
      --specs=nosys.specs -Wl,--gc-sections -static --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb \
      -Wl,--start-group -lc -lm -Wl,--end-group \
   && arm-none-eabi-objcopy -O binary relink.elf relink.bin \
   && ../../codec_cleaner.exe -i relink.bin -o relink_clean.bin >/dev/null) || return 1
  cmp -s "$s/obj/relink_clean.bin" "$s/OpenMDUV380.bin"; local rc=$?
  rm -f "$s/obj/relink.elf" "$s/obj/relink.bin" "$s/obj/relink_clean.bin"
  return $rc
}

# not the codec_cleaner shell script: on Windows copying it would overwrite codec_cleaner.exe
cp STM32F405VGTX_FLASH.ld tools/codec_cleaner.exe tools/codec_cleaner.Linux "$KIT/"

# 1) what is in the build folders now: the last language of the release build
last=${LANGS##*:}
for d in MDUV380_10W_PLUS_FW MDUV380_FW; do
  model=$([ $d = MDUV380_FW ] && echo 5W || echo PLUS_10W)
  save $d $model $last
  if [ -n "$PUB" ]; then
    f="$PUB/$(ls "$PUB" | grep "_${model}_${last}.bin$")"
    cmp -s "$d/OpenMDUV380.bin" "$f" && echo "$model $last: build folder = published file" || { echo "$model $last: NOT the published file"; fail=1; }
  fi
done

# 2) the other languages, built again from the same commit
for pair in $LANGS; do
  n=${pair%%:*}; code=${pair##*:}
  [ "$code" = "$last" ] && continue
  printf '// Written by tools/baglama_kiti.sh: the menu language of this build.\n#define LANGUAGE_BUILD_ONLY %s\n' "$n" > "$H"
  touch "$L"
  for d in MDUV380_10W_PLUS_FW MDUV380_FW; do
    model=$([ $d = MDUV380_FW ] && echo 5W || echo PLUS_10W)
    if ! (cd $d && make -j8 all > "$KIT/build_${model}_${code}.log" 2>&1); then
      echo "$model $code: build failed (log in kit)"; fail=1; continue
    fi
    rm -f "$KIT/build_${model}_${code}.log"
    save $d $model $code
  done
done
rm -f "$H"; touch "$L"

# 3) every set must relink to its own firmware from the kit alone
for s in "$KIT"/*_*/; do
  s=${s%/}
  relink "$s" && echo "$(basename "$s"): relinks to the same firmware" || { echo "$(basename "$s"): RELINK DIFFERS"; fail=1; }
done
{ echo "commit $(git rev-parse HEAD)"; git diff --quiet HEAD -- . && echo "tree clean" || echo "tree DIRTY"; echo "made $(date '+%Y-%m-%d %H:%M')"; } > "$KIT/KIT_INFO.txt"
exit $fail
