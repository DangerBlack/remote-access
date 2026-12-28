#!/bin/bash
# Prova i settori indicati (o tutti) nella ROM vera. Richiede build/bot già eseguito.
cd "$(dirname "$0")/../.."
SHOTS=${SHOTS:-4}
docker image inspect nds-emu >/dev/null 2>&1 || docker build -q -t nds-emu tests/emulator >/dev/null
one() {
  n=$1; d=build/replay$n; mkdir -p $d/build
  cp -r source arm7 Makefile $d/ && cp -p build/arm7.elf $d/build/ && touch $d/build/arm7.elf
  python3 - "$n" > $d/source/replay_data.h <<'P'
import sys
n = int(sys.argv[1]); rows = open(f'build/run{n:02d}.txt').read().split()
s = 1 if n >= 90 else n - 1 # da 90 in su: prove di carico nel settore 2
print('static const int16_t replay[][4] = {' + ','.join('{%s}' % r for r in rows) + '};')
print(f'enum {{ replay_length = {len(rows)} }};\nstatic const Progress replay_progress = {{ .sector = {s} }};')
P
  make -C $d rom DEFINES="-DREPLAY -DPROFILE" > $d/log 2>&1 || { echo "settore $n: non compila"; grep -i error $d/log; return; }
  docker run --rm -v "$PWD/$d":/w skylyrac/blocksds:slim-latest sh -c '/opt/wonderful/toolchain/gcc-arm-none-eabi/bin/arm-none-eabi-nm /w/build/remote-access.elf > /w/remote-access.nds.sym'
  echo "settore $n: $(timeout 100 docker run --rm -u $(id -u):$(id -g) -v "$PWD/$d":/w -v "$PWD/tests/emulator/replay.py":/r.py:ro nds-emu python /r.py /w/remote-access.nds $(wc -l < build/run$(printf %02d $n).txt) $SHOTS 2>&1 | grep -E 'ROM (V|N)|Error|error' | head -5)"
}
for n in ${@:-$(ls build/run*.txt | sed 's/[^0-9]//g; s/^0*//')}; do one $n & done; wait
