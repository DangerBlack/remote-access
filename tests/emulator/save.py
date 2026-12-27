# Salvataggio nella ROM vera su una scheda simulata: gioca, riavvia, ritrova la partita.
# Uso: save.py ROM [senza]   ("senza": nessuna scheda, il gioco deve partire lo stesso)
import ctypes, os, sys
os.environ['SDL_VIDEODRIVER'] = 'dummy'; os.environ['SDL_AUDIODRIVER'] = 'dummy'
import desmume
from desmume.emulator import DeSmuME
from PIL import Image
rom, missing = sys.argv[1], len(sys.argv) > 2
sym = dict(l.split()[::2][::-1] for l in open(rom + '.sym') if len(l.split()) == 3)
at = lambda s: int(sym[s], 16)
e = DeSmuME()
# L'emulatore non inserisce da solo una scheda per le ROM in formato R4: 2 = CompactFlash,
# modalità 1 = immagine su disco (card.img), così le scritture sopravvivono al riavvio.
lib = ctypes.CDLL(os.path.join(os.path.dirname(desmume.__file__), 'libdesmume.so'))
image = ctypes.create_string_buffer(os.path.join(os.path.dirname(rom), 'card.img').encode())
class CppString(ctypes.Structure): _fields_ = [('data', ctypes.c_void_p), ('size', ctypes.c_size_t)]
path = CppString.in_dll(lib, '_Z11CFlash_PathB5cxx11'); path.data = ctypes.addressof(image); path.size = len(image.value)
ctypes.c_int.in_dll(lib, 'CFlash_Mode').value = 1
lib._Z12slot2_Change14NDS_SLOT2_TYPE(2)
e.open(rom) # scheda inserita; e.volume_set(0)
state = lambda: e.memory.unsigned.read_byte(at('app'))
seq = lambda: e.memory.unsigned.read_long(at('sequence'))
shots = []
def run(n):
    for _ in range(n): e.cycle(False)
def shot(): shots.append(e.screenshot().convert('RGB'))
def tap(count, i):
    e.input.touch_set_pos(128, 96 - count * 18 + i * 36 + 18); run(6); e.input.touch_release(); run(12)
def expect(ok, what): print('ok     ' if ok else f'FALLITO (stato {state()}, scritture {seq()})', what)
def win():
    e.memory.unsigned[at('force_win')] = 1; run(140)
CARD, PLAY, CONFIRM = 4, 10, 8
run(150); tap(1, 0); shot()
tap(2, 0); expect(state() == CARD, 'primo avvio: nuova partita'); tap(1, 0); expect(state() == PLAY, 'si gioca')
win(); win(); win(); shot()
if missing: expect(seq() == 0 and state() == PLAY, 'senza scheda si gioca lo stesso, nessuna scrittura')
else:
    expect(seq() == 3, 'tre settori violati, tre scritture')
    e.reset(); run(150); expect(state() == 0 and seq() == 3, 'riavvio: riletta l\'ultima copia')
    tap(1, 0); shot(); tap(4, 0); shot(); expect(state() == PLAY, 'Continua dopo il riavvio')
    win(); e.reset(); run(150); expect(seq() == 4, 'secondo riavvio: quattro scritture')
    lang = lambda: e.memory.unsigned.read_long(at('language'))
    tap(1, 0); was = lang(); tap(4, 3); tap(4, 1); expect(lang() != was and seq() == 5, 'le opzioni cambiano lingua e la salvano')
    tap(4, 0); expect(not e.memory.unsigned.read_byte(at('music_on')) and seq() == 6, 'la musica si spegne e si salva')
    e.reset(); run(150); expect(lang() != was and seq() == 6 and not e.memory.unsigned.read_byte(at('music_on')), 'terzo riavvio: lingua e musica restano come scelte')
    tap(1, 0); tap(4, 1); expect(state() == CONFIRM, 'nuova partita chiede conferma')
sheet = Image.new('RGB', (264 * len(shots) - 8, 384), (32, 32, 40))
for i, im in enumerate(shots): sheet.paste(im, (i * 264, 0))
sheet.resize((sheet.width * 3 // 2, 576), 0).save('/tmp/s.png'); 
import shutil; shutil.copy('/tmp/s.png', os.path.dirname(rom) + ('/senza.png' if missing else '/save.png'))
