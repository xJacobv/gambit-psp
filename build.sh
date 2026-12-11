#!/usr/bin/env bash
set -e

export PSPDEV="$HOME/pspdev"
export PATH="$PSPDEV/bin:$PATH"

mkdir -p build

CFLAGS="-O2 -Wall -Wextra -D_PSP_FW_VERSION=600 -I$PSPDEV/psp/include -I$PSPDEV/psp/sdk/include $($PSPDEV/psp/bin/sdl2-config --cflags)"
LIBS="$($PSPDEV/psp/bin/sdl2-config --libs)"

for src in src/*.c; do
    obj="build/$(basename "${src%.c}.o")"
    echo "Compiling $src -> $obj"
    psp-gcc $CFLAGS -c "$src" -o "$obj"
done

echo "Linking build/gambit.elf"
psp-gcc -L"$PSPDEV/psp/sdk/lib" build/*.o $LIBS -o build/gambit.elf

echo "Fixing imports & stripping"
psp-fixup-imports build/gambit.elf
psp-strip build/gambit.elf -o build/gambit_strip.elf

echo "Creating PARAM.SFO"
mksfo "Gambit PSP" build/PARAM.SFO

echo "Packing EBOOT.PBP"
pack-pbp EBOOT.PBP build/PARAM.SFO NULL NULL NULL NULL NULL build/gambit_strip.elf NULL

echo "Done! Built EBOOT.PBP ($(wc -c < EBOOT.PBP) bytes)"
