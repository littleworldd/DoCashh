#!/usr/bin/env python3
# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
"""Genera el tema DoCashh para EmulationStation (ArkOS, R36S 640x480).
Lo usa tambien DoCashh para el arte de cada consola (/roms/themes/DoCashh).
Uso: python3 herramientas/generar_tema_es.py   (salida en build/tema/DoCashh)"""
import hashlib, math, os, shutil, struct, wave
import cairosvg

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.environ.get("DOCASHH_TEMA_SALIDA", os.path.join(RAIZ, "build", "tema", "DoCashh"))
FONTS = os.path.join(RAIZ, "assets", "fonts")
W, H = 640, 480

# ---------------------------------------------------------------- sistemas
ROMS_DIRS = """3do advision alg amiga amigacd32 amstradcpc apple2 arcade astrocde atari2600 atari5200 atari7800 atari800
atarijaguar atarilynx atarist atarixegs atomiswave c128 c16 c64 channelf coco3 coleco cps1 cps2 cps3 daphne doom dos dreamcast
easyrpg enterprise famicom fds gameandwatch gamegear gb gba gbc genesis gx4000 intellivision love2d lowresnx mame mame2003
mastersystem megadrive megaduck movies msumd msx msx2 mv n64 n64dd naomi nds neogeo neogeocd nes ngp ngpc odyssey2 onscripter
openbor palm pc98 pcengine pcenginecd pcfx pico pico-8 piece pokemonmini ports psp pspminis psx puzzlescript satellaview saturn
scummvm scv sega32x segacd sfc sg-1000 sgb snes snes-hacks snesmsu1 solarus sufami supergrafx supervision thomson ti99 tic80
turbografx turbografxcd tvc uzebox vectrex vic20 videopac vircon32 virtualboy vmac vmu wasm4 wolf wonderswan wonderswancolor
x1 x68000 zx81 zxspectrum auto-allgames auto-favorites auto-lastplayed custom-collections tools options setup retropie
fba fbneo mame2010 imageviewer""".split()

CAT = {}
for s in "arcade mame mame2003 mame2010 fba fbneo cps1 cps2 cps3 neogeo naomi atomiswave daphne alg".split(): CAT[s] = "arcade"
for s in "gba gamegear psp pspminis atarilynx ngp ngpc wonderswan wonderswancolor supervision pokemonmini gameandwatch".split(): CAT[s] = "hand"
for s in "gb gbc sgb megaduck".split(): CAT[s] = "vhand"
CAT["nds"] = "dual"
for s in "psx segacd saturn dreamcast 3do pcenginecd turbografxcd amigacd32 pcfx neogeocd".split(): CAT[s] = "disc"
for s in """dos amiga c64 c128 c16 vic20 apple2 atarist atari800 atarixegs msx msx2 pc98 x1 x68000 zx81 zxspectrum amstradcpc
gx4000 coco3 enterprise thomson ti99 tvc vmac palm lowresnx love2d pico-8 pico tic80 wasm4 puzzlescript scummvm easyrpg
onscripter openbor solarus doom wolf piece mv vmu""".split(): CAT[s] = "pc"
CAT["ports"] = "pc"
CAT["auto-favorites"] = "star"; CAT["auto-lastplayed"] = "clock"
CAT["auto-allgames"] = "grid"; CAT["custom-collections"] = "grid"
for s in "tools options setup retropie".split(): CAT[s] = "gear"
CAT["movies"] = "film"; CAT["imageviewer"] = "grid"

# abreviatura, fabricante, color claro, color oscuro, texto oscuro?
INFO = {
 "gba": ("GBA", "Nintendo", "#8B7BFF", "#4A35C4"), "gb": ("GB", "Nintendo", "#A5C96E", "#3E6B2E"),
 "gbc": ("GBC", "Nintendo", "#36D1B7", "#0E6E7C"), "nes": ("NES", "Nintendo", "#FF6A6A", "#A3202A"),
 "famicom": ("FC", "Nintendo", "#FF7B6B", "#B0283A"), "fds": ("FDS", "Nintendo", "#FFB36B", "#B4502A"),
 "snes": ("SNES", "Nintendo", "#9C8CFF", "#4B3BB0"), "sfc": ("SFC", "Nintendo", "#B48CFF", "#5B33B0"),
 "snes-hacks": ("HACKS", "Super Nintendo", "#9C8CFF", "#3B2B90"), "n64": ("N64", "Nintendo", "#5BD07A", "#1F7A44"),
 "nds": ("NDS", "Nintendo", "#6FA8FF", "#2C5FD0"), "virtualboy": ("VB", "Nintendo", "#FF5252", "#7A0F0F"),
 "megadrive": ("MD", "Sega", "#5A6CFF", "#1C2390"), "genesis": ("GEN", "Sega", "#5A6CFF", "#1C2390"),
 "mastersystem": ("SMS", "Sega", "#FF8A65", "#B8321A"), "gamegear": ("GG", "Sega", "#5C6BC0", "#232F80"),
 "segacd": ("SCD", "Sega", "#4FA3FF", "#1D4FC9"), "sega32x": ("32X", "Sega", "#FF5E7E", "#A3173F"),
 "saturn": ("SAT", "Sega", "#8E9AAF", "#3B4458"), "dreamcast": ("DC", "Sega", "#FF9F43", "#D2560B"),
 "psx": ("PS1", "Sony", "#5B9BFF", "#1D4FC9"), "psp": ("PSP", "Sony", "#7C82A0", "#2A2D44"),
 "pspminis": ("MINIS", "Sony", "#7C82A0", "#2A2D44"),
 "neogeo": ("NEO", "SNK", "#FFD54F", "#B88400", True), "neogeocd": ("NGCD", "SNK", "#FFD54F", "#B88400", True),
 "ngp": ("NGP", "SNK", "#C7CCD6", "#596075"), "ngpc": ("NGPC", "SNK", "#FF8AB8", "#A8285E"),
 "cps1": ("CPS1", "Capcom", "#FF8A5C", "#B8382A"), "cps2": ("CPS2", "Capcom", "#E8453F", "#9A142C"),
 "cps3": ("CPS3", "Capcom", "#C04BE0", "#651590"), "arcade": ("ARCADE", "Arcade", "#FF5FA2", "#A8155F"),
 "mame": ("MAME", "Arcade", "#FF5FA2", "#A8155F"), "fba": ("FBA", "Arcade", "#FF7AB8", "#A31E66"),
 "fbneo": ("FBNEO", "Arcade", "#FF7AB8", "#A31E66"), "pcengine": ("PCE", "NEC", "#FF7043", "#B0300C"),
 "pcenginecd": ("PCECD", "NEC", "#FF7043", "#B0300C"), "turbografx": ("TG16", "NEC", "#FF7043", "#B0300C"),
 "ports": ("PORTS", "PortMaster", "#FFC94D", "#D97A06", True), "dos": ("DOS", "PC", "#7ED6A8", "#1F7A55"),
 "auto-favorites": ("FAVORITOS", "Colección", "#FFE27A", "#D4A000", True),
 "auto-lastplayed": ("RECIENTES", "Colección", "#4BE6D2", "#0E8279"),
 "auto-allgames": ("TODOS", "Colección", "#F9A8D4", "#A21C8F"),
 "custom-collections": ("MIS COLECC.", "Colección", "#C084FC", "#6D28D9"),
 "tools": ("AJUSTES", "DoCashh", "#8A8F9E", "#33363F"), "options": ("AJUSTES", "DoCashh", "#8A8F9E", "#33363F"),
 "setup": ("AJUSTES", "DoCashh", "#8A8F9E", "#33363F"), "retropie": ("AJUSTES", "DoCashh", "#8A8F9E", "#33363F"),
 "pico-8": ("PICO-8", "Lexaloffle", "#FF77A8", "#7E2553"), "doom": ("DOOM", "PC", "#FF5A36", "#7A1208"),
 "scummvm": ("SCUMM", "Aventuras", "#7ED6A8", "#1F7A55"), "openbor": ("OPENBOR", "Beat 'em up", "#FF8A5C", "#8C2A14"),
 "movies": ("VIDEOS", "Multimedia", "#F472B6", "#9D174D"), "atari2600": ("2600", "Atari", "#E08A55", "#7A3A16"),
 "wonderswancolor": ("WSC", "Bandai", "#6EC6FF", "#1C6EA4"), "wonderswan": ("WS", "Bandai", "#B0BEC5", "#4B5A63"),
}
PALETTE = [("#F472B6", "#9D174D"), ("#A78BFA", "#5B21B6"), ("#60A5FA", "#1E40AF"), ("#34D399", "#047857"),
           ("#FBBF24", "#B45309"), ("#F87171", "#991B1B"), ("#22D3EE", "#0E7490"), ("#FB923C", "#9A3412")]

def info(s):
    if s in INFO:
        v = INFO[s]
        return v[0], v[1], v[2], v[3], (len(v) > 4 and v[4])
    h = int(hashlib.md5(s.encode()).hexdigest(), 16)
    c1, c2 = PALETTE[h % len(PALETTE)]
    return s.upper().replace("-", " ")[:8], "Sistema", c1, c2, False

def rgba(hexc, a):
    hexc = hexc.lstrip("#")
    r, g, b = int(hexc[0:2], 16), int(hexc[2:4], 16), int(hexc[4:6], 16)
    return f"rgba({r},{g},{b},{a})"

# ------------------------------------------------------------ ilustraciones
ART = {
 "arcade": '''<g transform="translate(102,54) scale(1.65)"><path d="M16 4h38l-3 14v16l9 9v37H10V43l9-9V18z" fill="#FFFFFF"/>
  <rect x="22" y="12" width="26" height="20" rx="3" fill="#2A0E0E"/><rect x="25" y="15" width="20" height="14" rx="2" fill="#FACC15"/>
  <path d="M19 40h32l6 6H13z" fill="#F3D3D3"/><circle cx="24" cy="44" r="3" fill="#2A0E0E"/><circle cx="40" cy="44" r="2.5" fill="#2FD4E8"/>
  <circle cx="47" cy="44" r="2.5" fill="#FACC15"/><rect x="23" y="56" width="24" height="12" rx="2" fill="#F3D3D3"/></g>''',
 "hand": '''<g transform="translate(76,78) scale(1.5)"><rect x="4" y="6" width="104" height="52" rx="22" fill="#FFFFFF"/>
  <rect x="32" y="12" width="48" height="36" rx="4" fill="#1E1A4A"/><rect x="36" y="16" width="40" height="28" rx="2" fill="#9EE6B8"/>
  <rect x="12" y="28" width="14" height="4" rx="1" fill="#1E1A4A"/><rect x="17" y="23" width="4" height="14" rx="1" fill="#1E1A4A"/>
  <circle cx="92" cy="26" r="5" fill="#{acc}"/><circle cx="99" cy="35" r="5" fill="#{acc}"/></g>''',
 "vhand": '''<g transform="translate(116,62) scale(1.28)"><rect x="4" y="2" width="64" height="104" rx="8" fill="#FFFFFF"/>
  <rect x="12" y="10" width="48" height="40" rx="4" fill="#33384A"/><rect x="17" y="15" width="38" height="30" rx="2" fill="#B5D99C"/>
  <rect x="12" y="70" width="16" height="5" rx="1" fill="#33384A"/><rect x="17.5" y="64.5" width="5" height="16" rx="1" fill="#33384A"/>
  <circle cx="50" cy="70" r="5" fill="#{acc}"/><circle cx="59" cy="64" r="5" fill="#{acc}"/>
  <rect x="28" y="92" width="8" height="3" rx="1.5" fill="#9AA0B0"/><rect x="40" y="92" width="8" height="3" rx="1.5" fill="#9AA0B0"/></g>''',
 "dual": '''<g transform="translate(106,58) scale(1.28)"><rect x="4" y="2" width="76" height="50" rx="8" fill="#FFFFFF"/>
  <rect x="16" y="9" width="52" height="36" rx="3" fill="#1E2A4A"/><rect x="19" y="12" width="46" height="30" rx="2" fill="#9EC9FF"/>
  <rect x="4" y="55" width="76" height="56" rx="8" fill="#F1F4FA"/><rect x="20" y="62" width="44" height="32" rx="3" fill="#1E2A4A"/>
  <rect x="23" y="65" width="38" height="26" rx="2" fill="#C8E1FF"/><rect x="8" y="76" width="9" height="3" rx="1" fill="#1E2A4A"/>
  <rect x="11" y="73" width="3" height="9" rx="1" fill="#1E2A4A"/><circle cx="72" cy="74" r="3" fill="#{acc}"/><circle cx="72" cy="83" r="3" fill="#{acc}"/></g>''',
 "pad": '''<g transform="translate(76,92) scale(1.5)"><rect x="4" y="8" width="104" height="40" rx="20" fill="#FFFFFF"/>
  <rect x="18" y="25" width="18" height="6" rx="1.5" fill="#2A2440"/><rect x="24" y="19" width="6" height="18" rx="1.5" fill="#2A2440"/>
  <rect x="46" y="30" width="8" height="3" rx="1.5" fill="#A9A6BC"/><rect x="58" y="30" width="8" height="3" rx="1.5" fill="#A9A6BC"/>
  <circle cx="86" cy="20" r="4.5" fill="#{acc}"/><circle cx="95" cy="28" r="4.5" fill="#{acc}"/><circle cx="77" cy="28" r="4.5" fill="#{acc}"/>
  <circle cx="86" cy="36" r="4.5" fill="#{acc}"/></g>''',
 "disc": '''<g transform="translate(86,56) scale(1.5)"><circle cx="40" cy="38" r="34" fill="#F2F5FF"/>
  <circle cx="40" cy="38" r="24" fill="none" stroke="#C9D3EE" stroke-width="2"/><circle cx="40" cy="38" r="9" fill="#{acc}"/>
  <circle cx="40" cy="38" r="4" fill="#F2F5FF"/>
  <path d="M58 52c0-7 5-10 12-10h16c7 0 12 3 12 10l-2 14c-1 6-8 7-11 2l-3-5H74l-3 5c-3 5-10 4-11-2z" fill="#1E2236"/>
  <circle cx="89" cy="52" r="2.5" fill="#F2F5FF"/><rect x="66" y="50" width="9" height="3" rx="1" fill="#F2F5FF"/>
  <rect x="69" y="47" width="3" height="9" rx="1" fill="#F2F5FF"/></g>''',
 "pc": '''<g transform="translate(86,58) scale(1.5)"><rect x="10" y="4" width="70" height="48" rx="5" fill="#1E1F24"/>
  <rect x="15" y="9" width="60" height="36" rx="2" fill="#FFF4DD"/><rect x="15" y="9" width="60" height="7" fill="#{acc}"/>
  <rect x="22" y="22" width="18" height="16" rx="2" fill="#{acc}"/><rect x="44" y="22" width="24" height="4" rx="2" fill="#1E1F24"/>
  <rect x="44" y="30" width="16" height="4" rx="2" fill="#1E1F24"/><rect x="38" y="52" width="14" height="8" fill="#1E1F24"/>
  <rect x="28" y="60" width="34" height="5" rx="2" fill="#1E1F24"/><rect x="62" y="48" width="34" height="22" rx="10" fill="#FFFFFF"/>
  <circle cx="72" cy="59" r="3" fill="#1E1F24"/><circle cx="86" cy="56" r="2.5" fill="#{acc}"/><circle cx="90" cy="62" r="2.5" fill="#{acc}"/></g>''',
 "star": '''<g transform="translate(100,40) scale(5)"><path d="M12 3l2.8 5.7 6.2.9-4.5 4.4 1 6.2L12 17.3 6.5 20.2l1-6.2L3 9.6l6.2-.9z"
  fill="#FFFFFF" stroke="#FFFFFF" stroke-width="1" stroke-linejoin="round"/></g>''',
 "clock": '''<g transform="translate(100,40) scale(5)" fill="none" stroke="#FFFFFF" stroke-width="2.2" stroke-linecap="round">
  <circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/></g>''',
 "grid": '''<g transform="translate(104,44) fill="#FFFFFF"><rect x="0" y="0" width="50" height="50" rx="10"/><rect x="62" y="0" width="50" height="50" rx="10" opacity=".75"/>
  <rect x="0" y="62" width="50" height="50" rx="10" opacity=".75"/><rect x="62" y="62" width="50" height="50" rx="10" opacity=".5"/></g>''',
 "gear": '''<g transform="translate(100,40) scale(5)" fill="none" stroke="#FFFFFF" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">
  <circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.7 1.7 0 0 0 .3 1.8l.1.1a2 2 0 1 1-2.8 2.8l-.1-.1a1.7 1.7 0 0 0-2.8 1.2V21a2 2 0 1 1-4 0v-.1a1.7 1.7 0 0 0-2.8-1.2l-.1.1a2 2 0 1 1-2.8-2.8l.1-.1A1.7 1.7 0 0 0 3 14.1H3a2 2 0 1 1 0-4h.1A1.7 1.7 0 0 0 4.6 9l-.1-.1a2 2 0 1 1 2.8-2.8l.1.1A1.7 1.7 0 0 0 10 4.6V4.5a2 2 0 1 1 4 0v.1a1.7 1.7 0 0 0 2.8 1.2l.1-.1a2 2 0 1 1 2.8 2.8l-.1.1a1.7 1.7 0 0 0 1.2 2.8h.1a2 2 0 1 1 0 4h-.1a1.7 1.7 0 0 0-1.4.6z"/></g>''',
 "film": '''<g transform="translate(96,52)"><rect x="0" y="0" width="128" height="100" rx="14" fill="#FFFFFF"/>
  <path d="M52 32l34 18-34 18z" fill="#{acc}"/></g>''',
}
ART["grid"] = ART["grid"].replace('translate(104,44) fill', 'translate(104,44)" fill')

FONT = "Nunito"

def tile_svg(system):
    abbr, maker, c1, c2, dark = info(system)
    fg = "#1E1F24" if dark else "#FFFFFF"
    acc = c2.lstrip("#")
    art = ART[CAT.get(system, "pad")].replace("{acc}", acc)
    size = 54 if len(abbr) <= 4 else (42 if len(abbr) <= 6 else 30)
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="320" height="320" viewBox="0 0 320 320">
<defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="{c1}"/><stop offset="1" stop-color="{c2}"/></linearGradient>
<linearGradient id="hl" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#FFFFFF" stop-opacity=".22"/><stop offset=".45" stop-color="#FFFFFF" stop-opacity="0"/></linearGradient></defs>
<rect x="6" y="6" width="308" height="308" rx="40" fill="url(#g)"/>
<rect x="6" y="6" width="308" height="308" rx="40" fill="url(#hl)"/>
<text x="30" y="46" font-family="{FONT}" font-weight="800" font-size="22" fill="{fg}" fill-opacity=".9">{maker}</text>
{art}
<text x="28" y="290" font-family="{FONT}" font-weight="900" font-size="{size}" fill="{fg}">{abbr}</text>
</svg>'''

def bg_system_svg(system):
    abbr, maker, c1, c2, dark = info(system)
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">
<defs>
<radialGradient id="a" cx="0.18" cy="0.05" r="0.8"><stop offset="0" stop-color="{c1}" stop-opacity=".55"/><stop offset=".55" stop-color="{c2}" stop-opacity=".18"/><stop offset="1" stop-color="{c2}" stop-opacity="0"/></radialGradient>
<radialGradient id="b" cx="0.95" cy="1.0" r="0.65"><stop offset="0" stop-color="#C026D3" stop-opacity=".30"/><stop offset="1" stop-color="#C026D3" stop-opacity="0"/></radialGradient>
<linearGradient id="av" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="#DB2777"/><stop offset="1" stop-color="#7E22CE"/></linearGradient>
<linearGradient id="ln" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#FFFFFF" stop-opacity="0"/><stop offset=".5" stop-color="#FFFFFF" stop-opacity=".18"/><stop offset="1" stop-color="#FFFFFF" stop-opacity="0"/></linearGradient>
</defs>
<rect width="{W}" height="{H}" fill="#141218"/>
<rect width="{W}" height="{H}" fill="url(#a)"/>
<rect width="{W}" height="{H}" fill="url(#b)"/>
<circle cx="42" cy="34" r="18" fill="url(#av)"/>
<text x="42" y="41" text-anchor="middle" font-family="{FONT}" font-weight="900" font-size="19" fill="#FFFFFF">D</text>
<text x="70" y="41" font-family="{FONT}" font-weight="800" font-size="18" fill="#E9E6F0">DoCashh</text>
<rect x="24" y="436" width="592" height="1.5" fill="url(#ln)"/>
</svg>'''

def bg_list_svg(system):
    abbr, maker, c1, c2, dark = info(system)
    fg = "#1E1F24" if dark else "#FFFFFF"
    bw = 22 + len(abbr) * 11
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">
<defs>
<radialGradient id="a" cx="0.05" cy="0.0" r="0.7"><stop offset="0" stop-color="{c1}" stop-opacity=".35"/><stop offset="1" stop-color="{c2}" stop-opacity="0"/></radialGradient>
<radialGradient id="b" cx="1.0" cy="1.0" r="0.6"><stop offset="0" stop-color="#C026D3" stop-opacity=".22"/><stop offset="1" stop-color="#C026D3" stop-opacity="0"/></radialGradient>
<linearGradient id="bd" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="{c1}"/><stop offset="1" stop-color="{c2}"/></linearGradient>
<linearGradient id="ln" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#FFFFFF" stop-opacity="0"/><stop offset=".5" stop-color="#FFFFFF" stop-opacity=".18"/><stop offset="1" stop-color="#FFFFFF" stop-opacity="0"/></linearGradient>
</defs>
<rect width="{W}" height="{H}" fill="#141218"/>
<rect width="{W}" height="{H}" fill="url(#a)"/>
<rect width="{W}" height="{H}" fill="url(#b)"/>
<rect x="20" y="14" width="{bw}" height="28" rx="8" fill="url(#bd)"/>
<text x="{20 + bw/2}" y="34" text-anchor="middle" font-family="{FONT}" font-weight="900" font-size="15" fill="{fg}">{abbr}</text>
<rect x="0" y="54" width="{W}" height="1" fill="#FFFFFF" fill-opacity=".08"/>
<rect x="318" y="66" width="304" height="196" rx="14" fill="#0C0B10" fill-opacity=".55"/>
<rect x="24" y="436" width="592" height="1.5" fill="url(#ln)"/>
</svg>'''

BATT = {
 "full": 1.0, "at75": .75, "at50": .5, "at25": .25, "empty": .06,
}
def batt_svg(level, charge=False):
    col = "#4ADE80" if level > .3 else ("#FACC15" if level > .1 else "#F87171")
    w = 34 * level
    bolt = '<path d="M21 3l-6 9h5l-2 7 6-9h-5z" fill="#FFFFFF"/>' if charge else ""
    return f'''<svg xmlns="http://www.w3.org/2000/svg" width="48" height="24" viewBox="0 0 48 24">
<rect x="2" y="3" width="40" height="18" rx="5" fill="none" stroke="#FFFFFF" stroke-width="2.4"/>
<rect x="43.5" y="8.5" width="3" height="7" rx="1.5" fill="#FFFFFF"/>
<rect x="5" y="6" width="{w:.1f}" height="12" rx="3" fill="{col}"/>{bolt}</svg>'''

# ------------------------------------------------------------------ sonidos
def tone(path, parts, rate=22050, vol=0.28):
    frames = []
    for freq, dur in parts:
        n = int(rate * dur)
        for i in range(n):
            env = min(1, i / (rate * 0.004)) * (1 - i / n) ** 2
            frames.append(int(32767 * vol * env * math.sin(2 * math.pi * freq * i / rate)))
    with wave.open(path, "w") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate)
        w.writeframes(b"".join(struct.pack("<h", f) for f in frames))

# ------------------------------------------------------------------ theme.xml
MAIN_XML = '''<?xml version="1.0" encoding="UTF-8"?>
<!--
  DoCashh - tema para R36S (ArkOS, 640x480)
  Hecho a medida para DoCashh. Fuente: Nunito (SIL Open Font License, ver _inc/fonts/OFL-Nunito.txt)
  Recomendado: Menu > Opciones de interfaz > Transicion = Fundido (fade), para el difuminado entre sistemas.
-->
<theme>
  <formatVersion>4</formatVersion>

  <!-- ================= PANTALLA DE SISTEMAS ================= -->
  <view name="system">
    <image name="background" extra="true">
      <origin>0 0</origin>
      <pos>0 0</pos>
      <size>1 1</size>
      <path>./_inc/bg.png</path>
      <zIndex>0</zIndex>
    </image>
    <carousel name="systemcarousel">
      <type>horizontal</type>
      <pos>0 0.13</pos>
      <size>1 0.46</size>
      <color>00000000</color>
      <logoScale>1.18</logoScale>
      <logoSize>0.27 0.36</logoSize>
      <maxLogoCount>3</maxLogoCount>
      <scrollSound>./_inc/move.wav</scrollSound>
      <zIndex>40</zIndex>
    </carousel>
    <image name="logo">
      <path>./_inc/system.png</path>
    </image>
    <text name="systemInfo">
      <pos>0 0.7</pos>
      <size>1 0.06</size>
      <backgroundColor>00000000</backgroundColor>
      <color>F9A8D4</color>
      <fontPath>./_inc/fonts/Nunito-ExtraBold.ttf</fontPath>
      <fontSize>0.042</fontSize>
      <alignment>center</alignment>
      <zIndex>50</zIndex>
    </text>
    <helpsystem name="help">
      <pos>0.04 0.94</pos>
      <fontPath>./_inc/fonts/Nunito-Bold.ttf</fontPath>
      <fontSize>0.034</fontSize>
      <textColor>C9C6D3</textColor>
      <iconColor>C9C6D3</iconColor>
    </helpsystem>
  </view>

  <feature supported="manufacturer">
    <view name="system">
      <text name="docashhSystemName" extra="static">
        <pos>0 0.615</pos>
        <size>1 0.08</size>
        <text>${system.fullName}</text>
        <alignment>center</alignment>
        <fontPath>./_inc/fonts/Nunito-Black.ttf</fontPath>
        <fontSize>0.058</fontSize>
        <color>FFFFFF</color>
        <zIndex>50</zIndex>
      </text>
    </view>
  </feature>

  <!-- ================= RELOJ Y BATERIA ================= -->
  <view name="screen">
    <text name="clock">
      <pos>0.74 0.035</pos>
      <size>0.13 0.06</size>
      <color>FFFFFFFF</color>
      <fontPath>./_inc/fonts/Nunito-ExtraBold.ttf</fontPath>
      <fontSize>0.042</fontSize>
      <alignment>right</alignment>
      <verticalAlignment>center</verticalAlignment>
    </text>
    <batteryIndicator name="batteryIndicator">
      <pos>0.885 0.04</pos>
      <size>0.075 0.05</size>
      <incharge>./_inc/battery/incharge.svg</incharge>
      <full>./_inc/battery/full.svg</full>
      <at75>./_inc/battery/75.svg</at75>
      <at50>./_inc/battery/50.svg</at50>
      <at25>./_inc/battery/25.svg</at25>
      <empty>./_inc/battery/empty.svg</empty>
      <color>FFFFFFFF</color>
    </batteryIndicator>
  </view>

  <!-- ================= LISTA DE JUEGOS ================= -->
  <view name="basic,detailed,video">
    <image name="background" extra="true">
      <origin>0 0</origin>
      <pos>0 0</pos>
      <size>1 1</size>
      <path>./_inc/bg_list.png</path>
    </image>
    <textlist name="gamelist">
      <pos>0.03 0.135</pos>
      <size>0.45 0.76</size>
      <selectorColor>3B2A48FF</selectorColor>
      <selectorHeight>0.058</selectorHeight>
      <selectedColor>FFFFFF</selectedColor>
      <primaryColor>CFCBD9</primaryColor>
      <secondaryColor>F9A8D4</secondaryColor>
      <fontPath>./_inc/fonts/Nunito-ExtraBold.ttf</fontPath>
      <fontSize>0.04</fontSize>
      <lineSpacing>1.45</lineSpacing>
      <alignment>left</alignment>
      <horizontalMargin>0.015</horizontalMargin>
      <forceUppercase>0</forceUppercase>
      <scrollSound>./_inc/move.wav</scrollSound>
    </textlist>
    <helpsystem name="help">
      <pos>0.04 0.94</pos>
      <fontPath>./_inc/fonts/Nunito-Bold.ttf</fontPath>
      <fontSize>0.034</fontSize>
      <textColor>C9C6D3</textColor>
      <iconColor>C9C6D3</iconColor>
    </helpsystem>
  </view>

  <view name="detailed,video">
    <image name="md_image">
      <origin>0.5 0.5</origin>
      <pos>0.7375 0.341</pos>
      <maxSize>0.45 0.385</maxSize>
      <zIndex>30</zIndex>
    </image>
    <video name="md_video">
      <origin>0.5 0.5</origin>
      <pos>0.7375 0.341</pos>
      <maxSize>0.45 0.385</maxSize>
      <delay>1</delay>
      <showSnapshotNoVideo>true</showSnapshotNoVideo>
      <showSnapshotDelay>true</showSnapshotDelay>
      <zIndex>31</zIndex>
    </video>
    <text name="md_name">
      <pos>0.5 0.57</pos>
      <size>0.47 0.06</size>
      <fontPath>./_inc/fonts/Nunito-Black.ttf</fontPath>
      <fontSize>0.045</fontSize>
      <color>FFFFFF</color>
      <alignment>left</alignment>
    </text>
    <text name="md_description">
      <pos>0.5 0.64</pos>
      <size>0.47 0.24</size>
      <fontPath>./_inc/fonts/Nunito-Bold.ttf</fontPath>
      <fontSize>0.03</fontSize>
      <color>B9B5C6</color>
      <alignment>left</alignment>
      <verticalAlignment>top</verticalAlignment>
    </text>
    <text name="md_lbl_rating, md_lbl_releasedate, md_lbl_developer, md_lbl_publisher, md_lbl_genre, md_lbl_players, md_lbl_lastplayed, md_lbl_playcount">
      <pos>1.5 1.5</pos>
    </text>
    <text name="md_developer, md_publisher, md_genre, md_players, md_playcount">
      <pos>1.5 1.5</pos>
    </text>
    <datetime name="md_releasedate, md_lastplayed">
      <pos>1.5 1.5</pos>
    </datetime>
    <rating name="md_rating">
      <pos>1.5 1.5</pos>
    </rating>
  </view>

  <view name="basic">
    <image name="docashhBoxart" extra="true">
      <origin>0.5 0.5</origin>
      <pos>0.7375 0.45</pos>
      <maxSize>0.38 0.5</maxSize>
      <path>./_inc/system.png</path>
    </image>
  </view>

  <view name="grid">
    <image name="background" extra="true">
      <origin>0 0</origin>
      <pos>0 0</pos>
      <size>1 1</size>
      <path>./_inc/bg_list.png</path>
    </image>
    <text name="md_name">
      <pos>0.05 0.13</pos>
      <size>0.9 0.06</size>
      <fontPath>./_inc/fonts/Nunito-Black.ttf</fontPath>
      <fontSize>0.045</fontSize>
      <color>FFFFFF</color>
    </text>
    <helpsystem name="help">
      <pos>0.04 0.94</pos>
      <fontPath>./_inc/fonts/Nunito-Bold.ttf</fontPath>
      <fontSize>0.034</fontSize>
      <textColor>C9C6D3</textColor>
      <iconColor>C9C6D3</iconColor>
    </helpsystem>
  </view>
</theme>
'''

SYS_XML = '''<theme>
	<formatVersion>4</formatVersion>
	<include>./../theme.xml</include>
	<view name="system">
		<image name="background" extra="true">
			<path>./_inc/bg.png</path>
		</image>
		<image name="logo">
			<path>./_inc/system.png</path>
		</image>
	</view>
	<view name="basic,detailed,video,grid">
		<image name="background" extra="true">
			<path>./_inc/bg_list.png</path>
		</image>
	</view>
	<view name="basic">
		<image name="docashhBoxart" extra="true">
			<path>./_inc/system.png</path>
		</image>
	</view>
</theme>
'''

def png(svg, path, w=None, h=None):
    cairosvg.svg2png(bytestring=svg.encode(), write_to=path, output_width=w, output_height=h)

def main():
    if os.path.exists(OUT): shutil.rmtree(OUT)
    inc = os.path.join(OUT, "_inc")
    os.makedirs(os.path.join(inc, "fonts")); os.makedirs(os.path.join(inc, "battery"))
    for f in os.listdir(FONTS):
        shutil.copy(os.path.join(FONTS, f), os.path.join(inc, "fonts", f))
    for name, lvl in [("full", 1), ("75", .75), ("50", .5), ("25", .25), ("empty", .06)]:
        open(os.path.join(inc, "battery", name + ".svg"), "w").write(batt_svg(lvl))
    open(os.path.join(inc, "battery", "incharge.svg"), "w").write(batt_svg(.6, True))
    tone(os.path.join(inc, "move.wav"), [(1320, 0.035)])
    tone(os.path.join(inc, "select.wav"), [(880, 0.05), (1320, 0.07)])
    # fondo y logo por defecto (para sistemas sin carpeta propia)
    png(bg_system_svg("_default"), os.path.join(inc, "bg.png"))
    png(bg_list_svg("_default"), os.path.join(inc, "bg_list.png"))
    png(tile_svg("_default"), os.path.join(inc, "system.png"))
    open(os.path.join(OUT, "theme.xml"), "w").write(MAIN_XML)
    for s in sorted(set(ROMS_DIRS)):
        d = os.path.join(OUT, s, "_inc"); os.makedirs(d)
        open(os.path.join(OUT, s, "theme.xml"), "w").write(SYS_XML)
        png(tile_svg(s), os.path.join(d, "system.png"))
        png(bg_system_svg(s), os.path.join(d, "bg.png"))
        png(bg_list_svg(s), os.path.join(d, "bg_list.png"))
    print("sistemas:", len(set(ROMS_DIRS)))

if __name__ == "__main__":
    main()
