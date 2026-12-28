# Esegue una ROM compilata con REPLAY e PROFILE e controlla che il settore sia completato.
import os, sys
os.environ['SDL_VIDEODRIVER'] = 'dummy'; os.environ['SDL_AUDIODRIVER'] = 'dummy'
from desmume.emulator import DeSmuME
from PIL import Image
rom, length, shots = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
sym = dict(l.split()[::2][::-1] for l in open(rom + '.sym') if len(l.split()) == 3)
e = DeSmuME(); e.open(rom); e.volume_set(0)
read = lambda s: e.memory.signed.read_long(int(sym[s], 16))
split = (0, 0)
images, worst, slow, t, last, want = [], 0, 0, 0, 0, [length * (i + 1) // (shots + 1) for i in range(shots)]
while read('replay_frame') < length and t < length * 2 + 200:
    e.cycle(False); t += 1
    f = read('replay_frame')
    if f > 10:
        total = (read('profile_lines') - 192 + 263) % 263
        if total > worst: worst, split = total, (read('profile_game'), read('profile_scene'))
        slow += f == last
    last = f
    if want and f >= want[0]:
        want.pop(0); images.append(e.screenshot().convert('RGB'))
for _ in range(3): e.cycle(False) # il contatore avanza prima della logica: lascia finire l'ultimo frame
sheet = Image.new('RGB', (264 * max(1, len(images)) - 8, 384), (32, 32, 40))
for i, im in enumerate(images): sheet.paste(im, (i * 264, 0))
sheet.resize((sheet.width * 3 // 2, 576), 0).save(rom + '.png')
print(f"ROM {'VINTO' if read('replay_won') else 'NON VINTO'} morti {read('replay_deaths')} frame {last}/{length}, frame persi {slow}, CPU max {worst}/263 (logica fino a {split[0]}, scena fino a {split[1]})")
