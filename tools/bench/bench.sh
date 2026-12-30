#!/bin/bash
# bench.sh 600,2915 : the CPU's part of these pictures, simulated on an AP68080 in RTL, clocks for each beside what the PC says they should give. Half a minute to some minutes a picture.
# Needs build/sim.path, the simulator's path (Masagin's tools/bench/bench.mk makes one). ACK: clocks before the first beat of the memory (28, as on the board).
# AGA=1: the pictures for AGA, only warm, without the way to chip RAM: aga.c.
# WARM=1: only warm. TEXTURE=3: instead how long it takes to make the texture of outline 3. PROFILE=1: where the clocks go, instead, warm; FUNCS: functions to show line by line.
set -e -o pipefail
cd "$(dirname "$0")/../.."
T=$(ls -d ~/.vscode/extensions/bartmanabyss.amiga-debug-*/bin/linux/opt/bin | tail -1)/m68k-amiga-elf-
sim=$(cat build/sim.path) b=build/bench dat=build/film.dat
mkdir -p $b; export TMPDIR=$PWD/$b; d=$(mktemp -d); trap 'rm -r "$d"' EXIT
size="-DDATSIZE=$(stat -c %s $dat) -DONLY_WARM=$([ "$PROFILE$WARM" ] && echo 1 || echo 0) ${TEXTURE:+-DTEXTURE=$TEXTURE}"
main="tools/bench/main.c src/shapes.c src/lines.c" model=tools/honig/model.c data=$dat
[ -z "$AGA" ] || { main="tools/bench/aga.c src/shapes_half.c src/lines_half.c" model= data="$dat build/aga.dat" size="$size -DDATSIZE2=$(stat -c %s build/aga.dat)"; }
gcc -O2 -DHOST -fno-math-errno "-DTIMES=$1" $size -Wno-parentheses $main $model -lm -o "$d/host"
"$d/host" $data > "$d/names"
[ -n "$AGA" ] || { echo "static const float known[][7] = {"; "$d/host" known $dat; echo "};"; } > "$d/known.h"
# as the Makefile does it for the program
${T}gcc $(make -s flags) -g -flto -flto-partition=one -fwhole-program "-DTIMES=$1" $size -I"$d" -w -Wl,--defsym=OFF=0,-T,tools/bench/ld.x $main src/mem.c -o "$d/elf" 2>&1 | { grep -v RWX || true; }
python3 tools/bench/elf2bin.py "$d/elf" "$d/bin"
python3 -I - "$d/bin" $data > "$d/hex" <<'P'
import sys
for f, at in zip(sys.argv[1:], (0, 0x200000, 0xb00000)):
    b = open(f, 'rb').read(); print('@%x' % (at // 2)); print(*(b[i:i + 2].hex() for i in range(0, len(b), 2)), sep='\n')
P
run="nice -n 19 stdbuf -oL $sim +prog=$d/hex +timeout=${CLOCKS:-300000000} +slowack=${ACK:-28}"
if [ -n "$PROFILE" ]; then $run +commits | python3 tools/bench/prof.py "$d/elf" "$T" $FUNCS; exit; fi
$run > "$d/log" || true
python3 tools/bench/join.py "$d/names" "$d/log"
