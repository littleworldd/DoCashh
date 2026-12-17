// © 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados. Prohibida su copia o uso sin autorización. Ver LICENSE.
#define _GNU_SOURCE
/*
 * DoCashh - interfaz propia para la consola R36S (ArkOS)
 * Copyright (c) 2026 Juan Pablo Caro Carrasco. Todos los derechos reservados.
 * SPDX-License-Identifier: LicenseRef-Propietario (ver LICENSE)
 *
 * C99 + SDL2 (SDL2_image, SDL2_ttf, SDL2_mixer). Pantalla 640x480, aarch64.
 *
 * Pantallas: intro animada, inicio (seguir jugando + favoritos), consolas, lista de juegos
 * con caratulas, favoritos, buscador con teclado QWERTY, reproductor de musica, ajustes,
 * informacion del sistema y menu de pausa.
 * Audio: motor propio (dr_mp3 + mezcla de efectos) que escribe PCM a aplay por una tuberia,
 *        para compartir la tarjeta de sonido con RetroArch a traves de dmix.
 * En el juego: SELECT+Y pausa (guarda estado y abre el menu DoCashh), SELECT+izq/der cambia
 *        la cancion. En ports de PC: SELECT+X musica, SELECT+arriba/abajo volumen,
 *        mantener SELECT+Y sale.
 * Los juegos se abren con los mismos comandos de /etc/emulationstation/es_systems.cfg.
 */
#include <SDL.h>
#include <SDL_image.h>
#include <SDL_ttf.h>
#include <SDL_mixer.h>
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"
#include <ctype.h>
#include <dlfcn.h>
#include <dirent.h>
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <sys/statvfs.h>
#include <ifaddrs.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define W 640
#define H 480
#define MAXSYS 200

/* ------------------------------------------------------------------ rutas */
static char g_exe[PATH_MAX], g_app[PATH_MAX], g_roms[PATH_MAX], g_escfg[PATH_MAX], g_esinput[PATH_MAX], g_theme[PATH_MAX];
static FILE *g_log;
static Uint32 last_input; /* ultima vez que se toco un boton (para el apagado automatico) */
static char last_sys[64], last_rom[PATH_MAX], last_name[160], last_img[PATH_MAX]; /* ultimo juego abierto */
static void save_last(void);
/* colores del tema (se cambian en Ajustes) */
static Uint32 ACC = 0xE9457A, ACC_L = 0xFF7AA8, ACC_R = 0x2FD4E8, ACC_T = 0xF9A8D4;
static int theme_idx = 0;
static const char *THEME_NAME[5] = {"DoCashh", "Celeste", "Violeta", "Verde", "Naranja"};
static const Uint32 THEMES[5][4] = {{0xE9457A, 0xFF7AA8, 0x2FD4E8, 0xF9A8D4}, {0x0EA5E9, 0x7DD3FC, 0x38BDF8, 0xBAE6FD},
    {0x8B5CF6, 0xC4B5FD, 0xA78BFA, 0xDDD6FE}, {0x10B981, 0x6EE7B7, 0x34D399, 0xA7F3D0}, {0xF97316, 0xFDBA74, 0xFB923C, 0xFED7AA}};
static void apply_theme(int i) { if (i < 0 || i > 4) i = 0; theme_idx = i; ACC = THEMES[i][0]; ACC_L = THEMES[i][1]; ACC_R = THEMES[i][2]; ACC_T = THEMES[i][3]; }
static void LOG(const char *fmt, ...) {
    if (!g_log) return;
    va_list ap; va_start(ap, fmt); vfprintf(g_log, fmt, ap); va_end(ap);
    fputc('\n', g_log); fflush(g_log);
}

static SDL_Window *win;
static SDL_Renderer *ren;
static int g_quit = 0;

/* ------------------------------------------------------------- utilidades */
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static float ease_out(float t) { t = clampf(t, 0, 1); return 1 - (1 - t) * (1 - t) * (1 - t); }
static float ease_back(float t) { t = clampf(t, 0, 1); float c1 = 1.70158f, c3 = c1 + 1; return 1 + c3 * powf(t - 1, 3) + c1 * powf(t - 1, 2); }
static float approach(float cur, float target, float dt, float speed) { return lerpf(cur, target, 1 - expf(-speed * dt)); }

static char *read_file(const char *path, long *len) {
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *b = malloc(n + 1); if (!b) { fclose(f); return NULL; }
    n = (long)fread(b, 1, n, f); b[n] = 0; fclose(f);
    if (len) *len = n; return b;
}
/* copia el contenido de <tag>...</tag> que aparece en [s, end) */
static int xml_tag(const char *s, const char *end, const char *tag, char *out, size_t n) {
    char open[64], close[64];
    snprintf(open, sizeof open, "<%s>", tag); snprintf(close, sizeof close, "</%s>", tag);
    const char *a = strstr(s, open); if (!a || a >= end) { out[0] = 0; return 0; }
    a += strlen(open);
    const char *b = strstr(a, close); if (!b || b > end) { out[0] = 0; return 0; }
    size_t l = (size_t)(b - a); if (l >= n) l = n - 1;
    memcpy(out, a, l); out[l] = 0;
    char *p = out; while (*p && isspace((unsigned char)*p)) p++;
    memmove(out, p, strlen(p) + 1);
    l = strlen(out); while (l && isspace((unsigned char)out[l - 1])) out[--l] = 0;
    /* entidades basicas */
    const char *ents[][2] = {{"&amp;", "&"}, {"&apos;", "'"}, {"&quot;", "\""}, {"&lt;", "<"}, {"&gt;", ">"}};
    for (int e = 0; e < 5; e++) {
        char *q;
        while ((q = strstr(out, ents[e][0]))) {
            size_t el = strlen(ents[e][0]);
            q[0] = ents[e][1][0];
            memmove(q + 1, q + el, strlen(q + el) + 1);
        }
    }
    return 1;
}
static int attr(const char *s, const char *name, char *out, size_t n) {
    char key[64]; snprintf(key, sizeof key, "%s=\"", name);
    const char *a = strstr(s, key); if (!a) { out[0] = 0; return 0; }
    a += strlen(key); const char *b = strchr(a, '"'); if (!b) { out[0] = 0; return 0; }
    size_t l = (size_t)(b - a); if (l >= n) l = n - 1; memcpy(out, a, l); out[l] = 0; return 1;
}
static int has_ext(const char *file, const char *exts) {
    const char *dot = strrchr(file, '.'); if (!dot) return 0;
    char e[32]; snprintf(e, sizeof e, "%s", dot);
    const char *p = exts;
    while (*p) {
        while (*p == ' ') p++;
        const char *q = p; while (*q && *q != ' ') q++;
        if ((size_t)(q - p) == strlen(e) && strncasecmp(p, e, q - p) == 0) return 1;
        p = q;
    }
    return 0;
}
static int skip_dir(const char *d) {
    static const char *skip[] = {"downloaded_images", "downloaded_videos", "media", "snap", "boxart", "cartart", "wheel",
        "images", "videos", "backup", "logs_arrm", "savestates", "cheats", "manuals", "fbneo", "fba", "mame2003-plus",
        "mame", "cfg", "hi", "nvram", "controls", "ppsspp", "docashh", "slot2", NULL};
    if (d[0] == '.') return 1;
    for (int i = 0; skip[i]; i++) if (strcasecmp(d, skip[i]) == 0) return 1;
    return 0;
}
static void basename_noext(const char *path, char *out, size_t n) {
    const char *b = strrchr(path, '/'); b = b ? b + 1 : path;
    snprintf(out, n, "%s", b);
    char *dot = strrchr(out, '.'); if (dot && dot != out) *dot = 0;
}
static void clean_name(char *s) {
    /* quita "(USA)", "[!]" etc del final */
    for (;;) {
        size_t l = strlen(s); while (l && s[l - 1] == ' ') s[--l] = 0;
        if (l && (s[l - 1] == ')' || s[l - 1] == ']')) {
            char open = s[l - 1] == ')' ? '(' : '[';
            char *o = strrchr(s, open);
            if (o && o != s) { *o = 0; continue; }
        }
        break;
    }
}
static int has_cjk(const char *s) { for (; *s; s++) if ((unsigned char)*s >= 0xE0) return 1; return 0; }

/* ------------------------------------------------------------ texto/fuentes */
typedef struct { int weight, size; TTF_Font *f; } FontSlot;
static FontSlot fonts[24]; static int nfonts;
static const char *FONTFILES[3] = {"Nunito-Bold.ttf", "Nunito-ExtraBold.ttf", "Nunito-Black.ttf"};
enum { BOLD = 0, XBOLD = 1, BLACK = 2 };
static TTF_Font *font(int weight, int size) {
    for (int i = 0; i < nfonts; i++) if (fonts[i].weight == weight && fonts[i].size == size) return fonts[i].f;
    if (nfonts >= 24) return fonts[0].f;
    char p[PATH_MAX]; snprintf(p, sizeof p, "%s/assets/fonts/%s", g_app, FONTFILES[weight]);
    TTF_Font *f = TTF_OpenFont(p, size);
    if (!f) { LOG("fuente: %s", TTF_GetError()); return NULL; }
    fonts[nfonts].weight = weight; fonts[nfonts].size = size; fonts[nfonts].f = f; nfonts++;
    return f;
}
typedef struct { char key[320]; SDL_Texture *t; int w, h; Uint32 used; } TxtSlot;
#define TXT_N 256
static TxtSlot txt[TXT_N];
static Uint32 g_frame;
static SDL_Texture *text_tex(int weight, int size, const char *s, int *w, int *h) {
    if (!s || !*s) { *w = *h = 0; return NULL; }
    char key[320]; snprintf(key, sizeof key, "%d|%d|%s", weight, size, s);
    int free_i = -1, old_i = 0;
    for (int i = 0; i < TXT_N; i++) {
        if (txt[i].t && strcmp(txt[i].key, key) == 0) { txt[i].used = g_frame; *w = txt[i].w; *h = txt[i].h; return txt[i].t; }
        if (!txt[i].t && free_i < 0) free_i = i;
        if (txt[i].used < txt[old_i].used) old_i = i;
    }
    int i = free_i >= 0 ? free_i : old_i;
    if (txt[i].t) SDL_DestroyTexture(txt[i].t);
    txt[i].t = NULL;
    TTF_Font *f = font(weight, size); if (!f) { *w = *h = 0; return NULL; }
    SDL_Color white = {255, 255, 255, 255};
    SDL_Surface *sf = TTF_RenderUTF8_Blended(f, s, white);
    if (!sf) { *w = *h = 0; return NULL; }
    txt[i].t = SDL_CreateTextureFromSurface(ren, sf);
    txt[i].w = sf->w; txt[i].h = sf->h; SDL_FreeSurface(sf);
    snprintf(txt[i].key, sizeof txt[i].key, "%s", key); txt[i].used = g_frame;
    *w = txt[i].w; *h = txt[i].h; return txt[i].t;
}
/* align: 0 izq, 1 centro, 2 der. y = linea superior */
static int text(int weight, int size, const char *s, int x, int y, Uint32 rgb, int alpha, int align) {
    int w, h; SDL_Texture *t = text_tex(weight, size, s, &w, &h); if (!t) return 0;
    if (align == 1) x -= w / 2; else if (align == 2) x -= w;
    SDL_SetTextureColorMod(t, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
    SDL_SetTextureAlphaMod(t, (Uint8)clampf((float)alpha, 0, 255));
    SDL_Rect d = {x, y, w, h}; SDL_RenderCopy(ren, t, NULL, &d);
    return w;
}
/* texto con zoom suave (sc ~1.0-1.06); crece desde el borde alineado y centrado en vertical */
static int text_sc(int weight, int size, const char *s, int x, int y, Uint32 rgb, int alpha, int align, float sc) {
    if (sc < 1.005f) return text(weight, size, s, x, y, rgb, alpha, align);
    int w, h; SDL_Texture *t = text_tex(weight, size, s, &w, &h); if (!t) return 0;
    float sw = w * sc, sh = h * sc; float fx = (float)x;
    if (align == 1) fx -= sw / 2; else if (align == 2) fx -= sw;
    SDL_SetTextureColorMod(t, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
    SDL_SetTextureAlphaMod(t, (Uint8)clampf((float)alpha, 0, 255));
    SDL_Rect d = {(int)lroundf(fx), (int)lroundf(y + h / 2.0f - sh / 2), (int)lroundf(sw), (int)lroundf(sh)};
    SDL_RenderCopy(ren, t, NULL, &d);
    return (int)sw;
}
static float zoom_at(int i, float hl, float amount) { float d = fabsf(i - hl); return d >= 1 ? 1.0f : 1.0f + amount * (1 - d); }
static int text_w(int weight, int size, const char *s) { int w = 0, h = 0; TTF_Font *f = font(weight, size); if (f) TTF_SizeUTF8(f, s, &w, &h); return w; }
static void fit_text(int weight, int size, const char *s, int maxw, char *out, size_t n) {
    snprintf(out, n, "%s", s);
    if (text_w(weight, size, out) <= maxw) return;
    size_t l = strlen(out);
    while (l > 1) {
        l--; while (l > 0 && ((unsigned char)out[l] & 0xC0) == 0x80) l--;
        out[l] = 0;
        char tmp[512]; snprintf(tmp, sizeof tmp, "%s…", out);
        if (text_w(weight, size, tmp) <= maxw) { snprintf(out, n, "%s", tmp); return; }
    }
}

/* ---------------------------------------------------------------- imagenes */
typedef struct { char path[PATH_MAX]; SDL_Texture *t; int w, h; Uint32 color; int missing; Uint32 used; } ImgSlot;
#define IMG_N 320
static ImgSlot imgs[IMG_N]; static int nimgs;
static ImgSlot *img_slot(const char *path) {
    for (int i = 0; i < nimgs; i++) if (strcmp(imgs[i].path, path) == 0) { imgs[i].used = SDL_GetTicks(); return &imgs[i]; }
    int i;
    if (nimgs < IMG_N) i = nimgs++;
    else { /* se descarta la que lleva mas tiempo sin usarse */
        i = 0; for (int k = 1; k < IMG_N; k++) if (imgs[k].used < imgs[i].used) i = k;
        if (imgs[i].t) SDL_DestroyTexture(imgs[i].t);
    }
    memset(&imgs[i], 0, sizeof imgs[i]);
    snprintf(imgs[i].path, sizeof imgs[i].path, "%s", path); imgs[i].used = SDL_GetTicks();
    SDL_Surface *s = IMG_Load(path);
    if (!s) { imgs[i].missing = 1; return &imgs[i]; }
    /* color de acento: pixel de la esquina superior izquierda del degradado */
    SDL_Surface *c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_RGBA32, 0);
    if (c) {
        int px = c->w / 6, py = c->h / 6;
        Uint8 *p = (Uint8 *)c->pixels + py * c->pitch + px * 4;
        imgs[i].color = ((Uint32)p[0] << 16) | ((Uint32)p[1] << 8) | p[2];
        SDL_FreeSurface(c);
    }
    imgs[i].t = SDL_CreateTextureFromSurface(ren, s);
    imgs[i].w = s->w; imgs[i].h = s->h; SDL_FreeSurface(s);
    if (imgs[i].t) SDL_SetTextureBlendMode(imgs[i].t, SDL_BLENDMODE_BLEND);
    return &imgs[i];
}
static void img_forget(const char *path) { /* para volver a leer una imagen que recien aparecio en disco */
    for (int i = 0; i < nimgs; i++) if (!strcmp(imgs[i].path, path)) {
        if (imgs[i].t) SDL_DestroyTexture(imgs[i].t);
        imgs[i].t = NULL; imgs[i].path[0] = 0; imgs[i].missing = 0; imgs[i].used = 0;
    }
}
static ImgSlot *ui(const char *name) { char p[PATH_MAX]; snprintf(p, sizeof p, "%s/assets/ui/%s", g_app, name); return img_slot(p); }
static void draw_img(ImgSlot *im, float cx, float cy, float w, float h, int alpha, Uint32 tint) {
    if (!im || !im->t) return;
    SDL_SetTextureColorMod(im->t, (tint >> 16) & 255, (tint >> 8) & 255, tint & 255);
    SDL_SetTextureAlphaMod(im->t, (Uint8)clampf((float)alpha, 0, 255));
    SDL_Rect d = {(int)lroundf(cx - w / 2), (int)lroundf(cy - h / 2), (int)lroundf(w), (int)lroundf(h)};
    SDL_RenderCopy(ren, im->t, NULL, &d);
}
static int bg_anim_flag(void);
/* fondo "respirando": dos luces suaves que se mueven muy lento detras del contenido */
static void bg_orbs(void) {
    if (!bg_anim_flag()) return;
    float t = SDL_GetTicks() / 1000.0f;
    ImgSlot *o = ui("orb.png");
    draw_img(o, W * 0.28f + 70 * sinf(t * 0.13f), H * 0.38f + 45 * cosf(t * 0.11f), 560, 360, (int)(60 + 25 * sinf(t * 0.4f)), 0xFFFFFF);
    draw_img(o, W * 0.78f + 60 * cosf(t * 0.09f), H * 0.78f + 35 * sinf(t * 0.12f), 520, 330, (int)(45 + 20 * cosf(t * 0.33f)), 0xC4B5FD);
}
static void draw_img_rot(ImgSlot *im, float cx, float cy, float w, float h, double ang) {
    if (!im || !im->t) return;
    SDL_SetTextureColorMod(im->t, 255, 255, 255); SDL_SetTextureAlphaMod(im->t, 255);
    SDL_Rect d = {(int)(cx - w / 2), (int)(cy - h / 2), (int)w, (int)h};
    SDL_RenderCopyEx(ren, im->t, NULL, &d, ang, NULL, SDL_FLIP_NONE);
}
static void clear_caches(void) {
    for (int i = 0; i < TXT_N; i++) { if (txt[i].t) SDL_DestroyTexture(txt[i].t); txt[i].t = NULL; txt[i].key[0] = 0; }
    for (int i = 0; i < nimgs; i++) if (imgs[i].t) SDL_DestroyTexture(imgs[i].t);
    nimgs = 0;
}
/* rectangulo redondeado relleno usando el circulo blanco como esquinas */
static void rrect(int x, int y, int w, int h, int r, Uint32 rgb, int alpha) {
    if (w <= 0 || h <= 0) return;
    if (r * 2 > h) r = h / 2; if (r * 2 > w) r = w / 2;
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, (Uint8)clampf((float)alpha, 0, 255));
    SDL_Rect a = {x + r, y, w - 2 * r, h}; SDL_RenderFillRect(ren, &a);
    SDL_Rect b = {x, y + r, r, h - 2 * r}; SDL_RenderFillRect(ren, &b);
    SDL_Rect c = {x + w - r, y + r, r, h - 2 * r}; SDL_RenderFillRect(ren, &c);
    ImgSlot *ci = ui("circle.png"); if (!ci->t) return;
    SDL_SetTextureColorMod(ci->t, (rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255);
    SDL_SetTextureAlphaMod(ci->t, (Uint8)clampf((float)alpha, 0, 255));
    int hw = ci->w / 2, hh = ci->h / 2;
    SDL_Rect s1 = {0, 0, hw, hh}, d1 = {x, y, r, r};
    SDL_Rect s2 = {hw, 0, hw, hh}, d2 = {x + w - r, y, r, r};
    SDL_Rect s3 = {0, hh, hw, hh}, d3 = {x, y + h - r, r, r};
    SDL_Rect s4 = {hw, hh, hw, hh}, d4 = {x + w - r, y + h - r, r, r};
    SDL_RenderCopy(ren, ci->t, &s1, &d1); SDL_RenderCopy(ren, ci->t, &s2, &d2);
    SDL_RenderCopy(ren, ci->t, &s3, &d3); SDL_RenderCopy(ren, ci->t, &s4, &d4);
}
static void keycap(int x, int y, const char *label, const char *what) {
    int w = text_w(BLACK, 11, label); int cw = w + 10 < 20 ? 20 : w + 10;
    rrect(x, y, cw, 20, 10, 0xE8EAED, 255);
    text(BLACK, 11, label, x + cw / 2, y + 3, 0x1E1F24, 255, 1);
    text(BOLD, 13, what, x + cw + 6, y + 1, 0xC9CCD3, 255, 0);
}
static int keycap_w(const char *label, const char *what) {
    int w = text_w(BLACK, 11, label); int cw = w + 10 < 20 ? 20 : w + 10;
    return cw + 6 + text_w(BOLD, 13, what);
}
static void hints(const char *items[][2], int n, int right_x, int y) {
    int x = right_x;
    for (int i = n - 1; i >= 0; i--) { x -= keycap_w(items[i][0], items[i][1]); keycap(x, y, items[i][0], items[i][1]); x -= 16; }
}

/* ---------------------------------------------------------------- sistemas */
typedef struct {
    char name[64], fullname[128], path[PATH_MAX], ext[512], cmd[1024], theme[64], emu[64], core[64], title[96];
    int count; Uint32 color; int virt; /* virt: 1 = favoritos */
} Sys;
static Sys sys[MAXSYS]; static int nsys;
/* sistemas que no son juegos (ajustes y herramientas de ArkOS): no cuentan como "seguir jugando" ni favoritos */
static int is_tool_theme(const char *th) {
    static const char *t[] = {"options", "tools", "setup", "retropie", "settings", "system", "retroarch", NULL};
    for (int i = 0; t[i]; i++) if (!strcmp(th, t[i])) return 1;
    return 0;
}
static int is_tool_sys(const Sys *y) { return is_tool_theme(y->theme) || !strncmp(y->path, "/opt/system", 11) || !strncmp(y->path, "/opt/cmds", 9); }

static const char *pretty_title(const char *theme, const char *full) {
    static const char *map[][2] = {
        {"gba", "Game Boy Advance"}, {"gb", "Game Boy"}, {"gbc", "Game Boy Color"}, {"nes", "Nintendo (NES)"},
        {"snes", "Super Nintendo"}, {"n64", "Nintendo 64"}, {"nds", "Nintendo DS"}, {"psx", "PlayStation"},
        {"psp", "PSP"}, {"megadrive", "Mega Drive"}, {"genesis", "Genesis"}, {"mastersystem", "Master System"},
        {"gamegear", "Game Gear"}, {"neogeo", "Neo Geo"}, {"cps1", "Arcade · Capcom CPS1"}, {"cps2", "Arcade · Capcom CPS2"},
        {"cps3", "Arcade · Capcom CPS3"}, {"pcengine", "PC Engine"}, {"dreamcast", "Dreamcast"}, {"ports", "Ports de PC"},
        {"options", "Ajustes de ArkOS"}, {"tools", "Herramientas"}, {"arcade", "Arcade"}, {"mame", "MAME"}, {NULL, NULL}};
    for (int i = 0; map[i][0]; i++) if (strcmp(map[i][0], theme) == 0) return map[i][1];
    const char *d = strstr(full, " - "); return d ? d + 3 : full;
}
typedef struct { char **v; int n, cap; } StrList;
static void sl_add(StrList *l, const char *s) {
    if (l->n == l->cap) { l->cap = l->cap ? l->cap * 2 : 256; l->v = realloc(l->v, sizeof(char *) * l->cap); }
    l->v[l->n++] = strdup(s);
}
static void sl_free(StrList *l) { for (int i = 0; i < l->n; i++) free(l->v[i]); free(l->v); memset(l, 0, sizeof *l); }
static void scan_dir(const char *dir, const char *exts, int depth, StrList *out, int count_only, int *count) {
    DIR *d = opendir(dir); if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_MAX]; snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        struct stat st; if (stat(p, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 2 && !skip_dir(e->d_name)) scan_dir(p, exts, depth + 1, out, count_only, count);
        } else if (has_ext(e->d_name, exts)) {
            if (strcasecmp(e->d_name, "DoCashh.sh") == 0) continue;
            if (count) (*count)++;
            if (!count_only && out) sl_add(out, p);
        }
    }
    closedir(d);
}
static void tile_path(const char *theme, const char *file, char *out, size_t n) {
    if (!strncmp(theme, "docashh_", 8)) { snprintf(out, n, "%s/assets/ui/%s_%s", g_app, theme, file); return; }
    snprintf(out, n, "%s/%s/_inc/%s", g_theme, theme, file);
    if (access(out, R_OK) != 0) snprintf(out, n, "%s/_inc/%s", g_theme, file);
}
static void load_systems(void) {
    long len; char *s = read_file(g_escfg, &len);
    if (!s) { LOG("no pude leer %s", g_escfg); return; }
    char *p = s;
    while ((p = strstr(p, "<system>")) && nsys < MAXSYS) {
        char *end = strstr(p, "</system>"); if (!end) break;
        Sys *y = &sys[nsys]; memset(y, 0, sizeof *y);
        xml_tag(p, end, "name", y->name, sizeof y->name);
        xml_tag(p, end, "fullname", y->fullname, sizeof y->fullname);
        xml_tag(p, end, "path", y->path, sizeof y->path);
        xml_tag(p, end, "extension", y->ext, sizeof y->ext);
        xml_tag(p, end, "command", y->cmd, sizeof y->cmd);
        xml_tag(p, end, "theme", y->theme, sizeof y->theme);
        if (!y->theme[0]) snprintf(y->theme, sizeof y->theme, "%s", y->name);
        char *em = strstr(p, "<emulator name=\"");
        if (em && em < end) {
            attr(em, "name", y->emu, sizeof y->emu);
            char *eend = strstr(em, "</emulator>");
            char core[64];
            if (eend && eend < end && xml_tag(em, eend, "core", core, sizeof core)) snprintf(y->core, sizeof y->core, "%s", core);
        }
        if (!y->emu[0]) snprintf(y->emu, sizeof y->emu, "retroarch");
        size_t pl = strlen(y->path); while (pl > 1 && y->path[pl - 1] == '/') y->path[--pl] = 0;
        /* /roms/... -> la carpeta real de roms */
        if (strncmp(y->path, "/roms/", 6) == 0 && strcmp(g_roms, "/roms") != 0) {
            char tmp[PATH_MAX]; snprintf(tmp, sizeof tmp, "%s/%s", g_roms, y->path + 6); snprintf(y->path, sizeof y->path, "%s", tmp);
        }
        snprintf(y->title, sizeof y->title, "%s", pretty_title(y->theme, y->fullname));
        int dup = 0;
        for (int i = 0; i < nsys; i++) if (strcmp(sys[i].path, y->path) == 0) dup = 1;
        if (!dup) { scan_dir(y->path, y->ext, 0, NULL, 1, &y->count); }
        if (!dup && y->count > 0) {
            LOG("sistema %s (%s) %d juegos", y->theme, y->path, y->count);
            nsys++;
        }
        p = end + 9;
    }
    free(s);
    /* orden: primero los mas conocidos, despues alfabetico */
    static const char *pri[] = {"gba", "snes", "nes", "megadrive", "psx", "gbc", "gb", "n64", "nds", "psp", "neogeo",
        "cps1", "cps2", "cps3", "arcade", "mame", "gamegear", "mastersystem", "pcengine", "dreamcast", "ports", NULL};
    for (int i = 0; i < nsys; i++) for (int j = i + 1; j < nsys; j++) {
        int pi = 100, pj = 100;
        for (int k = 0; pri[k]; k++) { if (!strcmp(pri[k], sys[i].theme)) pi = k; if (!strcmp(pri[k], sys[j].theme)) pj = k; }
        if (!strcmp(sys[i].theme, "options")) pi = 200; if (!strcmp(sys[j].theme, "options")) pj = 200;
        if (pj < pi || (pi == pj && strcasecmp(sys[j].title, sys[i].title) < 0)) { Sys t = sys[i]; sys[i] = sys[j]; sys[j] = t; }
    }
}

/* ----------------------------------------------------------------- juegos */
typedef struct { char path[PATH_MAX]; char name[160]; char shown[200]; char img[PATH_MAX]; int sys; } Game;
/* ---------------------------------------------------------------- caratulas */
/* Busca la caratula en las carpetas que usan los scrapers; si no hay, DoCashh la baja de
   thumbnails.libretro.com (las mismas que usa RetroArch) y la guarda en docashh/caratulas. */
static const char *lr_db(const char *theme) {
    static const char *m[][2] = {{"gba", "Nintendo - Game Boy Advance"}, {"gb", "Nintendo - Game Boy"}, {"gbc", "Nintendo - Game Boy Color"},
        {"nes", "Nintendo - Nintendo Entertainment System"}, {"famicom", "Nintendo - Nintendo Entertainment System"},
        {"snes", "Nintendo - Super Nintendo Entertainment System"}, {"sfc", "Nintendo - Super Nintendo Entertainment System"},
        {"n64", "Nintendo - Nintendo 64"}, {"nds", "Nintendo - Nintendo DS"}, {"virtualboy", "Nintendo - Virtual Boy"},
        {"pokemini", "Nintendo - Pokemon Mini"}, {"psx", "Sony - PlayStation"}, {"psp", "Sony - PlayStation Portable"},
        {"megadrive", "Sega - Mega Drive - Genesis"}, {"genesis", "Sega - Mega Drive - Genesis"}, {"mastersystem", "Sega - Master System - Mark III"},
        {"gamegear", "Sega - Game Gear"}, {"segacd", "Sega - Mega-CD - Sega CD"}, {"sega32x", "Sega - 32X"}, {"saturn", "Sega - Saturn"},
        {"dreamcast", "Sega - Dreamcast"}, {"sg-1000", "Sega - SG-1000"}, {"pcengine", "NEC - PC Engine - TurboGrafx 16"},
        {"pcenginecd", "NEC - PC Engine CD - TurboGrafx-CD"}, {"ngp", "SNK - Neo Geo Pocket"}, {"ngpc", "SNK - Neo Geo Pocket Color"},
        {"atari2600", "Atari - 2600"}, {"atari7800", "Atari - 7800"}, {"atarilynx", "Atari - Lynx"}, {"wonderswan", "Bandai - WonderSwan"},
        {"wonderswancolor", "Bandai - WonderSwan Color"}, {"colecovision", "Coleco - ColecoVision"}, {"msx", "Microsoft - MSX"}, {NULL, NULL}};
    for (int i = 0; m[i][0]; i++) if (!strcmp(m[i][0], theme)) return m[i][1];
    return NULL;
}
static void cover_cache(const Game *g, char *out, size_t n) {
    char b[200]; basename_noext(g->path, b, sizeof b);
    snprintf(out, n, "%s/caratulas/%s/%s.png", g_app, g->sys >= 0 ? sys[g->sys].theme : "otros", b);
}
/* Ports de PortMaster: cada carpeta trae gameinfo.xml con nombre y caratula (cover.png) */
static int is_ports_dir(const char *d) {
    const char *b = strrchr(d, '/'); b = b ? b + 1 : d;
    return strcasecmp(b, "ports") == 0;
}
static char *gameinfo_all(const char *dir) {
    DIR *dd = opendir(dir); if (!dd) return NULL;
    char *all = NULL; size_t n = 0; struct dirent *e;
    while ((e = readdir(dd))) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_MAX]; snprintf(p, sizeof p, "%s/%s/gameinfo.xml", dir, e->d_name);
        long l = 0; char *x = read_file(p, &l); if (!x) continue;
        char *na = realloc(all, n + (size_t)l + 2); if (!na) { free(x); break; }
        all = na; memcpy(all + n, x, (size_t)l); n += (size_t)l; all[n++] = '\n'; all[n] = 0; free(x);
    }
    closedir(dd);
    return all;
}
/* busca <path>./rel</path> en un gamelist; devuelve nombre e imagen (ruta completa) */
static int xml_game_lookup(const char *xml, const char *dir, const char *rel, char *nm, size_t nn, char *im, size_t ni) {
    if (nm && nn) nm[0] = 0; if (im && ni) im[0] = 0;
    if (!xml) return 0;
    char key[PATH_MAX]; snprintf(key, sizeof key, "<path>.%s</path>", rel);
    const char *hit = strstr(xml, key); if (!hit) return 0;
    const char *gs = hit; while (gs > xml && strncmp(gs, "<game", 5) != 0) gs--;
    const char *ge = strstr(hit, "</game>"); if (!ge) return 0;
    char t[PATH_MAX];
    if (nm && xml_tag(gs, ge, "name", t, sizeof t) && t[0] && !has_cjk(t)) snprintf(nm, nn, "%s", t);
    if (im && xml_tag(gs, ge, "image", t, sizeof t) && t[0]) {
        if (t[0] == '.') snprintf(im, ni, "%s%s", dir, t + 1); else snprintf(im, ni, "%s", t);
        if (access(im, R_OK) != 0) im[0] = 0;
    }
    return 1;
}
static int port_art(const char *dir, const char *path, char *out, size_t n) {
    if (!is_ports_dir(dir) || strncmp(path, dir, strlen(dir)) != 0) return 0;
    char *gi = gameinfo_all(dir);
    xml_game_lookup(gi, dir, path + strlen(dir), NULL, 0, out, n);
    free(gi);
    return out[0] != 0;
}
static int find_local_art(const Game *g, char *out, size_t n) {
    if (g->sys < 0) return 0;
    char b[200]; basename_noext(g->path, b, sizeof b);
    const char *d = sys[g->sys].path;
    static const char *pat[] = {"%s/downloaded_images/%s.png", "%s/images/%s-image.png", "%s/images/%s.png", "%s/media/images/%s.png",
        "%s/media/box2dfront/%s.png", "%s/boxart/%s.png", "%s/Imgs/%s.png", "%s/downloaded_images/%s.jpg", "%s/images/%s-image.jpg", NULL};
    char p[PATH_MAX];
    for (int i = 0; pat[i]; i++) { snprintf(p, sizeof p, pat[i], d, b); if (access(p, R_OK) == 0) { snprintf(out, n, "%s", p); return 1; } }
    cover_cache(g, p, sizeof p);
    if (access(p, R_OK) == 0) { snprintf(out, n, "%s", p); return 1; }
    if (port_art(d, g->path, p, sizeof p)) { snprintf(out, n, "%s", p); return 1; }
    return 0;
}

static Game *games; static int ngames;
static int game_cmp(const void *a, const void *b) { return strcasecmp(((const Game *)a)->name, ((const Game *)b)->name); }
static void load_games(Sys *y) {
    free(games); games = NULL; ngames = 0;
    StrList files = {0}; scan_dir(y->path, y->ext, 0, &files, 0, NULL);
    games = calloc(files.n ? files.n : 1, sizeof(Game));
    char gl[PATH_MAX]; snprintf(gl, sizeof gl, "%s/gamelist.xml", y->path);
    char *xml = read_file(gl, NULL);
    char *gi = is_ports_dir(y->path) ? gameinfo_all(y->path) : NULL;
    for (int i = 0; i < files.n; i++) {
        Game *g = &games[ngames++];
        g->sys = (int)(y - sys);
        snprintf(g->path, sizeof g->path, "%s", files.v[i]);
        basename_noext(g->path, g->name, sizeof g->name);
        {
            const char *rel = g->path + strlen(y->path);
            char nm[160], im[PATH_MAX];
            int hit = xml_game_lookup(xml, y->path, rel, nm, sizeof nm, im, sizeof im);
            if ((!hit || !im[0]) && gi) {
                char nm2[160], im2[PATH_MAX];
                if (xml_game_lookup(gi, y->path, rel, nm2, sizeof nm2, im2, sizeof im2)) {
                    if (!nm[0]) snprintf(nm, sizeof nm, "%s", nm2);
                    if (!im[0]) snprintf(im, sizeof im, "%s", im2);
                }
            }
            if (nm[0]) snprintf(g->name, sizeof g->name, "%s", nm);
            if (im[0]) snprintf(g->img, sizeof g->img, "%s", im);
        }
        clean_name(g->name);
        if (!g->img[0] || access(g->img, R_OK) != 0) find_local_art(g, g->img, sizeof g->img);
    }
    free(xml); free(gi); sl_free(&files);
    qsort(games, ngames, sizeof(Game), game_cmp);
    for (int i = 0; i < ngames; i++) fit_text(XBOLD, 15, games[i].name, 262, games[i].shown, sizeof games[i].shown);
}

/* -------------------------------------------------------------- favoritos */
typedef struct { char path[PATH_MAX], theme[64], name[160], img[PATH_MAX]; } Fav;
static Fav *favs; static int nfavs;
static int fav_has(const char *path) { for (int i = 0; i < nfavs; i++) if (!strcmp(favs[i].path, path)) return 1; return 0; }
static void fav_save(void) {
    char p[PATH_MAX]; snprintf(p, sizeof p, "%s/favoritos.txt", g_app);
    FILE *f = fopen(p, "w"); if (!f) return;
    for (int i = 0; i < nfavs; i++) fprintf(f, "%s\t%s\t%s\t%s\n", favs[i].theme, favs[i].path, favs[i].name, favs[i].img);
    fclose(f);
}
static void fav_count_update(void) { for (int i = 0; i < nsys; i++) if (sys[i].virt) sys[i].count = nfavs; }
static void fav_load(void) {
    char p[PATH_MAX], line[PATH_MAX * 2 + 256]; snprintf(p, sizeof p, "%s/favoritos.txt", g_app);
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\n")] = 0;
        char *t[4] = {line, NULL, NULL, NULL}; int k = 1;
        for (char *c = line; *c && k < 4; c++) if (*c == '\t') { *c = 0; t[k++] = c + 1; }
        if (k < 3 || access(t[1], R_OK) != 0) continue;
        favs = realloc(favs, sizeof(Fav) * (nfavs + 1)); Fav *v = &favs[nfavs++]; memset(v, 0, sizeof *v);
        snprintf(v->theme, sizeof v->theme, "%s", t[0]); snprintf(v->path, sizeof v->path, "%s", t[1]);
        snprintf(v->name, sizeof v->name, "%s", t[2]); if (k > 3) snprintf(v->img, sizeof v->img, "%s", t[3]);
    }
    fclose(f);
}
static void cover_request(const Game *g);
/* agrega/quita; devuelve 1 si quedo como favorito */
static int fav_toggle(const Game *g) {
    for (int i = 0; i < nfavs; i++) if (!strcmp(favs[i].path, g->path)) {
        memmove(&favs[i], &favs[i + 1], sizeof(Fav) * (nfavs - i - 1)); nfavs--; fav_save(); fav_count_update(); return 0;
    }
    favs = realloc(favs, sizeof(Fav) * (nfavs + 1)); Fav *v = &favs[nfavs++]; memset(v, 0, sizeof *v);
    snprintf(v->theme, sizeof v->theme, "%s", sys[g->sys].theme); snprintf(v->path, sizeof v->path, "%s", g->path);
    snprintf(v->name, sizeof v->name, "%s", g->name); snprintf(v->img, sizeof v->img, "%s", g->img);
    if (!v->img[0] || access(v->img, R_OK) != 0) { v->img[0] = 0; find_local_art(g, v->img, sizeof v->img); }
    if (!v->img[0]) { Game t = *g; t.img[0] = 0; cover_request(&t); }
    fav_save(); fav_count_update(); return 1;
}
/* descargas de caratulas en segundo plano (una a la vez) */
static Game dl_q[32]; static int dl_n = 0; static pid_t dl_pid = 0; static Game dl_cur;
static char dl_asked[64][PATH_MAX]; static int dl_nasked = 0;
static void url_enc(const char *in, char *out, size_t n) {
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && o + 4 < n; p++) {
        unsigned char c = *p;
        if (strchr("&*/:`<>?\\|\"", c)) c = '_'; /* asi nombra los archivos libretro */
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out[o++] = (char)c;
        else o += (size_t)snprintf(out + o, n - o, "%%%02X", c);
    }
    out[o] = 0;
}
static void cover_request(const Game *g) {
    if (g->sys < 0 || g->img[0] || !lr_db(sys[g->sys].theme)) return;
    for (int i = 0; i < dl_nasked; i++) if (!strcmp(dl_asked[i], g->path)) return; /* ya se pidio en esta sesion */
    char c[PATH_MAX + 8]; cover_cache(g, c, sizeof c);
    if (access(c, R_OK) == 0) return;
    strcat(c, ".none"); if (access(c, F_OK) == 0) return; /* ya se busco y no existe */
    if (dl_nasked < 64) snprintf(dl_asked[dl_nasked++], PATH_MAX, "%s", g->path);
    if (dl_n < 32) dl_q[dl_n++] = *g;
}
static void cover_apply(const char *rom, const char *img) {
    img_forget(img);
    int ch = 0;
    for (int i = 0; i < nfavs; i++) if (!strcmp(favs[i].path, rom)) { snprintf(favs[i].img, sizeof favs[i].img, "%s", img); ch = 1; }
    if (ch) fav_save();
    for (int i = 0; i < ngames; i++) if (!strcmp(games[i].path, rom)) snprintf(games[i].img, sizeof games[i].img, "%s", img);
    if (!strcmp(last_rom, rom)) { snprintf(last_img, sizeof last_img, "%s", img); save_last(); }
}
static void cover_tick(void) {
    if (dl_pid > 0) {
        int st = 0;
        if (waitpid(dl_pid, &st, WNOHANG) != dl_pid) return;
        dl_pid = 0;
        int rc = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
        char c[PATH_MAX + 8]; cover_cache(&dl_cur, c, sizeof c);
        if (rc == 0 && access(c, R_OK) == 0) { LOG("caratula lista: %s", c); cover_apply(dl_cur.path, c); }
        else if (rc == 22) { strcat(c, ".none"); FILE *f = fopen(c, "w"); if (f) fclose(f); LOG("sin caratula en libretro: %s", dl_cur.name); }
        else LOG("caratula: sin internet o error (%d)", rc);
    }
    if (dl_n == 0 || (getenv("DOCASHH_TEST") && !getenv("DOCASHH_TEST_DL"))) return;
    dl_cur = dl_q[0]; memmove(&dl_q[0], &dl_q[1], sizeof(Game) * (--dl_n));
    char cache[PATH_MAX], dir[PATH_MAX], b[200], db[160], v[6][600];
    cover_cache(&dl_cur, cache, sizeof cache);
    snprintf(dir, sizeof dir, "%s", cache); char *sl = strrchr(dir, '/'); if (sl) *sl = 0;
    basename_noext(dl_cur.path, b, sizeof b);
    url_enc(lr_db(sys[dl_cur.sys].theme), db, sizeof db);
    int nv = 0; url_enc(b, v[nv++], 600);
    if (!strchr(b, '(')) {
        static const char *reg[] = {" (USA)", " (USA, Europe)", " (Europe)", " (World)", " (Japan)"};
        for (int i = 0; i < 5; i++) { char t[260]; snprintf(t, sizeof t, "%s%s", b, reg[i]); url_enc(t, v[nv++], 600); }
    }
    char sc[6000]; int o = snprintf(sc, sizeof sc,
        "mkdir -p '%s' || exit 1; T='%s.tmp'; nf=0;"
        "for n in", dir, cache);
    for (int i = 0; i < nv; i++) o += snprintf(sc + o, sizeof sc - o, " '%s'", v[i]);
    snprintf(sc + o, sizeof sc - o,
        "; do U=\"https://thumbnails.libretro.com/%s/Named_Boxarts/$n.png\";"
        " if command -v curl >/dev/null; then curl -kfsL --max-time 12 -o \"$T\" \"$U\"; r=$?; [ $r = 22 ] && r=8;"
        " else wget -q --no-check-certificate -T 12 -O \"$T\" \"$U\"; r=$?; fi;"
        " if [ $r = 0 ] && [ -s \"$T\" ]; then mv \"$T\" '%s'; exit 0; fi; [ $r = 8 ] && nf=1;"
        " done; rm -f \"$T\"; [ $nf = 1 ] && exit 22; exit 7", db, cache);
    if (getenv("DOCASHH_TEST_DL")) LOG("script: %s", sc);
    pid_t pid = fork();
    if (pid == 0) {
        int nul = open("/dev/null", O_RDWR); if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); dup2(nul, 2); }
        for (int f = 3; f < 1024; f++) close(f);
        execl("/bin/sh", "sh", "-c", sc, (char *)NULL); _exit(127);
    }
    if (pid > 0) { dl_pid = pid; LOG("buscando caratula: %s", dl_cur.name); }
}
static void load_fav_games(void) {
    free(games); games = calloc(nfavs ? nfavs : 1, sizeof(Game)); ngames = 0;
    for (int i = 0; i < nfavs; i++) {
        int si = -1; for (int k = 0; k < nsys; k++) if (!sys[k].virt && !strcmp(sys[k].theme, favs[i].theme)) { si = k; break; }
        if (si < 0) continue;
        Game *g = &games[ngames++]; g->sys = si;
        snprintf(g->path, sizeof g->path, "%s", favs[i].path); snprintf(g->name, sizeof g->name, "%s", favs[i].name);
        snprintf(g->img, sizeof g->img, "%s", favs[i].img);
    }
    qsort(games, ngames, sizeof(Game), game_cmp);
    for (int i = 0; i < ngames; i++) fit_text(XBOLD, 15, games[i].name, 262, games[i].shown, sizeof games[i].shown);
}
static void add_fav_system(void) { /* tarjeta "Favoritos" al principio del carrusel */
    if (nsys >= MAXSYS) return;
    memmove(&sys[1], &sys[0], sizeof(Sys) * nsys); nsys++;
    Sys *y = &sys[0]; memset(y, 0, sizeof *y);
    snprintf(y->name, sizeof y->name, "favoritos"); snprintf(y->theme, sizeof y->theme, "docashh_favs");
    snprintf(y->title, sizeof y->title, "Favoritos"); y->virt = 1; y->count = nfavs;
}

/* ------------------------------------------------------------------ musica */
static StrList songs; static int song_cur = -1, music_on = 0, music_paused = 0;
static Mix_Music *mus; static volatile int song_done = 0; static Uint32 song_t0;
static int audio_ok = 0;
static int music_in_game = 1; /* seguir sonando mientras se juega */
static int music_game_vol = 70; /* % del volumen de la musica durante el juego */
static int game_vol = 100;      /* % del volumen de los juegos (RetroArch) */
static int sfx_on = 1, bg_anim = 1, auto_off_min = 0, show_continue = 1, last_hidden = 0;
static const int AUTO_OFF[5] = {0, 5, 10, 15, 30};
static int bg_anim_flag(void) { return bg_anim; }
static void song_finished(void) { song_done = 1; }
static Mix_Chunk *sfx[3]; /* 0 mover, 1 elegir, 2 volver */
/* ------------------------------------------------------- motor de audio propio
   En este firmware, el audio de SDL va directo a la tarjeta y la bloquea (RetroArch se queda sin sonido
   y se acelera). Los programas normales como aplay si pasan por el mezclador del sistema. Entonces DoCashh
   decodifica y mezcla la musica y los sonidos en su propio hilo (MP3 con dr_mp3) y se los entrega a aplay
   por un tubo. Si aplay se cierra, el hilo lo vuelve a abrir solo; nunca se cae DoCashh. */
typedef struct { Sint16 *d; Uint32 n; } Snd; /* estereo 44100, n = cuadros */
static struct {
    int on; volatile int quit; SDL_mutex *mx; SDL_Thread *th;
    drmp3 mp3; int open, playing, paused; volatile int vol; Uint32 rate; int ch;
    double pos; Sint16 a[2], b[2]; int have_b;          /* para remuestrear si el mp3 no es de 44100 */
    struct { const Snd *s; Uint32 p; int vol; } voice[8];
    int fd; pid_t pid; Uint32 retry_at; int fails;
} E;
static Snd esfx[3];
static void child_close_fds(void) { for (int f = 3; f < 1024; f++) close(f); }
static void eng_spawn(void) {
    int fd[2]; if (pipe(fd) != 0) return;
    pid_t pid = fork();
    if (pid == 0) {
        dup2(fd[0], 0);
        int nul = open("/dev/null", O_WRONLY); if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
        child_close_fds();
        const char *ap = getenv("DOCASHH_APLAY") ? getenv("DOCASHH_APLAY") : "/usr/bin/aplay";
        execl(ap, "aplay", "-q", "-D", "default", "-t", "raw", "-f", "S16_LE", "-r", "44100", "-c", "2", (char *)NULL);
        _exit(127);
    }
    close(fd[0]);
    if (pid < 0) { close(fd[1]); return; }
    fcntl(fd[1], F_SETFD, FD_CLOEXEC);
#ifdef F_SETPIPE_SZ
    fcntl(fd[1], F_SETPIPE_SZ, 8192); /* poco retraso */
#endif
    E.fd = fd[1]; E.pid = pid;
}
static void eng_reap(void) {
    if (E.fd >= 0) { close(E.fd); E.fd = -1; }
    if (E.pid > 0) {
        kill(E.pid, SIGTERM);
        for (int i = 0; i < 30; i++) { if (waitpid(E.pid, NULL, WNOHANG) == E.pid) { E.pid = 0; break; } SDL_Delay(10); }
        if (E.pid > 0) { kill(E.pid, SIGKILL); waitpid(E.pid, NULL, 0); E.pid = 0; }
    }
}
/* lee un cuadro del mp3 (estereo) */
static int eng_read1(Sint16 t[2]) {
    t[0] = t[1] = 0;
    Sint16 x[2] = {0, 0};
    if (drmp3_read_pcm_frames_s16(&E.mp3, 1, x) != 1) return 0;
    t[0] = x[0]; t[1] = E.ch == 1 ? x[0] : x[1];
    return 1;
}
/* un cuadro estereo ya a 44100 Hz. Devuelve 0 si la cancion termino */
static int eng_src(Sint16 out[2]) {
    if (E.rate == 44100) return eng_read1(out);
    if (!E.have_b) {
        if (!eng_read1(E.a) || !eng_read1(E.b)) return 0;
        E.have_b = 1; E.pos = 0;
    }
    while (E.pos >= 1.0) {
        E.a[0] = E.b[0]; E.a[1] = E.b[1];
        if (!eng_read1(E.b)) return 0;
        E.pos -= 1.0;
    }
    for (int c = 0; c < 2; c++) out[c] = (Sint16)(E.a[c] + (E.b[c] - E.a[c]) * E.pos);
    E.pos += E.rate / 44100.0;
    return 1;
}
static void eng_mix(Sint16 *out, int n) {
    static int acc[2048];
    memset(acc, 0, sizeof(int) * 2 * n);
    if (E.open && E.playing && !E.paused) {
        int vol = E.vol;
        for (int i = 0; i < n; i++) {
            Sint16 f[2];
            if (!eng_src(f)) { E.playing = 0; song_done = 1; break; }
            acc[2 * i] += f[0] * vol / 128; acc[2 * i + 1] += f[1] * vol / 128;
        }
    }
    for (int v = 0; v < 8; v++) {
        if (!E.voice[v].s) continue;
        const Snd *sd = E.voice[v].s; Uint32 p = E.voice[v].p;
        for (int i = 0; i < n && p < sd->n; i++, p++) {
            acc[2 * i] += sd->d[2 * p] * E.voice[v].vol / 128; acc[2 * i + 1] += sd->d[2 * p + 1] * E.voice[v].vol / 128;
        }
        if (p >= sd->n) E.voice[v].s = NULL; else E.voice[v].p = p;
    }
    for (int i = 0; i < 2 * n; i++) out[i] = (Sint16)(acc[i] > 32767 ? 32767 : acc[i] < -32768 ? -32768 : acc[i]);
}
static int eng_thread(void *u) {
    (void)u;
    static Sint16 buf[512 * 2];
    while (!E.quit) {
        if (E.fd < 0) {
            if (SDL_GetTicks() >= E.retry_at) { eng_spawn(); E.retry_at = SDL_GetTicks() + 1000; }
            if (E.fd < 0) { SDL_Delay(12); continue; }
        }
        SDL_LockMutex(E.mx); eng_mix(buf, 512); SDL_UnlockMutex(E.mx);
        const char *p = (const char *)buf; size_t left = sizeof buf;
        while (left > 0 && !E.quit) { /* escritura bloqueante: aplay marca el ritmo */
            ssize_t w = write(E.fd, p, left);
            if (w < 0) { if (errno == EINTR) continue; break; }
            p += w; left -= (size_t)w;
        }
        if (left > 0 && !E.quit) { /* aplay se cerro: se reabre en un momento */
            E.fails++; close(E.fd); E.fd = -1;
            if (E.pid > 0) { waitpid(E.pid, NULL, 0); E.pid = 0; }
            E.retry_at = SDL_GetTicks() + (E.fails > 5 ? 3000 : 500);
        }
    }
    return 0;
}
static int load_snd(const char *path, Snd *out) {
    SDL_AudioSpec sp; Uint8 *buf; Uint32 len;
    out->d = NULL; out->n = 0;
    if (!SDL_LoadWAV(path, &sp, &buf, &len)) return 0;
    if (sp.format == AUDIO_S16LSB && (sp.channels == 1 || sp.channels == 2) && sp.freq > 0) {
        Uint32 frames = len / (2 * sp.channels);
        double step = sp.freq / 44100.0; Uint32 nout = (Uint32)(frames / step);
        out->d = malloc(sizeof(Sint16) * 2 * (nout ? nout : 1)); out->n = nout;
        Sint16 *in = (Sint16 *)buf;
        for (Uint32 i = 0; i < nout; i++) {
            Uint32 j = (Uint32)(i * step); if (j >= frames) j = frames - 1;
            out->d[2 * i] = in[j * sp.channels]; out->d[2 * i + 1] = in[j * sp.channels + (sp.channels - 1)];
        }
    }
    SDL_FreeWAV(buf);
    return out->d != NULL;
}
static int eng_start(void) {
    const char *ap = getenv("DOCASHH_APLAY") ? getenv("DOCASHH_APLAY") : "/usr/bin/aplay";
    if ((getenv("DOCASHH_TEST") && !getenv("DOCASHH_APLAY")) || access(ap, X_OK) != 0) return 0;
    memset(&E, 0, sizeof E); E.fd = -1; E.vol = 128;
    E.mx = SDL_CreateMutex(); if (!E.mx) return 0;
    eng_spawn();
    if (E.fd < 0) { SDL_DestroyMutex(E.mx); E.mx = NULL; return 0; }
    E.th = SDL_CreateThread(eng_thread, "docashh_audio", NULL);
    if (!E.th) { eng_reap(); SDL_DestroyMutex(E.mx); E.mx = NULL; return 0; }
    E.on = 1;
    return 1;
}
static void eng_stop(void) {
    if (!E.on) return;
    E.quit = 1;
    if (E.pid > 0) kill(E.pid, SIGTERM); /* destraba la escritura */
    SDL_WaitThread(E.th, NULL); E.th = NULL;
    eng_reap();
    if (E.open) { drmp3_uninit(&E.mp3); E.open = 0; }
    SDL_DestroyMutex(E.mx); E.mx = NULL; E.on = 0;
}
/* ---- funciones de musica (motor propio o SDL_mixer de respaldo) */
static int au_play_file(const char *path) {
    if (E.on) {
        SDL_LockMutex(E.mx);
        if (E.open) { drmp3_uninit(&E.mp3); E.open = 0; }
        E.playing = 0; song_done = 0;
        if (drmp3_init_file(&E.mp3, path, NULL)) {
            E.open = 1; E.rate = E.mp3.sampleRate ? E.mp3.sampleRate : 44100; E.ch = E.mp3.channels;
            E.pos = 0; E.have_b = 0; E.playing = 1; E.paused = 0;
        }
        int ok = E.open; SDL_UnlockMutex(E.mx); return ok;
    }
    Mix_HaltMusic(); song_done = 0;
    if (mus) Mix_FreeMusic(mus); mus = NULL;
    mus = Mix_LoadMUS(path); if (!mus) return 0;
    Mix_PlayMusic(mus, 0); return 1;
}
static void au_halt(void) {
    if (E.on) { SDL_LockMutex(E.mx); E.playing = 0; if (E.open) { drmp3_uninit(&E.mp3); E.open = 0; } SDL_UnlockMutex(E.mx); return; }
    if (audio_ok) Mix_HaltMusic();
}
static void au_pause(int p) {
    if (E.on) { SDL_LockMutex(E.mx); E.paused = p; SDL_UnlockMutex(E.mx); return; }
    if (p) Mix_PauseMusic(); else Mix_ResumeMusic();
}
static void au_volume(int v) {
    if (E.on) { E.vol = v; return; }
    Mix_VolumeMusic(v);
}
static int au_playing(void) { if (E.on) return E.open && E.playing; return Mix_PlayingMusic(); }
static void play_sfx(int k) {
    if (!sfx_on || !audio_ok) return;
    if (E.on) {
        if (!esfx[k].d) return;
        SDL_LockMutex(E.mx);
        for (int v = 0; v < 8; v++) if (!E.voice[v].s) { E.voice[v].s = &esfx[k]; E.voice[v].p = 0; E.voice[v].vol = 80; break; }
        SDL_UnlockMutex(E.mx);
        return;
    }
    if (sfx[k]) Mix_PlayChannelTimed(-1, sfx[k], 0, -1);
}

static void load_songs(void) {
    sl_free(&songs);
    char d[PATH_MAX]; snprintf(d, sizeof d, "%s/music", g_roms);
    scan_dir(d, ".mp3 .ogg .flac .wav", 1, &songs, 0, NULL);
    for (int i = 0; i < songs.n; i++) for (int j = i + 1; j < songs.n; j++)
        if (strcasecmp(songs.v[j], songs.v[i]) < 0) { char *t = songs.v[i]; songs.v[i] = songs.v[j]; songs.v[j] = t; }
}
static void song_title(int i, char *artist, size_t an, char *title, size_t tn) {
    char b[256]; basename_noext(songs.v[i], b, sizeof b);
    char *sep = strstr(b, " - ");
    if (sep) { *sep = 0; snprintf(artist, an, "%s", b); snprintf(title, tn, "%s", sep + 3); }
    else { snprintf(artist, an, "%s", ""); snprintf(title, tn, "%s", b); }
}
static void show_pill(const char *icon, const char *l1, const char *l2);
static void save_settings(void);
static void play_song(int i) {
    if (!audio_ok || songs.n == 0) return;
    if (i < 0) i = songs.n - 1; if (i >= songs.n) i = 0;
    if (!au_play_file(songs.v[i])) { LOG("no pude abrir %s", songs.v[i]); show_pill("note", "No pude abrir la canción", ""); return; }
    song_done = 0; song_cur = i; music_on = 1; music_paused = 0; song_t0 = SDL_GetTicks();
    char a[128], t[160]; song_title(i, a, sizeof a, t, sizeof t);
    show_pill("note", "Ahora suena", t);
}
static void stop_music(void) { music_on = 0; music_paused = 0; if (audio_ok) au_halt(); song_done = 0; }

/* --------------------------------------------------------------- entrada */
enum { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_A, K_B, K_X, K_Y, K_L, K_R, K_START, K_SELECT, K_R3, K_N };
typedef struct { int type, id, value; } Bind; /* type: 0 nada, 1 boton, 2 hat, 3 eje */
static Bind binds[K_N];
static int held[K_N]; static Uint32 held_t[K_N], rep_t[K_N];
static int pressed[K_N];
static SDL_Joystick *joy;
static void default_binds(void) {
    /* R36S / OGS (respaldo si no se puede leer es_input.cfg) */
    Bind d[K_N] = {{1, 8, 1}, {1, 9, 1}, {1, 10, 1}, {1, 11, 1}, {1, 1, 1}, {1, 0, 1}, {1, 2, 1}, {1, 3, 1},
                   {1, 4, 1}, {1, 5, 1}, {1, 13, 1}, {1, 12, 1}, {1, 15, 1}};
    memcpy(binds, d, sizeof d);
}
static void load_binds(void) {
    default_binds();
    char *s = read_file(g_esinput, NULL); if (!s) { LOG("sin es_input.cfg, uso botones por defecto"); return; }
    char *cfg = strstr(s, "type=\"joystick\"");
    if (!cfg) { free(s); return; }
    char *end = strstr(cfg, "</inputConfig>"); if (!end) end = s + strlen(s);
    static const char *names[K_N] = {"up", "down", "left", "right", "a", "b", "x", "y", "leftshoulder", "rightshoulder", "start", "select", "rightthumb"};
    for (char *p = strstr(cfg, "<input "); p && p < end; p = strstr(p + 1, "<input ")) {
        char nm[32], ty[16], id[16], va[16];
        attr(p, "name", nm, sizeof nm); attr(p, "type", ty, sizeof ty); attr(p, "id", id, sizeof id); attr(p, "value", va, sizeof va);
        int k = -1;
        for (int i = 0; i < K_N; i++) if (!strcmp(nm, names[i])) k = i;
        if (k < 0 && !strcmp(nm, "pageup")) k = K_L;
        if (k < 0 && !strcmp(nm, "pagedown")) k = K_R;
        if (k < 0) continue;
        binds[k].type = !strcmp(ty, "button") ? 1 : !strcmp(ty, "hat") ? 2 : !strcmp(ty, "axis") ? 3 : 0;
        binds[k].id = atoi(id); binds[k].value = atoi(va);
        LOG("boton %s -> %s %d %d", nm, ty, binds[k].id, binds[k].value);
    }
    free(s);
}
static void set_key(int k, int down) {
    if (down && !held[k]) { pressed[k] = 1; held_t[k] = SDL_GetTicks(); rep_t[k] = held_t[k]; }
    held[k] = down;
}
static void handle_event(SDL_Event *e) {
    switch (e->type) {
    case SDL_QUIT: g_quit = 1; break;
    case SDL_KEYDOWN: case SDL_KEYUP: {
        if (e->key.repeat) break;
        int d = e->type == SDL_KEYDOWN, k = -1;
        switch (e->key.keysym.sym) {
        case SDLK_UP: k = K_UP; break; case SDLK_DOWN: k = K_DOWN; break; case SDLK_LEFT: k = K_LEFT; break;
        case SDLK_RIGHT: k = K_RIGHT; break; case SDLK_z: k = K_A; break; case SDLK_x: k = K_B; break;
        case SDLK_a: k = K_X; break; case SDLK_s: k = K_Y; break; case SDLK_q: k = K_L; break; case SDLK_w: k = K_R; break;
        case SDLK_RETURN: k = K_START; break; case SDLK_BACKSPACE: k = K_SELECT; break; case SDLK_r: k = K_R3; break;
        case SDLK_ESCAPE: g_quit = 1; break;
        }
        if (k >= 0) set_key(k, d);
        break; }
    case SDL_JOYBUTTONDOWN: case SDL_JOYBUTTONUP:
        for (int k = 0; k < K_N; k++) if (binds[k].type == 1 && binds[k].id == e->jbutton.button) set_key(k, e->type == SDL_JOYBUTTONDOWN);
        break;
    case SDL_JOYHATMOTION:
        for (int k = 0; k < K_N; k++) if (binds[k].type == 2 && binds[k].id == e->jhat.hat) set_key(k, (e->jhat.value & binds[k].value) != 0);
        break;
    case SDL_JOYAXISMOTION:
        for (int k = 0; k < K_N; k++) if (binds[k].type == 3 && binds[k].id == e->jaxis.axis) {
            int v = e->jaxis.value; set_key(k, binds[k].value < 0 ? v < -16000 : v > 16000);
        }
        break;
    }
}
static void update_repeat(void) {
    Uint32 now = SDL_GetTicks();
    for (int k = K_UP; k <= K_RIGHT; k++) {
        if (held[k] && now - held_t[k] > 320 && now - rep_t[k] > 75) { pressed[k] = 1; rep_t[k] = now; }
    }
    for (int k = K_L; k <= K_R; k++) {
        if (held[k] && now - held_t[k] > 400 && now - rep_t[k] > 160) { pressed[k] = 1; rep_t[k] = now; }
    }
}

/* ------------------------------------------------------- burbuja de aviso */
static struct { int on; char icon[16], l1[128], l2[160]; Uint32 t0; float w, h, vw, vh, a; int vol; float vfill; } pill;
static void show_pill(const char *icon, const char *l1, const char *l2) {
    snprintf(pill.icon, sizeof pill.icon, "%s", icon); snprintf(pill.l1, sizeof pill.l1, "%s", l1);
    snprintf(pill.l2, sizeof pill.l2, "%s", l2 ? l2 : "");
    if (!pill.on) { pill.w = 110; pill.h = 30; pill.vw = pill.vh = 0; pill.a = 0; }
    pill.on = 1; pill.t0 = SDL_GetTicks(); pill.vol = -1;
}
/* burbuja de volumen: parlante + barra + porcentaje, con un saltito en cada cambio */
static void show_vol(int pct) {
    int was = pill.on && pill.vol >= 0;
    if (!pill.on) { pill.w = 110; pill.h = 30; pill.vw = pill.vh = 0; pill.a = 0; }
    if (!was) pill.vfill = (float)pct;
    pill.on = 1; pill.t0 = SDL_GetTicks(); pill.vol = pct;
    snprintf(pill.icon, sizeof pill.icon, "speaker"); pill.l1[0] = pill.l2[0] = 0;
    pill.vh += 70; pill.vw += 90;
}
static void draw_pill(float dt) {
    if (!pill.on) return;
    Uint32 age = SDL_GetTicks() - pill.t0;
    int two = pill.l2[0] != 0;
    char l2[200]; fit_text(BLACK, 14, pill.l2, 300, l2, sizeof l2);
    int tw = text_w(two ? XBOLD : BLACK, two ? 11 : 14, pill.l1); int tw2 = two ? text_w(BLACK, 14, l2) : 0;
    float tgw = 14 + 30 + 10 + (tw > tw2 ? tw : tw2) + 20, tgh = two ? 52 : 40;
    if (tgw < 200) tgw = 200;
    if (pill.vol >= 0) { tgw = 250; tgh = 40; }
    float ta = 255;
    if (age > 2600) { tgw = 110; tgh = 30; ta = 0; }
    if (age > 3200) { pill.on = 0; return; }
    /* resorte con rebote, como en el iPhone */
    float k = 260, damp = 18;
    pill.vw += ((tgw - pill.w) * k - pill.vw * damp) * dt; pill.w += pill.vw * dt;
    pill.vh += ((tgh - pill.h) * k - pill.vh * damp) * dt; pill.h += pill.vh * dt;
    pill.a = approach(pill.a, ta, dt, age > 2600 ? 9 : 14);
    int w = (int)pill.w, h = (int)pill.h, x = W / 2 - w / 2, y = 10;
    rrect(x + 2, y + 4, w, h, h / 2, 0x000000, (int)(pill.a * 0.3f));
    rrect(x, y, w, h, h / 2, 0x000000, (int)pill.a);
    if (pill.a < 120 || w < 150) return;
    int ca = (int)clampf((w - 150) * 4.0f, 0, pill.a);
    if (pill.vol >= 0) {
        pill.vfill = approach(pill.vfill, (float)pill.vol, dt, 18);
        draw_img(ui("ic_speaker.png"), x + 16 + 12, y + h / 2.0f, 24, 24, ca, pill.vol == 0 ? 0x8E8E93 : 0xFFFFFF);
        int bx = x + 50, bw = w - 50 - 52, by = y + h / 2 - 3;
        rrect(bx, by, bw, 6, 3, 0x3A3A3C, ca);
        int fw = (int)(bw * clampf(pill.vfill, 0, 100) / 100.0f);
        if (fw > 0) rrect(bx, by, fw < 6 ? 6 : fw, 6, 3, 0xFFFFFF, ca);
        char pc[8]; snprintf(pc, sizeof pc, "%d", pill.vol);
        text(BLACK, 15, pc, x + w - 18, y + h / 2 - 10, 0xFFFFFF, ca, 2);
        return;
    }
    char ic[32]; snprintf(ic, sizeof ic, "ic_%s.png", pill.icon);
    ImgSlot *im = ui(ic);
    Uint32 tint = !strcmp(pill.icon, "note") ? ACC_L : 0xFFFFFF;
    draw_img(im, x + 14 + 15, y + h / 2.0f, 26, 26, ca, tint);
    int tx = x + 14 + 30 + 10;
    if (two) {
        text(XBOLD, 11, pill.l1, tx, y + h / 2 - 17, !strcmp(pill.icon, "battery") ? 0xFF453A : ACC_T, ca, 0);
        text(BLACK, 14, l2, tx, y + h / 2 - 3, 0xFFFFFF, ca, 0);
    } else text(BLACK, 14, pill.l1, tx, y + h / 2 - 10, 0xFFFFFF, ca, 0);
}

/* ------------------------------------------------- volumen del sistema */
/* Lee el volumen de ALSA (el que cambian los botones de la consola) sin depender de headers:
   se carga libasound en tiempo de ejecucion. Si no existe, la funcion simplemente no hace nada. */
typedef struct { void *h, *mixer, *elem; long min, max; int last; Uint32 next; int ok; } VolState;
static VolState vol = {0};
static int (*a_open)(void **, int); static int (*a_attach)(void *, const char *);
static int (*a_register)(void *, void *, void *); static int (*a_load)(void *);
static void *(*a_first)(void *); static void *(*a_next)(void *);
static const char *(*a_name)(void *); static int (*a_hasvol)(void *);
static int (*a_range)(void *, long *, long *); static int (*a_get)(void *, int, long *);
static int (*a_events)(void *); static int (*a_close)(void *);
static int vol_read(void) {
    long v = 0;
    if (!vol.ok) return -1;
    a_events(vol.mixer);
    if (a_get(vol.elem, 0, &v) < 0 || vol.max <= vol.min) return -1;
    return (int)lroundf((v - vol.min) * 100.0f / (vol.max - vol.min));
}
static void vol_init(void) {
    vol.h = dlopen("libasound.so.2", RTLD_NOW);
    if (!vol.h) { LOG("volumen: sin libasound"); return; }
    a_open = dlsym(vol.h, "snd_mixer_open"); a_attach = dlsym(vol.h, "snd_mixer_attach");
    a_register = dlsym(vol.h, "snd_mixer_selem_register"); a_load = dlsym(vol.h, "snd_mixer_load");
    a_first = dlsym(vol.h, "snd_mixer_first_elem"); a_next = dlsym(vol.h, "snd_mixer_elem_next");
    a_name = dlsym(vol.h, "snd_mixer_selem_get_name"); a_hasvol = dlsym(vol.h, "snd_mixer_selem_has_playback_volume");
    a_range = dlsym(vol.h, "snd_mixer_selem_get_playback_volume_range");
    a_get = dlsym(vol.h, "snd_mixer_selem_get_playback_volume");
    a_events = dlsym(vol.h, "snd_mixer_handle_events"); a_close = dlsym(vol.h, "snd_mixer_close");
    if (!a_open || !a_attach || !a_register || !a_load || !a_first || !a_next || !a_name || !a_hasvol || !a_range || !a_get || !a_events) {
        LOG("volumen: faltan funciones de ALSA"); return;
    }
    if (a_open(&vol.mixer, 0) < 0) { LOG("volumen: no abre mixer"); return; }
    if (a_attach(vol.mixer, "default") < 0 && a_attach(vol.mixer, "hw:0") < 0) { LOG("volumen: no se conecta"); return; }
    if (a_register(vol.mixer, NULL, NULL) < 0 || a_load(vol.mixer) < 0) { LOG("volumen: no carga"); return; }
    static const char *pref[] = {"Playback", "Master", "Speaker", "PCM", "DAC", NULL};
    void *found = NULL;
    for (int k = 0; pref[k] && !found; k++)
        for (void *e = a_first(vol.mixer); e; e = a_next(e))
            if (a_hasvol(e) && strcmp(a_name(e), pref[k]) == 0) { found = e; break; }
    if (!found) for (void *e = a_first(vol.mixer); e; e = a_next(e)) if (a_hasvol(e)) { found = e; break; }
    if (!found) { LOG("volumen: no hay control de volumen"); return; }
    vol.elem = found; a_range(found, &vol.min, &vol.max); vol.ok = 1;
    vol.last = vol_read();
    LOG("volumen: control '%s' rango %ld-%ld actual %d%%", a_name(found), vol.min, vol.max, vol.last);
}
static void vol_poll(void) {
    if (!vol.ok || SDL_GetTicks() < vol.next) return;
    vol.next = SDL_GetTicks() + 80;
    int v = vol_read();
    if (v >= 0 && v != vol.last) { if (vol.last >= 0) { show_vol(v); last_input = SDL_GetTicks(); } vol.last = v; }
}

/* ------------------------------------------------------------- estado UI */
enum { SC_INTRO, SC_HOME, SC_LIST, SC_MUSIC, SC_CONFIRM, SC_PAUSE, SC_RESUMEQ, SC_SEARCH, SC_SETTINGS, SC_CONSOLES, SC_INFO };
static int list_ret = SC_CONSOLES;
static int game_ret = SC_LIST; /* a donde volver despues de jugar */
static Game ask_game; static int ask_ret = SC_LIST;
static int screen = SC_INTRO; static Uint32 screen_t0;
static int sel_sys = 0, prev_sys = 0; static Uint32 bg_t0;
static float cam_x = 0;
static int home_focus = 0, btn_sel = 0;
static float list_hl = 0, list_scroll = 0; static int sel_game = 0; static Uint32 sel_game_t;
static int music_sel = 0; static float music_rot = 0;
static int confirm_kind = 0; /* 0 apagar, 1 reiniciar, 2 salir, 3 salir del juego sin guardar */
static int music_ret = SC_HOME;
static int confirm_ret = SC_HOME;
static int batt_low_shown = 0;
#define NBTN 5
static const char *BTN_IMG[NBTN] = {"btn_consoles.png", "btn_favs.png", "btn_music.png", "btn_search.png", "btn_settings.png"};
static const char *BTN_LBL[NBTN] = {"Consolas", "Favoritos", "Música", "Buscar", "Ajustes"};
static float btn_hl = 0, con_hl = 1, home_hl = 0; static int home_sel = 0, hb_cur = -1, hb_prev = -1; static Uint32 hb_t0;
static void open_search(void); static void open_settings(void);
static void launch_game(Sys *y, Game *g, int resume); static int pend_has(const char *path); static void save_last(void);

static int dlg_sel = 0; static float dlg_hl = 0;
static void au_volume(int v);
static void go(int sc) {
    if (screen == SC_PAUSE && sc != SC_PAUSE && sc != SC_MUSIC && sc != SC_CONFIRM && audio_ok) au_volume(MIX_MAX_VOLUME);
    if (screen == SC_MUSIC && sc != SC_PAUSE && audio_ok) au_volume(MIX_MAX_VOLUME);
    screen = sc; screen_t0 = SDL_GetTicks();
    if (sc == SC_CONFIRM) dlg_sel = confirm_kind == 2 ? 0 : 1; /* por seguridad parte en "No" (salvo salir a ES) */
    if (sc == SC_RESUMEQ) dlg_sel = 0;
    dlg_hl = (float)dlg_sel;
}
/* dos botones elegibles con las flechas; devuelve 1 si se confirmo con A */
static int dlg_buttons(int x, int y, int bw, int gap, const char *l0, const char *l1, Uint32 acc, Uint32 acc_txt, int alpha, float dt) {
    if (pressed[K_LEFT]) dlg_sel = 0;
    if (pressed[K_RIGHT]) dlg_sel = 1;
    dlg_hl = approach(dlg_hl, (float)dlg_sel, dt, 18);
    for (int i = 0; i < 2; i++) rrect(x + i * (bw + gap), y, bw, 40, 20, 0x3A3D47, alpha);
    float z = 1 + 0.06f * (1 - fabsf(dlg_hl - roundf(dlg_hl)) * 2);
    int hx = (int)(x + dlg_hl * (bw + gap)), hw = (int)(bw * z), hh = (int)(40 * z);
    rrect(hx + bw / 2 - hw / 2, y + 20 - hh / 2, hw, hh, hh / 2, acc, alpha);
    const char *l[2] = {l0, l1};
    for (int i = 0; i < 2; i++)
        text_sc(BLACK, 14, l[i], x + i * (bw + gap) + bw / 2, y + 11, i == dlg_sel ? acc_txt : 0xFFFFFF, alpha, 1, zoom_at(i, dlg_hl, 0.06f));
    return pressed[K_A];
}

static int battery(int *charging) {
    char b[32]; int v = -1; *charging = 0;
    FILE *f = fopen("/sys/class/power_supply/battery/capacity", "r"); if (f) { if (fgets(b, sizeof b, f)) v = atoi(b); fclose(f); }
    f = fopen("/sys/class/power_supply/battery/status", "r"); if (f) { if (fgets(b, sizeof b, f)) *charging = !strncmp(b, "Charging", 8); fclose(f); }
    return v;
}
static void top_right(void) {
    char clk[16]; time_t t = time(NULL); strftime(clk, sizeof clk, "%H:%M", localtime(&t));
    int ch, b = battery(&ch);
    int x = 616;
    if (b >= 0) {
        char bs[16]; snprintf(bs, sizeof bs, "%d%%", b);
        x -= text(XBOLD, 14, bs, x, 26, b <= 15 ? 0xF87171 : 0xFFFFFF, 255, 2) + 6;
        /* icono bateria */
        int bx = x - 28, by = 27;
        rrect(bx, by, 26, 14, 3, 0xFFFFFF, 255); rrect(bx + 2, by + 2, 22, 10, 2, 0x141218, 255);
        rrect(bx + 26, by + 4, 2, 6, 1, 0xFFFFFF, 255);
        int fill = (int)(20 * b / 100.0f); if (fill < 2) fill = 2;
        rrect(bx + 3, by + 3, fill, 8, 2, b > 30 ? 0x4ADE80 : b > 15 ? 0xFACC15 : 0xF87171, 255);
        x = bx - 12;
        if (b <= 15 && !batt_low_shown && !ch) { batt_low_shown = 1; show_pill("battery", "Batería baja", "Conecta el cargador pronto"); }
        if (b > 20) batt_low_shown = 0;
    }
    text(BLACK, 16, clk, x, 25, 0xFFFFFF, 255, 2);
}

/* ------------------------------------------------------------- pantallas */
/* precarga: todo lo que el inicio necesita se carga durante la intro,
   asi el menu aparece completo y nunca a medias */
static StrList pre_q; static int pre_i = 0, pre_built = 0;
static void preload_build(void) {
    pre_built = 1;
    char d[PATH_MAX]; snprintf(d, sizeof d, "%s/assets/ui", g_app);
    DIR *dr = opendir(d);
    if (dr) { struct dirent *e; while ((e = readdir(dr))) if (has_ext(e->d_name, ".png .jpg")) { char p[PATH_MAX]; snprintf(p, sizeof p, "%s/%s", d, e->d_name); sl_add(&pre_q, p); } closedir(dr); }
    char p[PATH_MAX];
    for (int i = 0; i < nsys; i++) { tile_path(sys[i].theme, "system.png", p, sizeof p); sl_add(&pre_q, p); }
    tile_path("docashh_favs", "bg.png", p, sizeof p); sl_add(&pre_q, p);
    for (int i = nfavs - 1, n = 0; i >= 0 && n < 10; i--, n++) {
        if (favs[i].img[0]) sl_add(&pre_q, favs[i].img);
        for (int k = 0; k < nsys; k++) if (!sys[k].virt && !strcmp(sys[k].theme, favs[i].theme)) { tile_path(sys[k].theme, "bg.png", p, sizeof p); sl_add(&pre_q, p); break; }
    }
    if (nsys > 1) { tile_path(sys[sel_sys > 0 ? sel_sys : 1].theme, "bg.png", p, sizeof p); sl_add(&pre_q, p); }
}
static float preload_step(Uint32 budget) {
    if (!pre_built) preload_build();
    Uint32 t0 = SDL_GetTicks();
    while (pre_i < pre_q.n && SDL_GetTicks() - t0 < budget) img_slot(pre_q.v[pre_i++]);
    return pre_q.n ? (float)pre_i / pre_q.n : 1.0f;
}
static int fade_kind; static Uint32 fade_t0;
static void intro_done(void) { go(SC_HOME); bg_t0 = SDL_GetTicks(); fade_kind = 2; fade_t0 = SDL_GetTicks(); }

/* intro al encender: parte exactamente desde la imagen de arranque (todo ya armado)
   y solo se anima: brillo del titulo, orbe y barra de carga */
static int g_boot = 0;
static void draw_intro_boot(float t) {
    static float t_end = -1;
    float prog = preload_step(14);
    SDL_SetRenderDrawColor(ren, 7, 5, 10, 255); SDL_RenderClear(ren);
    draw_img(ui("intro_photo.jpg"), W / 2, H / 2, W * 1.02f, H * 1.02f, 255, 0xFFFFFF);
    draw_img(ui("intro_shade.png"), W / 2, H / 2, W, H, 255, 0xFFFFFF);
    float orb = 0.75f + 0.25f * sinf(t * 2.2f);
    draw_img(ui("orb.png"), 130, 240, 380 * (0.95f + 0.08f * orb), 240 * (0.95f + 0.08f * orb), (int)(255 * orb), 0xFFFFFF);
    for (int i = 0; i < 4; i++) {
        char n[16]; snprintf(n, sizeof n, "sq%d.png", i);
        draw_img(ui(n), 44 + (i % 2) * 27 + 11, 150 + (i / 2) * 27 + 11, 22, 22, 255, 0xFFFFFF);
    }
    ImgSlot *ti = ui("title.png");
    if (ti->t) {
        draw_img(ti, 28 + ti->w / 2.0f, 214 + ti->h / 2.0f - 6, ti->w, ti->h, 255, 0xFFFFFF);
        ImgSlot *tw = ui("title_white.png");
        if (tw->t && t > 0.3f) {
            float band = fmodf((t - 0.3f) * 260, 900) - 100;
            SDL_Rect clip = {(int)(28 + band), 0, 46, H};
            SDL_RenderSetClipRect(ren, &clip);
            SDL_SetTextureBlendMode(tw->t, SDL_BLENDMODE_ADD);
            draw_img(tw, 28 + tw->w / 2.0f, 214 + tw->h / 2.0f - 6, tw->w, tw->h, 110, 0xFFFFFF);
            SDL_SetTextureBlendMode(tw->t, SDL_BLENDMODE_BLEND);
            SDL_RenderSetClipRect(ren, NULL);
        }
    }
    text(XBOLD, 13, "R 3 6 S   ·   v 1", 45, 302, 0xF9A8D4, 255, 0);
    rrect(45, 334, 210, 4, 2, 0xFFFFFF, 30);
    ImgSlot *bar = ui("bar.png");
    float bp = fminf(ease_out(t / 2.4f), prog);
    if (bar->t && bp > 0) {
        SDL_Rect src = {0, 0, (int)(bar->w * bp), bar->h}, dst = {45, 334, (int)(210 * bp), 4};
        SDL_SetTextureAlphaMod(bar->t, 255); SDL_SetTextureColorMod(bar->t, 255, 255, 255);
        SDL_RenderCopy(ren, bar->t, &src, &dst);
    }
    if (t_end < 0 && t > 2.7f && prog >= 1) t_end = t;
    if (t_end >= 0) {
        float f = clampf((t - t_end) / 0.5f, 0, 1);
        rrect(0, 0, W, H, 0, 0x141218, (int)(255 * f));
        if (f >= 1) intro_done();
    }
}
static void draw_intro(float dt) {
    (void)dt;
    if (g_boot) { draw_intro_boot((SDL_GetTicks() - screen_t0) / 1000.0f); return; }
    float t = (SDL_GetTicks() - screen_t0) / 1000.0f;
    static float t_end = -1;
    float prog = preload_step(12);
    SDL_SetRenderDrawColor(ren, 7, 5, 10, 255); SDL_RenderClear(ren);
    float k = ease_out(t / 3.2f);
    float sc = lerpf(1.16f, 1.02f, k);
    draw_img(ui("intro_photo.jpg"), W / 2 + lerpf(28, 0, k), H / 2, W * sc, H * sc, (int)(255 * ease_out(t / 1.4f)), 0xFFFFFF);
    draw_img(ui("intro_shade.png"), W / 2, H / 2, W, H, 255, 0xFFFFFF);
    float orb = 0.75f + 0.25f * sinf(t * 2.2f);
    draw_img(ui("orb.png"), 130, 240, 380 * (0.95f + 0.08f * orb), 240 * (0.95f + 0.08f * orb), (int)(255 * orb * ease_out((t - 0.3f) / 1.0f)), 0xFFFFFF);
    for (int i = 0; i < 4; i++) {
        float tt = ease_back((t - 0.15f * i - 0.1f) / 0.7f);
        char n[16]; snprintf(n, sizeof n, "sq%d.png", i);
        float x = 44 + (i % 2) * 27 + 11, y = 150 + (i / 2) * 27 + 11;
        draw_img(ui(n), x, y - 30 * (1 - tt), 22 * tt, 22 * tt, (int)(255 * clampf(tt, 0, 1)), 0xFFFFFF);
    }
    /* titulo: aparece abriendose y luego un brillo lo recorre */
    ImgSlot *ti = ui("title.png");
    float ta = ease_out((t - 0.45f) / 1.2f);
    if (ti->t) {
        float sx = lerpf(1.25f, 1.0f, ta);
        draw_img(ti, 28 + ti->w / 2.0f, 214 + ti->h / 2.0f - 6, ti->w * sx, ti->h, (int)(255 * ta), 0xFFFFFF);
        ImgSlot *tw = ui("title_white.png");
        if (tw->t && t > 1.7f) {
            float band = fmodf((t - 1.7f) * 260, 900) - 100;
            SDL_Rect clip = {(int)(28 + band), 0, 46, H};
            SDL_RenderSetClipRect(ren, &clip);
            SDL_SetTextureBlendMode(tw->t, SDL_BLENDMODE_ADD);
            draw_img(tw, 28 + tw->w / 2.0f, 214 + tw->h / 2.0f - 6, tw->w, tw->h, 110, 0xFFFFFF);
            SDL_SetTextureBlendMode(tw->t, SDL_BLENDMODE_BLEND);
            SDL_RenderSetClipRect(ren, NULL);
        }
    }
    float sa = ease_out((t - 1.5f) / 0.6f);
    text(XBOLD, 13, "R 3 6 S   ·   v 1", 45, 302 + (int)(8 * (1 - sa)), 0xF9A8D4, (int)(255 * sa), 0);
    rrect(45, 334, 210, 4, 2, 0xFFFFFF, 30);
    ImgSlot *bar = ui("bar.png");
    float bp = fminf(ease_out((t - 1.3f) / 2.0f), prog);
    if (bar->t && bp > 0) {
        SDL_Rect src = {0, 0, (int)(bar->w * bp), bar->h}, dst = {45, 334, (int)(210 * bp), 4};
        SDL_SetTextureAlphaMod(bar->t, 255); SDL_SetTextureColorMod(bar->t, 255, 255, 255);
        SDL_RenderCopy(ren, bar->t, &src, &dst);
    }
    if (t_end < 0 && t > 3.6f && prog >= 1) t_end = t;
    if (t_end >= 0) {
        float f = clampf((t - t_end) / 0.5f, 0, 1);
        rrect(0, 0, W, H, 0, 0x141218, (int)(255 * f));
        if (f >= 1) intro_done();
    }
}

static void home_bg(void) {
    char p[PATH_MAX];
    float f = clampf((SDL_GetTicks() - bg_t0) / 500.0f, 0, 1);
    if (nsys == 0) { SDL_SetRenderDrawColor(ren, 20, 18, 24, 255); SDL_RenderClear(ren); return; }
    tile_path(sys[prev_sys].theme, "bg.png", p, sizeof p); draw_img(img_slot(p), W / 2, H / 2, W, H, 255, 0xFFFFFF);
    tile_path(sys[sel_sys].theme, "bg.png", p, sizeof p); draw_img(img_slot(p), W / 2, H / 2, W, H, (int)(255 * ease_out(f)), 0xFFFFFF);
}

static void open_system(void) {
    if (nsys == 0) return;
    if (sys[sel_sys].virt) load_fav_games(); else load_games(&sys[sel_sys]);
    sel_game = 0; list_hl = 0; list_scroll = 0; sel_game_t = SDL_GetTicks();
    if (ngames > 0) go(SC_LIST);
    else if (sys[sel_sys].virt) show_pill("star", "Aún no tienes favoritos", "En una lista, presiona Y sobre un juego");
}

/* ---- Consolas: carrusel de sistemas (sin la tarjeta virtual de Favoritos) */
static void draw_consoles(float dt) {
    home_bg(); bg_orbs();
    top_right();
    int first = (nsys > 0 && sys[0].virt) ? 1 : 0;
    if (sel_sys < first) sel_sys = first;
    if (nsys - first <= 0) {
        text(BLACK, 20, "No encontré juegos", W / 2, 200, 0xFFFFFF, 255, 1);
        text(BOLD, 14, "Revisa la carpeta roms", W / 2, 232, 0xC9C6D3, 255, 1);
    }
    text(XBOLD, 12, "CONSOLAS", 28, 60, ACC_T, 255, 0);
    const int TS = 150, GAP = 16, Y0 = 100;
    float sel_x = (sel_sys - first) * (TS + GAP);
    float target = cam_x;
    if (sel_x - cam_x < 28) target = sel_x - 28;
    if (sel_x - cam_x > W - 28 - TS) target = sel_x - (W - 28 - TS);
    if (target < -28) target = -28;
    cam_x = approach(cam_x, target, dt, 12);
    con_hl = approach(con_hl, (float)sel_sys, dt, 14);
    for (int i = first; i < nsys; i++) {
        float x = (i - first) * (TS + GAP) - cam_x;
        if (x < -TS - 20 || x > W + 20) continue;
        char p[PATH_MAX]; tile_path(sys[i].theme, "system.png", p, sizeof p);
        ImgSlot *im = img_slot(p);
        if (i == sel_sys) sys[i].color = im->color;
        float s = zoom_at(i, con_hl, 0.06f);
        float cx = x + TS / 2.0f, cy = Y0 + TS / 2.0f;
        if (i == sel_sys) {
            float pulse = 0.5f + 0.5f * sinf(SDL_GetTicks() / 1000.0f * 3.6f);
            draw_img(ui("glow.png"), cx, cy, TS * 1.55f * s, TS * 1.55f * s, (int)(70 + 90 * pulse), im->color ? im->color : ACC_R);
            draw_img(ui("ring.png"), cx, cy, (TS + 16) * s, (TS + 16) * s, (int)(180 + 75 * pulse), ACC_R);
        }
        if (im->t) draw_img(im, cx, cy, TS * s * 1.04f, TS * s * 1.04f, 255, 0xFFFFFF);
        else { rrect((int)(cx - TS / 2), (int)(cy - TS / 2), TS, TS, 18, 0x3A3D47, 255); text(BLACK, 18, sys[i].theme, (int)cx, (int)cy - 10, 0xFFFFFF, 255, 1); }
        if (i == sel_sys) { char c[16]; snprintf(c, sizeof c, "%d", sys[i].count);
            int cw = text_w(BLACK, 12, c) + 14; rrect((int)(cx + TS * s / 2 - cw - 12), (int)(cy + TS * s / 2 - 30), cw, 20, 10, 0x000000, 140);
            text(BLACK, 12, c, (int)(cx + TS * s / 2 - 12 - cw / 2), (int)(cy + TS * s / 2 - 28), 0xFFFFFF, 255, 1); }
    }
    if (nsys - first > 0) {
        Sys *y = &sys[sel_sys];
        int tw = text(BLACK, 22, y->title, 28, 282, 0xFFFFFF, 255, 0);
        char c[64]; snprintf(c, sizeof c, y->count == 1 ? "%d juego" : "%d juegos", y->count);
        text(BOLD, 14, c, 28 + tw + 12, 290, ACC_R, 255, 0);
        if (!strcmp(last_sys, y->theme) && last_rom[0]) {
            char b[160], f[160]; basename_noext(last_rom, b, sizeof b); clean_name(b); fit_text(BOLD, 12, b, 300, f, sizeof f);
            char s2[200]; snprintf(s2, sizeof s2, "Último: %s", f);
            text(BOLD, 12, s2, 28, 312, 0xA9ADB7, 255, 0);
        }
        char pos[48]; snprintf(pos, sizeof pos, "%d de %d  ·  L / R saltan de a 4", sel_sys - first + 1, nsys - first);
        text(BOLD, 12, pos, 28, 400, 0x8E8A9C, 255, 0);
    }
    const char *h[][2] = {{"A", "Abrir"}, {"B", "Inicio"}};
    hints(h, 2, 616, 446);
    int old = sel_sys;
    if (pressed[K_LEFT] && sel_sys > first) sel_sys--;
    if (pressed[K_RIGHT] && sel_sys < nsys - 1) sel_sys++;
    if (pressed[K_L]) sel_sys = sel_sys - 4 > first ? sel_sys - 4 : first;
    if (pressed[K_R] && nsys > 0) sel_sys = sel_sys + 4 < nsys ? sel_sys + 4 : nsys - 1;
    if (sel_sys != old) { prev_sys = old; bg_t0 = SDL_GetTicks(); }
    if (pressed[K_A] && nsys - first > 0) { list_ret = SC_CONSOLES; open_system(); }
    if (pressed[K_B]) { home_focus = 1; btn_sel = 0; go(SC_HOME); }
}

static void card_game(int fi, Game *g);
/* al abrir: busca caratula para los favoritos y el ultimo juego que no tengan (en disco o descargandola) */
static void covers_startup(void) {
    int ch = 0;
    for (int i = 0; i < nfavs; i++) {
        if (favs[i].img[0] && access(favs[i].img, R_OK) == 0) continue;
        Game g; card_game(i, &g); g.img[0] = 0; favs[i].img[0] = 0;
        if (g.sys >= 0 && find_local_art(&g, favs[i].img, sizeof favs[i].img)) ch = 1; else cover_request(&g);
    }
    if (ch) fav_save();
    if (last_rom[0] && (!last_img[0] || access(last_img, R_OK) != 0)) {
        Game g; card_game(-1, &g); g.img[0] = 0; last_img[0] = 0;
        if (g.sys >= 0 && find_local_art(&g, last_img, sizeof last_img)) save_last(); else cover_request(&g);
    }
}
/* ---- Inicio: "Seguir jugando" + hasta 10 favoritos (los ultimos agregados) + secciones */
static int fav_sys(int fi) { for (int k = 0; k < nsys; k++) if (!sys[k].virt && !strcmp(sys[k].theme, favs[fi].theme)) return k; return -1; }
static int sys_by_theme(const char *th) { for (int k = 0; k < nsys; k++) if (!sys[k].virt && !strcmp(sys[k].theme, th)) return k; return -1; }
/* tarjetas: fi = -1 es "Seguir jugando", si no es el indice del favorito */
static int home_cards(int *fi) {
    int n = 0;
    if (show_continue && !last_hidden && last_rom[0] && !is_tool_theme(last_sys) && sys_by_theme(last_sys) >= 0 &&
        !is_tool_sys(&sys[sys_by_theme(last_sys)]) && access(last_rom, R_OK) == 0) fi[n++] = -1;
    for (int i = nfavs - 1, c = 0; i >= 0 && c < 10; i--) { if (n && fi[0] == -1 && !strcmp(favs[i].path, last_rom)) continue; fi[n++] = i; c++; }
    return n;
}
static void card_game(int fi, Game *g) {
    memset(g, 0, sizeof *g);
    if (fi < 0) {
        g->sys = sys_by_theme(last_sys);
        snprintf(g->path, sizeof g->path, "%s", last_rom); snprintf(g->name, sizeof g->name, "%s", last_name); snprintf(g->img, sizeof g->img, "%s", last_img);
    } else {
        g->sys = fav_sys(fi);
        snprintf(g->path, sizeof g->path, "%s", favs[fi].path); snprintf(g->name, sizeof g->name, "%s", favs[fi].name);
        snprintf(g->img, sizeof g->img, "%s", favs[fi].img);
    }
}
static void draw_home(float dt) {
    int idx[11], n = home_cards(idx);
    if (home_sel >= n) home_sel = n ? n - 1 : 0;
    if (n == 0 && home_focus == 0) home_focus = 1;
    Game cg; if (n) card_game(idx[home_sel], &cg);
    /* fondo: el del sistema de la tarjeta elegida, con fundido */
    int want = n ? cg.sys : -1;
    if (want != hb_cur) { hb_prev = hb_cur; hb_cur = want; hb_t0 = SDL_GetTicks(); }
    char p[PATH_MAX];
    float f = clampf((SDL_GetTicks() - hb_t0) / 500.0f, 0, 1);
    tile_path(hb_prev >= 0 ? sys[hb_prev].theme : "docashh_favs", "bg.png", p, sizeof p); draw_img(img_slot(p), W / 2, H / 2, W, H, 255, 0xFFFFFF);
    tile_path(hb_cur >= 0 ? sys[hb_cur].theme : "docashh_favs", "bg.png", p, sizeof p); draw_img(img_slot(p), W / 2, H / 2, W, H, (int)(255 * ease_out(f)), 0xFFFFFF);
    bg_orbs();
    top_right();
    text(XBOLD, 12, n && idx[0] == -1 ? "SEGUIR JUGANDO  ·  FAVORITOS" : "FAVORITOS", 28, 60, ACC_T, 255, 0);
    const int TS = 150, GAP = 16, Y0 = 96;
    float sel_x = home_sel * (TS + GAP);
    float target = cam_x;
    if (sel_x - cam_x < 28) target = sel_x - 28;
    if (sel_x - cam_x > W - 28 - TS) target = sel_x - (W - 28 - TS);
    if (target < -28) target = -28;
    cam_x = approach(cam_x, target, dt, 12);
    home_hl = approach(home_hl, (float)home_sel, dt, 14);
    if (n == 0) {
        float cx = 28 + TS / 2.0f, cy = Y0 + TS / 2.0f;
        rrect((int)(cx - TS / 2), (int)(cy - TS / 2), TS, TS, 26, 0x1E1F24, 200);
        draw_img(ui("ic_star.png"), cx, cy - 8, 46, 46, 255, 0x4A4D56);
        text(XBOLD, 12, "Sin favoritos", (int)cx, (int)cy + 30, 0x8E8A9C, 255, 1);
        text(BLACK, 22, "Aún no tienes favoritos", 28, 266, 0xFFFFFF, 255, 0);
        text(BOLD, 13, "Entra a Consolas y presiona Y sobre un juego", 28, 296, 0xA9ADB7, 255, 0);
    }
    for (int k = 0; k < n; k++) {
        float x = k * (TS + GAP) - cam_x;
        if (x < -TS - 20 || x > W + 20) continue;
        Game g; card_game(idx[k], &g);
        float s = home_focus == 0 ? zoom_at(k, home_hl, 0.06f) : 1.0f;
        float cx = x + TS / 2.0f, cy = Y0 + TS / 2.0f;
        char tp[PATH_MAX]; tile_path(g.sys >= 0 ? sys[g.sys].theme : "docashh_favs", "system.png", tp, sizeof tp);
        ImgSlot *tile = img_slot(tp);
        ImgSlot *art = g.img[0] ? img_slot(g.img) : NULL;
        if (!g.img[0]) cover_request(&g);
        if (k == home_sel && home_focus == 0) {
            float pulse = 0.5f + 0.5f * sinf(SDL_GetTicks() / 1000.0f * 3.6f);
            draw_img(ui("glow.png"), cx, cy, TS * 1.55f * s, TS * 1.55f * s, (int)(70 + 90 * pulse), tile->color ? tile->color : ACC_R);
            draw_img(ui("ring.png"), cx, cy, (TS + 16) * s, (TS + 16) * s, (int)(180 + 75 * pulse), ACC_R);
        }
        float cw = TS * s * 1.04f;
        if (art && art->t) {
            draw_img(tile, cx, cy, cw, cw, 255, 0xFFFFFF);
            rrect((int)(cx - cw / 2 + 5), (int)(cy - cw / 2 + 5), (int)(cw - 10), (int)(cw - 10), (int)(20 * s), 0x0C0B10, 235);
            float sc = fminf((cw - 22) / art->w, (cw - 22) / art->h);
            draw_img(art, cx, cy, art->w * sc, art->h * sc, 255, 0xFFFFFF);
        } else draw_img(tile, cx, cy, cw, cw, 255, 0xFFFFFF);
        if (idx[k] == -1) { /* etiqueta "seguir" */
            int bx = (int)(cx + cw / 2 - 94), by = (int)(cy - cw / 2 + 10);
            rrect(bx, by, 84, 22, 11, ACC, 255);
            draw_img(ui("ic_play.png"), bx + 14, by + 11, 10, 10, 255, 0xFFFFFF);
            text(XBOLD, 11, "SEGUIR", bx + 24, by + 4, 0xFFFFFF, 255, 0);
        }
    }
    if (n > 0) {
        char nm[200]; fit_text(BLACK, 22, cg.name, 584, nm, sizeof nm);
        text(BLACK, 22, nm, 28, 266, 0xFFFFFF, 255, 0);
        char c[200];
        if (idx[home_sel] == -1) snprintf(c, sizeof c, "Seguir jugando  ·  %s", cg.sys >= 0 ? sys[cg.sys].title : "");
        else snprintf(c, sizeof c, "%s  ·  Favorito", cg.sys >= 0 ? sys[cg.sys].title : "");
        text(BOLD, 13, c, 28, 296, ACC_R, 255, 0);
        if (pend_has(cg.path)) text(BOLD, 12, "Tienes una partida en pausa", 28, 316, ACC_T, 255, 0);
    }
/* secciones */
    btn_hl = approach(btn_hl, (float)btn_sel, dt, 16);
    float bx0 = W / 2.0f - (NBTN * 56 + (NBTN - 1) * 44) / 2.0f;
    for (int i = 0; i < NBTN; i++) {
        float cx = bx0 + i * 100 + 28, cy = 360;
        float s = home_focus == 1 ? zoom_at(i, btn_hl, 0.10f) : 1.0f;
        if (home_focus == 1 && btn_sel == i) draw_img(ui("ring.png"), cx, cy, 70 * s, 70 * s, 230, ACC_R);
        draw_img(ui(BTN_IMG[i]), cx, cy, 56 * s, 56 * s, 255, 0xFFFFFF);
        text_sc(XBOLD, 11, BTN_LBL[i], (int)cx, 396, home_focus == 1 && btn_sel == i ? 0xFFFFFF : 0xA9ADB7, 255, 1, s > 1.0f ? 1 + (s - 1) * 0.6f : 1.0f);
    }
    /* pie */
    if (music_on && song_cur >= 0) {
        char a[128], ti[160], f2[200]; song_title(song_cur, a, sizeof a, ti, sizeof ti); fit_text(XBOLD, 13, ti, 230, f2, sizeof f2);
        draw_img(ui("ic_note.png"), 34, 455, 14, 14, 255, ACC_L);
        text(XBOLD, 13, f2, 46, 446, ACC_L, 255, 0);
    } else text(BOLD, 12, "DoCashh v1 · R36S", 28, 448, 0x77738A, 255, 0);
    if (home_focus == 0 && n && idx[home_sel] == -1) { const char *h[][2] = {{"A", pend_has(cg.path) ? "Continuar" : "Jugar"}, {"Y", "Quitar del inicio"}}; hints(h, 2, 616, 446); }
    else if (home_focus == 0) { const char *h[][2] = {{"A", "Jugar"}, {"Y", "Quitar favorito"}}; hints(h, 2, 616, 446); }
    else { const char *h[][2] = {{"A", "Abrir"}}; hints(h, 1, 616, 446); }

    if (home_focus == 0) {
        if (pressed[K_LEFT] && home_sel > 0) home_sel--;
        if (pressed[K_RIGHT] && home_sel < n - 1) home_sel++;
        if (pressed[K_DOWN]) home_focus = 1;
        if (n && pressed[K_Y] && idx[home_sel] == -1) {
            last_hidden = 1; save_last(); show_pill("game", "Quitado del inicio", "Vuelve cuando juegues otra cosa");
        } else if (n && pressed[K_Y] && idx[home_sel] >= 0) {
            Game g; card_game(idx[home_sel], &g);
            if (g.sys >= 0) { fav_toggle(&g); show_pill("star", "Quitado de favoritos", g.name); }
        } else if (n && pressed[K_A]) {
            Game g; card_game(idx[home_sel], &g);
            if (g.sys >= 0) {
                game_ret = SC_HOME;
                if (pend_has(g.path)) { ask_game = g; ask_ret = SC_HOME; go(SC_RESUMEQ); }
                else launch_game(&sys[g.sys], &g, 0);
            }
        }
    } else {
        if (pressed[K_LEFT] && btn_sel > 0) btn_sel--;
        if (pressed[K_RIGHT] && btn_sel < NBTN - 1) btn_sel++;
        if (pressed[K_UP] && n) home_focus = 0;
        if (pressed[K_A]) {
            if (btn_sel == 0) { cam_x = -28; if (sel_sys < 1) sel_sys = prev_sys = 1; go(SC_CONSOLES); }
            else if (btn_sel == 1) { if (nsys && sys[0].virt) { sel_sys = 0; list_ret = SC_HOME; open_system(); if (screen != SC_LIST) sel_sys = 1; } }
            else if (btn_sel == 2) { music_ret = SC_HOME; load_songs(); music_sel = song_cur >= 0 ? song_cur : 0; go(SC_MUSIC); }
            else if (btn_sel == 3) open_search();
            else open_settings();
        }
    }
}

static void launch_game(Sys *y, Game *g, int resume);
static int bind_down(SDL_Joystick *j, const Bind *b);
/* partidas suspendidas con el menu de pausa (se pueden continuar despues) */
static StrList pend;
static Game cur_game; static int cur_sys = 0; static int pause_sel = 0; static float pause_hl = 0;
static int pend_has(const char *path) { for (int i = 0; i < pend.n; i++) if (!strcmp(pend.v[i], path)) return 1; return 0; }
static void pend_save(void) {
    char p[PATH_MAX]; snprintf(p, sizeof p, "%s/pendientes.txt", g_app);
    FILE *f = fopen(p, "w"); if (!f) return;
    for (int i = 0; i < pend.n; i++) fprintf(f, "%s\n", pend.v[i]);
    fclose(f);
}
static void pend_set(const char *path, int on) {
    int i; for (i = 0; i < pend.n; i++) if (!strcmp(pend.v[i], path)) break;
    if (on && i == pend.n) sl_add(&pend, path);
    if (!on && i < pend.n) { free(pend.v[i]); pend.v[i] = pend.v[--pend.n]; }
    pend_save();
}
static void pend_load(void) {
    char p[PATH_MAX], line[PATH_MAX]; snprintf(p, sizeof p, "%s/pendientes.txt", g_app);
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(line, sizeof line, f)) { line[strcspn(line, "\n")] = 0; if (line[0] && access(line, R_OK) == 0) sl_add(&pend, line); }
    fclose(f);
}
static void draw_list(float dt) {
    Sys *y = &sys[sel_sys];
    char p[PATH_MAX]; tile_path(y->theme, "bg_list.png", p, sizeof p);
    draw_img(img_slot(p), W / 2, H / 2, W, H, 255, 0xFFFFFF);
    bg_orbs();
    text(BLACK, 17, y->title, 152, 18, 0xFFFFFF, 255, 0);
    top_right();
    const int ROW = 34, LX = 20, LY = 66, ROWS = 10;
    float target_scroll = list_scroll;
    if (sel_game < target_scroll + 2) target_scroll = sel_game - 2;
    if (sel_game > target_scroll + ROWS - 3) target_scroll = sel_game - (ROWS - 3);
    if (target_scroll > ngames - ROWS) target_scroll = ngames - ROWS;
    if (target_scroll < 0) target_scroll = 0;
    list_scroll = approach(list_scroll, target_scroll, dt, 16);
    list_hl = approach(list_hl, (float)sel_game, dt, 22);
    SDL_Rect clip = {LX - 4, LY - 2, 300, ROW * ROWS + 4}; SDL_RenderSetClipRect(ren, &clip);
    float hy = LY + (list_hl - list_scroll) * ROW;
    Uint32 acc = y->color ? y->color : ACC_R;
    rrect(LX, (int)hy, 290, ROW - 4, 10, 0x2B2D33, 255);
    rrect(LX, (int)hy, 4, ROW - 4, 2, acc, 255);
    int first = (int)list_scroll; if (first < 0) first = 0;
    for (int i = first; i < ngames && i < first + ROWS + 2; i++) {
        float ry = LY + (i - list_scroll) * ROW;
        float ap = 1.0f;
        int x = LX + 14;
        int tw = text_sc(XBOLD, 15, games[i].shown, x, (int)ry + 6, i == sel_game ? 0xFFFFFF : 0xC9C6D3, 255, 0, zoom_at(i, list_hl, 0.05f));
        int ex = x + tw + 8;
        if (!y->virt && nfavs && fav_has(games[i].path)) { draw_img(ui("ic_star.png"), ex + 6, ry + 15, 13, 13, (int)(255 * ap), 0xFBBF24); ex += 18; }
        if (pend.n && pend_has(games[i].path)) rrect(ex, (int)ry + 12, 8, 8, 4, ACC_L, (int)(255 * ap));
    }
    SDL_RenderSetClipRect(ren, NULL);
    char pos[64]; snprintf(pos, sizeof pos, "%d de %d · L / R saltan de a 10", sel_game + 1, ngames);
    text(BOLD, 12, pos, LX + 4, LY + ROW * ROWS + 6, 0xA9ADB7, 255, 0);
    /* panel derecho */
    Game *g = &games[sel_game];
    Sys *gy = &sys[g->sys]; /* en Favoritos cada juego es de su propio sistema */
    SDL_Rect box = {318, 66, 304, 196};
    int shown = 0;
    /* al cambiar de juego la caratula entra con un desliz corto (ya cargada, nunca aparece a medias) */
    float slide = 1 - ease_out((SDL_GetTicks() - sel_game_t) / 180.0f);
    float bx = box.x + box.w / 2.0f + 14 * slide, bsc = 1.0f - 0.03f * slide;
    if (!g->img[0] && SDL_GetTicks() - sel_game_t > 700) cover_request(g);
    if (g->img[0]) {
        ImgSlot *im = img_slot(g->img);
        if (im->t) {
            float s = fminf((box.w - 16) / (float)im->w, (box.h - 16) / (float)im->h) * bsc;
            draw_img(im, bx, box.y + box.h / 2.0f, im->w * s, im->h * s, 255, 0xFFFFFF);
            shown = 1;
        }
    }
    if (!shown) {
        char tp[PATH_MAX]; tile_path(gy->theme, "system.png", tp, sizeof tp);
        draw_img(img_slot(tp), bx, box.y + box.h / 2.0f, 150 * bsc, 150 * bsc, 120, 0xFFFFFF);
    }
    char nm[200]; fit_text(BLACK, 19, g->name, 280, nm, sizeof nm);
    int nw = text(BLACK, 19, nm, 320, 276, 0xFFFFFF, 255, 0);
    int isfav = fav_has(g->path);
    if (isfav) draw_img(ui("ic_star.png"), 320 + nw + 14, 288, 17, 17, 255, 0xFBBF24);
    text(BOLD, 13, gy->title, 320, 302, 0xA9ADB7, 255, 0);
    int pending = pend_has(g->path);
    int bw2 = pending ? 146 : 118;
    rrect(320, 332, bw2, 40, 20, pending ? ACC_L : acc, 255);
    draw_img(ui("ic_play.png"), 342, 352, 16, 16, 255, 0x10242A);
    text(BLACK, 15, pending ? "Continuar" : "Jugar", 356, 342, 0x10242A, 255, 0);
    if (pending) text(BOLD, 12, "Tienes una partida en pausa", 320, 380, ACC_T, 255, 0);
    if (is_tool_sys(gy)) { const char *h2[][2] = {{"A", "Abrir"}, {"B", "Volver"}}; hints(h2, 2, 616, 446); }
    else { const char *h[][2] = {{"A", pending ? "Continuar" : "Jugar"}, {"Y", isfav ? "Quitar favorito" : "Favorito"}, {"B", "Volver"}}; hints(h, 3, 616, 446); }

    if (pressed[K_UP] && sel_game > 0) { sel_game--; sel_game_t = SDL_GetTicks(); }
    if (pressed[K_DOWN] && sel_game < ngames - 1) { sel_game++; sel_game_t = SDL_GetTicks(); }
    if (pressed[K_L]) { sel_game = sel_game > 10 ? sel_game - 10 : 0; sel_game_t = SDL_GetTicks(); }
    if (pressed[K_R]) { sel_game = sel_game + 10 < ngames ? sel_game + 10 : ngames - 1; sel_game_t = SDL_GetTicks(); }
    if (pressed[K_B]) { go(list_ret); return; }
    if (pressed[K_Y] && ngames > 0 && is_tool_sys(gy)) { show_pill("star", "Las herramientas no van a favoritos", "Solo los juegos"); return; }
    if (pressed[K_Y] && ngames > 0) {
        int on = fav_toggle(g);
        show_pill("star", on ? "Agregado a favoritos" : "Quitado de favoritos", g->name);
        if (y->virt) { /* en Favoritos se quita de la lista al tiro */
            load_fav_games();
            if (ngames == 0) { go(list_ret); return; }
            if (sel_game >= ngames) sel_game = ngames - 1;
            sel_game_t = SDL_GetTicks();
        }
        return;
    }
    if (pressed[K_A] && ngames > 0) {
        game_ret = SC_LIST;
        if (pending) { ask_game = *g; ask_ret = SC_LIST; go(SC_RESUMEQ); } else launch_game(gy, g, 0);
    }
}

static void draw_music(float dt) {
    draw_img(ui("bg_music.png"), W / 2, H / 2, W, H, 255, 0xFFFFFF); bg_orbs();
    text(BLACK, 18, "Música", 28, 22, 0xFFFFFF, 255, 0);
    top_right();
    if (!audio_ok) { text(BLACK, 16, "El audio no se pudo iniciar", W / 2, 200, 0xFFFFFF, 255, 1); }
    if (songs.n == 0) {
        text(BLACK, 18, "No hay canciones", W / 2, 190, 0xFFFFFF, 255, 1);
        text(BOLD, 14, "Pon tus MP3 en la carpeta roms/music", W / 2, 222, 0xC9C6D3, 255, 1);
    } else {
        if (music_on && !music_paused) music_rot += dt * 60;
        draw_img_rot(ui("disc.png"), 120, 150, 170, 170, music_rot);
        char a[128], ti[160], f[200];
        if (song_cur >= 0) {
            song_title(song_cur, a, sizeof a, ti, sizeof ti);
            text(XBOLD, 11, music_paused ? "EN PAUSA" : music_on ? "REPRODUCIENDO" : "DETENIDA", 232, 78, ACC_L, 255, 0);
            fit_text(BLACK, 22, ti, 380, f, sizeof f); text(BLACK, 22, f, 232, 96, 0xFFFFFF, 255, 0);
            fit_text(BOLD, 15, a, 380, f, sizeof f); text(BOLD, 15, f, 232, 128, 0xA9ADB7, 255, 0);
            Uint32 el = music_on ? (SDL_GetTicks() - song_t0) / 1000 : 0; char tm[32];
            snprintf(tm, sizeof tm, "%u:%02u", el / 60, el % 60); text(BOLD, 13, tm, 232, 156, 0xA9ADB7, 255, 0);
        } else {
            text(BLACK, 20, "Elige una canción", 232, 100, 0xFFFFFF, 255, 0);
            text(BOLD, 14, "A para reproducir", 232, 130, 0xA9ADB7, 255, 0);
        }
        /* controles */
        const char *ics[3] = {"ic_prev.png", music_on && !music_paused ? "ic_pause.png" : "ic_play.png", "ic_next.png"};
        for (int i = 0; i < 3; i++) {
            float cx = 270 + i * 64, cy = 205;
            if (i == 1) rrect((int)cx - 26, (int)cy - 26, 52, 52, 26, ACC, 255);
            draw_img(ui(ics[i]), cx, cy, 22, 22, 255, 0xFFFFFF);
        }
        /* interruptor: sonar al jugar */
        {
            int tx = 440, ty = 190;
            text(XBOLD, 12, "Sonar al jugar", tx, ty - 4, 0xFFFFFF, 255, 0);
            text(BOLD, 11, "SELECT para cambiar", tx, ty + 12, 0xA9ADB7, 255, 0);
            static float knob = 1;
            knob = approach(knob, music_in_game ? 1.0f : 0.0f, dt, 14);
            rrect(tx + 128, ty - 2, 44, 24, 12, music_in_game ? ACC : 0x4A4D56, 255);
            rrect(tx + 130 + (int)(20 * knob), ty, 20, 20, 10, 0xFFFFFF, 255);
        }
        /* lista */
        int LY = 262, ROW = 26, ROWS = 6;
        static float m_scroll = 0, m_hl = 0;
        float ts = m_scroll;
        if (music_sel < ts + 2) ts = music_sel - 2;
        if (music_sel > ts + ROWS - 3) ts = music_sel - (ROWS - 3);
        if (ts > songs.n - ROWS) ts = songs.n - ROWS; if (ts < 0) ts = 0;
        m_scroll = approach(m_scroll, ts, dt, 16); m_hl = approach(m_hl, (float)music_sel, dt, 22);
        SDL_Rect mclip = {20, LY - 3, 600, ROW * ROWS + 2}; SDL_RenderSetClipRect(ren, &mclip);
        rrect(24, (int)(LY + (m_hl - m_scroll) * ROW) - 2, 592, ROW - 2, 8, 0x2B2D33, 255);
        int first = (int)m_scroll;
        for (int i = first; i < songs.n && i < first + ROWS + 1; i++) {
            int y = (int)(LY + (i - m_scroll) * ROW);
            char ar[128], tt[160], line[300], fl[300]; song_title(i, ar, sizeof ar, tt, sizeof tt);
            snprintf(line, sizeof line, "%s%s%s", tt, ar[0] ? "  ·  " : "", ar);
            fit_text(XBOLD, 14, line, 540, fl, sizeof fl);
            if (i == song_cur && music_on) draw_img(ui("ic_note.png"), 42, y + 11, 13, 13, 255, ACC_L);
            text_sc(XBOLD, 14, fl, 56, y + 2, i == music_sel ? 0xFFFFFF : 0xC9C6D3, 255, 0, zoom_at(i, m_hl, 0.04f));
        }
        SDL_RenderSetClipRect(ren, NULL);
    }
    const char *h[][2] = {{"A", "Tocar"}, {"X", "Pausa"}, {"Y", "Detener"}, {"L/R", "Cambiar"}, {"B", "Volver"}};
    hints(h, 5, 616, 446);
    if (pressed[K_UP] && music_sel > 0) music_sel--;
    if (pressed[K_DOWN] && music_sel < songs.n - 1) music_sel++;
    if (pressed[K_A] && songs.n) play_song(music_sel);
    if (pressed[K_X] && music_on && audio_ok) {
        if (music_paused) { au_pause(0); music_paused = 0; show_pill("play", "Reanudada", ""); }
        else { au_pause(1); music_paused = 1; show_pill("pause", "En pausa", ""); }
    }
    if (pressed[K_Y] && music_on) { stop_music(); show_pill("pause", "Música detenida", ""); }
    if (pressed[K_R] && songs.n) { play_song(song_cur + 1); music_sel = song_cur; }
    if (pressed[K_L] && songs.n) { play_song(song_cur - 1); music_sel = song_cur; }
    if (pressed[K_SELECT] && !held[K_START]) {
        music_in_game = !music_in_game; save_settings();
        show_pill("note", music_in_game ? "La música seguirá sonando" : "La música se pausará", "al abrir un juego");
    }
    if (pressed[K_B]) go(music_ret);
}

static void draw_confirm(float dt) {
    home_bg();
    float a = ease_out((SDL_GetTicks() - screen_t0) / 250.0f);
    rrect(0, 0, W, H, 0, 0x000000, (int)(150 * a));
    const char *q[5] = {"¿Apagar la consola?", "¿Reiniciar la consola?", "¿Volver a EmulationStation?", "¿Salir sin guardar?", "¿Borrar las partidas en pausa?"};
    int bw = 380, bh = 150, x = W / 2 - bw / 2, y = H / 2 - bh / 2 + (int)(20 * (1 - a));
    rrect(x, y, bw, bh, 22, 0x1E1F24, (int)(255 * a));
    text(BLACK, 20, q[confirm_kind], W / 2, y + 30, 0xFFFFFF, (int)(255 * a), 1);
    text(BOLD, 13, confirm_kind == 2 ? "Puedes volver a abrir DoCashh desde Ports" : confirm_kind == 3 ? "Se pierde el punto donde pausaste" : confirm_kind == 4 ? "Esos juegos empezarán desde el inicio" : "Guarda tu partida antes", W / 2, y + 62, 0xA9ADB7, (int)(255 * a), 1);
    int ok = dlg_buttons(x + 40, y + 94, 140, 20, "Sí", "No", ACC_R, 0x10242A, (int)(255 * a), dt);
    const char *h[][2] = {{"A", "Elegir"}, {"B", "Cancelar"}};
    hints(h, 2, 616, 446);
    if (pressed[K_B] || (ok && dlg_sel == 1)) { go(confirm_ret); return; }
    if (ok) {
        if (confirm_kind == 2) g_quit = 1;
        else if (confirm_kind == 4) { while (pend.n) { free(pend.v[pend.n - 1]); pend.n--; } pend_save(); show_pill("game", "Partidas en pausa borradas", ""); go(SC_SETTINGS); }
        else if (confirm_kind == 3) { pend_set(cur_game.path, 0); show_pill("game", "Saliste del juego", ""); go(game_ret); }
        else {
            stop_music();
            SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren); SDL_RenderPresent(ren);
            if (system(confirm_kind == 0 ? "sudo shutdown now" : "sudo reboot") != 0) LOG("fallo apagar/reiniciar");
            g_quit = 1;
        }
    }
}

/* ------------------------------------------------------------ video/audio */
static int video_init(void) {
    if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) != 0) { LOG("SDL video: %s", SDL_GetError()); return 0; }
    win = SDL_CreateWindow("DoCashh", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, W, H,
                           getenv("DOCASHH_WINDOWED") ? 0 : SDL_WINDOW_FULLSCREEN);
    if (!win) { LOG("ventana: %s", SDL_GetError()); return 0; }
    int soft = getenv("DOCASHH_SOFT") != NULL;
    ren = SDL_CreateRenderer(win, -1, soft ? SDL_RENDERER_SOFTWARE : (SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC));
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { LOG("renderer: %s", SDL_GetError()); return 0; }
    SDL_RenderSetLogicalSize(ren, W, H);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_ShowCursor(SDL_DISABLE);
    if (SDL_NumJoysticks() > 0) { joy = SDL_JoystickOpen(0); LOG("control: %s", SDL_JoystickName(joy)); }
    return 1;
}
static void video_quit(void) {
    clear_caches();
    for (int i = 0; i < nfonts; i++) TTF_CloseFont(fonts[i].f);
    nfonts = 0;
    if (joy) SDL_JoystickClose(joy); joy = NULL;
    if (ren) SDL_DestroyRenderer(ren); ren = NULL;
    if (win) SDL_DestroyWindow(win); win = NULL;
    SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK);
}
static int have_dmixer(void);
static void audio_health(void) {} /* el motor propio se recupera solo */
static void audio_init(void) {
    if (eng_start()) {
        static const char *SF[3] = {"move.wav", "select.wav", "back.wav"};
        for (int k = 0; k < 3; k++) { char p[PATH_MAX]; snprintf(p, sizeof p, "%s/assets/sfx/%s", g_app, SF[k]); if (!esfx[k].d) load_snd(p, &esfx[k]); }
        audio_ok = 1; LOG("audio: motor propio -> aplay -> mezclador");
        return;
    }
    /* respaldo: SDL_mixer normal */
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { LOG("SDL audio: %s", SDL_GetError()); return; }
    Mix_Init(MIX_INIT_MP3 | MIX_INIT_OGG | MIX_INIT_FLAC);
    if (Mix_OpenAudio(44100, AUDIO_S16LSB, 2, 1024) != 0) { LOG("Mix_OpenAudio: %s", Mix_GetError()); return; }
    Mix_HookMusicFinished(song_finished);
    audio_ok = 1; LOG("audio: SDL_mixer directo (sin aplay)");
    static const char *SFX[3] = {"move.wav", "select.wav", "back.wav"};
    for (int k = 0; k < 3; k++) {
        char p[PATH_MAX]; snprintf(p, sizeof p, "%s/assets/sfx/%s", g_app, SFX[k]);
        sfx[k] = Mix_LoadWAV_RW(SDL_RWFromFile(p, "rb"), 1); if (sfx[k]) Mix_VolumeChunk(sfx[k], 80);
    }
}
static void audio_quit(void) {
    if (E.on) { eng_stop(); audio_ok = 0; song_done = 0; return; }
    if (audio_ok) { Mix_HaltMusic(); Mix_HaltChannel(-1); song_done = 0; if (mus) Mix_FreeMusic(mus); mus = NULL;
        for (int k = 0; k < 3; k++) { if (sfx[k]) Mix_FreeChunk(sfx[k]); sfx[k] = NULL; } Mix_CloseAudio(); }
    audio_ok = 0; SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

/* ------------------------------------------------ transiciones limpias */
/* Cuando DoCashh suelta la pantalla (para abrir un juego) lo que se ve es el "framebuffer"
   de la consola: ahi quedaba la imagen de carga del firmware o la consola de texto con su cursor.
   DoCashh pone la consola en modo grafico (sin texto ni cursor) y dibuja en ese framebuffer
   su propia pantalla de transicion, asi entre DoCashh y el juego nunca se ve otra cosa. */
static int fb_warned = 0;
static void tty_text_reset(void) {
    int fd = open("/dev/tty1", O_WRONLY | O_NOCTTY);
    if (fd >= 0) { if (write(fd, "\033c\033[?25l", 8)) {} close(fd); }
}
static int kd_set(int graphics) {
    int fd = open("/dev/tty1", O_RDWR | O_NOCTTY);
    if (fd < 0) fd = open("/dev/tty1", O_WRONLY | O_NOCTTY);
    if (fd < 0) return -1;
    int r = ioctl(fd, KDSETMODE, graphics ? KD_GRAPHICS : KD_TEXT);
    close(fd); return r;
}
static void tty_mode(int graphics) {
    if (getenv("DOCASHH_TEST")) return;
    if (!graphics) tty_text_reset();
    if (kd_set(graphics) != 0) { /* sin permiso: se lo pide a sudo */
        char c[PATH_MAX + 64]; snprintf(c, sizeof c, "sudo -n '%s' --kd %d >/dev/null 2>&1", g_exe, graphics);
        if (system(c)) LOG("no pude cambiar el modo de la consola");
    }
    if (graphics) tty_text_reset();
}
static void on_crash(int sig) { kd_set(0); signal(sig, SIG_DFL); raise(sig); }
static void fb_put(const Uint32 *px, int w, int h) {
    if (getenv("DOCASHH_TEST") || !px) return;
    int fd = open("/dev/fb0", O_RDWR);
    if (fd < 0) { if (system("sudo -n chmod 666 /dev/fb0 2>/dev/null")) {} fd = open("/dev/fb0", O_RDWR); }
    if (fd < 0) { if (!fb_warned++) LOG("fb0: no se puede abrir"); return; }
    struct fb_var_screeninfo v; struct fb_fix_screeninfo f;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &v) || ioctl(fd, FBIOGET_FSCREENINFO, &f)) { close(fd); return; }
    int bpp = v.bits_per_pixel / 8;
    if (!fb_warned++) LOG("fb0: %ux%u %dbpp linea %u desplaz %u,%u", v.xres, v.yres, v.bits_per_pixel, f.line_length, v.xoffset, v.yoffset);
    if ((bpp != 4 && bpp != 2) || (v.xres < v.yres) != (w < h)) { close(fd); return; } /* pantalla rotada: no se toca */
    unsigned char *row = malloc(f.line_length);
    if (!row) { close(fd); return; }
    off_t base = (off_t)v.yoffset * f.line_length + (off_t)v.xoffset * bpp;
    for (unsigned y = 0; y < v.yres; y++) {
        const Uint32 *src = px + (size_t)(y * h / v.yres) * w;
        for (unsigned x = 0; x < v.xres; x++) {
            Uint32 c = src[x * w / v.xres];
            unsigned r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
            Uint32 o = ((r >> (8 - v.red.length)) << v.red.offset) | ((g >> (8 - v.green.length)) << v.green.offset) |
                       ((b >> (8 - v.blue.length)) << v.blue.offset);
            if (v.transp.length) o |= ((1u << v.transp.length) - 1) << v.transp.offset;
            if (bpp == 4) memcpy(row + x * 4, &o, 4); else { Uint16 o2 = (Uint16)o; memcpy(row + x * 2, &o2, 2); }
        }
        if (pwrite(fd, row, (size_t)v.xres * bpp, base + (off_t)y * f.line_length) < 0) break;
    }
    free(row); close(fd);
}
/* pantalla de transicion: 0 limpia, 1 guardando partida */
static void draw_transition(int kind, int alpha) {
    if (alpha <= 0) return;
    rrect(0, 0, W, H, 0, 0x141218, alpha);
    if (kind == 2) return; /* solo oscuro */
    draw_img(ui("orb.png"), W / 2, H / 2 - 6, 520, 340, alpha * 55 / 100, 0xFFFFFF);
    ImgSlot *ti = ui("title.png");
    if (ti->t) draw_img(ti, W / 2, H / 2 - 6, ti->w * 0.62f, ti->h * 0.62f, alpha, 0xFFFFFF);
    if (kind == 1) text(BOLD, 14, "Guardando tu partida…", W / 2, H / 2 + 34, ACC_T, alpha, 1);
}
/* dibuja la transicion (sin mostrarla) y devuelve sus pixeles */
static Uint32 *grab_transition(int kind, int *w, int *h) {
    int ow = W, oh = H; SDL_GetRendererOutputSize(ren, &ow, &oh);
    Uint32 *px = malloc((size_t)ow * oh * 4); if (!px) return NULL;
    SDL_SetRenderDrawColor(ren, 20, 18, 24, 255); SDL_RenderClear(ren);
    draw_transition(kind, 255);
    SDL_RenderSetViewport(ren, NULL);
    SDL_Rect all = {0, 0, ow, oh};
    if (SDL_RenderReadPixels(ren, &all, SDL_PIXELFORMAT_ARGB8888, px, ow * 4) != 0) { free(px); return NULL; }
    SDL_RenderSetLogicalSize(ren, W, H);
    *w = ow; *h = oh; return px;
}

static void save_last(void) {
    char p[PATH_MAX]; snprintf(p, sizeof p, "%s/ultimo.txt", g_app);
    FILE *f = fopen(p, "w"); if (f) { fprintf(f, "%s\n%s\n%s\n%s\n%d\n", last_sys, last_rom, last_name, last_img, last_hidden); fclose(f); }
}
static void save_settings(void) {
    char p[PATH_MAX]; snprintf(p, sizeof p, "%s/ajustes.txt", g_app);
    FILE *f = fopen(p, "w");
    if (f) { fprintf(f, "musica_en_juego=%d\nvolumen_en_juego=%d\ntema=%d\nsonidos=%d\nfondos_animados=%d\napagado_auto=%d\n",
                     music_in_game, music_game_vol, theme_idx, sfx_on, bg_anim, auto_off_min);
              fprintf(f, "seguir_jugando=%d\nvolumen_juegos=%d\n", show_continue, game_vol); fclose(f); }
}
static void load_settings(void) {
    char p[PATH_MAX], line[128]; snprintf(p, sizeof p, "%s/ajustes.txt", g_app);
    FILE *f = fopen(p, "r"); if (!f) return;
    while (fgets(line, sizeof line, f)) {
        if (!strncmp(line, "musica_en_juego=", 16)) music_in_game = atoi(line + 16) != 0;
        if (!strncmp(line, "volumen_en_juego=", 17)) { music_game_vol = atoi(line + 17); if (music_game_vol < 10 || music_game_vol > 100) music_game_vol = 70; }
        if (!strncmp(line, "tema=", 5)) apply_theme(atoi(line + 5));
        if (!strncmp(line, "sonidos=", 8)) sfx_on = atoi(line + 8) != 0;
        if (!strncmp(line, "fondos_animados=", 16)) bg_anim = atoi(line + 16) != 0;
        if (!strncmp(line, "apagado_auto=", 13)) auto_off_min = atoi(line + 13);
        if (!strncmp(line, "seguir_jugando=", 15)) show_continue = atoi(line + 15) != 0;
        if (!strncmp(line, "volumen_juegos=", 15)) { game_vol = atoi(line + 15); if (game_vol < 10 || game_vol > 100) game_vol = 100; }
    }
    fclose(f);
}
static void load_last(void) {
    char p[PATH_MAX]; snprintf(p, sizeof p, "%s/ultimo.txt", g_app);
    FILE *f = fopen(p, "r"); if (!f) return;
    if (fgets(last_sys, sizeof last_sys, f)) last_sys[strcspn(last_sys, "\n")] = 0;
    if (fgets(last_rom, sizeof last_rom, f)) last_rom[strcspn(last_rom, "\n")] = 0;
    if (fgets(last_name, sizeof last_name, f)) last_name[strcspn(last_name, "\n")] = 0;
    if (fgets(last_img, sizeof last_img, f)) last_img[strcspn(last_img, "\n")] = 0;
    char hb[16]; if (fgets(hb, sizeof hb, f)) last_hidden = atoi(hb) != 0;
    fclose(f);
    if (!last_name[0] && last_rom[0]) { basename_noext(last_rom, last_name, sizeof last_name); clean_name(last_name); }
}

static void replace_all(char *s, size_t n, const char *from, const char *to) {
    char out[4096]; size_t o = 0; size_t fl = strlen(from), tl = strlen(to);
    for (const char *p = s; *p && o < sizeof out - 1;) {
        if (strncmp(p, from, fl) == 0) { if (o + tl >= sizeof out - 1) break; memcpy(out + o, to, tl); o += tl; p += fl; }
        else out[o++] = *p++;
    }
    out[o] = 0; snprintf(s, n, "%s", out);
}
/* ------------------------------------------------ RetroArch: avisos y pausa */
/* DoCashh le habla a RetroArch por la red local (comandos UDP, puerto 55355).
   Para eso los juegos abiertos desde DoCashh cargan un ajuste extra (--appendconfig)
   que no toca la configuracion normal de RetroArch. */
static void ra_send(const char *msg) {
    int s = socket(AF_INET, SOCK_DGRAM, 0); if (s < 0) return;
    struct sockaddr_in a; memset(&a, 0, sizeof a);
    a.sin_family = AF_INET; a.sin_port = htons(55355); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sendto(s, msg, strlen(msg), 0, (struct sockaddr *)&a, sizeof a); close(s);
}
static void ra_msg_song(void) {
    if (song_cur < 0) return;
    char a[128], t[160], m[400]; song_title(song_cur, a, sizeof a, t, sizeof t);
    snprintf(m, sizeof m, "SHOW_MSG Sonando: %s%s%s", t, a[0] ? " - " : "", a); ra_send(m);
}
/* el mezclador "dmixer" de ~/.asoundrc permite que suenen varios programas a la vez.
   DoCashh y RetroArch lo piden por nombre (con "default" iban directo a la tarjeta y la bloqueaban). */
static int have_dmixer(void) {
    char p[PATH_MAX]; snprintf(p, sizeof p, "%s/.asoundrc", getenv("HOME") ? getenv("HOME") : "/home/ark");
    char *t = read_file(p, NULL); int ok = t && strstr(t, "pcm.dmixer") != NULL; free(t); return ok;
}
static void write_ra_cfgs(void) {
    for (int k = 0; k < 2; k++) {
        char p[PATH_MAX]; snprintf(p, sizeof p, "%s/%s", g_app, k ? "ra_continuar.cfg" : "ra_docashh.cfg");
        FILE *f = fopen(p, "w"); if (!f) { LOG("no pude escribir %s", p); continue; }
        fprintf(f, "network_cmd_enable = \"true\"\nnetwork_cmd_port = \"55355\"\n"
                   "savestate_auto_save = \"true\"\nsavestate_auto_load = \"%s\"\n"
                   "input_screenshot_btn = \"nul\"\n" /* SELECT+Y queda para la pausa de DoCashh */, k ? "true" : "false");
        /* SELECT + izquierda/derecha son de DoCashh (musica): se sueltan los atajos de RetroArch que puedan estar ahi
           (por ejemplo "avance rapido", que hacia que el juego se acelerara y se silenciara) */
        static const char *HK[] = {"hold_fast_forward", "hold_slowmotion", "toggle_slowmotion", "rewind", "frame_advance",
            "shader_next", "shader_prev", "disk_next", "disk_prev", "disk_eject_toggle", "volume_up", "volume_down", "audio_mute",
            "movie_record_toggle", "recording_toggle", "streaming_toggle", "cheat_index_plus", "cheat_index_minus", "cheat_toggle",
            "netplay_game_watch", "overlay_next", "grab_mouse_toggle", "game_focus_toggle", "desktop_menu_toggle", "ai_service",
            "fps_toggle", "osk_toggle", "toggle_fullscreen", "send_debug_info", "runahead_toggle", "preempt_toggle", NULL};
        for (int i = 0; HK[i]; i++) fprintf(f, "input_%s_btn = \"nul\"\ninput_%s_axis = \"nul\"\n", HK[i], HK[i]);
        static const char *AX[] = {"toggle_fast_forward", "pause_toggle", "reset", "menu_toggle", "exit_emulator", "save_state",
            "load_state", "state_slot_increase", "state_slot_decrease", "screenshot", NULL};
        for (int i = 0; AX[i]; i++) fprintf(f, "input_%s_axis = \"nul\"\n", AX[i]);
        /* musica + juego a la vez: RetroArch usa el mismo mezclador (dmix) que DoCashh, al mismo ritmo (44100 Hz),
           con el driver "alsa" (el "alsathread" se descontrolaba al compartir el audio y el juego se aceleraba).
           vsync asegura que el juego nunca vaya mas rapido de lo normal. */
        /* el audio compartido se arregla en ~/.asoundrc (arreglar_audio.sh); aca no se toca el audio ni el video de RetroArch */
        fprintf(f, "config_save_on_exit = \"false\"\n"); /* que nada de esto se guarde en tu retroarch.cfg normal */
        /* volumen propio de los juegos (en decibeles, como lo pide RetroArch) */
        fprintf(f, "audio_volume = \"%.1f\"\n", game_vol >= 100 ? 0.0 : 20.0 * log10(game_vol / 100.0));
        /* RetroArch ya usa "default" (= el mezclador de ~/.asoundrc); no se toca */
        /* registro de RetroArch para revisar problemas de audio */
        fprintf(f, "log_to_file = \"true\"\nlog_to_file_timestamp = \"false\"\nlog_dir = \"%s\"\nlog_verbosity = \"true\"\nfrontend_log_level = \"1\"\nlibretro_log_level = \"2\"\n", g_app);
        fclose(f);
    }
}
/* agrega --appendconfig despues de "retroarch" / "retroarch32" (solo si el comando los usa) */
static int inject_ra(char *cmd, size_t n, int resume) {
    char cfg[PATH_MAX + 64]; snprintf(cfg, sizeof cfg, "--appendconfig '%s/%s' -L ", g_app, resume ? "ra_continuar.cfg" : "ra_docashh.cfg");
    const char *bins[2] = {"retroarch32 -L ", "retroarch -L "};
    for (int b = 0; b < 2; b++) {
        char *hit = strstr(cmd, bins[b]);
        if (!hit || (hit > cmd && hit[-1] != '/' && hit[-1] != ' ')) continue;
        char out[4096]; size_t pre = (size_t)(hit - cmd) + strlen(bins[b]) - 3; /* hasta "retroarch " */
        snprintf(out, sizeof out, "%.*s%s%s", (int)pre, cmd, cfg, hit + strlen(bins[b]));
        snprintf(cmd, n, "%s", out); return 1;
    }
    return 0;
}
static int bind_down(SDL_Joystick *j, const Bind *b) {
    if (!j) return 0;
    switch (b->type) {
    case 1: return SDL_JoystickGetButton(j, b->id);
    case 2: return (SDL_JoystickGetHat(j, b->id) & b->value) != 0;
    case 3: { int v = SDL_JoystickGetAxis(j, b->id); return b->value < 0 ? v < -16000 : v > 16000; }
    }
    return 0;
}
/* cambiar de cancion con el juego abierto (enciende el audio si estaba apagado) */
static void ingame_song(int dir) {
    if (songs.n == 0) load_songs();
    if (songs.n == 0) { ra_send("SHOW_MSG No hay canciones en la carpeta music"); return; }
    if (!audio_ok) audio_init();
    if (!audio_ok) { ra_send("SHOW_MSG DoCashh: no se pudo iniciar el audio"); return; }
    au_volume(MIX_MAX_VOLUME * music_game_vol / 100);
    play_song(song_cur < 0 ? (dir > 0 ? 0 : songs.n - 1) : song_cur + dir);
    ra_msg_song();
}

/* ---- atajos para ports de PC (no hay guardado rapido ni se puede dibujar encima del juego) ---- */
static void ingame_music_toggle(void) {
    if (!audio_ok || !music_on) { ingame_song(+1); return; }
    if (music_paused) { au_pause(0); music_paused = 0; } else { au_pause(1); music_paused = 1; }
    LOG("musica en juego: %s", music_paused ? "pausa" : "sigue");
}
static void ingame_music_vol(int d) {
    music_game_vol += d; if (music_game_vol < 10) music_game_vol = 10; if (music_game_vol > 100) music_game_vol = 100;
    if (audio_ok) au_volume(MIX_MAX_VOLUME * music_game_vol / 100);
    save_settings(); LOG("volumen musica en juego: %d", music_game_vol);
}
/* cierra el juego del port pero deja vivos los scripts, para que hagan su limpieza (desmontar, etc.) */
static int port_signal(pid_t pg, const char *sig) {
    DIR *d = opendir("/proc"); if (!d) return 0;
    char list[2048] = ""; size_t o = 0; int n = 0; struct dirent *e;
    while ((e = readdir(d))) {
        if (!isdigit((unsigned char)e->d_name[0])) continue;
        char p[64], buf[512]; snprintf(p, sizeof p, "/proc/%s/stat", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        size_t r = fread(buf, 1, sizeof buf - 1, f); fclose(f); buf[r] = 0;
        char *lp = strchr(buf, '('), *rp = strrchr(buf, ')'); if (!lp || !rp) continue;
        char comm[64]; size_t cl = (size_t)(rp - lp - 1); if (cl >= sizeof comm) cl = sizeof comm - 1;
        memcpy(comm, lp + 1, cl); comm[cl] = 0;
        char st; int ppid, pgrp; if (sscanf(rp + 2, "%c %d %d", &st, &ppid, &pgrp) != 3) continue;
        if (pgrp != pg || atoi(e->d_name) == (int)getpid()) continue;
        /* el nombre real sale de cmdline (comm se corta a 15 letras) */
        char a0[256] = "";
        snprintf(p, sizeof p, "/proc/%s/cmdline", e->d_name);
        f = fopen(p, "r");
        if (f) { size_t k = fread(a0, 1, sizeof a0 - 1, f); fclose(f); a0[k] = 0; }
        const char *bn = strrchr(a0, '/'); bn = bn ? bn + 1 : (a0[0] ? a0 : comm);
        size_t ln = strlen(bn);
        if (!strcmp(bn, "sh") || !strcmp(bn, "bash") || !strcmp(bn, "dash") || !strcmp(bn, "sudo") || !strcmp(bn, "env") ||
            !strcmp(bn, "tee") || (ln > 3 && !strcmp(bn + ln - 3, ".sh"))) continue;
        if (o + 16 < sizeof list) o += (size_t)snprintf(list + o, sizeof list - o, " %s", e->d_name);
        n++;
    }
    closedir(d);
    if (n) {
        char cmd[2200]; snprintf(cmd, sizeof cmd, "sudo -n kill -%s%s 2>/dev/null || kill -%s%s 2>/dev/null", sig, list, sig, list);
        LOG("salir del port (%s):%s", sig, list);
        if (system(cmd)) {}
    }
    return n;
}

static void launch_game(Sys *y, Game *g, int resume) {
    if (g != &cur_game) cur_game = *g;
    cur_sys = (int)(y - sys);
    char q[PATH_MAX * 2]; size_t o = 0; q[o++] = '\'';
    for (const char *p = cur_game.path; *p && o < sizeof q - 6; p++) {
        if (*p == '\'') { memcpy(q + o, "'\\''", 4); o += 4; } else q[o++] = *p;
    }
    q[o++] = '\''; q[o] = 0;
    char cmd[4096]; snprintf(cmd, sizeof cmd, "%s", y->cmd);
    replace_all(cmd, sizeof cmd, "%ROM%", q);
    replace_all(cmd, sizeof cmd, "%EMULATOR%", y->emu);
    replace_all(cmd, sizeof cmd, "%CORE%", y->core);
    replace_all(cmd, sizeof cmd, "%GOVERNOR%", "performance");
    /* "perfmax" del firmware muestra su imagen de "cargando": se quita y DoCashh sube el rendimiento por su cuenta */
    {
        char *pm = strstr(cmd, "sudo perfmax");
        char *semi = pm ? strchr(pm, ';') : NULL;
        if (pm && semi) {
            memmove(pm, semi + 1, strlen(semi + 1) + 1);
            if (system("sudo -n sh -c 'for f in /sys/devices/system/cpu/cpufreq/policy*/scaling_governor /sys/class/devfreq/*/governor; do echo performance > \"$f\"; done' 2>/dev/null")) {}
        }
    }
    int is_ra = inject_ra(cmd, sizeof cmd, resume);
    LOG("lanzando%s: %s", resume ? " (continuar)" : "", cmd);
    if (!is_tool_sys(y)) { /* las herramientas no quedan como "seguir jugando" */
        snprintf(last_sys, sizeof last_sys, "%s", y->theme); snprintf(last_rom, sizeof last_rom, "%s", cur_game.path);
        snprintf(last_name, sizeof last_name, "%s", cur_game.name); snprintf(last_img, sizeof last_img, "%s", cur_game.img); last_hidden = 0; save_last();
    }
    /* pantalla de salida */
    for (int i = 0; i <= 12; i++) {
        SDL_SetRenderDrawColor(ren, 20, 18, 24, 255); SDL_RenderClear(ren);
        text(BLACK, 22, cur_game.name, W / 2, 210, 0xFFFFFF, 255 * i / 12, 1);
        text(BOLD, 14, resume ? "Volviendo al juego…" : "Abriendo…", W / 2, 244, ACC_T, 255 * i / 12, 1);
        if (is_ra && !resume) text(BOLD, 12, "SELECT + Y: pausa   ·   SELECT + izq / der: canción", W / 2, 420, 0x8E8A9C, 255 * i / 12, 1);
        else if (!is_ra && !is_tool_sys(y)) {
            text(BOLD, 12, "SELECT + X: música   ·   SELECT + izq / der: canción   ·   SELECT + arriba / abajo: volumen", W / 2, 404, 0x8E8A9C, 255 * i / 12, 1);
            text(BOLD, 12, "Mantén SELECT + Y para salir (guarda antes en el juego)", W / 2, 424, 0x8E8A9C, 255 * i / 12, 1);
        }
        SDL_RenderPresent(ren); SDL_Delay(16);
    }
    if (!resume && (is_ra || !is_tool_sys(y))) SDL_Delay(is_ra ? 900 : 1600); /* que alcance a leerse la ayuda */
    for (int i = 0; i <= 10; i++) { /* el texto se funde en la pantalla de transicion */
        SDL_SetRenderDrawColor(ren, 20, 18, 24, 255); SDL_RenderClear(ren);
        text(BLACK, 22, cur_game.name, W / 2, 210, 0xFFFFFF, 255 * (10 - i) / 10, 1);
        draw_transition(0, 255 * i / 10);
        SDL_RenderPresent(ren); SDL_Delay(16);
    }
    int tw0 = 0, th0 = 0, tw1 = 0, th1 = 0;
    Uint32 *fr_clean = grab_transition(0, &tw0, &th0), *fr_save = is_ra ? grab_transition(1, &tw1, &th1) : NULL;
    SDL_SetRenderDrawColor(ren, 20, 18, 24, 255); SDL_RenderClear(ren); draw_transition(0, 255); SDL_RenderPresent(ren);
    fb_put(fr_clean, tw0, th0);
    if (getenv("DOCASHH_DUMPTRANS") && fr_save) { /* solo pruebas en PC */
        SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormatFrom(fr_save, tw1, th1, 32, tw1 * 4, SDL_PIXELFORMAT_ARGB8888);
        if (sf) { IMG_SavePNG(sf, getenv("DOCASHH_DUMPTRANS")); SDL_FreeSurface(sf); }
    }
    int was_music = music_on && !music_paused; int cur = song_cur;
    int keep_music = was_music && music_in_game && audio_ok;
    if (keep_music) au_volume(MIX_MAX_VOLUME * music_game_vol / 100); /* un poco mas bajo para no tapar el juego */
    else audio_quit();
    video_quit();
    int rc = -1, pause_req = 0;
    int tool = is_tool_sys(y);
    char full[4300];
    if (tool) { /* las herramientas de ArkOS se manejan en la consola de texto: se les deja la pantalla y el teclado */
        snprintf(full, sizeof full, "( %s ) </dev/tty1", cmd);
        tty_mode(0);
    } else snprintf(full, sizeof full, "( %s ) </dev/null >/dev/null 2>&1", cmd); /* nada se escribe en pantalla */
    pid_t pid = fork();
    if (pid == 0) { child_close_fds(); if (!tool) setpgid(0, 0); execl("/bin/sh", "sh", "-c", full, (char *)NULL); _exit(127); }
    if (pid > 0 && !tool) setpgid(pid, pid);
    if (pid > 0) {
        int st = 0;
        SDL_InitSubSystem(SDL_INIT_JOYSTICK);
        SDL_Joystick *gj = SDL_NumJoysticks() > 0 ? SDL_JoystickOpen(0) : NULL;
        LOG("control durante el juego: %s", gj ? "si" : "no");
        int pr = 0, pl = 0, pp = 0, termd = 0, killd = 0;
        int port_mode = !is_ra && !tool, pmx = 0, pvu = 0, pvd = 0, quit_req = 0;
        Uint32 hold_t = 0, tquit = 0;
        Uint32 t0 = SDL_GetTicks(), tq = 0;
        const char *tp = getenv("DOCASHH_TEST_PAUSE"); Uint32 test_pause = tp ? (Uint32)atoi(tp) : 0;
        while (waitpid(pid, &st, WNOHANG) == 0) {
            Uint32 now = SDL_GetTicks();
            if (gj) SDL_JoystickUpdate();
            SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
            int sel = bind_down(gj, &binds[K_SELECT]);
            int r = sel && bind_down(gj, &binds[K_RIGHT]);
            int l = sel && bind_down(gj, &binds[K_LEFT]);
            int pz = sel && bind_down(gj, &binds[K_Y]); /* SELECT+R3 lo usa el firmware para decir la bateria */
            if (test_pause && !pause_req && now - t0 > test_pause) pz = 1;
            if (r && !pr) ingame_song(+1);
            if (l && !pl) ingame_song(-1);
            if (port_mode) {
                int mx = sel && bind_down(gj, &binds[K_X]);
                int vu = sel && bind_down(gj, &binds[K_UP]);
                int vd = sel && bind_down(gj, &binds[K_DOWN]);
                if (mx && !pmx) ingame_music_toggle();
                if (vu && !pvu) ingame_music_vol(+10);
                if (vd && !pvd) ingame_music_vol(-10);
                pmx = mx; pvu = vu; pvd = vd;
                if (pz && !quit_req) {
                    if (!hold_t) hold_t = now;
                    else if (now - hold_t > 2000) { quit_req = 1; tquit = now; fb_put(fr_clean, tw0, th0); port_signal(pid, "TERM"); }
                } else if (!pz) hold_t = 0;
                if (quit_req) {
                    Uint32 el = now - tquit;
                    if (el > 5000 && !killd) { port_signal(pid, "KILL"); killd = 1; }
                    if (el > 15000 && termd != 2) { LOG("el port no termina, cierre total"); char kc[96]; snprintf(kc, sizeof kc, "sudo -n kill -KILL -- -%d 2>/dev/null", (int)pid); if (system(kc)) {} kill(-pid, SIGKILL); termd = 2; }
                }
            }
            if (pz && !pp && !pause_req && !port_mode) {
                if (is_ra) {
                    /* cierre directo por senal: RetroArch guarda y sale sin preguntar "presiona otra vez" */
                    pause_req = 1; tq = now; LOG("pausa pedida");
                    fb_put(fr_save, tw1, th1); /* lo que se vera mientras se cierra el juego */
                    if (system("pkill -TERM -x retroarch; pkill -TERM -x retroarch32")) {}
                } else LOG("pausa: este emulador no es RetroArch");
            }
            pr = r; pl = l; pp = pz;
            if (pause_req) {
                Uint32 el = now - tq;
                if (el > 6000 && !termd) { LOG("RetroArch sigue abierto, reintento"); if (system("pkill -TERM -x retroarch; pkill -TERM -x retroarch32")) {} termd = 1; }
                if (el > 12000 && !killd) { LOG("cierre forzado"); if (system("pkill -KILL -x retroarch; pkill -KILL -x retroarch32")) {} killd = 1; }
                if (el > 20000) kill(pid, SIGKILL);
            }
            /* si una cancion termina, pasa a la siguiente */
            if (audio_ok && song_done) {
                song_done = 0;
                if (music_on && !music_paused && !au_playing()) { play_song(song_cur + 1); ra_msg_song(); }
            }
            audio_health();
            SDL_Delay(30);
        }
        if (gj) SDL_JoystickClose(gj);
        SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
        rc = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
    }
    free(fr_clean); free(fr_save);
    if (tool) tty_mode(1);
    LOG("el juego termino (rc=%d)%s", rc, pause_req ? " por pausa" : "");
    if (!video_init()) { g_quit = 1; return; }
    SDL_SetRenderDrawColor(ren, 20, 18, 24, 255); SDL_RenderClear(ren); draw_transition(pause_req ? 1 : 0, 255); SDL_RenderPresent(ren);
    if (audio_ok) au_volume(MIX_MAX_VOLUME);
    else { audio_init(); if (was_music && cur >= 0) play_song(cur); }
    memset(held, 0, sizeof held); memset(pressed, 0, sizeof pressed);
    vol.last = vol_read();
    pill.on = 0; last_input = SDL_GetTicks();
    fade_kind = pause_req ? 1 : 0; fade_t0 = SDL_GetTicks(); /* DoCashh aparece desde la misma pantalla */
    if (pause_req) {
        pend_set(cur_game.path, 1); /* por si se apaga: igual se puede continuar despues */
        pause_sel = 0; pause_hl = 0; go(SC_PAUSE);
    } else { pend_set(cur_game.path, 0); go(game_ret); }
}

/* ------------------------------------------------------------ menu de pausa */
static void music_keys(void) {
    if ((pressed[K_R] || pressed[K_L]) && songs.n == 0) load_songs();
    if ((pressed[K_R] || pressed[K_L]) && songs.n && !audio_ok) audio_init();
    if (pressed[K_R] && songs.n) { play_song(song_cur + 1); music_sel = song_cur; }
    if (pressed[K_L] && songs.n) { play_song(song_cur < 0 ? songs.n - 1 : song_cur - 1); music_sel = song_cur; }
    if (pressed[K_X] && audio_ok) {
        if (!music_on && songs.n) play_song(song_cur < 0 ? 0 : song_cur);
        else if (music_paused) { au_pause(0); music_paused = 0; show_pill("play", "Reanudada", ""); }
        else if (music_on) { au_pause(1); music_paused = 1; show_pill("pause", "En pausa", ""); }
    }
}
static void game_art(Game *g, Sys *y, float cx, float cy, float bw, float bh, int alpha) {
    ImgSlot *im = g->img[0] ? img_slot(g->img) : NULL;
    if (im && im->t) {
        float s = fminf(bw / im->w, bh / im->h);
        draw_img(im, cx, cy, im->w * s, im->h * s, alpha, 0xFFFFFF);
    } else {
        char tp[PATH_MAX]; tile_path(y->theme, "system.png", tp, sizeof tp);
        float s = fminf(bw, bh) * 0.85f;
        draw_img(img_slot(tp), cx, cy, s, s, alpha, 0xFFFFFF);
    }
}
static void draw_pause(float dt) {
    Sys *y = &sys[cur_sys];
    char p[PATH_MAX]; tile_path(y->theme, "bg.png", p, sizeof p);
    draw_img(img_slot(p), W / 2, H / 2, W, H, 255, 0xFFFFFF); bg_orbs();
    rrect(0, 0, W, H, 0, 0x0B0A10, 150);
    float a = 1.0f; /* todo aparece completo de una vez */
    top_right();
    rrect(162, 21, 104, 26, 13, ACC, 255);
    draw_img(ui("ic_pause.png"), 178, 34, 12, 12, 255, 0xFFFFFF);
    text(BLACK, 12, "EN PAUSA", 190, 27, 0xFFFFFF, 255, 0);
    /* tarjeta del juego */
    int cy = 64 + (int)(18 * (1 - a));
    rrect(28, cy, 270, 186, 22, 0x1E1F24, (int)(235 * a));
    game_art(&cur_game, y, 28 + 135, cy + 93, 246, 162, (int)(255 * a));
    char nm[200]; fit_text(BLACK, 19, cur_game.name, 270, nm, sizeof nm);
    text(BLACK, 19, nm, 30, cy + 198, 0xFFFFFF, (int)(255 * a), 0);
    text(BOLD, 13, y->title, 30, cy + 224, 0xA9ADB7, (int)(255 * a), 0);
    /* opciones (0-3) y barras de volumen (4 juego, 5 musica) */
    static const char *lbl[4] = {"Continuar", "Música", "Guardar y salir", "Salir sin guardar"};
    static const char *sub[4] = {"Vuelve justo donde quedaste", "Elige otra canción", "Sigue otro día desde aquí", "Vuelve al menú"};
    static const char *ico[4] = {"ic_play.png", "ic_note.png", "ic_game.png", "ic_prev.png"};
    const int IX = 318, IW = 294, NROW = 6;
    const int ry[6] = {60, 112, 164, 216, 272, 310}, rh[6] = {46, 46, 46, 46, 32, 32};
    au_volume(MIX_MAX_VOLUME * music_game_vol / 100); /* aqui ya se escucha como sonara en el juego */
    pause_hl = approach(pause_hl, (float)pause_sel, dt, 20);
    int h0 = (int)pause_hl; if (h0 > NROW - 2) h0 = NROW - 2; if (h0 < 0) h0 = 0;
    float fr = pause_hl - h0;
    float hy = lerpf((float)ry[h0], (float)ry[h0 + 1], fr), hh = lerpf((float)rh[h0], (float)rh[h0 + 1], fr);
    for (int i = 0; i < NROW; i++) rrect(IX, ry[i], IW, rh[i], i < 4 ? 16 : 14, 0x1E1F24, 215);
    rrect(IX, (int)hy, IW, (int)hh, hh > 40 ? 16 : 14, ACC, 255);
    for (int i = 0; i < 4; i++) {
        int x = IX, yy = ry[i], on = i == pause_sel;
        rrect(x + 10, yy + 8, 30, 30, 15, on ? 0xFFFFFF : 0x2B2D33, on ? 60 : 255);
        draw_img(ui(ico[i]), x + 25, yy + 23, 16, 16, 255, on ? 0xFFFFFF : ACC_L);
        text_sc(BLACK, 15, lbl[i], x + 50, yy + 5, 0xFFFFFF, 255, 0, zoom_at(i, pause_hl, 0.05f));
        text(BOLD, 11, sub[i], x + 50, yy + 26, on ? 0xFFE4EE : 0xA9ADB7, 255, 0);
    }
    /* barras horizontales (sin numeros): se mueven con izquierda / derecha */
    static float shown[2] = {-1, -1};
    int target[2] = {game_vol, music_game_vol};
    static const char *vl[2] = {"Juego", "Música"}, *vi[2] = {"ic_game.png", "ic_speaker.png"};
    for (int k = 0; k < 2; k++) {
        int i = 4 + k, x = IX, yy = ry[i], on = i == pause_sel;
        if (shown[k] < 0) shown[k] = (float)target[k];
        shown[k] = approach(shown[k], (float)target[k], dt, 16);
        draw_img(ui(vi[k]), x + 22, yy + rh[i] / 2.0f, 16, 16, 255, on ? 0xFFFFFF : ACC_L);
        text_sc(XBOLD, 13, vl[k], x + 40, yy + 7, 0xFFFFFF, 255, 0, zoom_at(i, pause_hl, 0.05f));
        int tx = x + 104, tw = IW - 104 - 22, ty = yy + rh[i] / 2 - 3;
        rrect(tx, ty, tw, 6, 3, on ? 0xFFFFFF : 0x3A3D47, on ? 70 : 255);
        int fw = (int)(tw * clampf(shown[k], 0, 100) / 100.0f);
        rrect(tx, ty, fw < 6 ? 6 : fw, 6, 3, on ? 0xFFFFFF : ACC_L, 255);
        int kr = on ? 8 : 6;
        rrect(tx + fw - kr, ty + 3 - kr, kr * 2, kr * 2, kr, 0xFFFFFF, 255);
    }
    /* barra de musica */
    int my = 352;
    rrect(28, my, 584, 76, 24, 0x1E1F24, (int)(235 * a));
    if (music_on && !music_paused) music_rot += dt * 60;
    draw_img_rot(ui("disc.png"), 70, my + 38, 56, 56, music_rot);
    char ar[128], ti[160], f[200];
    if (song_cur >= 0) {
        song_title(song_cur, ar, sizeof ar, ti, sizeof ti);
        text(XBOLD, 11, music_paused ? "EN PAUSA" : music_on ? "SONANDO" : "DETENIDA", 112, my + 11, ACC_L, (int)(255 * a), 0);
        fit_text(BLACK, 17, ti, 300, f, sizeof f); text(BLACK, 17, f, 112, my + 26, 0xFFFFFF, (int)(255 * a), 0);
        fit_text(BOLD, 13, ar, 300, f, sizeof f); text(BOLD, 13, f, 112, my + 49, 0xA9ADB7, (int)(255 * a), 0);
    } else {
        text(BLACK, 17, "Sin música", 112, my + 18, 0xFFFFFF, (int)(255 * a), 0);
        text(BOLD, 13, "L / R para poner una canción", 112, my + 42, 0xA9ADB7, (int)(255 * a), 0);
    }
    const char *ics[3] = {"ic_prev.png", music_on && !music_paused ? "ic_pause.png" : "ic_play.png", "ic_next.png"};
    const char *kc[3] = {"L", "X", "R"};
    for (int i = 0; i < 3; i++) {
        int cx = 470 + i * 56, ccy = my + 32;
        if (i == 1) rrect(cx - 22, ccy - 22, 44, 44, 22, ACC, (int)(255 * a));
        draw_img(ui(ics[i]), cx, ccy, 18, 18, (int)(255 * a), 0xFFFFFF);
        text(BLACK, 10, kc[i], cx, my + 58, 0x8E8A9C, (int)(255 * a), 1);
    }
    if (pause_sel >= 4) { const char *h[][2] = {{"IZQ/DER", "Volumen"}, {"B", "Volver al juego"}, {"L/R", "Canción"}, {"X", "Pausa música"}}; hints(h, 4, 616, 446); }
    else { const char *h[][2] = {{"A", "Elegir"}, {"B", "Volver al juego"}, {"L/R", "Canción"}, {"X", "Pausa música"}}; hints(h, 4, 616, 446); }

    if (pressed[K_UP] && pause_sel > 0) pause_sel--;
    if (pressed[K_DOWN] && pause_sel < NROW - 1) pause_sel++;
    if (pause_sel >= 4 && (pressed[K_LEFT] || pressed[K_RIGHT])) {
        int d = pressed[K_RIGHT] ? 10 : -10;
        if (pause_sel == 4) { game_vol = (int)clampf((float)(game_vol + d), 10, 100); write_ra_cfgs(); }
        else music_game_vol = (int)clampf((float)(music_game_vol + d), 10, 100);
        save_settings();
    }
    music_keys();
    if (pressed[K_B]) launch_game(y, &cur_game, 1);
    else if (pressed[K_A] && pause_sel < 4) {
        if (pause_sel == 0) launch_game(y, &cur_game, 1);
        else if (pause_sel == 1) { if (songs.n == 0) load_songs(); music_sel = song_cur >= 0 ? song_cur : 0; music_ret = SC_PAUSE; go(SC_MUSIC); }
        else if (pause_sel == 2) { pend_set(cur_game.path, 1); show_pill("game", "Partida guardada", "Ábrelo otra vez para continuar"); go(game_ret); }
        else { confirm_kind = 3; confirm_ret = SC_PAUSE; go(SC_CONFIRM); }
    }
}

/* al abrir un juego con partida en pausa */
static void draw_resumeq(float dt) {
    Game *g = &ask_game; Sys *y = &sys[g->sys];
    char p[PATH_MAX]; tile_path(y->theme, "bg_list.png", p, sizeof p);
    draw_img(img_slot(p), W / 2, H / 2, W, H, 255, 0xFFFFFF);
    float a = ease_out((SDL_GetTicks() - screen_t0) / 250.0f);
    rrect(0, 0, W, H, 0, 0x000000, (int)(160 * a));
    int bw = 420, bh = 270, x = W / 2 - bw / 2, yy = H / 2 - bh / 2 + (int)(20 * (1 - a));
    rrect(x, yy, bw, bh, 24, 0x1E1F24, (int)(255 * a));
    game_art(g, y, W / 2, yy + 70, 180, 100, (int)(255 * a));
    text(BLACK, 20, "¿Continuar donde quedaste?", W / 2, yy + 132, 0xFFFFFF, (int)(255 * a), 1);
    char nm[200]; fit_text(BOLD, 13, g->name, 360, nm, sizeof nm);
    text(BOLD, 13, nm, W / 2, yy + 162, 0xA9ADB7, (int)(255 * a), 1);
    int ok = dlg_buttons(x + 30, yy + 200, 170, 20, "Continuar", "Desde cero", ACC_L, 0x2A0D18, (int)(255 * a), dt);
    const char *h[][2] = {{"A", "Elegir"}, {"B", "Cancelar"}};
    hints(h, 2, 616, 446);
    if (pressed[K_B]) go(ask_ret);
    else if (ok && dlg_sel == 0) { game_ret = ask_ret; launch_game(y, g, 1); }
    else if (ok) { game_ret = ask_ret; pend_set(g->path, 0); launch_game(y, g, 0); }
}

/* ----------------------------------------------------------------- buscador */
typedef struct { int sys; char *path, *name, *key; } SItem;
static SItem *sidx; static int nsidx = -1;
static char sq[40]; static int *sres, nsres;
static int s_focus = 0, s_kr = 0, s_kc = 0, s_sel = 0; static float s_hl = 0, s_scroll = 0;
/* teclado espanol (QWERTY con Ñ). \x01 = Ñ, \b = borrar, espacio = barra */
#define KB_ROWS 5
static const char *KB[KB_ROWS] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL\x01", "ZXCVBNM\b\b\b", "          "};
static int kb_wide(char k) { return k == ' ' || k == '\b'; }
static void sq_backspace(void) {
    size_t l = strlen(sq); if (!l) return;
    l--; while (l > 0 && ((unsigned char)sq[l] & 0xC0) == 0x80) l--;
    sq[l] = 0;
}
/* minusculas sin tildes, todo lo que no sea letra o numero pasa a espacio */
static void norm_key(const char *in, char *out, size_t n) {
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && o < n - 1; p++) {
        unsigned char c = *p, r = ' ';
        if (c == 0xC3 && p[1]) {
            unsigned char d = *++p | 0x20; /* mayuscula -> minuscula en latin-1 */
            if (d >= 0xA0 && d <= 0xA5) r = 'a'; else if (d == 0xA7) r = 'c'; else if (d >= 0xA8 && d <= 0xAB) r = 'e';
            else if (d >= 0xAC && d <= 0xAF) r = 'i'; else if (d == 0xB1) r = 'n'; else if (d >= 0xB2 && d <= 0xB6) r = 'o';
            else if (d >= 0xB9 && d <= 0xBC) r = 'u';
        } else if (isalnum(c)) r = (unsigned char)tolower(c);
        else if (c >= 0x80) continue;
        if (r == ' ' && (o == 0 || out[o - 1] == ' ')) continue;
        out[o++] = (char)r;
    }
    while (o && out[o - 1] == ' ') o--;
    out[o] = 0;
}
static int sitem_cmp(const void *a, const void *b) { return strcmp(((const SItem *)a)->key, ((const SItem *)b)->key); }
static void build_index(void) {
    SDL_SetRenderDrawColor(ren, 20, 18, 24, 255); SDL_RenderClear(ren);
    draw_img(ui("bg_music.png"), W / 2, H / 2, W, H, 255, 0xFFFFFF);
    text(BLACK, 18, "Preparando la búsqueda…", W / 2, 220, 0xFFFFFF, 255, 1);
    SDL_RenderPresent(ren);
    nsidx = 0; int cap = 0;
    for (int i = 0; i < nsys; i++) {
        if (sys[i].virt) continue;
        StrList fl = {0}; scan_dir(sys[i].path, sys[i].ext, 0, &fl, 0, NULL);
        for (int k = 0; k < fl.n; k++) {
            if (nsidx == cap) { cap = cap ? cap * 2 : 1024; sidx = realloc(sidx, sizeof(SItem) * cap); }
            char nm[200], key[200]; basename_noext(fl.v[k], nm, sizeof nm); clean_name(nm); norm_key(nm, key, sizeof key);
            SItem *it = &sidx[nsidx++]; it->sys = i; it->path = strdup(fl.v[k]); it->name = strdup(nm); it->key = strdup(key);
        }
        sl_free(&fl);
    }
    qsort(sidx, nsidx, sizeof(SItem), sitem_cmp);
    sres = malloc(sizeof(int) * (nsidx ? nsidx : 1));
    LOG("buscador: %d juegos", nsidx);
}
static void run_search(void) {
    char q[64]; norm_key(sq, q, sizeof q); nsres = 0; s_sel = 0; s_hl = 0; s_scroll = 0;
    if (!q[0]) return;
    char tok[8][64]; int nt = 0;
    for (char *t = strtok(q, " "); t && nt < 8; t = strtok(NULL, " ")) snprintf(tok[nt++], 64, "%s", t);
    for (int pass = 0; pass < 2; pass++) /* primero los que empiezan con lo escrito */
        for (int i = 0; i < nsidx; i++) {
            const char *k = sidx[i].key; int ok = 1;
            for (int j = 0; j < nt && ok; j++) if (!strstr(k, tok[j])) ok = 0;
            if (!ok) continue;
            int pre = strncmp(k, tok[0], strlen(tok[0])) == 0;
            if ((pass == 0) == pre) sres[nsres++] = i;
        }
}
static void open_search(void) { if (nsidx < 0) build_index(); s_focus = 0; go(SC_SEARCH); }
static void search_launch(int idx) {
    SItem *it = &sidx[idx]; Game g; memset(&g, 0, sizeof g);
    g.sys = it->sys; snprintf(g.path, sizeof g.path, "%s", it->path); snprintf(g.name, sizeof g.name, "%s", it->name);
    char b[200]; basename_noext(g.path, b, sizeof b);
    snprintf(g.img, sizeof g.img, "%s/downloaded_images/%s.png", sys[g.sys].path, b);
    if (access(g.img, R_OK) != 0) g.img[0] = 0;
    game_ret = SC_SEARCH;
    if (pend_has(g.path)) { ask_game = g; ask_ret = SC_SEARCH; go(SC_RESUMEQ); }
    else launch_game(&sys[g.sys], &g, 0);
}
static void draw_search(float dt) {
    draw_img(ui("bg_music.png"), W / 2, H / 2, W, H, 255, 0xFFFFFF); bg_orbs();
    draw_img(ui("ic_search.png"), 38, 32, 18, 18, 255, ACC_L);
    text(BLACK, 18, "Buscar", 54, 22, 0xFFFFFF, 255, 0);
    top_right();
    /* campo */
    rrect(20, 58, 600, 40, 20, 0x1E1F24, 240);
    if (s_focus == 0) rrect(20, 58, 600, 40, 20, ACC, 40);
    if (sq[0]) {
        int tw = text(BLACK, 18, sq, 44, 66, 0xFFFFFF, 255, 0);
        if (s_focus == 0 && (SDL_GetTicks() / 500) % 2 == 0) rrect(46 + tw, 67, 2, 22, 1, ACC_L, 255);
        char c[48]; snprintf(c, sizeof c, nsres == 1 ? "%d resultado" : "%d resultados", nsres);
        text(BOLD, 12, c, 604, 72, 0xA9ADB7, 255, 2);
    } else text(BOLD, 15, "Escribe el nombre de un juego", 44, 68, 0x77738A, 255, 0);
    /* resultados */
    const int RY = 108, ROW = 34, ROWS = 4;
    if (!sq[0]) text(BOLD, 14, "Usa el teclado de abajo  ·  busca en todas tus consolas", W / 2, 180, 0xA9ADB7, 255, 1);
    else if (nsres == 0) { char m[120]; snprintf(m, sizeof m, "No encontré juegos con \"%s\"", sq); text(BLACK, 16, m, W / 2, 176, 0xC9C6D3, 255, 1); }
    else {
        float ts = s_scroll;
        if (s_sel < ts) ts = s_sel; if (s_sel > ts + ROWS - 1) ts = s_sel - (ROWS - 1);
        s_scroll = approach(s_scroll, ts, dt, 16); s_hl = approach(s_hl, (float)s_sel, dt, 22);
        SDL_Rect clip = {20, RY - 2, 600, ROW * ROWS + 2}; SDL_RenderSetClipRect(ren, &clip);
        if (s_focus == 1) rrect(20, (int)(RY + (s_hl - s_scroll) * ROW), 600, ROW - 4, 10, 0x2B2D33, 255);
        int first = (int)s_scroll;
        for (int i = first; i < nsres && i < first + ROWS + 1; i++) {
            SItem *it = &sidx[sres[i]]; float ry = RY + (i - s_scroll) * ROW;
            char tp[PATH_MAX]; tile_path(sys[it->sys].theme, "system.png", tp, sizeof tp);
            draw_img(img_slot(tp), 44, ry + 15, 24, 24, 255, 0xFFFFFF);
            char nm[200]; fit_text(XBOLD, 15, it->name, 380, nm, sizeof nm);
            int on = s_focus == 1 && i == s_sel;
            int tw = text_sc(XBOLD, 15, nm, 66, (int)ry + 6, on ? 0xFFFFFF : 0xC9C6D3, 255, 0, s_focus == 1 ? zoom_at(i, s_hl, 0.05f) : 1.0f);
            if (fav_has(it->path)) draw_img(ui("ic_star.png"), 66 + tw + 12, ry + 15, 13, 13, 255, 0xFBBF24);
            text(BOLD, 12, sys[it->sys].title, 604, (int)ry + 9, 0x8E8A9C, 255, 2);
        }
        SDL_RenderSetClipRect(ren, NULL);
    }
    /* teclado */
    const int KW = 56, KH = 28, KG = 4, KX = (W - (10 * KW + 9 * KG)) / 2, KY = 272;
    for (int r = 0; r < KB_ROWS; r++)
        for (int c = 0; c < 10; c++) {
            char k = KB[r][c];
            if (c > 0 && KB[r][c - 1] == k && kb_wide(k)) continue; /* tecla ancha ya dibujada */
            int span = 1; if (kb_wide(k)) while (c + span < 10 && KB[r][c + span] == k) span++;
            int x = KX + c * (KW + KG), y = KY + r * (KH + KG), w = span * KW + (span - 1) * KG;
            int on = s_focus == 0 && r == s_kr && s_kc >= c && s_kc < c + span;
            if (on) { x -= 2; y -= 2; w += 4; } /* zoom suave en la tecla elegida */
            rrect(x, y, w, on ? KH + 4 : KH, 10, on ? ACC : 0x2B2D33, on ? 255 : 230);
            if (on) y += 2;
            if (k == ' ') text(XBOLD, 12, "espacio", x + w / 2, y + 6, 0xFFFFFF, 255, 1);
            else if (k == '\b') { draw_img(ui("ic_back.png"), x + w / 2 - 22, y + KH / 2.0f, 14, 14, 255, 0xFFFFFF); text(XBOLD, 12, "borrar", x + w / 2 + 8, y + 6, 0xFFFFFF, 255, 1); }
            else { const char *t = k == '\x01' ? "Ñ" : (char[]){k, 0}; text(BLACK, 15, t, x + w / 2, y + 4, 0xFFFFFF, 255, 1); }
        }
    if (s_focus == 0) { const char *h[][2] = {{"A", "Escribir"}, {"B", "Borrar"}, {"X", "Espacio"}}; hints(h, 3, 616, 446); }
    else { const char *h[][2] = {{"A", "Jugar"}, {"Y", "Favorito"}, {"B", "Teclado"}}; hints(h, 3, 616, 446); }

    size_t ql = strlen(sq); int changed = 0;
    if (s_focus == 0) {
        if (pressed[K_UP]) { if (s_kr > 0) s_kr--; else if (nsres > 0) { s_focus = 1; if (s_sel >= nsres) s_sel = nsres - 1; pressed[K_UP] = 0; } }
        if (pressed[K_DOWN] && s_kr < KB_ROWS - 1) s_kr++;
        if (pressed[K_RIGHT]) { /* salta toda la tecla ancha */
            char k = KB[s_kr][s_kc]; int c = s_kc + 1;
            if (kb_wide(k)) while (c < 10 && KB[s_kr][c] == k) c++;
            if (c < 10) s_kc = c;
        }
        if (pressed[K_LEFT]) {
            char k = KB[s_kr][s_kc]; int c = s_kc;
            if (kb_wide(k)) while (c > 0 && KB[s_kr][c - 1] == k) c--;
            if (c > 0) s_kc = c - 1;
        }
        if (pressed[K_A]) {
            char k = KB[s_kr][s_kc];
            if (k == '\b') { if (ql) { sq_backspace(); changed = 1; } }
            else if (k == '\x01') { if (ql < sizeof sq - 3) { strcat(sq, "Ñ"); changed = 1; } }
            else if (ql < sizeof sq - 1 && !(k == ' ' && (ql == 0 || sq[ql - 1] == ' '))) { sq[ql] = k; sq[ql + 1] = 0; changed = 1; }
        }
        if (pressed[K_X] && ql && ql < sizeof sq - 1 && sq[ql - 1] != ' ') { sq[ql] = ' '; sq[ql + 1] = 0; changed = 1; }
        /* B borra; manteniendolo borra rapido. Solo sale del buscador con un toque nuevo y el texto ya vacio */
        static Uint32 b_t0, b_rep; Uint32 now = SDL_GetTicks();
        int on_bksp = KB[s_kr][s_kc] == '\b';
        if (pressed[K_B] || (pressed[K_A] && on_bksp)) { b_t0 = now; b_rep = now; }
        if (pressed[K_B]) { if (ql) { sq_backspace(); changed = 1; } else go(SC_HOME); }
        else if ((held[K_B] || (held[K_A] && on_bksp)) && now - b_t0 > 350 && now - b_rep > 55 && strlen(sq)) { sq_backspace(); changed = 1; b_rep = now; }
    } else {
        if (pressed[K_UP] && s_sel > 0) s_sel--;
        if (pressed[K_DOWN]) { if (s_sel < nsres - 1) s_sel++; else { s_focus = 0; s_kr = 0; } }
        if (pressed[K_B]) s_focus = 0;
        else if (pressed[K_Y] && nsres && is_tool_sys(&sys[sidx[sres[s_sel]].sys])) show_pill("star", "Las herramientas no van a favoritos", "Solo los juegos");
        else if (pressed[K_Y] && nsres) {
            SItem *it = &sidx[sres[s_sel]]; Game g; memset(&g, 0, sizeof g);
            g.sys = it->sys; snprintf(g.path, sizeof g.path, "%s", it->path); snprintf(g.name, sizeof g.name, "%s", it->name);
            int on = fav_toggle(&g); show_pill("star", on ? "Agregado a favoritos" : "Quitado de favoritos", g.name);
        } else if (pressed[K_A] && nsres) search_launch(sres[s_sel]);
    }
    if (changed) run_search();
}

/* ------------------------------------------------------------------ ajustes */
static int set_sel = 0; static float set_hl = 0; static float set_scroll;
static char bl_path[PATH_MAX]; static int bl_max = 0, bright_pct = -1, boot_on = 0;
static void bright_init(void) {
    bl_path[0] = 0; bright_pct = -1;
    DIR *d = opendir("/sys/class/backlight"); if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_MAX], b[32]; snprintf(p, sizeof p, "/sys/class/backlight/%s/max_brightness", e->d_name);
        FILE *f = fopen(p, "r"); if (!f) continue;
        if (fgets(b, sizeof b, f)) bl_max = atoi(b); fclose(f);
        snprintf(bl_path, sizeof bl_path, "/sys/class/backlight/%s/brightness", e->d_name);
        f = fopen(bl_path, "r"); int cur = 0; if (f) { if (fgets(b, sizeof b, f)) cur = atoi(b); fclose(f); }
        if (bl_max > 0) bright_pct = (int)lroundf(cur * 100.0f / bl_max);
        break;
    }
    closedir(d);
}
static void bright_set(int pct) {
    if (!bl_path[0] || bl_max <= 0) return;
    int v = bl_max * pct / 100; if (v < 1) v = 1;
    char c[PATH_MAX + 64]; snprintf(c, sizeof c, "echo %d | sudo -n tee '%s' >/dev/null 2>&1", v, bl_path);
    if (system(c)) LOG("no pude cambiar el brillo");
}
static int boot_check(void) {
    char *s2 = read_file("/usr/bin/emulationstation/emulationstation.sh", NULL);
    int on = s2 && strstr(s2, "# >>> DoCashh arranque directo"); free(s2); return on;
}
static void open_settings(void) { bright_init(); boot_on = boot_check(); set_sel = 0; set_hl = 0; set_scroll = 0; go(SC_SETTINGS); }
static void draw_switch(int x, int y, int on) {
    rrect(x, y, 44, 24, 12, on ? ACC : 0x4A4D56, 255);
    rrect(x + 2 + (on ? 20 : 0), y + 2, 20, 20, 10, 0xFFFFFF, 255);
}
static void open_info(void);
static void draw_settings(float dt) {
    draw_img(ui("bg_music.png"), W / 2, H / 2, W, H, 255, 0xFFFFFF); bg_orbs();
    draw_img(ui("btn_settings.png"), 38, 32, 22, 22, 255, 0xFFFFFF);
    text(BLACK, 18, "Ajustes", 56, 22, 0xFFFFFF, 255, 0);
    top_right();
    enum { N = 15 };
    enum { S_MUS, S_VOL, S_GVOL, S_SFX, S_BRI, S_THEME, S_BGA, S_CONT, S_AUTO, S_BOOT, S_PEND, S_INFO, S_ES, S_REBOOT, S_OFF };
    static const char *lbl[N] = {"Música al jugar", "Volumen de la música en juego", "Volumen de los juegos", "Sonidos del menú", "Brillo de pantalla", "Color del tema",
        "Fondos animados", "Seguir jugando en el inicio", "Apagado automático", "Encender en DoCashh", "Partidas en pausa", "Información",
        "Volver a EmulationStation", "Reiniciar", "Apagar"};
    static const char *sub[N] = {"Tu música sigue sonando dentro de los juegos", "Qué tan fuerte suena sobre el juego",
        "El sonido del juego, aparte de la música",
        "Un toque suave al moverte y al elegir", "También con R3 + arriba / abajo", "Cambia los colores de DoCashh",
        "Luces suaves que se mueven en el fondo", "Muestra el último juego que abriste", "Si no tocas nada, la pantalla se apaga lento", "Al prender la consola se abre DoCashh",
        "Puntos guardados con el menú de pausa", "Espacio, juegos, batería, temperatura y red",
        "Sale de DoCashh al menú clásico de ArkOS", "Reinicia la consola", "Apaga la consola"};
    const int X = 28, Y0 = 66, RH = 50, RS = 56, RW = 584, VIS = 6;
    float ts = set_scroll;
    if (set_sel < ts + 1) ts = set_sel - 1;
    if (set_sel > ts + VIS - 2) ts = set_sel - (VIS - 2);
    if (ts > N - VIS) ts = N - VIS; if (ts < 0) ts = 0;
    set_scroll = approach(set_scroll, ts, dt, 16);
    set_hl = approach(set_hl, (float)set_sel, dt, 20);
    SDL_Rect clip = {0, Y0 - 4, W, RS * VIS + 2}; SDL_RenderSetClipRect(ren, &clip);
    for (int i = 0; i < N; i++) rrect(X, (int)(Y0 + (i - set_scroll) * RS), RW, RH, 16, 0x1E1F24, 220);
    float hy = Y0 + (set_hl - set_scroll) * RS;
    rrect(X, (int)hy, RW, RH, 16, 0x2B2D33, 255);
    rrect(X, (int)hy + 10, 4, RH - 20, 2, ACC, 255);
    for (int i = 0; i < N; i++) {
        int x = X, y = (int)(Y0 + (i - set_scroll) * RS), on = i == set_sel, a = 255;
        if (y < Y0 - RS || y > Y0 + RS * VIS) continue;
        text_sc(BLACK, 15, lbl[i], x + 18, y + 7, i == S_OFF ? 0xF87171 : 0xFFFFFF, a, 0, zoom_at(i, set_hl, 0.05f));
        text(BOLD, 11, sub[i], x + 18, y + 28, on ? 0xC9C6D3 : 0x8E8A9C, a, 0);
        char v[64] = ""; int rx = x + RW - 18, arrows = 0;
        switch (i) {
        case S_MUS: draw_switch(rx - 44, y + 13, music_in_game); break;
        case S_VOL: snprintf(v, sizeof v, "%d%%", music_game_vol); arrows = 1; break;
        case S_GVOL: snprintf(v, sizeof v, "%d%%", game_vol); arrows = 1; break;
        case S_SFX: draw_switch(rx - 44, y + 13, sfx_on); break;
        case S_BRI: if (bright_pct >= 0) { snprintf(v, sizeof v, "%d%%", bright_pct); arrows = 1; } else snprintf(v, sizeof v, "No disponible"); break;
        case S_THEME: snprintf(v, sizeof v, "%s", THEME_NAME[theme_idx]); arrows = 1; break;
        case S_BGA: draw_switch(rx - 44, y + 13, bg_anim); break;
        case S_CONT: draw_switch(rx - 44, y + 13, show_continue); break;
        case S_AUTO: if (auto_off_min) snprintf(v, sizeof v, "%d min", auto_off_min); else snprintf(v, sizeof v, "Nunca"); arrows = 1; break;
        case S_BOOT: draw_switch(rx - 44, y + 13, boot_on); break;
        case S_PEND: snprintf(v, sizeof v, pend.n == 1 ? "1 guardada" : "%d guardadas", pend.n); break;
        default: draw_img(ui("ic_chev_r.png"), rx - 8, y + 25, 16, 16, on ? 255 : 120, 0xFFFFFF); break;
        }
        if (v[0]) {
            arrows = arrows && on;
            int vx = arrows ? rx - 18 : rx;
            int vw = text(XBOLD, 15, v, vx, y + 15, 0xFFFFFF, a, 2);
            if (i == S_THEME) rrect(vx - vw - 22, y + 18, 14, 14, 7, ACC, a);
            if (arrows) {
                draw_img(ui("ic_chev_r.png"), rx - 6, y + 25, 14, 14, a, ACC_L);
                draw_img(ui("ic_chev_l.png"), vx - vw - (i == S_THEME ? 36 : 12), y + 25, 14, 14, a, ACC_L);
            }
        }
    }
    SDL_RenderSetClipRect(ren, NULL);
    text(BOLD, 12, "DoCashh v1  ·  R36S", X + 4, 410, 0x77738A, 255, 0);
    const char *h[][2] = {{"A", "Elegir"}, {"IZQ/DER", "Ajustar"}, {"B", "Volver"}};
    hints(h, 3, 616, 446);

    if (pressed[K_UP] && set_sel > 0) set_sel--;
    if (pressed[K_DOWN] && set_sel < N - 1) set_sel++;
    int d = pressed[K_RIGHT] ? 1 : pressed[K_LEFT] ? -1 : 0, A = pressed[K_A];
    switch (set_sel) {
    case S_MUS: if (A || d) { music_in_game = !music_in_game; save_settings(); } break;
    case S_VOL: if (d) { music_game_vol = (int)clampf((float)(music_game_vol + 10 * d), 10, 100); save_settings(); } break;
    case S_GVOL: if (d) { game_vol = (int)clampf((float)(game_vol + 10 * d), 10, 100); save_settings(); write_ra_cfgs(); } break;
    case S_SFX: if (A || d) { sfx_on = !sfx_on; save_settings(); if (sfx_on) play_sfx(1); } break;
    case S_BRI: if (d && bright_pct >= 0) { bright_pct = (int)clampf((float)((bright_pct + 5) / 10 * 10 + 10 * d), 10, 100); bright_set(bright_pct); } break;
    case S_THEME: if (d || A) { apply_theme((theme_idx + (d ? d : 1) + 5) % 5); save_settings(); } break;
    case S_BGA: if (A || d) { bg_anim = !bg_anim; save_settings(); } break;
    case S_CONT: if (A || d) { show_continue = !show_continue; if (show_continue) { last_hidden = 0; save_last(); } save_settings(); } break;
    case S_AUTO: if (d || A) {
            int k = 0; for (int j = 0; j < 5; j++) if (AUTO_OFF[j] == auto_off_min) k = j;
            k = (k + (d ? d : 1) + 5) % 5; auto_off_min = AUTO_OFF[k]; save_settings(); last_input = SDL_GetTicks();
        } break;
    case S_BOOT: if (A || d) {
            SDL_SetRenderDrawColor(ren, 20, 18, 24, 255); SDL_RenderClear(ren);
            draw_img(ui("bg_music.png"), W / 2, H / 2, W, H, 255, 0xFFFFFF);
            text(BLACK, 18, boot_on ? "Quitando el arranque directo…" : "Activando el arranque directo…", W / 2, 220, 0xFFFFFF, 255, 1);
            SDL_RenderPresent(ren);
            char c[PATH_MAX + 96]; snprintf(c, sizeof c, "bash '%s/arranque_directo.sh' %s >/dev/null 2>&1", g_app, boot_on ? "desactivar" : "activar");
            int was = boot_on;
            if (system(c)) LOG("arranque_directo fallo");
            boot_on = boot_check();
            if (boot_on == was) show_pill("game", "No se pudo cambiar", "Revisa que arranque_directo.sh este en la carpeta");
            else show_pill("game", boot_on ? "La consola encenderá en DoCashh" : "La consola encenderá en EmulationStation", "");
            memset(held, 0, sizeof held);
        } break;
    case S_PEND: if (A && pend.n) { confirm_kind = 4; confirm_ret = SC_SETTINGS; go(SC_CONFIRM); } break;
    case S_INFO: if (A) open_info(); break;
    default: if (A) { confirm_kind = set_sel == S_ES ? 2 : set_sel == S_REBOOT ? 1 : 0; confirm_ret = SC_SETTINGS; go(SC_CONFIRM); } break;
    }
    if (pressed[K_B]) { save_settings(); go(SC_HOME); }
}

/* ------------------------------------------------------------- informacion */
static struct { double total, freev; char ip[64], arkos[96]; int temp, batt, charging, games, nsongs; Uint32 next; } inf;
static void info_refresh(void) {
    struct statvfs sv;
    if (statvfs(g_roms, &sv) == 0) { inf.total = (double)sv.f_blocks * sv.f_frsize; inf.freev = (double)sv.f_bavail * sv.f_frsize; }
    char b[64]; inf.temp = -1;
    FILE *f = fopen("/sys/class/thermal/thermal_zone0/temp", "r"); if (f) { if (fgets(b, sizeof b, f)) inf.temp = atoi(b) / 1000; fclose(f); }
    inf.batt = battery(&inf.charging);
    snprintf(inf.ip, sizeof inf.ip, "Sin conexión");
    struct ifaddrs *ia;
    if (getifaddrs(&ia) == 0) {
        for (struct ifaddrs *i = ia; i; i = i->ifa_next)
            if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && strcmp(i->ifa_name, "lo") != 0) {
                inet_ntop(AF_INET, &((struct sockaddr_in *)i->ifa_addr)->sin_addr, inf.ip, sizeof inf.ip); break;
            }
        freeifaddrs(ia);
    }
    inf.next = SDL_GetTicks() + 1000;
}
static void open_info(void) {
    char *t = read_file("/usr/share/plymouth/themes/text.plymouth", NULL);
    snprintf(inf.arkos, sizeof inf.arkos, "ArkOS");
    if (t) { char *p = strstr(t, "title="); if (p) { p += 6; size_t l = strcspn(p, "\r\n"); snprintf(inf.arkos, sizeof inf.arkos, "%.*s", (int)(l < 90 ? l : 90), p); } free(t); }
    inf.games = 0; for (int i = 0; i < nsys; i++) if (!sys[i].virt) inf.games += sys[i].count;
    if (songs.n == 0) load_songs();
    inf.nsongs = songs.n;
    info_refresh(); go(SC_INFO);
}
static void info_row(int x, int y, const char *k, const char *v) {
    text(BOLD, 13, k, x, y, 0xA9ADB7, 255, 0); text(XBOLD, 14, v, x + 252, y - 1, 0xFFFFFF, 255, 2);
}
static void draw_info(float dt) {
    (void)dt;
    if (SDL_GetTicks() > inf.next) info_refresh();
    draw_img(ui("bg_music.png"), W / 2, H / 2, W, H, 255, 0xFFFFFF); bg_orbs();
    draw_img(ui("btn_settings.png"), 38, 32, 22, 22, 255, 0xFFFFFF);
    text(BLACK, 18, "Información", 56, 22, 0xFFFFFF, 255, 0);
    top_right();
    /* izquierda: almacenamiento + sistema */
    rrect(28, 64, 284, 362, 20, 0x1E1F24, 225);
    text(XBOLD, 11, "ALMACENAMIENTO", 46, 80, ACC_T, 255, 0);
    char b[96];
    if (inf.total > 0) {
        snprintf(b, sizeof b, "%.1f GB libres", inf.freev / 1e9); text(BLACK, 22, b, 46, 98, 0xFFFFFF, 255, 0);
        float used = (float)(1 - inf.freev / inf.total);
        rrect(46, 134, 248, 10, 5, 0x3A3D47, 255);
        rrect(46, 134, (int)fmaxf(10, 248 * used), 10, 5, used > 0.9f ? 0xF87171 : ACC, 255);
        snprintf(b, sizeof b, "Usado %.1f de %.1f GB", (inf.total - inf.freev) / 1e9, inf.total / 1e9); text(BOLD, 12, b, 46, 152, 0x8E8A9C, 255, 0);
    } else text(BOLD, 14, "No disponible", 46, 100, 0xA9ADB7, 255, 0);
    text(XBOLD, 11, "SISTEMA", 46, 190, ACC_T, 255, 0);
    info_row(46, 212, "DoCashh", "v1");
    char ark[64]; fit_text(XBOLD, 14, inf.arkos, 150, ark, sizeof ark); info_row(46, 240, "Firmware", ark);
    info_row(46, 268, "Dirección IP", inf.ip);
    if (inf.temp >= 0) snprintf(b, sizeof b, "%d °C", inf.temp); else snprintf(b, sizeof b, "—");
    info_row(46, 296, "Temperatura", b);
    if (inf.batt >= 0) snprintf(b, sizeof b, "%d%%%s", inf.batt, inf.charging ? " · cargando" : ""); else snprintf(b, sizeof b, "—");
    info_row(46, 324, "Batería", b);
    snprintf(b, sizeof b, "%d", inf.nsongs); info_row(46, 352, "Canciones", b);
    snprintf(b, sizeof b, "%d", nfavs); info_row(46, 380, "Favoritos", b);
    /* derecha: juegos por consola */
    rrect(328, 64, 284, 362, 20, 0x1E1F24, 225);
    text(XBOLD, 11, "TUS JUEGOS", 346, 80, ACC_T, 255, 0);
    snprintf(b, sizeof b, "%d", inf.games); int tw = text(BLACK, 22, b, 346, 98, 0xFFFFFF, 255, 0);
    text(BOLD, 13, "juegos en total", 346 + tw + 8, 106, 0xA9ADB7, 255, 0);
    int order[MAXSYS], no = 0, mx = 1;
    for (int i = 0; i < nsys; i++) if (!sys[i].virt) order[no++] = i;
    for (int i = 0; i < no; i++) for (int j = i + 1; j < no; j++) if (sys[order[j]].count > sys[order[i]].count) { int t2 = order[i]; order[i] = order[j]; order[j] = t2; }
    if (no) mx = sys[order[0]].count > 0 ? sys[order[0]].count : 1;
    for (int k = 0; k < no && k < 8; k++) {
        Sys *y = &sys[order[k]]; int yy = 140 + k * 34;
        char tp[PATH_MAX]; tile_path(y->theme, "system.png", tp, sizeof tp);
        draw_img(img_slot(tp), 358, yy + 10, 22, 22, 255, 0xFFFFFF);
        char nm[64]; fit_text(XBOLD, 13, y->title, 150, nm, sizeof nm); text(XBOLD, 13, nm, 376, yy, 0xFFFFFF, 255, 0);
        snprintf(b, sizeof b, "%d", y->count); text(BLACK, 13, b, 594, yy, 0xFFFFFF, 255, 2);
        rrect(376, yy + 20, 218, 4, 2, 0x3A3D47, 255);
        rrect(376, yy + 20, (int)fmaxf(4, 218.0f * y->count / mx), 4, 2, y->color ? y->color : ACC_R, 255);
    }
    if (no > 8) { snprintf(b, sizeof b, "y %d consolas más", no - 8); text(BOLD, 12, b, 346, 412 - 6, 0x8E8A9C, 255, 0); }
    const char *h[][2] = {{"B", "Volver"}};
    hints(h, 1, 616, 446);
    if (pressed[K_B]) go(SC_SETTINGS);
}

/* --------------------------------------------------- apagado automatico */
/* sin tocar nada X minutos: la pantalla se oscurece de a poco (15 s) y recien ahi se apaga.
   Cualquier boton lo cancela y todo vuelve como estaba. No corre mientras suena musica. */
#define DIM_MS 15000
static int dimming = 0, dim_b0 = -1; static Uint32 dim_t0, dim_bt;
static void dim_cancel(void) {
    dimming = 0;
    if (dim_b0 >= 0) { bright_pct = dim_b0; bright_set(dim_b0); }
    show_pill("moon", "Apagado automático cancelado", "");
}
static void auto_off_tick(void) {
    Uint32 now = SDL_GetTicks();
    if (!dimming) {
        if (!auto_off_min || screen == SC_INTRO || (music_on && !music_paused)) { if (music_on && !music_paused) last_input = now; return; }
        Uint32 lim = (Uint32)auto_off_min * 60000u;
        if (getenv("DOCASHH_IDLE_MS")) lim = (Uint32)atoi(getenv("DOCASHH_IDLE_MS")); /* solo pruebas */
        if (now - last_input < lim) return;
        dimming = 1; dim_t0 = now; dim_bt = 0; bright_init(); dim_b0 = bright_pct;
        LOG("apagado automatico: empieza a oscurecer");
    }
    float p = clampf((now - dim_t0) / (float)DIM_MS, 0, 1);
    if (dim_b0 > 0 && now > dim_bt) { int v = (int)(dim_b0 * (1 - ease_out(p))); bright_set(v < 1 ? 1 : v); dim_bt = now + 500; }
    float e = p * p * (3 - 2 * p);
    rrect(0, 0, W, H, 0, 0x000000, (int)(255 * e));
    int ta = (int)(255 * clampf(1 - p * 1.3f, 0, 1));
    if (ta > 0) {
        rrect(W / 2 - 180, H / 2 - 68, 360, 118, 24, 0x141218, ta * 92 / 100);
        draw_img(ui("ic_moon.png"), W / 2, H / 2 - 40, 34, 34, ta, 0xFFFFFF);
        text(BLACK, 18, "La consola se va a apagar", W / 2, H / 2 - 10, 0xFFFFFF, ta, 1);
        text(BOLD, 13, "Presiona cualquier botón para seguir", W / 2, H / 2 + 20, 0xC9C6D3, ta, 1);
    }
    if (p >= 1) {
        LOG("apagado automatico: apagando");
        stop_music(); save_settings();
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren); SDL_RenderPresent(ren);
        if (!getenv("DOCASHH_TEST") && system("sudo shutdown now")) LOG("fallo apagar");
        g_quit = 1;
    }
}

/* ------------------------------------------------------- modo de prueba */
/* DOCASHH_TEST="wait:3800,key:RIGHT,shot:/tmp/a.png,quit" (solo para probar en PC) */
static const char *test_script; static Uint32 test_next;
static void save_shot(const char *path) {
    int ow = W, oh = H; SDL_GetRendererOutputSize(ren, &ow, &oh);
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!s) return;
    SDL_Rect all = {0, 0, ow, oh}; SDL_RenderSetViewport(ren, NULL);
    SDL_RenderReadPixels(ren, &all, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch);
    IMG_SavePNG(s, path); SDL_FreeSurface(s);
}
static void run_test_step(int *shot_pending, char *shot_path) {
    if (!test_script || !*test_script || SDL_GetTicks() < test_next) return;
    char tok[256]; size_t i = 0;
    while (*test_script && *test_script != ',' && i < sizeof tok - 1) tok[i++] = *test_script++;
    tok[i] = 0; if (*test_script == ',') test_script++;
    if (!strncmp(tok, "wait:", 5)) test_next = SDL_GetTicks() + atoi(tok + 5);
    else if (!strncmp(tok, "key:", 4)) {
        static const char *n[K_N] = {"UP", "DOWN", "LEFT", "RIGHT", "A", "B", "X", "Y", "L", "R", "START", "SELECT", "R3"};
        last_input = SDL_GetTicks(); if (dimming) { dim_cancel(); test_next = SDL_GetTicks() + 120; return; }
        for (int k = 0; k < K_N; k++) if (!strcmp(tok + 4, n[k])) pressed[k] = 1;
        test_next = SDL_GetTicks() + 120;
    } else if (!strncmp(tok, "shot:", 5)) { *shot_pending = 1; snprintf(shot_path, PATH_MAX, "%s", tok + 5); }
    else if (!strncmp(tok, "pill:", 5)) show_pill("note", "Ahora suena", tok + 5);
    else if (!strncmp(tok, "type:", 5)) { snprintf(sq, sizeof sq, "%s", tok + 5); run_search(); }
    else if (!strncmp(tok, "vol:", 4)) show_vol(atoi(tok + 4));
    else if (!strcmp(tok, "quit")) g_quit = 1;
}

/* ------------------------------------------------------------------- main */
int main(int argc, char **argv) {
    char exe[PATH_MAX];
    if (realpath(argv[0], g_exe) == NULL) snprintf(g_exe, sizeof g_exe, "%s", argv[0]);
    if (argc >= 3 && !strcmp(argv[1], "--kd")) return kd_set(atoi(argv[2])) == 0 ? 0 : 1; /* ayudante (con sudo) */
    if (argc >= 3 && !strcmp(argv[1], "--splash")) { /* al encender (servicio): pinta la imagen DoCashh */
        long n = 0; char *px = read_file(argv[2], &n);
        if (!px || n < W * H * 4) return 1;
        kd_set(1); tty_text_reset(); fb_put((Uint32 *)px, W, H); free(px); return 0;
    }
    if (realpath(argv[0], exe)) { char *s = strrchr(exe, '/'); if (s) *s = 0; snprintf(g_app, sizeof g_app, "%s", exe); }
    else snprintf(g_app, sizeof g_app, ".");
    const char *r = getenv("DOCASHH_ROMS");
    if (r) snprintf(g_roms, sizeof g_roms, "%s", r);
    else { /* /roms/ports/docashh -> /roms */
        snprintf(g_roms, sizeof g_roms, "%s", g_app);
        for (int k = 0; k < 2; k++) { char *s = strrchr(g_roms, '/'); if (s && s != g_roms) *s = 0; }
    }
    snprintf(g_escfg, sizeof g_escfg, "%s", getenv("DOCASHH_ESCFG") ? getenv("DOCASHH_ESCFG") : "/etc/emulationstation/es_systems.cfg");
    snprintf(g_esinput, sizeof g_esinput, "%s", getenv("DOCASHH_ESINPUT") ? getenv("DOCASHH_ESINPUT") : "/etc/emulationstation/es_input.cfg");
    snprintf(g_theme, sizeof g_theme, "%s/themes/DoCashh", g_roms);
    char lp[PATH_MAX]; snprintf(lp, sizeof lp, "%s/log.txt", g_app); g_log = fopen(lp, "w");
    LOG("DoCashh v1 (audio 9)  app=%s roms=%s  usuario=%d HOME=%s", g_app, g_roms, (int)getuid(), getenv("HOME") ? getenv("HOME") : "?");

    if (SDL_Init(0) != 0) { LOG("SDL_Init: %s", SDL_GetError()); return 1; }
    if (TTF_Init() != 0) { LOG("TTF_Init: %s", TTF_GetError()); return 1; }
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    signal(SIGPIPE, SIG_IGN); /* si aplay se cierra, DoCashh no se cae */
    signal(SIGSEGV, on_crash); signal(SIGABRT, on_crash); signal(SIGBUS, on_crash);
    tty_mode(1); /* sin consola de texto ni cursor */
    if (!video_init()) { tty_mode(0); return 1; }
    audio_init();
    load_binds(); load_last(); load_settings(); load_systems(); fav_load(); add_fav_system(); covers_startup(); vol_init(); pend_load(); write_ra_cfgs();
    for (int i = 0; i < nsys; i++) if (!strcmp(sys[i].theme, last_sys)) { sel_sys = prev_sys = i; }
    /* arranque directo: si al encender se mantiene L1 presionado, se va directo a EmulationStation */
    for (int i = 1; i < argc; i++) if (!strcmp(argv[i], "--arranque")) {
        SDL_Delay(150); SDL_JoystickUpdate();
        if (bind_down(joy, &binds[K_L])) { LOG("L1 presionado al encender: voy a EmulationStation"); g_quit = 1; }
        else { LOG("arranque directo"); g_boot = 1; }
    }
    if (getenv("DOCASHH_RENDER_SPLASH")) g_boot = 1;
    test_script = getenv("DOCASHH_TEST");
    last_input = SDL_GetTicks();
    if (getenv("DOCASHH_SKIPINTRO")) { go(SC_HOME); bg_t0 = 0; } else go(SC_INTRO);

    Uint32 last = SDL_GetTicks(); int shot_pending = 0; char shot_path[PATH_MAX];
    while (!g_quit) {
        memset(pressed, 0, sizeof pressed);
        SDL_Event e; int touched = 0;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_JOYBUTTONDOWN || e.type == SDL_KEYDOWN || e.type == SDL_JOYHATMOTION ||
                (e.type == SDL_JOYAXISMOTION && abs(e.jaxis.value) > 16000)) touched = 1;
            handle_event(&e);
        }
        if (touched) { last_input = SDL_GetTicks(); if (dimming) { dim_cancel(); memset(pressed, 0, sizeof pressed); } }
        update_repeat();
        if (screen != SC_INTRO && !dimming) {
            if (pressed[K_UP] || pressed[K_DOWN] || pressed[K_LEFT] || pressed[K_RIGHT] || pressed[K_L] || pressed[K_R]) play_sfx(0);
            if (pressed[K_A]) play_sfx(1); else if (pressed[K_B]) play_sfx(2);
        }
        vol_poll();
        run_test_step(&shot_pending, shot_path);
        Uint32 now = SDL_GetTicks(); float dt = (now - last) / 1000.0f; last = now; if (dt > 0.1f) dt = 0.1f;
        g_frame++;
        if (held[K_SELECT] && held[K_START]) { confirm_kind = 2; confirm_ret = screen == SC_CONFIRM ? SC_HOME : screen; if (screen != SC_CONFIRM) go(SC_CONFIRM); memset(held, 0, sizeof held); }
        if (song_done) {
            song_done = 0;
            /* solo avanza si la cancion realmente termino sola (no si la cortamos) */
            if (music_on && !music_paused && audio_ok && !au_playing()) {
                int keep = music_sel != song_cur; /* si el usuario esta mirando otra, no le movemos la seleccion */
                play_song(song_cur + 1);
                if (!keep) music_sel = song_cur;
            }
        }
        if (screen == SC_INTRO) memset(pressed, 0, sizeof pressed); /* la intro no se puede saltar */
        SDL_SetRenderDrawColor(ren, 20, 18, 24, 255); SDL_RenderClear(ren);
        switch (screen) {
        case SC_INTRO: draw_intro(dt); break;
        case SC_HOME: draw_home(dt); break;
        case SC_LIST: draw_list(dt); break;
        case SC_MUSIC: draw_music(dt); break;
        case SC_CONFIRM: draw_confirm(dt); break;
        case SC_PAUSE: draw_pause(dt); break;
        case SC_RESUMEQ: draw_resumeq(dt); break;
        case SC_SEARCH: draw_search(dt); break;
        case SC_SETTINGS: draw_settings(dt); break;
        case SC_CONSOLES: draw_consoles(dt); break;
        case SC_INFO: draw_info(dt); break;
        }
        if (!ren) break;
        draw_pill(dt);
        if (screen != SC_INTRO) auto_off_tick();
        cover_tick(); audio_health();
        if (fade_t0) {
            float fa = (SDL_GetTicks() - fade_t0) / 350.0f;
            if (fa >= 1) fade_t0 = 0; else draw_transition(fade_kind, (int)(255 * (1 - ease_out(fa))));
        }
        if (shot_pending) { save_shot(shot_path); shot_pending = 0; }
        if (getenv("DOCASHH_RENDER_SPLASH") && g_boot) { save_shot(getenv("DOCASHH_RENDER_SPLASH")); g_quit = 1; }
        SDL_RenderPresent(ren);
        if (getenv("DOCASHH_SOFT")) SDL_Delay(16);
    }
    LOG("saliendo");
    if (ren) { /* se apaga suave a negro */
        for (int i = 0; i <= 10; i++) { SDL_SetRenderDrawColor(ren, 0, 0, 0, 255); SDL_RenderClear(ren);
            if (i < 10) { switch (screen) { case SC_HOME: home_bg(); break; default: break; } rrect(0, 0, W, H, 0, 0x000000, 255 * i / 10); }
            SDL_RenderPresent(ren); SDL_Delay(16); }
        int bw = W, bh = H; SDL_GetRendererOutputSize(ren, &bw, &bh);
        Uint32 *blk = calloc((size_t)bw * bh, 4); fb_put(blk, bw, bh); free(blk);
    }
    audio_quit(); video_quit();
    tty_mode(0); TTF_Quit(); IMG_Quit(); SDL_Quit();
    if (g_log) fclose(g_log);
    return 0;
}
