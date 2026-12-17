# © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
"""Genera los iconos y graficos de la interfaz (assets/ui) desde SVG.
Uso: python3 herramientas/generar_iconos.py"""
import io, cairosvg
from PIL import Image, ImageEnhance, ImageFilter
import os, sys
RAIZ=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT=os.path.join(RAIZ,'assets','ui')+'/'
def svgpng(svg, path=None):
    im=Image.open(io.BytesIO(cairosvg.svg2png(bytestring=svg.encode()))).convert('RGBA')
    if path: im.save(OUT+path)
    return im
W,H=640,480
# El fondo de la intro (intro_photo.jpg) se genera con generar_fondo.py

svgpng('''<svg xmlns="http://www.w3.org/2000/svg" width="640" height="480"><defs>
<linearGradient id="h" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#07050A" stop-opacity=".94"/><stop offset=".32" stop-color="#07050A" stop-opacity=".78"/><stop offset=".58" stop-color="#140616" stop-opacity=".35"/><stop offset=".78" stop-color="#07050A" stop-opacity="0"/></linearGradient>
<linearGradient id="v" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#07050A" stop-opacity=".55"/><stop offset=".3" stop-color="#07050A" stop-opacity="0"/><stop offset=".62" stop-color="#07050A" stop-opacity="0"/><stop offset="1" stop-color="#07050A" stop-opacity=".9"/></linearGradient>
</defs><rect width="640" height="480" fill="url(#h)"/><rect width="640" height="480" fill="url(#v)"/></svg>''','intro_shade.png')
svgpng('''<svg xmlns="http://www.w3.org/2000/svg" width="400" height="260"><defs><radialGradient id="o" cx="0.5" cy="0.5" r="0.5">
<stop offset="0" stop-color="#EC4899" stop-opacity=".45"/><stop offset=".55" stop-color="#A855F7" stop-opacity=".2"/><stop offset="1" stop-color="#A855F7" stop-opacity="0"/></radialGradient></defs>
<ellipse cx="200" cy="130" rx="200" ry="130" fill="url(#o)"/></svg>''','orb.png')
title='''<svg xmlns="http://www.w3.org/2000/svg" width="330" height="96"><defs>
<linearGradient id="t" x1="0" y1="0" x2="300" y2="0" gradientUnits="userSpaceOnUse"><stop offset="0" stop-color="#FFE4F1"/><stop offset=".35" stop-color="#F9A8D4"/><stop offset=".65" stop-color="#EC4899"/><stop offset="1" stop-color="#A855F7"/></linearGradient></defs>
<text x="14" y="70" font-family="Nunito" font-weight="900" font-size="64" fill="FILL">DoCashh</text></svg>'''
t=svgpng(title.replace('FILL','url(#t)'))
g=svgpng(title.replace('FILL','#EC4899')).filter(ImageFilter.GaussianBlur(12))
g.putalpha(g.split()[3].point(lambda v:int(v*0.75)))
g.alpha_composite(t); g.save(OUT+'title.png')
svgpng(title.replace('FILL','#FFFFFF'),'title_white.png')
for i,(a,b) in enumerate([('#FDA4CF','#EC4899'),('#E879F9','#A21CAF'),('#C084FC','#7C3AED'),('#F9A8D4','#BE185D')]):
    svgpng(f'''<svg xmlns="http://www.w3.org/2000/svg" width="22" height="22"><defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="{a}"/><stop offset="1" stop-color="{b}"/></linearGradient></defs><rect width="22" height="22" rx="6" fill="url(#g)"/></svg>''',f'sq{i}.png')
svgpng('''<svg xmlns="http://www.w3.org/2000/svg" width="210" height="4"><defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#F472B6"/><stop offset=".5" stop-color="#C026D3"/><stop offset="1" stop-color="#7C3AED"/></linearGradient></defs><rect width="210" height="4" rx="2" fill="url(#g)"/></svg>''','bar.png')
# ---- formas para la interfaz (blancas, se tiñen en el programa)
svgpng('<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64"><circle cx="32" cy="32" r="31.5" fill="#FFFFFF"/></svg>','circle.png')
svgpng('<svg xmlns="http://www.w3.org/2000/svg" width="176" height="176"><rect x="4" y="4" width="168" height="168" rx="26" fill="none" stroke="#FFFFFF" stroke-width="5"/></svg>','ring.png')
gl=svgpng('<svg xmlns="http://www.w3.org/2000/svg" width="220" height="220"><rect x="30" y="30" width="160" height="160" rx="28" fill="#FFFFFF"/></svg>').filter(ImageFilter.GaussianBlur(14)); gl.save(OUT+'glow.png')
# ---- botones redondos
icons={
'music':'<path d="M9 18V5l12-2v13" fill="none" stroke="ICON" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/><circle cx="6" cy="18" r="3" fill="none" stroke="ICON" stroke-width="2.2"/><circle cx="18" cy="16" r="3" fill="none" stroke="ICON" stroke-width="2.2"/>',
'es':'<rect x="3" y="4" width="18" height="13" rx="2" fill="none" stroke="ICON" stroke-width="2.2"/><path d="M8 21h8M12 17v4" stroke="ICON" stroke-width="2.2" stroke-linecap="round"/>',
'reboot':'<path d="M20 12a8 8 0 1 1-2.3-5.6" fill="none" stroke="ICON" stroke-width="2.2" stroke-linecap="round"/><path d="M20 4v5h-5" fill="none" stroke="ICON" stroke-width="2.2" stroke-linecap="round" stroke-linejoin="round"/>',
'power':'<path d="M18.4 6.6a9 9 0 1 1-12.8 0" fill="none" stroke="ICON" stroke-width="2.4" stroke-linecap="round"/><path d="M12 2v10" stroke="ICON" stroke-width="2.4" stroke-linecap="round"/>',
}
btn={'music':('#FF7AA8','#D62F6B','#FFFFFF'),'es':('#74AAFF','#2259D6','#FFFFFF'),'reboot':('#4BE6D2','#0E8F82','#FFFFFF'),'power':('#3A3D47','#22242A','#F87171')}
for k,(a,b,ic) in btn.items():
    svgpng(f'''<svg xmlns="http://www.w3.org/2000/svg" width="112" height="112"><defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="{a}"/><stop offset="1" stop-color="{b}"/></linearGradient></defs>
<circle cx="56" cy="56" r="55" fill="url(#g)"/><g transform="translate(32,32) scale(2)">{icons[k].replace("ICON",ic)}</g></svg>''',f'btn_{k}.png')
# ---- iconos chicos blancos (para la burbuja y el reproductor)
small={
'note':icons['music'],
'speaker':'<path d="M4 9v6h4l5 4V5L8 9z" fill="ICON"/><path d="M16.5 8.5a5 5 0 0 1 0 7M19 6a8.5 8.5 0 0 1 0 12" fill="none" stroke="ICON" stroke-width="2" stroke-linecap="round"/>',
'battery':'<rect x="2" y="7" width="17" height="10" rx="2.5" fill="none" stroke="ICON" stroke-width="2"/><rect x="20" y="10" width="2" height="4" rx="1" fill="ICON"/><rect x="4.5" y="9.5" width="3.5" height="5" rx="1" fill="#FF453A"/>',
'moon':'<path d="M20 14.5A8.5 8.5 0 0 1 9.5 4a8.5 8.5 0 1 0 10.5 10.5z" fill="#FACC15"/>',
'play':'<path d="M7 4l13 8-13 8z" fill="ICON"/>',
'pause':'<rect x="6" y="4" width="4" height="16" rx="1" fill="ICON"/><rect x="14" y="4" width="4" height="16" rx="1" fill="ICON"/>',
'next':'<path d="M5 4l10 8-10 8z" fill="ICON"/><rect x="16.5" y="4" width="2.5" height="16" rx="1" fill="ICON"/>',
'prev':'<path d="M19 20L9 12l10-8z" fill="ICON"/><rect x="5" y="4" width="2.5" height="16" rx="1" fill="ICON"/>',
'game':'<rect x="2" y="7" width="20" height="12" rx="4" fill="none" stroke="ICON" stroke-width="2"/><path d="M7 11v4M5 13h4" stroke="ICON" stroke-width="2" stroke-linecap="round"/><circle cx="16" cy="12" r="1.2" fill="ICON"/><circle cx="18" cy="14" r="1.2" fill="ICON"/>',
}
for k,v in small.items():
    svgpng(f'<svg xmlns="http://www.w3.org/2000/svg" width="48" height="48" viewBox="0 0 24 24">{v.replace("ICON","#FFFFFF")}</svg>',f'ic_{k}.png')
# ---- disco del reproductor
svgpng('''<svg xmlns="http://www.w3.org/2000/svg" width="200" height="200"><circle cx="100" cy="100" r="98" fill="#0E0F12"/>
<circle cx="100" cy="100" r="84" fill="none" stroke="#24262C" stroke-width="2"/><circle cx="100" cy="100" r="72" fill="none" stroke="#24262C" stroke-width="2"/>
<circle cx="100" cy="100" r="60" fill="none" stroke="#24262C" stroke-width="2"/><circle cx="100" cy="100" r="40" fill="#E9457A"/>
<path d="M100 60 A40 40 0 0 1 140 100 L100 100 Z" fill="#FF8A3D"/><circle cx="100" cy="100" r="6" fill="#0E0F12"/></svg>''','disc.png')
# ---- fondo del reproductor
svgpng('''<svg xmlns="http://www.w3.org/2000/svg" width="640" height="480"><defs>
<radialGradient id="a" cx="0.2" cy="0.1" r="0.8"><stop offset="0" stop-color="#FF7AA8" stop-opacity=".45"/><stop offset=".6" stop-color="#C026D3" stop-opacity=".15"/><stop offset="1" stop-color="#C026D3" stop-opacity="0"/></radialGradient>
<radialGradient id="b" cx="0.95" cy="1" r="0.6"><stop offset="0" stop-color="#7C3AED" stop-opacity=".3"/><stop offset="1" stop-color="#7C3AED" stop-opacity="0"/></radialGradient></defs>
<rect width="640" height="480" fill="#141218"/><rect width="640" height="480" fill="url(#a)"/><rect width="640" height="480" fill="url(#b)"/></svg>''','bg_music.png')
# ---- tarjeta de favoritos y botones extra
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import generar_tema_es as bt
bt.INFO['docashh_favs']=("FAVORITOS","Tus juegos","#FBBF24","#DB2777")
bt.CAT['docashh_favs']='star'
bt.png(bt.tile_svg('docashh_favs'), OUT+'docashh_favs_system.png', 320, 320)
bt.png(bt.bg_system_svg('docashh_favs'), OUT+'docashh_favs_bg.png')
bt.png(bt.bg_list_svg('docashh_favs'), OUT+'docashh_favs_bg_list.png')
icons={
'search':'<circle cx="10.5" cy="10.5" r="6.5" fill="none" stroke="ICON" stroke-width="2.4"/><path d="M15.5 15.5L21 21" stroke="ICON" stroke-width="2.6" stroke-linecap="round"/>',
'settings':'<circle cx="12" cy="12" r="3" fill="none" stroke="ICON" stroke-width="2.2"/><path d="M19.4 15a1.7 1.7 0 0 0 .3 1.8l.1.1a2 2 0 1 1-2.8 2.8l-.1-.1a1.7 1.7 0 0 0-2.8 1.2V21a2 2 0 1 1-4 0v-.1a1.7 1.7 0 0 0-2.8-1.2l-.1.1a2 2 0 1 1-2.8-2.8l.1-.1A1.7 1.7 0 0 0 3 14.1H3a2 2 0 1 1 0-4h.1A1.7 1.7 0 0 0 4.6 9l-.1-.1a2 2 0 1 1 2.8-2.8l.1.1A1.7 1.7 0 0 0 10 4.6V4.5a2 2 0 1 1 4 0v.1a1.7 1.7 0 0 0 2.8 1.2l.1-.1a2 2 0 1 1 2.8 2.8l-.1.1a1.7 1.7 0 0 0 1.2 2.8h.1a2 2 0 1 1 0 4h-.1a1.7 1.7 0 0 0-1.4.6z" fill="none" stroke="ICON" stroke-width="2" stroke-linejoin="round"/>',
}
btn={'search':('#FCD34D','#F59E0B','#FFFFFF'),'settings':('#C4B5FD','#7C3AED','#FFFFFF')}
for k,(a,b,ic) in btn.items():
    svgpng(f'''<svg xmlns="http://www.w3.org/2000/svg" width="112" height="112"><defs><linearGradient id="g" x1="0" y1="0" x2="1" y2="1"><stop offset="0" stop-color="{a}"/><stop offset="1" stop-color="{b}"/></linearGradient></defs>
<circle cx="56" cy="56" r="55" fill="url(#g)"/><g transform="translate(32,32) scale(2)">{icons[k].replace("ICON",ic)}</g></svg>''',f'btn_{k}.png')
small={'star':'<path d="M12 3l2.8 5.7 6.2.9-4.5 4.4 1 6.2L12 17.3 6.5 20.2l1-6.2L3 9.6l6.2-.9z" fill="ICON" stroke="ICON" stroke-width="1" stroke-linejoin="round"/>',
       'search':icons['search'], 'back':'<path d="M20 12H5M11 5l-7 7 7 7" fill="none" stroke="ICON" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"/>',
       'chev_l':'<path d="M15 5l-7 7 7 7" fill="none" stroke="ICON" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"/>',
       'chev_r':'<path d="M9 5l7 7-7 7" fill="none" stroke="ICON" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"/>'}
for k,v in small.items():
    svgpng(f'<svg xmlns="http://www.w3.org/2000/svg" width="48" height="48" viewBox="0 0 24 24">{v.replace("ICON","#FFFFFF")}</svg>',f'ic_{k}.png')


print('iconos listos en', OUT)
