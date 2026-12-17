#!/usr/bin/env python3
# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
"""Genera el fondo original de la intro de DoCashh (lirios vectoriales, 640x480).
Uso: python3 generar_fondo.py salida.jpg"""
import math, random, sys
import cairocffi as cairo
from PIL import Image, ImageFilter

W, H = 640, 480
rnd = random.Random(36)

def radial(ctx, x, y, r, rgba):
    g = cairo.RadialGradient(x, y, 0, x, y, r)
    g.add_color_stop_rgba(0, *rgba)
    g.add_color_stop_rgba(1, rgba[0], rgba[1], rgba[2], 0)
    ctx.set_source(g); ctx.arc(x, y, r, 0, 2 * math.pi); ctx.fill()

def swirl(ctx, cx, cy, r0, turns, ang, rgba, w):
    ctx.save(); ctx.translate(cx, cy); ctx.rotate(ang)
    ctx.set_source_rgba(*rgba); ctx.set_line_width(w)
    n = 120
    for i in range(n + 1):
        t = i / n * turns * 2 * math.pi
        r = r0 * (1 - i / n * 0.85)
        x, y = r * math.cos(t), r * math.sin(t)
        ctx.line_to(x, y) if i else ctx.move_to(x, y)
    ctx.stroke()
    # hojitas a lo largo
    for i in range(6, n, 14):
        t = i / n * turns * 2 * math.pi; r = r0 * (1 - i / n * 0.85)
        x, y = r * math.cos(t), r * math.sin(t)
        ctx.save(); ctx.translate(x, y); ctx.rotate(t + 0.9)
        ctx.move_to(0, 0); ctx.curve_to(w * 4, -w * 3, w * 9, -w * 1, w * 11, 0)
        ctx.curve_to(w * 9, w * 1, w * 4, w * 3, 0, 0); ctx.fill(); ctx.restore()
    ctx.restore()

def petal(ctx, L, Wd, c1, c2):
    g = cairo.LinearGradient(0, 0, L, 0)
    g.add_color_stop_rgba(0, 1, 0.97, 0.98, 1)
    g.add_color_stop_rgba(0.25, *c1, 1)
    g.add_color_stop_rgba(1, *c2, 1)
    ctx.move_to(0, 0)
    ctx.curve_to(L * 0.3, -Wd, L * 0.75, -Wd * 0.8, L, 0)
    ctx.curve_to(L * 0.75, Wd * 0.8, L * 0.3, Wd, 0, 0)
    ctx.set_source(g); ctx.fill_preserve()
    ctx.set_source_rgba(0.45, 0.05, 0.25, 0.35); ctx.set_line_width(1); ctx.stroke()
    # nervio central y pintas
    ctx.set_source_rgba(0.75, 0.1, 0.4, 0.5); ctx.set_line_width(1.2)
    ctx.move_to(L * 0.08, 0); ctx.curve_to(L * 0.4, -2, L * 0.7, -1, L * 0.95, 0); ctx.stroke()
    ctx.set_source_rgba(0.55, 0.02, 0.22, 0.7)
    for _ in range(7):
        x = rnd.uniform(L * 0.15, L * 0.5); y = rnd.uniform(-Wd * 0.35, Wd * 0.35)
        ctx.arc(x, y, rnd.uniform(0.8, 1.8), 0, 2 * math.pi); ctx.fill()

def lily(ctx, x, y, size, rot, hue):
    c1 = (1.0, 0.55 + hue * 0.1, 0.78); c2 = (0.86 - hue * 0.2, 0.12, 0.45 + hue * 0.2)
    ctx.save(); ctx.translate(x, y); ctx.rotate(rot)
    radial(ctx, 0, 0, size * 1.5, (0.95, 0.2, 0.6, 0.25))
    for k in range(6):
        ctx.save(); ctx.rotate(k * math.pi / 3 + (0.18 if k % 2 else 0))
        sc = 1.0 if k % 2 == 0 else 0.86
        petal(ctx, size * sc, size * 0.24 * sc, c1, c2); ctx.restore()
    # estambres
    for k in range(6):
        a = k * math.pi / 3 + 0.5
        ex, ey = math.cos(a) * size * 0.45, math.sin(a) * size * 0.45
        ctx.set_source_rgba(0.98, 0.85, 0.9, 0.9); ctx.set_line_width(1.1)
        ctx.move_to(0, 0); ctx.curve_to(ex * 0.3, ey * 0.3 - 4, ex * 0.7, ey * 0.7, ex, ey); ctx.stroke()
        ctx.set_source_rgba(0.55, 0.18, 0.08, 1); ctx.save(); ctx.translate(ex, ey); ctx.rotate(a)
        ctx.scale(1, 0.45); ctx.arc(0, 0, size * 0.045, 0, 2 * math.pi); ctx.restore(); ctx.fill()
    radial(ctx, 0, 0, size * 0.18, (1, 0.95, 0.75, 0.9))
    ctx.restore()

def main(out):
    surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, H); ctx = cairo.Context(surf)
    ctx.set_source_rgb(0.027, 0.02, 0.04); ctx.paint()
    radial(ctx, 520, 360, 380, (0.45, 0.05, 0.35, 0.55))
    radial(ctx, 380, 120, 260, (0.32, 0.1, 0.5, 0.45))
    radial(ctx, 80, 60, 220, (0.35, 0.08, 0.3, 0.35))
    # filigrana
    for (cx, cy, r, t, a, al) in [(150, 70, 95, 1.6, 0.3, 0.32), (300, 40, 70, 1.4, 2.2, 0.25), (430, 150, 80, 1.5, 4.0, 0.22),
                                  (60, 200, 60, 1.3, 1.0, 0.2), (560, 60, 55, 1.4, 5.0, 0.22)]:
        swirl(ctx, cx, cy, r, t, a, (0.78, 0.35, 0.85, al), 1.6)
    # puntos de luz
    for _ in range(70):
        x, y = rnd.uniform(0, W), rnd.uniform(0, H * 0.7)
        radial(ctx, x, y, rnd.uniform(1.5, 4), (1, 0.7, 0.95, rnd.uniform(0.2, 0.6)))
    # lirios (los de atras primero)
    for (x, y, s, r, h) in [(600, 470, 105, 0.3, 0.6), (380, 470, 90, 1.2, 0.8), (470, 300, 95, 2.3, 0.2),
                            (300, 420, 80, 0.7, 0.5), (560, 210, 85, 4.0, 0.9), (520, 400, 120, 5.2, 0.1),
                            (420, 470, 70, 3.0, 0.4)]:
        lily(ctx, x, y, s, r, h)
    surf.write_to_png("/tmp/_fondo.png")
    im = Image.open("/tmp/_fondo.png").convert("RGB")
    im = Image.blend(im, im.filter(ImageFilter.GaussianBlur(1.2)), 0.35)
    im.save(out, quality=92)

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "intro_photo.jpg")
