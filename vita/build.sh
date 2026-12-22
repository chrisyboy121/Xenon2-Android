set -euo pipefail
arm-vita-eabi-g++ --version
compile(){
 local f="$1" cc=arm-vita-eabi-g++ lang=c++20
 if [[ $f == *.c ]];then cc=arm-vita-eabi-gcc; lang=gnu99;fi
 "$cc" -std="$lang" -O3 -ffp-contract=off -ffunction-sections -fdata-sections -fmax-errors=2 -DX2_VITA -Iruntime -Iobj/gen -Ivendor/musashi -Ivendor/audio -Ivendor/puff '-DMUSASHI_CNF="x2_m68kconf.h"' '-DX2_VERSION="0.3.0"' -c "$f" -o "obj/${f//\//_}.o"
}
export -f compile
(cat sources.txt; echo; echo ../vita/vita.cpp) | xargs -P4 -n1 bash -c 'compile "$1"' _
arm-vita-eabi-g++ -Wl,-q,--gc-sections obj/*.o -o player.elf -lpthread -lSceDisplay_stub -lSceAudio_stub -lSceTouch_stub -lSceCtrl_stub -lScePower_stub -lSceSysmem_stub -lSceLibKernel_stub -latomic
vita-elf-create player.elf player.velf
vita-make-fself -s player.velf eboot.bin
vita-mksfoex -s TITLE_ID=XN2VITA01 'Xenon 2' param.sfo
vita-pack-vpk -s param.sfo -b eboot.bin Player.vpk
