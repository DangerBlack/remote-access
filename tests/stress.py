# Genera build/run90.txt: otto cubi impilati più il personaggio in movimento, per misurare il caso peggiore.
import random
random.seed(4); out = []
def f(b=0, x=0, y=0): out.append(f"{b},0,{x},{y}")
for _ in range(20): f()
for _ in range(60): f(2)            # raggiunge la libreria del polimero
for k in range(8):
    cx, cy, s = 150 + (k % 2) * 6 + k % 3, 150 - k * 14, 7
    for x, y in ((-s,-s),(0,-s),(s,-s),(s,0),(s,s),(0,s),(-s,s),(-s,0),(-s,-s)): f(16, cx + x, max(20, cy + y))
    for _ in range(14): f()
for i in range(300): f(2 if i % 90 < 60 else 1 | (12 if i % 30 == 0 else 0))
open('build/run90.txt', 'w').write('\n'.join(out) + '\n')
