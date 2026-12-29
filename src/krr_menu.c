/* Layar milik port ini, digambar CPU ke kanvas ARGB dan ditampilkan renderer
 * deko3d (krr_dk_show): menu utama, splashscreen, daftar setelan, menu saat game
 * dijeda (PLUS + MINUS), updater, dan teks FPS. Gambar: tools/make_art.sh. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __SWITCH__
#include <switch.h>
#endif

#include "krr_dk.h"
#include "krr_hd.h"
#include "krr_menu.h"
#include "stb_image.h"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb_truetype.h"
#pragma GCC diagnostic pop

#ifndef KRR_VERSION
#define KRR_VERSION "0.0.0"
#endif
#define SCREEN_W 1920
#define SCREEN_H 1080
#define PANEL_W 1300
#define PANEL_H 1000

enum { K_SELECT = 1 << 0, K_START = 1 << 3, K_UP = 1 << 4, K_RIGHT = 1 << 5,
       K_DOWN = 1 << 6, K_LEFT = 1 << 7, K_BACK = 1 << 14, K_OK = 1 << 13 };
enum { C_WHITE = 0xFFF4F4F6, C_GREY = 0xFFA8A8B0, C_DIM = 0xFF66666E, C_RED = 0xFFD01018, C_BRIGHT = 0xFFFF4048,
       C_PANEL = 0xFF0C0A0D, C_ROW = 0xFF1A171C, C_GOLD = 0xFFFFC22A };

/* ---- gambar dan huruf, ditanam di program ------------------------------------ */
#define BLOB(sym, file) \
    __asm__(".pushsection .rodata." #sym ",\"a\",%progbits\n.balign 16\n" \
            ".global krr_" #sym "\n.global krr_" #sym "_end\n" \
            "krr_" #sym ":\n.incbin \"" file "\"\nkrr_" #sym "_end:\n.popsection\n"); \
    extern const uint8_t krr_##sym[], krr_##sym##_end[];
BLOB(bg_jpg, "background.jpg")
BLOB(splash_jpg, "splash.jpg")
BLOB(font_ttf, "font.ttf")
BLOB(b0, "btn0.png") BLOB(b0s, "btn0s.png")
BLOB(b1, "btn1.png") BLOB(b1s, "btn1s.png")
BLOB(b2, "btn2.png") BLOB(b2s, "btn2s.png")
BLOB(b3, "btn3.png") BLOB(b3s, "btn3s.png")

/* ---- setelan ------------------------------------------------------------------ */
#define SETTINGS_FILE (getenv("KRR_SETTINGS") ? getenv("KRR_SETTINGS") : "krr-settings.txt")
static const int k_res_lines[] = { 240, 480, 720, 960, 1080 };   /* scale 1..5 */
static struct { int fps, dyn, handheld, docked, vib, hd, lang; unsigned misc; } s_set = { 0, 1, 5, 5, 50, 1, KRR_LANG_EN, 0 };
static int s_set_loaded;
static const char *const k_misc_key[KRR_MISCS] = { "misc_capeless_femme", "misc_hide_rider_cards", "misc_original_portraits",
    "misc_original_particles", "misc_original_button_prompt", "misc_original_card_type", "misc_swap_ryuki_ryuga" };

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
/* Teks menu ikut bahasa tekstur: Indonesia, selain itu Inggris. */
int krr_text_indonesian(void);
#define T(en, id) (s_set.lang == KRR_LANG_ID ? (id) : (en))

static void settings_apply(void)
{
    krr_hd_configure(s_set.hd, s_set.lang, s_set.misc);
    krr_dk_hd_changed();
}

static void settings_load(void)
{
    if (s_set_loaded) return;
    s_set_loaded = 1;
    FILE *f = fopen(SETTINGS_FILE, "r");
    char line[96];
    while (f && fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        int v = atoi(eq + 1);
        if (!strcmp(line, "show_fps")) s_set.fps = !!v;
        else if (!strcmp(line, "auto_resolution")) s_set.dyn = !!v;      /* versi 0.1: dynamic_resolution, bawaannya mati */
        else if (!strcmp(line, "vibration")) s_set.vib = clampi(v / 10 * 10, 0, 100);
        else if (!strcmp(line, "handheld_scale")) s_set.handheld = clampi(v, 1, 5);
        else if (!strcmp(line, "docked_scale")) s_set.docked = clampi(v, 1, 5);
        else if (!strcmp(line, "hd_textures")) s_set.hd = !!v;
        else if (!strcmp(line, "texture_language")) s_set.lang = clampi(v, 0, KRR_LANGS - 1);
        for (int i = 0; i < KRR_MISCS; ++i)
            if (!strcmp(line, k_misc_key[i])) s_set.misc = (s_set.misc & ~(1u << i)) | (unsigned)!!v << i;
    }
    if (f) fclose(f);
    settings_apply();
}

static void settings_save(void)
{
    FILE *f = fopen(SETTINGS_FILE, "w");
    if (!f) return;
    fprintf(f, "show_fps=%d\nvibration=%d\nauto_resolution=%d\nhandheld_scale=%d\ndocked_scale=%d\nhd_textures=%d\n"
               "texture_language=%d\n", s_set.fps, s_set.vib, s_set.dyn, s_set.handheld, s_set.docked, s_set.hd, s_set.lang);
    for (int i = 0; i < KRR_MISCS; ++i) fprintf(f, "%s=%u\n", k_misc_key[i], s_set.misc >> i & 1);
    fclose(f);
}

int krr_ui_scale(int docked)
{
    static const char *file = (const char *)-1;     /* uji: skala diganti saat berjalan */
    settings_load();
    if (file == (const char *)-1) file = getenv("KRR_SCALE_FILE");
    FILE *f = file ? fopen(file, "r") : NULL;
    int v = 0;
    if (f) { if (fscanf(f, "%d", &v) != 1) v = 0; fclose(f); }
    return v ? clampi(v, 1, 5) : docked ? s_set.docked : s_set.handheld;
}
int krr_ui_vibration(void) { settings_load(); return s_set.vib; }
int krr_ui_dynamic(void) { settings_load(); return s_set.dyn; }

/* ---- menggambar ----------------------------------------------------------------- */
typedef struct { uint32_t *px; int w, h; } Canvas;

static uint32_t over(uint32_t d, uint32_t s, uint32_t a)       /* a 0..255 */
{
    uint32_t k = a + (a >> 7), rb = d & 0xFF00FF, g = d & 0xFF00;
    rb += (((s & 0xFF00FF) - rb) * k) >> 8;
    g += (((s & 0xFF00) - g) * k) >> 8;
    return 0xFF000000u | (rb & 0xFF00FF) | (g & 0xFF00);
}

static void fill(Canvas *c, int x, int y, int w, int h, uint32_t col)
{
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > c->w) w = c->w - x;
    if (y + h > c->h) h = c->h - y;
    for (int j = 0; j < h; ++j) {
        uint32_t *p = c->px + (size_t)(y + j) * c->w + x;
        for (int i = 0; i < w; ++i) p[i] = col;
    }
}

/* Jajar genjang miring ke kanan: tiap baris bergeser `lean` piksel dari bawah ke atas. */
static void slant(Canvas *c, int x, int y, int w, int h, int lean, uint32_t col)
{
    for (int j = 0; j < h; ++j) {
        float l = (float)x + (float)lean * (float)(h - j) / (float)h, r = l + (float)w;
        int a = (int)l, b = (int)r;
        if (y + j < 0 || y + j >= c->h) continue;
        uint32_t *p = c->px + (size_t)(y + j) * c->w;
        fill(c, a + 1, y + j, b - a - 1, 1, col);
        if (a >= 0 && a < c->w) p[a] = over(p[a], col, (uint32_t)(255.0f * (1.0f - (l - (float)a))));
        if (b >= 0 && b < c->w) p[b] = over(p[b], col, (uint32_t)(255.0f * (r - (float)b)));
    }
}

#define GLYPHS 256
static stbtt_fontinfo s_font;
int krr_text_indonesian(void) { return s_set.lang == KRR_LANG_ID; }

static struct { int key, w, h, ox, oy; float adv; uint8_t *a; } s_glyph[GLYPHS];

static int glyph(int ch, int px)
{
    static int ready;
    if (!ready) ready = stbtt_InitFont(&s_font, krr_font_ttf, 0) ? 1 : -1;
    if (ready < 0) return -1;
    int key = ch | px << 8, i = (ch * 31 + px * 7) & (GLYPHS - 1);
    for (int n = 0; n < GLYPHS && s_glyph[i].key; ++n, i = (i + 1) & (GLYPHS - 1)) if (s_glyph[i].key == key) return i;
    if (s_glyph[i].key) return -1;
    float k = stbtt_ScaleForPixelHeight(&s_font, (float)px);
    int adv, lsb;
    stbtt_GetCodepointHMetrics(&s_font, ch, &adv, &lsb);
    s_glyph[i].a = stbtt_GetCodepointBitmap(&s_font, k, k, ch, &s_glyph[i].w, &s_glyph[i].h, &s_glyph[i].ox, &s_glyph[i].oy);
    s_glyph[i].adv = (float)adv * k;
    s_glyph[i].key = key;
    return i;
}

static int text_width(const char *s, int px)
{
    float w = 0;
    for (; *s; ++s) { int g = glyph((unsigned char)*s, px); if (g >= 0) w += s_glyph[g].adv; }
    return (int)(w + 0.5f);
}

/* y = tengah tinggi huruf besar. */
static void text(Canvas *c, int x, int y, const char *s, int px, uint32_t col)
{
    float at = (float)x;
    int base = y + px * 28 / 100;
    for (; *s; ++s) {
        int g = glyph((unsigned char)*s, px);
        if (g < 0) continue;
        int gx = (int)(at + 0.5f) + s_glyph[g].ox, gy = base + s_glyph[g].oy;
        for (int j = 0; j < s_glyph[g].h; ++j)
            for (int i = 0; i < s_glyph[g].w; ++i) {
                int xx = gx + i, yy = gy + j;
                uint32_t a = s_glyph[g].a[j * s_glyph[g].w + i];
                if (a && xx >= 0 && yy >= 0 && xx < c->w && yy < c->h) {
                    uint32_t *p = c->px + (size_t)yy * c->w + xx;
                    *p = over(*p, col, a);
                }
            }
        at += s_glyph[g].adv;
    }
}
static void text_mid(Canvas *c, int cx, int y, const char *s, int px, uint32_t col)
{ text(c, cx - text_width(s, px) / 2, y, s, px, col); }
static void text_right(Canvas *c, int x, int y, const char *s, int px, uint32_t col)
{ text(c, x - text_width(s, px), y, s, px, col); }

/* ---- gambar ----------------------------------------------------------------------- */
typedef struct { int x, y, w, h; } Box;
#define BTN_X 10
static const int k_btn_y[4] = { 525, 640, 748, 856 };
static const Box k_btn[4] = { { 20, 545, 750, 105 }, { 25, 668, 660, 90 }, { 25, 776, 660, 90 }, { 25, 884, 660, 90 } };
static uint32_t *s_bg, *s_splash;
static struct { uint8_t *px; int w, h; } s_btn[4][2];
static Canvas s_screen;

static uint32_t *picture(const uint8_t *a, const uint8_t *z)
{
    int w = 0, h = 0, n = 0;
    uint8_t *rgba = stbi_load_from_memory(a, (int)(z - a), &w, &h, &n, 4);
    uint32_t *o = malloc(SCREEN_W * SCREEN_H * 4);
    if (rgba && o && w == SCREEN_W && h == SCREEN_H) {
        for (int i = 0; i < SCREEN_W * SCREEN_H; ++i)
            o[i] = 0xFF000000u | (uint32_t)rgba[i * 4] << 16 | (uint32_t)rgba[i * 4 + 1] << 8 | rgba[i * 4 + 2];
    } else { free(o); o = NULL; }
    stbi_image_free(rgba);
    return o;
}

static int art_load(void)
{
    static int state;
    if (state) return state > 0;
    state = -1;
    static const uint8_t *const b[8][2] = { { krr_b0, krr_b0_end }, { krr_b0s, krr_b0s_end }, { krr_b1, krr_b1_end },
        { krr_b1s, krr_b1s_end }, { krr_b2, krr_b2_end }, { krr_b2s, krr_b2s_end }, { krr_b3, krr_b3_end }, { krr_b3s, krr_b3s_end } };
    s_bg = picture(krr_bg_jpg, krr_bg_jpg_end);
    s_splash = picture(krr_splash_jpg, krr_splash_jpg_end);
    s_screen = (Canvas){ malloc(SCREEN_W * SCREEN_H * 4), SCREEN_W, SCREEN_H };
    int ok = s_bg && s_splash && s_screen.px;
    for (int i = 0; i < 8; ++i) {
        int n;
        s_btn[i / 2][i & 1].px = stbi_load_from_memory(b[i][0], (int)(b[i][1] - b[i][0]), &s_btn[i / 2][i & 1].w,
                                                       &s_btn[i / 2][i & 1].h, &n, 4);
        ok = ok && s_btn[i / 2][i & 1].px;
    }
    if (!ok) { fprintf(stderr, "[menu] gambar menu gagal dimuat\n"); return 0; }
    Canvas bg = { s_bg, SCREEN_W, SCREEN_H };
    text(&bg, 28, 32, "Port by Javscode v" KRR_VERSION, 34, C_WHITE);
    state = 1;
    return 1;
}

static void button(int i, int selected)
{
    int w = s_btn[i][selected].w, h = s_btn[i][selected].h;
    for (int j = 0; j < h; ++j) {
        const uint8_t *q = s_btn[i][selected].px + (size_t)j * w * 4;
        uint32_t *p = s_screen.px + (size_t)(k_btn_y[i] + j) * SCREEN_W + BTN_X;
        for (int k = 0; k < w; ++k, q += 4)
            if (q[3]) p[k] = over(p[k], (uint32_t)q[0] << 16 | (uint32_t)q[1] << 8 | q[2], q[3]);
    }
}

/* ---- input ------------------------------------------------------------------ */
static double now_s(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

static uint16_t s_held = 0xFFFF;       /* what was down last frame */
static double s_repeat;

/* Buttons newly pressed; directions repeat while held. */
static uint16_t pressed(void)
{
    uint16_t h = krr_input_ui(), p = h & (uint16_t)~s_held;
    double t = now_s();
    if (p) s_repeat = t + 0.4;
    else if ((h & (K_UP | K_DOWN | K_LEFT | K_RIGHT)) && t > s_repeat) {
        p = h & (K_UP | K_DOWN | K_LEFT | K_RIGHT);
        s_repeat = t + 0.12;
    }
    s_held = h;
    return p;
}

/* A new tap, in screen pixels. */
static int tapped(int *x, int *y)
{
#ifdef __SWITCH__
    static int down;
    HidTouchScreenState t = { 0 };
    int now = hidGetTouchScreenStates(&t, 1) && t.count > 0;
    int fresh = now && !down;
    down = now;
    if (!fresh) return 0;
    *x = (int)t.touches[0].x * 3 / 2;              /* the panel is 1280x720 */
    *y = (int)t.touches[0].y * 3 / 2;
    return 1;
#else
    (void)x; (void)y;
    return 0;
#endif
}

/* ---- daftar setelan (menu utama dan saat game dijeda) ------------------------------ */
enum { ROW_FPS, ROW_HANDHELD, ROW_DOCKED, ROW_DYN, ROW_VIB, ROW_HD, ROW_LANG, ROW_MISC, ROW_BACK = ROW_MISC + KRR_MISCS, ROWS };
#define ROW_H 49
#define ROW_GAP 4

static int row_y(int i) { return 122 + i * (ROW_H + ROW_GAP) + (i >= ROW_MISC ? 40 : 0) + (i == ROW_BACK ? 6 : 0); }
static int row_on(int i) { return i < ROW_HD || i == ROW_BACK || (krr_hd_available() && (i == ROW_HD || s_set.hd)); }

static void panel(Canvas *c, const char *title)
{
    fill(c, 0, 0, c->w, c->h, C_RED);
    fill(c, 4, 4, c->w - 8, c->h - 8, C_PANEL);
    slant(c, 0, 26, 430, 72, 40, C_RED);
    slant(c, 450, 26, 14, 72, 40, C_RED);
    slant(c, 482, 26, 8, 72, 40, C_RED);
    fill(c, 4, 96, c->w - 8, 3, C_RED);
    text(c, 60, 62, title, 56, C_WHITE);
}

static void settings_draw(Canvas *c, int row, const char *title, const char *back)
{
    static const char *const lang[KRR_LANGS] = { "ENGLISH", "INDONESIA", "JAPANESE" };
    const char *name[ROWS] = {
        [ROW_FPS] = T("SHOW FPS", "TAMPILKAN FPS"), [ROW_HANDHELD] = T("HANDHELD RESOLUTION", "RESOLUSI HANDHELD"),
        [ROW_DOCKED] = T("DOCKED RESOLUTION", "RESOLUSI DOCKED"), [ROW_DYN] = T("DYNAMIC RESOLUTION", "RESOLUSI DINAMIS"),
        [ROW_VIB] = T("VIBRATION", "GETARAN"),
        [ROW_HD] = T("HD TEXTURES", "TEKSTUR HD"), [ROW_LANG] = T("TEXTURE LANGUAGE", "BAHASA TEKSTUR"),
        [ROW_MISC + KRR_MISC_CAPELESS] = T("CAPELESS FEMME", "FEMME TANPA JUBAH"),
        [ROW_MISC + KRR_MISC_HIDE_CARDS] = T("HIDE RIDER CARDS", "SEMBUNYIKAN KARTU RIDER"),
        [ROW_MISC + KRR_MISC_PORTRAIT] = T("ORIGINAL CHARACTER PORTRAITS", "POTRET KARAKTER ASLI"),
        [ROW_MISC + KRR_MISC_PARTICLE] = T("ORIGINAL MONSTER PARTICLE EFFECT", "EFEK PARTIKEL MONSTER ASLI"),
        [ROW_MISC + KRR_MISC_BUTTON] = T("RESTORE BUTTON PROMPT", "PETUNJUK TOMBOL ASLI"),
        [ROW_MISC + KRR_MISC_CARD_TYPE] = T("RESTORE CARD TYPE NAME", "NAMA JENIS KARTU ASLI"),
        [ROW_MISC + KRR_MISC_SWAP] = T("SWAP RYUKI & RYUGA SKIN", "TUKAR SKIN RYUKI & RYUGA"), [ROW_BACK] = back };
    panel(c, title);
    text(c, 60, row_y(ROW_MISC) - 20, "MISCELLANEOUS", 26, C_BRIGHT);
    for (int i = 0; i < ROWS; ++i) {
        int y = row_y(i), on = i == row, live = row_on(i);
        slant(c, 40, y, c->w - 110, ROW_H, 24, on ? C_RED : C_ROW);
        slant(c, 40, y, 8, ROW_H, 24, on ? C_WHITE : C_RED);
        if (i == ROW_BACK) { text_mid(c, c->w / 2, y + ROW_H / 2, name[i], 36, C_WHITE); continue; }
        text(c, 92, y + ROW_H / 2, name[i], 34, live ? C_WHITE : C_DIM);
        char v[40], shown[48];
        int flag = i == ROW_FPS ? s_set.fps : i == ROW_VIB ? s_set.vib : i == ROW_DYN ? s_set.dyn : i == ROW_HD ? s_set.hd :
                   i >= ROW_MISC ? (int)(s_set.misc >> (i - ROW_MISC) & 1) : 0;
        if (i == ROW_LANG) snprintf(v, sizeof v, "%s", lang[s_set.lang]);
        else if (i == ROW_VIB) snprintf(v, sizeof v, "%d%%", s_set.vib);
        else if (i == ROW_HANDHELD || i == ROW_DOCKED)
            snprintf(v, sizeof v, "%dP", k_res_lines[(i == ROW_HANDHELD ? s_set.handheld : s_set.docked) - 1]);
        else if (i == ROW_HD && !live) snprintf(v, sizeof v, "%s", T("NOT INSTALLED", "BELUM TERPASANG"));
        else snprintf(v, sizeof v, "%s", flag ? "ON" : "OFF");
        snprintf(shown, sizeof shown, on && live ? "< %s >" : "%s", v);
        text_right(c, c->w - 92, y + ROW_H / 2, shown, 34, !live ? C_DIM : on ? C_WHITE : flag || i == ROW_LANG ? C_GOLD : C_GREY);
    }
    text_mid(c, c->w / 2, c->h - 24, T("UP/DOWN: SELECT     LEFT/RIGHT: CHANGE     B: BACK",
             "ATAS/BAWAH: PILIH     KIRI/KANAN: UBAH     B: KEMBALI"), 24, C_GREY);
}

static void setting_change(int row, int dir)
{
    if (!row_on(row)) return;
    if (row == ROW_FPS) s_set.fps ^= 1;
    else if (row == ROW_DYN) s_set.dyn ^= 1;
    else if (row == ROW_HANDHELD) s_set.handheld = (s_set.handheld - 1 + dir + 5) % 5 + 1;
    else if (row == ROW_DOCKED) s_set.docked = (s_set.docked - 1 + dir + 5) % 5 + 1;
    else if (row == ROW_VIB) s_set.vib = (s_set.vib + dir * 10 + 110) % 110;
    else if (row == ROW_HD) s_set.hd ^= 1;
    else if (row == ROW_LANG) s_set.lang = (s_set.lang + dir + KRR_LANGS) % KRR_LANGS;
    else if (row >= ROW_MISC && row < ROW_BACK) s_set.misc ^= 1u << (row - ROW_MISC);
    else return;
    settings_save();
    if (row == ROW_VIB) krr_rumble_preview();
    if (row >= ROW_HD) settings_apply();
}

/* 0 = tetap, 1 = keluar dari daftar. x0/y0: letak daftar di layar. */
static int settings_input(int *row, uint16_t p, int x0, int y0)
{
    int tx, ty, tap = 0;
    if (tapped(&tx, &ty)) {
        tx -= x0; ty -= y0;
        for (int i = 0; i < ROWS; ++i)
            if (tx >= 40 && tx < PANEL_W - 40 && ty >= row_y(i) && ty < row_y(i) + ROW_H) {
                *row = i;
                if (i == ROW_BACK) return 1;
                tap = tx > PANEL_W * 2 / 3;
            }
    }
    if (p & K_UP) *row = (*row + ROWS - 1) % ROWS;
    if (p & K_DOWN) *row = (*row + 1) % ROWS;
    if (p & K_LEFT) setting_change(*row, -1);
    if ((p & K_RIGHT) || tap) setting_change(*row, 1);
    if (p & K_OK) { if (*row == ROW_BACK) return 1; setting_change(*row, 1); }
    return (p & (K_BACK | K_START)) != 0;
}

static void screen_panel(const uint32_t *px, int h)
{
    int x0 = (SCREEN_W - PANEL_W) / 2, y0 = (SCREEN_H - h) / 2;
    for (int y = 0; y < h; ++y)
        memcpy(s_screen.px + (size_t)(y + y0) * SCREEN_W + x0, px + (size_t)y * PANEL_W, PANEL_W * 4);
}

/* ---- layar updater ------------------------------------------------------------------ */
static KrrRelease s_rel;
static char s_line1[96], s_line2[96];
static double s_bar = -1;
static int s_update;            /* 0 = tutup, 1 = pesan, 2 = tawaran, 3 = selesai */
static uint32_t s_panel_px[PANEL_W * PANEL_H];

static void update_draw(void)
{
    Canvas c = { s_panel_px, PANEL_W, 520 };
    panel(&c, "UPDATE GAME");
    text_mid(&c, c.w / 2, 200, s_line1, 40, C_WHITE);
    text_mid(&c, c.w / 2, 270, s_line2, 34, C_GOLD);
    if (s_bar >= 0) {
        slant(&c, 130, 330, c.w - 280, 44, 20, C_GREY);
        slant(&c, 135, 334, c.w - 290, 36, 17, C_PANEL);
        slant(&c, 135, 334, (int)((c.w - 290) * s_bar), 36, 17, C_RED);
    }
    text_mid(&c, c.w / 2, 460, s_update == 2 ? T("A: DOWNLOAD AND INSTALL     B: CANCEL", "A: UNDUH DAN PASANG     B: BATAL") :
             s_update == 3 ? T("A: CLOSE GAME", "A: TUTUP GAME") : T("B: BACK", "B: KEMBALI"), 28, C_GREY);
    screen_panel(s_panel_px, c.h);
}

static void show_screen(void) { krr_dk_show(s_screen.px, SCREEN_W, SCREEN_H, 0, 0, 0); }

static void update_show(const char *a, const char *b)
{
    snprintf(s_line1, sizeof s_line1, "%s", a);
    snprintf(s_line2, sizeof s_line2, "%s", b);
    update_draw();
    show_screen();
}

static int update_progress(long long done, long long total)
{
    static double last;
    if (now_s() - last < 0.1) return 0;
    last = now_s();
    char b[64];
    s_bar = total > 0 ? (double)done / (double)total : 0;
    if (s_bar > 1) s_bar = 1;
    snprintf(b, sizeof b, "%.1f / %.1f MB", (double)done / 1048576.0, (double)total / 1048576.0);
    update_show(T("DOWNLOADING...   B: CANCEL", "MENGUNDUH...   B: BATAL"), b);
    return (krr_input_ui() & K_BACK) != 0;
}

static void update_start(void)
{
    char err[96] = "", a[96];
    s_update = 1;
    s_bar = -1;
    update_show(T("CHECKING GITHUB...", "MENGECEK VERSI DI GITHUB..."), "");
    int r = krr_update_check(KRR_VERSION, &s_rel, err, sizeof err);
    if (r < 0) {
        update_show(T("COULD NOT CHECK FOR UPDATES", "GAGAL MENGECEK UPDATE"), err);
    } else if (!r) {
        update_show(T("THE GAME IS UP TO DATE", "GAME SUDAH VERSI TERBARU"), T("VERSION " KRR_VERSION, "VERSI " KRR_VERSION));
    } else {
        s_update = 2;
        snprintf(a, sizeof a, T("NEW VERSION: %s   (CURRENT: %s)", "VERSI BARU: %s   (SEKARANG: %s)"), s_rel.tag, KRR_VERSION);
        update_show(a, s_rel.name);
    }
}

static void update_install(void)
{
    char err[96] = "";
    s_update = 1;
    s_bar = 0;
    update_show(T("DOWNLOADING...", "MENGUNDUH..."), "");
    if (krr_update_install(&s_rel, update_progress, err, sizeof err) == 0) {
        s_update = 3;
        s_bar = 1;
        update_show(T("UPDATE INSTALLED", "UPDATE TERPASANG"),
                    T("OPEN THE GAME AGAIN FROM THE HOMEBREW MENU", "BUKA LAGI GAME DARI HOMEBREW MENU"));
    } else {
        s_bar = -1;
        update_show(T("UPDATE FAILED, THE GAME IS UNCHANGED", "UPDATE GAGAL, GAME TIDAK BERUBAH"), err);
    }
    s_held = 0xFFFF;
}

/* ---- splashscreen ----------------------------------------------------------------------
 * Bilahnya mengikuti tekstur HD yang benar-benar sudah dimuat. Paling lama
 * SPLASH_MAX detik; sisanya menyusul di latar saat logo dan video pembuka. */
#define SPLASH_MIN 1.2
#define SPLASH_MAX 10.0
static double s_splash_at;

static int splash_frame(void)
{
    double t = now_s() - s_splash_at, k = 1.0;
    long long done, total;
    krr_hd_progress(&done, &total);
    if (krr_hd_active()) k = total > 0 ? (double)done / (double)total : 0.0;
    if (k < t / SPLASH_MAX) k = t / SPLASH_MAX;
    if (k > t / SPLASH_MIN) k = t / SPLASH_MIN;
    if (k > 1.0) k = 1.0;
    memcpy(s_screen.px, s_splash, SCREEN_W * SCREEN_H * 4);
    Canvas *c = &s_screen;
    fill(c, 0, 1010, 100, 4, C_RED);
    slant(c, 0, 1000, 118, 30, 30, C_RED);
    slant(c, 124, 984, 1720, 50, 38, 0xFFB8B8C0);
    slant(c, 129, 988, 1710, 42, 32, 0xFF08070A);
    slant(c, 1836, 1000, 100, 30, 30, C_RED);
    if (k > 0) {
        slant(c, 154, 996, (int)(1330 * k), 26, 20, C_RED);
        slant(c, 154 + 9, 998, (int)(1330 * k) - 4, 8, 6, C_BRIGHT);
    }
    text(c, 1530, 1010, "Now Loading...", 40, C_WHITE);
    show_screen();
    return k >= 1.0;
}

/* ---- menu utama --------------------------------------------------------------------------- */
static int s_item, s_in_settings, s_row;

int krr_menu_boot_frame(void)
{
    settings_load();
    if (!art_load()) return 1;
    if (s_splash_at > 0) return splash_frame();
    krr_menu_music_want(1);
    uint16_t p = pressed();
    int tx, ty;
    memcpy(s_screen.px, s_bg, SCREEN_W * SCREEN_H * 4);
    for (int i = 0; i < 4; ++i) button(i, i == s_item);

    if (s_update) {
        if (s_update == 2 && (p & K_OK)) { update_install(); return 0; }
        if (s_update == 3 && (p & (K_OK | K_START))) return 2;
        if (s_update != 3 && (p & (K_BACK | K_START))) s_update = 0;
        else { update_draw(); show_screen(); return 0; }
    } else if (s_in_settings) {
        Canvas c = { s_panel_px, PANEL_W, PANEL_H };
        if (settings_input(&s_row, p, (SCREEN_W - PANEL_W) / 2, (SCREEN_H - PANEL_H) / 2)) s_in_settings = 0;
        else {
            settings_draw(&c, s_row, "SETTINGS", T("BACK", "KEMBALI"));
            screen_panel(s_panel_px, PANEL_H);
        }
    } else {
        int go = -1;
        if (tapped(&tx, &ty))
            for (int i = 0; i < 4; ++i)
                if (tx >= k_btn[i].x && tx < k_btn[i].x + k_btn[i].w && ty >= k_btn[i].y && ty < k_btn[i].y + k_btn[i].h)
                    go = s_item = i;
        if (p & K_UP) s_item = (s_item + 3) % 4;
        if (p & K_DOWN) s_item = (s_item + 1) % 4;
        if (p & (K_OK | K_START)) go = s_item;
        if (go == 0) { krr_menu_music_want(0); s_splash_at = now_s(); return 0; }
        if (go == 1) { s_in_settings = 1; s_row = 0; }
        if (go == 2) { update_start(); return 0; }
        if (go == 3) return 2;
    }
    show_screen();
    return 0;
}

/* ---- menu saat game dijeda -------------------------------------------------------------------- */
static int s_ingame, s_ingame_row, s_release;

void krr_menu_open_ingame(void)
{
    settings_load();
    s_ingame = 1;
    s_ingame_row = 0;
    s_held = 0xFFFF;
    s_release = 0;
}

int krr_menu_ingame_open(void) { return s_ingame; }

int krr_menu_ingame_frame(void)
{
    Canvas c = { s_panel_px, PANEL_W, PANEL_H };
    int x0 = (SCREEN_W - PANEL_W) / 2, y0 = (SCREEN_H - PANEL_H) / 2;
    if (!s_ingame) return 0;
    uint16_t p = pressed();
    /* Kombinasi yang membukanya harus dilepas dulu. */
    if (!s_release) { if (!s_held) s_release = 1; p = 0; }
    static int combo_was;
    int combo = krr_input_combo(), closing = combo && !combo_was && s_release;
    combo_was = combo;
    if (closing || settings_input(&s_ingame_row, p, x0, y0)) {
        s_ingame = 0;
        return 0;
    }
    settings_draw(&c, s_ingame_row, T("PAUSE", "JEDA"), T("RESUME GAME", "LANJUT MAIN"));
    krr_dk_show(s_panel_px, PANEL_W, PANEL_H, x0, y0, 1);
    return 1;
}

/* ---- FPS ------------------------------------------------------------------------------------------ */
int krr_ui_fps(double fps, int scale, const uint32_t **out, int *w, int *h)
{
    static uint32_t px[320 * 48];
    static char was[32];
    static int width;
    settings_load();
    if (!s_set.fps) return 0;
    char s[32];
    snprintf(s, sizeof s, "FPS %.0f  %dP", fps, k_res_lines[clampi(scale, 1, 5) - 1]);
    if (strcmp(s, was)) {
        snprintf(was, sizeof was, "%s", s);
        width = clampi(text_width(s, 32) + 24, 24, 320);
        Canvas c = { px, width, 48 };
        fill(&c, 0, 0, width, 48, 0xFF000000);
        text(&c, 12, 24, s, 32, 0xFF60FF60);
    }
    *out = px; *w = width; *h = 48;
    return 1;
}
