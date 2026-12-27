# Percorre avvio, menu, storia, gioco, pausa e mappa nella ROM vera, col pennino.
import os, sys
os.environ['SDL_VIDEODRIVER'] = 'dummy'; os.environ['SDL_AUDIODRIVER'] = 'dummy'
from desmume.emulator import DeSmuME
from desmume.controls import Keys, keymask
from PIL import Image
rom = sys.argv[1]
sym = dict(l.split()[::2][::-1] for l in open(rom + '.sym') if len(l.split()) == 3)
e = DeSmuME(); e.open(rom); e.volume_set(0); e.input.keypad_update(0) # all'inizio l'emulatore li dà tutti premuti
state = lambda: e.memory.unsigned.read_byte(int(sym['app'], 16))
shots = []
def run(n):
    for _ in range(n): e.cycle(False)
def shot(): shots.append(e.screenshot().convert('RGB'))
def tap(count, i):
    e.input.touch_set_pos(128, 96 - count * 18 + i * 36 + 18); run(6); e.input.touch_release(); run(12)
def key(k): e.input.keypad_add_key(keymask(k)); run(4); e.input.keypad_rm_key(keymask(k)); run(12)
def expect(s, what): print('ok     ' if state() == s else f'FALLITO (stato {state()})', what)
run(150); shot(); expect(0, 'titolo')
tap(1, 0); shot(); expect(1, 'menu del primo avvio')
tap(2, 1); shot(); expect(9, 'opzioni'); tap(4, 2); shot(); expect(2, 'comandi'); tap(1, 0); tap(4, 3); expect(1, 'di nuovo nel menu')
tap(2, 0); shot(); expect(4, 'storia')
tap(1, 0); run(30); shot(); expect(10, 'gioco')
key(Keys.KEY_START); shot(); expect(5, 'pausa')
tap(4, 1); expect(10, 'dal checkpoint')
e.reset(); e.input.keypad_update(0); e.input.keypad_add_key(keymask(Keys.KEY_L) | keymask(Keys.KEY_R)); run(150); e.input.keypad_rm_key(keymask(Keys.KEY_L) | keymask(Keys.KEY_R)); run(5)
tap(1, 0); tap(4, 2); shot(); expect(3, 'L+R: elenco completo per le prove')
tap(4, 0); tap(4, 2); run(20); shot(); expect(10, 'settore scelto dall\'elenco')
sheet = Image.new('RGB', (264 * 5 - 8, 392 * 2 - 8), (32, 32, 40))
for i, im in enumerate(shots): sheet.paste(im, (i % 5 * 264, i // 5 * 392))
sheet.resize((sheet.width * 3 // 2, sheet.height * 3 // 2), 0).save(rom + '.png')
