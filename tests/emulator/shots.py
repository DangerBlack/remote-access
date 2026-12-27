# Fotografa la ROM: shots.py ROM settore spostamento_px materiale (premute di R). Usa L+R all'avvio.
import os, sys
os.environ['SDL_VIDEODRIVER'] = 'dummy'; os.environ['SDL_AUDIODRIVER'] = 'dummy'
from desmume.emulator import DeSmuME
from desmume.controls import Keys, keymask
rom, sector, walk, presses = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
e = DeSmuME(); e.open(rom); e.volume_set(0); e.input.keypad_update(0)
def run(n):
    for _ in range(n): e.cycle(False)
def key(k, n=4): e.input.keypad_add_key(keymask(k)); run(n); e.input.keypad_rm_key(keymask(k)); run(6)
def tap(c, i): e.input.touch_set_pos(128, 96 - c * 18 + i * 36 + 18); run(6); e.input.touch_release(); run(12)
e.input.keypad_add_key(keymask(Keys.KEY_L) | keymask(Keys.KEY_R)); run(150); e.input.keypad_rm_key(keymask(Keys.KEY_L) | keymask(Keys.KEY_R)); run(5)
tap(1, 0)
if len(sys.argv) > 5: tap(4, 3); tap(4, 1); tap(4, 3) # altra lingua
tap(4, 2)
for _ in range(30 - sector): key(Keys.KEY_UP)
key(Keys.KEY_A); run(10)
if (sector - 1) in (0, 7, 14, 22, 29): key(Keys.KEY_A)
run(20)
for _ in range(presses): key(Keys.KEY_R)
if walk: key(Keys.KEY_RIGHT, walk)
im = e.screenshot().convert('RGB'); im.resize((512, 768), 0).save(os.path.dirname(rom) + f'/s{sector}_{presses}.png')
