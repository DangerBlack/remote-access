#!/bin/bash
# Prova il salvataggio nella ROM in formato R4, su immagini di SD da 1 GB con altri file dentro.
cd "$(dirname "$0")/../.." || exit 1
d=build/save; rm -rf build/save; mkdir -p $d/src/build
cp -r source arm7 Makefile $d/src/ && cp -p build/arm7.elf $d/src/build/ && touch $d/src/build/arm7.elf
make -C $d/src rom DEFINES="-DSAVE_TEST" > $d/log 2>&1 || { tail $d/log; exit 1; }
docker run --rm -v "$PWD/$d/src":/w skylyrac/blocksds:slim-latest /opt/wonderful/toolchain/gcc-arm-none-eabi/bin/arm-none-eabi-nm /w/build/remote-access.elf > $d/sym
head -c 1024 /dev/zero > $d/remote.sav; head -c 9000000 /dev/urandom > $d/gioco.nds; head -c 65536 /dev/urandom > $d/gioco.sav
one() { # tipo di FAT e caso: vuoto (file già presente), nuovo (lo crea il gioco), corto (file rovinato), senza (nessuna scheda)
  k=$d/$2$1; mkdir -p $k; img=$k/card.img; arg=
  cp $d/src/remote-access.nds $k/t.nds; cp $d/sym $k/t.nds.sym
  truncate -s 1000M $img; mkfs.vfat -F $1 $img > /dev/null
  mmd -i $img ::/Games; mcopy -i $img $d/gioco.nds $d/gioco.sav ::/Games/
  list() { mdir -/ -b -i $img ::/ | grep -v remote.sav; }
  list > $k/before
  [ $2 = vuoto ] && mcopy -i $img $d/remote.sav ::/
  [ $2 = corto ] && { head -c 100 /dev/urandom > $k/corto; mcopy -i $img $k/corto ::/remote.sav; }
  [ $2 = senza ] && { mv $img $k/spenta.img; arg=senza; }
  timeout 80 docker run --rm -u $(id -u):$(id -g) -e HOME=/tmp -v "$PWD/$k":/w -v "$PWD/tests/emulator/save.py":/s.py:ro nds-emu python /s.py /w/t.nds $arg > $k/log 2>&1
  { echo "== FAT$1 $2"; grep -E "^ok |^FALL|rror" $k/log
    if [ $2 != senza ]; then
      list | cmp -s - $k/before && echo "ok      altri file invariati" || echo "FALLITO file cambiati"
      mcopy -n -o -i $img ::/remote.sav $k/r && [ $(stat -c %s $k/r) = 1024 ] && echo "ok      remote.sav da 1024 byte" || echo "FALLITO remote.sav"
      for f in gioco.nds gioco.sav; do mcopy -n -o -i $img ::/Games/$f $k/x && cmp -s $k/x $d/$f && echo "ok      $f intatto" || echo "FALLITO $f"; done
      fsck.vfat -n $img > $k/fsck 2>&1 && echo "ok      file system senza errori" || { echo "FALLITO fsck"; tail -5 $k/fsck; }
    fi
  } > $k/result; cat $k/result
}
one 16 vuoto & one 16 nuovo & one 32 nuovo & one 16 corto & one 16 senza & wait
! grep -q FALLITO $d/*/result
