#!/bin/bash
# All Mode release: one firmware per model (10W, 5W) and per menu language (TR EN ES RU DE FR PT).
# Usage (Git Bash):  bash tools/derle_tum_diller.sh <version> <output folder>
# Writes application/include/user_interface/languageBuild.h for each language, touches
# uiLocalisation.h so every file that depends on the language is rebuilt, and removes
# languageBuild.h at the end (a plain build is Turkish again).
set -u
VER="${1:?version, e.g. v2.0}"; OUT="${2:?output folder}"
P=/c/ST/STM32CubeIDE_2.2.0/STM32CubeIDE/plugins
export PATH="$(dirname $P/*/tools/bin/arm-none-eabi-gcc.exe):$(dirname $P/*/tools/bin/make.exe):$PATH"
cd "$(dirname "$0")/.."
H=application/include/user_interface/languageBuild.h
L=application/include/user_interface/uiLocalisation.h
mkdir -p "$OUT"
fail=0
# Which source these files come from: the commit, and whether files were changed since (dirty).
{ echo "version $VER"; echo "commit $(git rev-parse HEAD)"; git diff --quiet HEAD -- . && echo "tree clean" || echo "tree DIRTY (uncommitted changes)"; echo "built $(date '+%Y-%m-%d %H:%M')"; } > "$OUT/BUILD_INFO.txt"
for pair in ${ONLY_LANGS:-0:EN 1:TR 2:ES 3:RU 4:DE 5:FR 6:PT}; do
  n=${pair%%:*}; code=${pair##*:}
  printf '// Written by tools/derle_tum_diller.sh: the menu language of this build.\n#define LANGUAGE_BUILD_ONLY %s\n' "$n" > "$H"
  touch "$L"
  for d in MDUV380_10W_PLUS_FW MDUV380_FW; do
    model=$([ $d = MDUV380_FW ] && echo 5W || echo PLUS_10W)
    (cd $d && make -j8 all > "$OUT/build_${model}_${code}.log" 2>&1); rc=$?
    et=$(arm-none-eabi-objdump -h $d/MDUV380_firmware.elf 2>/dev/null | awk '$2==".fini_array"{print $4}') # where the flash before the codec ends (limit 0807537c)
    # the compiler command lines say -Wno-stringop-overflow: look only at the other lines
    if [ $rc -ne 0 ] || grep -v '^arm-none-eabi-gcc' "$OUT/build_${model}_${code}.log" | grep -q -E "error:|\*\*\*|will not fit"; then
      echo "$model $code: HATA (log: build_${model}_${code}.log)"; fail=1
    else
      if ! cp $d/OpenMDUV380.bin "$OUT/OpenMDUV380_TA8BMO_${VER}_MD-UV390_${model}_${code}.bin"; then
        echo "$model $code: HATA (kopyalanamadi)"; fail=1; continue
      fi
      mkdir -p "$OUT/elf" && cp $d/MDUV380_firmware.elf "$OUT/elf/${model}_${code}.elf" # for the simulator, not for the release
      echo "$model $code: tamam, kodun alt sonu 0x$et (sınır 0x0807537c), $(stat -c %s $d/OpenMDUV380.bin) bayt"
      rm -f "$OUT/build_${model}_${code}.log"
    fi
  done
done
rm -f "$H"; touch "$L"
(cd "$OUT" && sha256sum *.bin > SHA256SUMS_firmware.txt)
exit $fail
