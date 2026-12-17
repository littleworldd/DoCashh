#!/usr/bin/env python3
# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
"""Crea una carpeta "roms" de demostracion para probar DoCashh en el PC.

Todo es inventado: nombres de juegos, caratulas (generadas aqui) y canciones (tonos
sinteticos), para poder mostrar la interfaz sin usar material de terceros.

Uso: python3 pruebas/crear_demo.py build/demo
Crea build/demo/roms/... y build/demo/es_systems.cfg
"""
import math, os, random, shutil, subprocess, sys, wave, struct
from PIL import Image, ImageDraw, ImageFont, ImageFilter

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FUENTE = os.path.join(RAIZ, "assets", "fonts", "Nunito-Black.ttf")
rnd = random.Random(7)

SISTEMAS = {
    # carpeta: (nombre completo, extension, juegos)
    "gba": ("Nintendo - Game Boy Advance", ".gba", ["Nebula Drift", "Pixel Knight", "Luna Runner", "Coral Quest",
            "Turbo Tanuki", "Sky Garden", "Crystal Caves", "Robo Rally", "Ember Tales"]),
    "snes": ("Nintendo - Super Nintendo", ".sfc", ["Star Forge", "Wild Meadow", "Iron Comet", "Dream Tower"]),
    "nes": ("Nintendo - NES", ".nes", ["Block Hopper", "Mini Ninja", "Space Miner"]),
    "gb": ("Nintendo - Game Boy", ".gb", ["Tiny Tetra", "Moss Dungeon"]),
    "megadrive": ("Sega - Mega Drive", ".md", ["Blast Rider", "Neon Avenue", "Ocean Strike"]),
    "psx": ("Sony - PlayStation", ".chd", ["Velvet Racer", "Shadow Archive", "Polygon Park"]),
    "ports": ("Ports", ".sh", ["Cave Explorer", "Retro Kart"]),
}
CANCIONES = ["Lofi Lab - Neon Nights", "Pixel Beats - Arcade Sunset", "Synth Club - Midnight Drive",
             "Chip Bros - Level Up", "Lofi Lab - Rainy Menu"]
COLORES = [("#8B5CF6", "#EC4899"), ("#06B6D4", "#3B82F6"), ("#F59E0B", "#EF4444"), ("#10B981", "#0EA5E9"),
           ("#F472B6", "#7C3AED"), ("#22D3EE", "#A855F7"), ("#FB923C", "#DB2777"), ("#84CC16", "#059669")]


def hexrgb(h):
    h = h.lstrip("#"); return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def caratula(titulo, ruta):
    w, h = 300, 420
    a, b = (hexrgb(c) for c in rnd.choice(COLORES))
    im = Image.new("RGB", (w, h))
    px = im.load()
    for y in range(h):
        for x in range(w):
            t = (x / w * 0.4 + y / h * 0.6)
            px[x, y] = tuple(int(a[i] * (1 - t) + b[i] * t) for i in range(3))
    d = ImageDraw.Draw(im, "RGBA")
    for _ in range(14):  # formas decorativas
        r = rnd.randint(12, 70); x = rnd.randint(-20, w); y = rnd.randint(-20, h)
        d.ellipse((x - r, y - r, x + r, y + r), fill=(255, 255, 255, rnd.randint(18, 50)))
    for i in range(5):
        y0 = h - 150 + i * 22
        d.polygon([(0, y0), (w, y0 - 60), (w, y0 - 50), (0, y0 + 10)], fill=(0, 0, 0, 40))
    im = im.filter(ImageFilter.GaussianBlur(0.6)); d = ImageDraw.Draw(im, "RGBA")
    f = ImageFont.truetype(FUENTE, 38)
    palabras = titulo.upper().split(); lineas = [" ".join(palabras[:1]), " ".join(palabras[1:])] if len(palabras) > 1 else [titulo.upper()]
    y = 150
    for ln in lineas:
        tw = d.textlength(ln, font=f)
        d.text(((w - tw) / 2 + 2, y + 3), ln, font=f, fill=(0, 0, 0, 90))
        d.text(((w - tw) / 2, y), ln, font=f, fill=(255, 255, 255))
        y += 44
    d.rounded_rectangle((20, h - 46, 110, h - 20), 8, fill=(0, 0, 0, 110))
    d.text((32, h - 44), "DEMO", font=ImageFont.truetype(FUENTE, 18), fill=(255, 255, 255))
    im.save(ruta)


def cancion(ruta, semilla):
    """Melodia sintetica (~48 s) en MP3 si hay ffmpeg; si no, se omite."""
    if not shutil.which("ffmpeg"):
        return
    sr = 22050; r = random.Random(semilla); notas = [r.choice([262, 294, 330, 392, 440, 523]) for _ in range(16)] * 6
    tmp = ruta + ".wav"
    with wave.open(tmp, "w") as wv:
        wv.setnchannels(1); wv.setsampwidth(2); wv.setframerate(sr)
        frames = bytearray()
        for n in notas:
            for i in range(int(sr * 0.5)):
                env = min(1, i / 400) * max(0, 1 - i / (sr * 0.5))
                v = 0.25 * env * (math.sin(2 * math.pi * n * i / sr) + 0.3 * math.sin(4 * math.pi * n * i / sr))
                frames += struct.pack("<h", int(v * 32767))
        wv.writeframes(bytes(frames))
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", tmp, "-b:a", "96k", ruta], check=False)
    os.remove(tmp)


def main(destino):
    roms = os.path.join(os.path.abspath(destino), "roms")
    if os.path.isdir(roms):
        shutil.rmtree(roms)
    falso = os.path.join(RAIZ, "pruebas", "bin", "retroarch")  # se llama asi para que DoCashh lo trate como RetroArch
    cfg = ['<?xml version="1.0"?>', "<systemList>"]
    for carpeta, (nombre, ext, juegos) in SISTEMAS.items():
        d = os.path.join(roms, carpeta); os.makedirs(os.path.join(d, "boxart"), exist_ok=True)
        for j in juegos:
            ruta = os.path.join(d, j + ext)
            with open(ruta, "w") as fh:
                fh.write("#!/bin/sh\nsleep 30\n" if ext == ".sh" else "demo\n")
            if ext == ".sh":
                os.chmod(ruta, 0o755)
            caratula(j, os.path.join(d, "boxart", j + ".png"))
        comando = "%ROM%" if carpeta == "ports" else f"nice -n -19 {falso} -L /x/demo_libretro.so %ROM%"
        cfg.append(f"  <system><name>{carpeta}</name><fullname>{nombre}</fullname><path>{d}</path>"
                   f"<extension>{ext}</extension><command>{comando}</command><platform>{carpeta}</platform>"
                   f"<theme>{carpeta}</theme></system>")
    cfg.append("</systemList>")
    with open(os.path.join(os.path.abspath(destino), "es_systems.cfg"), "w") as fh:
        fh.write("\n".join(cfg) + "\n")
    m = os.path.join(roms, "music"); os.makedirs(m, exist_ok=True)
    for i, c in enumerate(CANCIONES):
        cancion(os.path.join(m, c + ".mp3"), i)
    print("demo lista en", roms)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "build/demo")
