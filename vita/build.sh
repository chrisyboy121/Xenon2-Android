set -euo pipefail
arm-vita-eabi-g++ --version
mkdir -p cache
export base=$(cat runtime/*.h runtime/*/*.h ../vita/build.sh obj/gen/*.h | sha256sum | cut -c1-20)
compile(){
 local f="$1" cc=arm-vita-eabi-g++ lang=c++20
 if [[ $f == *.c ]];then cc=arm-vita-eabi-gcc; lang=gnu99;fi
 local out="obj/${f//\//_}.o"
 local key=cache/$base-$(sha256sum "$f"|cut -c1-32)
 if [[ -s "$key" ]]; then cp "$key" "$out";return;fi
 "$cc" -std="$lang" -O3 -mtune=cortex-a9 -ffp-contract=off -ffunction-sections -fdata-sections -fmax-errors=2 -DX2_VITA -Iruntime -Iobj/gen -Ivendor/musashi -Ivendor/audio -Ivendor/puff '-DMUSASHI_CNF="x2_m68kconf.h"' '-DX2_VERSION="0.3.0"' -c "$f" -o "$out" && cp "$out" "$key"
}
export -f compile
cp ../vita/vita.cpp ./
(cat sources.txt; echo; echo vita.cpp) | xargs -P4 -n1 bash -c 'compile "$1"' _
arm-vita-eabi-g++ -Wl,-q,--gc-sections obj/*.o -o player.elf -lvita2d -lSceGxm_stub -lSceSysmodule_stub -lSceCommonDialog_stub -lSceAppMgr_stub -lScePgf_stub -lScePvf_stub -lpthread -lSceDisplay_stub -lSceAudio_stub -lSceTouch_stub -lSceCtrl_stub -lScePower_stub -lSceSysmem_stub -lSceLibKernel_stub -lstdc++ -lpthread
vita-elf-create player.elf player.velf
vita-make-fself -s player.velf eboot.bin
vita-mksfoex -s APP_VER=00.03 -s TITLE_ID=XN2VITA01 'Xenon 2' param.sfo
vita-pack-vpk -s param.sfo -b eboot.bin Player.vpk
