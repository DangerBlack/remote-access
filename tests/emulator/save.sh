#!/bin/bash
# Prova il salvataggio nella ROM in formato R4, su immagini di SD da 1 GB con altri file dentro.
cd "$(dirname "$0")/../.." || exit 1
d=build/save; rm -rf build/save; mkdir -p $d/src/build
cp -r source arm7 Makefile $d/src/ && cp -p build/arm7.elf $d/src/build/ && touch $d/src/build/arm7.elf
make -C $d/src rom DEFINES="-DSAVE_TEST" > $d/log 2>&1 || { tail $d/log; exit 1; }
docker run --rm -v "$PWD/$d/src":/w skylyrac/blocksds:slim-latest /opt/wonderful/toolchain/gcc-arm-none-eabi/bin/arm-none-eabi-nm /w/build/prototipo.elf > $d/sym
head -c 1024 /dev/zero > $d/remote.sav; head -c 9000000 /dev/urandom > $d/gioco.nds; head -c 65536 /dev/urandom > $d/gioco.sav
one() { # tipo di FAT, "senza" se manca il file di salvataggio
  k=$d/fat$1$2; mkdir -p $k; img=$k/card.img
  cp $d/src/prototipo.nds $k/t.nds; cp $d/sym $k/t.nds.sym
  truncate -s 1000M $img; mkfs.vfat -F $1 $img > /dev/null
  mmd -i $img ::/Games; mcopy -i $img $d/gioco.nds $d/gioco.sav ::/Games/
  [ "$2" ] || mcopy -i $img $d/remote.sav ::/
  mdir -/ -b -i $img ::/ > $k/before
  timeout 80 docker run --rm -u $(id -u):$(id -g) -e HOME=/tmp -v "$PWD/$k":/w -v "$PWD/tests/emulator/save.py":/s.py:ro nds-emu python /s.py /w/t.nds $2 > $k/log 2>&1
  { echo "== FAT$1 $2"; grep -E "^ok |^FALL|rror" $k/log
    mdir -/ -b -i $img ::/ | cmp -s - $k/before && echo "ok      stessi file di prima" || echo "FALLITO file cambiati"
    for f in gioco.nds gioco.sav; do mcopy -n -o -i $img ::/Games/$f $k/x && cmp -s $k/x $d/$f && echo "ok      $f intatto" || echo "FALLITO $f"; done
    fsck.vfat -n $img > $k/fsck 2>&1 && echo "ok      file system senza errori" || { echo "FALLITO fsck"; tail -5 $k/fsck; }
  } > $k/result; cat $k/result
}
one 16 & one 32 & one 16 senza & wait
! grep -q FALLITO $d/*/result
