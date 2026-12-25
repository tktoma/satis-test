# -*- coding: utf-8 -*-
"""Icônes des quatre recherches de vitesse (2026-12-25) : compteur, un arc allumé et un chevron par vitesse. python3 vitesses.py"""
import math, os
import cairocffi as cairo
ICI = os.path.dirname(os.path.abspath(__file__)); T = 256
def rgb(h): return tuple(int(h[i:i + 2], 16) / 255 for i in (0, 2, 4))
ORANGE, CLAIR, GRIS, SOMBRE, CYAN = map(rgb, ("E59344", "ECECEC", "7C8288", "2B2E32", "60C8F5"))
for n in range(1, 5):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, T, T); c = cairo.Context(s); x, y, r = 128, 132, 104
    c.arc(x, y, r + 14, 0, 2 * math.pi); c.set_source_rgb(*SOMBRE); c.fill()
    c.arc(x, y, r + 11, 0, 2 * math.pi); c.set_source_rgb(*CLAIR); c.set_line_width(6); c.stroke()
    a0, a1 = math.radians(150), math.radians(390); pas = (a1 - a0) / 4
    for i in range(4):
        c.arc(x, y, r - 14, a0 + i * pas + 0.045, a0 + (i + 1) * pas - 0.045); c.set_line_width(22); c.set_source_rgb(*(ORANGE if i < n else GRIS)); c.stroke()
    a = a0 + n * pas - pas * 0.5; c.save(); c.translate(x, y); c.rotate(a)
    c.move_to(-16, -9); c.line_to(74, -2.5); c.line_to(74, 2.5); c.line_to(-16, 9); c.close_path(); c.set_source_rgb(*CLAIR); c.fill(); c.restore()
    c.arc(x, y, 15, 0, 2 * math.pi); c.set_source_rgb(*CLAIR); c.fill(); c.arc(x, y, 7, 0, 2 * math.pi); c.set_source_rgb(*SOMBRE); c.fill()
    l = 26; debut = x - (n - 1) * l / 2                          # chevrons : une vitesse chacun
    for i in range(n):
        px = debut + i * l; c.move_to(px - 9, 178); c.line_to(px + 7, 194); c.line_to(px - 9, 210); c.set_line_width(9); c.set_line_join(cairo.LINE_JOIN_MITER); c.set_source_rgb(*CYAN); c.stroke()
    s.write_to_png(os.path.join(ICI, "T_Vitesse%d.png" % n))
