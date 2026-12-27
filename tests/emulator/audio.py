# Registra l'audio della ROM vera: menu, settore 1, pausa, musica spenta. Uso: audio.py ROM
import ctypes, os, re, sys
os.environ['SDL_VIDEODRIVER'] = 'dummy'; os.environ['SDL_AUDIODRIVER'] = 'dummy'
import desmume
from desmume.emulator import DeSmuME
from desmume.controls import Keys, keymask
rom = sys.argv[1]
so = os.path.join(os.path.dirname(desmume.__file__), 'libdesmume.so')
names = sorted(set(x.decode() for x in re.findall(rb'_Z\d+WAV_[A-Za-z_0-9]+', open(so, 'rb').read())))
begin = next(x for x in names if 'WAV_Begin' in x); end = next(x for x in names if 'WAV_End' in x)
lib = ctypes.CDLL(so); e = DeSmuME(); e.open(rom); e.input.keypad_update(0)
def run(n):
    for _ in range(n): e.cycle(False)
def tap(c, i): e.input.touch_set_pos(128, 96 - c * 18 + i * 36 + 18); run(6); e.input.touch_release(); run(12)
def record(name, frames):
    ok = getattr(lib, begin)(ctypes.c_char_p(os.path.join(os.path.dirname(rom), name + '.wav').encode()), 0); run(frames); getattr(lib, end)(); return ok
run(150); tap(1, 0); record('menu', 600)
tap(2, 0); tap(1, 0); record('settore1', 1500)
e.input.keypad_add_key(keymask(Keys.KEY_START)); run(4); e.input.keypad_rm_key(keymask(Keys.KEY_START)); run(10); record('pausa', 300)
tap(4, 2); tap(4, 0); run(10); record('spenta', 200)
print('registrato', begin)
