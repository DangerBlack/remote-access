# Genera le prove di carico nel settore 2, da rigiocare nella ROM:
#   run90: otto cubi ammucchiati; run91: otto poligoni a 4-5 lati ammucchiati; run92: una forma per tipo.

def write(n, shapes, spots, pause, tail):
    out = []
    def f(b=0, x=0, y=0): out.append(f"{b},0,{round(x)},{round(y)}")
    for _ in range(20): f()
    for _ in range(60): f(2)            # raggiunge la libreria del polimero
    for shape, (cx, cy) in zip(shapes, spots):
        pts = shape + shape[:1]
        f(16, cx + pts[0][0], max(26, cy + pts[0][1]))
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
            for t in (.25, .5, .75, 1): f(16, cx + x0 + (x1 - x0) * t, max(26, cy + y0 + (y1 - y0) * t))
        for _ in range(pause): f()
    for i in range(tail): f(2 if i % 90 < 60 else 1 | (12 if i % 30 == 0 else 0))
    open(f'build/run{n}.txt', 'w').write('\n'.join(out) + '\n')

pile = [(150 + (k % 2) * 6 + k % 3, 150 - k * 14) for k in range(8)]
square = [(-7, -7), (7, -7), (7, 7), (-7, 7)]
write(90, [square] * 8, pile, 14, 300)
house, trap = [(0, -9), (8, -2), (7, 8), (-7, 8), (-8, -2)], [(-4, -7), (4, -7), (9, 7), (-9, 7)]
write(91, [house, trap] * 4, pile, 14, 300)
write(92, [[(-16, 12), (16, 12), (16, -12)], [(0, -14), (13, 11), (-13, 11)], [(0, -14), (12, -4), (12, 11), (-12, 11), (-12, -4)],
           [(0, -15), (4, -5), (14, -5), (6, 2), (9, 13), (0, 6), (-9, 13), (-6, 2), (-14, -5), (-4, -5)], [(-7, -10), (7, -10), (14, 10), (-14, 10)]],
      [(140, 140), (176, 140), (208, 140), (176, 90), (208, 85)], 25, 40)
