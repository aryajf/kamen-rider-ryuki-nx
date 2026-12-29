/* Penentu perampingan 16:9 (lihat krr_ws.h).
 *
 * - Poligon 3D: titiknya sama persis dengan keluaran GTE. Dirampingkan terhadap
 *   tengah layar, sehingga pandangannya melebar.
 * - 2D yang digambar di antara poligon 3D (percikan, bayangan) ikut dunia 3D.
 * - 2D lain (HUD, teks, menu): yang bersentuhan atau sebaris disatukan, lalu
 *   tiap kelompok dirampingkan terhadap tengahnya sendiri.
 * - HUD pertarungan dan layar judul titiknya tetap, tidak ikut kelompok: kartu
 *   yang terbang atau tokoh yang masuk pernah membuat benda di dekatnya pindah.
 * - Yang membentang dari tepi ke tepi (latar, bilah, fade) tetap selebar layar.
 * - Deretan ubin yang melewati tepi (pita berjalan) dirampingkan terhadap tengah
 *   layar, lalu polanya diulang di kedua ujung sampai menutup layar. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "krr_hd.h"
#include "krr_ws.h"

extern uint32_t psx_read_word(uint32_t addr);
float krr_ws_a = 1.0f, krr_ws_b = 0.0f;

/* ---- titik GTE dari beberapa frame terakhir ---- */
#define SXY_SIZE 32768
static uint32_t s_sxy[SXY_SIZE];
static uint8_t s_sxy_at[SXY_SIZE];
static uint8_t s_now = 8;
static uint32_t sxy_slot(uint32_t w) { return (w * 0x9E3779B1u) >> 17; }

void krr_ws_sxy(uint32_t w)
{
    uint32_t i = sxy_slot(w);
    s_sxy[i] = w; s_sxy_at[i] = s_now;
}
static int is_sxy(uint32_t w)
{
    uint32_t i = sxy_slot(w);
    return s_sxy[i] == w && (uint8_t)(s_now - s_sxy_at[i]) < 4;
}

/* ---- satu daftar gambar ---- */
enum { K_3D, K_2D, K_FULL, K_ROLL, K_PIN };
typedef struct { uint32_t src; short x0, y0, x1, y1, root, lo, hi, period; uint8_t kind, op; uint32_t look, tint; float pivot; } Prim;
#define PRIMS 2048
static Prim s_p[PRIMS];
static int s_n, s_at, s_log = -1, s_width;

static int words_of(int op)
{
    if (op >= 0x20 && op < 0x40) {
        int nv = op & 8 ? 4 : 3;
        return 1 + nv * (1 + (op >> 2 & 1)) + (op & 0x10 ? nv - 1 : 0);
    }
    if (op >= 0x40 && op < 0x60) return op & 8 ? 0 : op & 0x10 ? 4 : 3;
    if (op >= 0x60 && op < 0x80) return 2 + (op >> 2 & 1) + !(op & 0x18);
    if (op == 0x02) return 3;
    if (op >= 0x80 && op < 0xA0) return 4;
    if (op >= 0xA0 && op < 0xE0) return 0;
    return 1;
}
static short s11(uint32_t v) { return (short)((int32_t)(v << 21) >> 21); }

static void add(const uint32_t *w, int op, uint32_t src)
{
    static const short side[4] = { 0, 1, 8, 16 };
    if (s_n == PRIMS) return;
    Prim *p = &s_p[s_n++];
    int nv = 2, step = 1, hit = 0;
    p->src = src; p->op = (uint8_t)op; p->root = (short)(s_n - 1); p->kind = K_2D; p->period = 0;
    p->look = op & 4 ? w[2] : w[0]; p->tint = w[0] & 0xFFFFFF;
    if (op >= 0x60) {
        int k = op >> 3 & 3;
        uint32_t size = w[op & 4 ? 3 : 2];
        p->x0 = s11(w[1]); p->y0 = s11(w[1] >> 16);
        p->x1 = (short)(p->x0 + (k ? side[k] : (int)(size & 0x3FF)));
        p->y1 = (short)(p->y0 + (k ? side[k] : (int)(size >> 16 & 0x1FF)));
        return;
    }
    if (op < 0x40) { nv = op & 8 ? 4 : 3; step = 1 + (op >> 2 & 1) + (op >> 4 & 1); }
    else step = 1 + (op >> 4 & 1);
    for (int i = 0; i < nv; ++i) {
        uint32_t v = w[1 + i * step];
        short x = s11(v), y = s11(v >> 16);
        hit += is_sxy(v);
        if (!i || x < p->x0) p->x0 = x;
        if (!i || x > p->x1) p->x1 = x;
        if (!i || y < p->y0) p->y0 = y;
        if (!i || y > p->y1) p->y1 = y;
    }
    if (hit >= (nv == 4 ? 3 : nv)) p->kind = K_3D;
}

static int root(int i) { while (s_p[i].root != i) i = s_p[i].root = s_p[s_p[i].root].root; return i; }

static int joined(const Prim *a, const Prim *b)
{
    int gx = a->x0 > b->x1 ? a->x0 - b->x1 : b->x0 > a->x1 ? b->x0 - a->x1 : 0;
    int gy = a->y0 > b->y1 ? a->y0 - b->y1 : b->y0 > a->y1 ? b->y0 - a->y1 : 0;
    if (gx <= 1 && gy <= 1) return 1;
    return gx <= 12 && abs(a->y0 - b->y0) <= 2 && abs(a->y1 - b->y1) <= 2;      /* huruf sebaris */
}

/* Deretan ubin setinggi yang sama yang bersambung dari tepi ke tepi. */
static void rows(int first, int width)
{
    static short row[PRIMS];
    for (int i = first; i < s_n; ++i) {
        const Prim *a = &s_p[i];
        if (a->kind != K_2D || a->x0 > 2 || a->x1 <= a->x0 || a->y1 <= a->y0) continue;
        int n = 0, lo = a->x0, hi = a->x1;
        for (int j = first; j < s_n; ++j)
            if (s_p[j].kind == K_2D && abs(s_p[j].y0 - a->y0) <= 2 && abs(s_p[j].y1 - a->y1) <= 2) row[n++] = (short)j;
        for (int grown = 1; grown;) {
            grown = 0;
            for (int k = 0; k < n; ++k) {
                const Prim *p = &s_p[row[k]];
                if (p->x0 > hi + 1 || p->x1 < lo - 1 || (p->x0 >= lo && p->x1 <= hi)) continue;
                if (p->x0 < lo) lo = p->x0;
                if (p->x1 > hi) hi = p->x1;
                grown = 1;
            }
        }
        if (lo > 2 || hi < width - 2) continue;
        int fits = lo >= -2 && hi <= width + 2, period = hi - lo;
        for (int k = 0; k < n && !fits; ++k)
            for (int m = k + 1; m < n; ++m) {
                const Prim *p = &s_p[row[k]], *q = &s_p[row[m]];
                int d = abs(p->x0 - q->x0);
                if (d >= 16 && d < period && p->look == q->look && p->x1 - p->x0 == q->x1 - q->x0) period = d;
            }
        for (int k = 0; k < n; ++k) {
            Prim *p = &s_p[row[k]];
            if (p->x0 < lo || p->x1 > hi) continue;
            p->kind = fits ? K_FULL : K_ROLL;
            p->pivot = (float)width * 0.5f;
            p->lo = (short)lo; p->hi = (short)hi; p->period = (short)period;
        }
    }
}

/* ---- HUD pertarungan ----
 * Selalu diawali bingkai bar nyawa, digambar sesudah semua 3D dan ledakan. */
static int hud_start(void)
{
    for (int i = 0; i < s_n; ++i) {
        const Prim *p = &s_p[i];
        if ((p->op & 0xFC) == 0x64 && p->x1 - p->x0 == 224 && p->y1 - p->y0 == 16 && p->y0 < 40) return i;
    }
    return -1;
}
#define SIDE 40.0f          /* titik tetap kartu dan nama kartunya, dari tepi layar */
static uint32_t s_card[64];
static unsigned s_cards;
static int card(const Prim *p)
{
    for (int i = 0; i < 64; ++i) if (s_card[i] == p->look) return 1;
    if ((p->op & 0xFC) != 0x64 || p->x1 - p->x0 != 32 || p->y1 - p->y0 != 48) return 0;
    s_card[s_cards++ % 64] = p->look;
    return 1;
}
static void hud(int first, int width)
{
    for (int i = first; i < s_n; ++i) {
        Prim *p = &s_p[i];
        int w = p->x1 - p->x0, h = p->y1 - p->y0, edge = p->x0 <= 0 || p->x1 >= width;
        p->kind = K_2D;
        p->pivot = (float)width * 0.5f;
        if (w <= 0 || h <= 0 || (p->x0 <= 2 && p->x1 >= width - 2) || (edge && w >= width / 2 - 2 && h <= 8)) p->kind = K_FULL;
        else if (((p->op & 4) && card(p)) || (p->y0 >= 214 && h <= 8))
            p->pivot = p->x0 + p->x1 < width ? SIDE : (float)width - SIDE;
    }
}

/* ---- layar judul ----
 * Logo, kedua tokoh, hak cipta, dan PRESS START: semuanya terhadap tengah. */
static void title(int width)
{
    int on = 0;
    for (int i = 0; i < s_n && !on; ++i) on = s_p[i].look == 0x7A000000u && s_p[i].x1 - s_p[i].x0 == 255 && s_p[i].y1 - s_p[i].y0 == 232;
    for (int i = 0; on && i < s_n; ++i) {
        Prim *p = &s_p[i];
        uint32_t clut = p->look >> 16;
        if (!(p->op & 4) || !(clut == 0x7A00 || clut == 0x7AC0 || clut == 0x7B40 || clut == 0x7A40 || p->look == 0x78C0A000u ||
                              (clut == 0x7900 && p->y0 >= 290 && p->y1 <= 318))) continue;
        p->kind = K_PIN; p->pivot = (float)width * 0.5f;
    }
}

static void group(int first, int width)
{
    for (int i = first; i < s_n; ++i) {
        Prim *p = &s_p[i];
        if (p->kind == K_2D && p->x0 <= 2 && p->x1 >= width - 2) p->kind = K_FULL;
        /* Bilah setengah layar yang menempel di tepi, biasanya berpasangan. */
        else if (p->kind == K_2D && (p->x0 <= 0 || p->x1 >= width) && p->x1 - p->x0 >= width / 2 - 2 &&
                 p->y1 - p->y0 <= 8) p->kind = K_FULL;
        if (p->x1 <= p->x0 || p->y1 <= p->y0) { if (p->kind == K_2D) p->kind = K_FULL; }
    }
    for (int i = first; i < s_n; ++i) {
        if (s_p[i].kind != K_2D) continue;
        for (int j = i + 1; j < s_n; ++j)
            if (s_p[j].kind == K_2D && joined(&s_p[i], &s_p[j])) {
                int a = root(i), b = root(j);
                if (a != b) s_p[b > a ? b : a].root = (short)(b > a ? a : b);
            }
    }
    static short lo[PRIMS], hi[PRIMS];
    for (int i = first; i < s_n; ++i) { lo[i] = 32767; hi[i] = -32768; }
    for (int i = first; i < s_n; ++i) {
        if (s_p[i].kind != K_2D) continue;
        int r = root(i);
        if (s_p[i].x0 < lo[r]) lo[r] = s_p[i].x0;
        if (s_p[i].x1 > hi[r]) hi[r] = s_p[i].x1;
    }
    for (int i = first; i < s_n; ++i) {
        if (s_p[i].kind != K_2D) continue;
        int r = root(i);
        s_p[i].pivot = (float)(lo[r] + hi[r]) * 0.5f;
        if (lo[r] <= 2 && hi[r] >= width - 2) {
            /* Bilah berjalan yang cukup panjang tetap menutupi layar setelah dirampingkan. */
            s_p[i].pivot = (float)width * 0.5f;
            if (lo[r] > -width / 6 || hi[r] < width + width / 6) s_p[i].kind = K_FULL;
        }
    }
}

void krr_ws_list(uint32_t addr, int width, int height)
{
    (void)height;
    ++s_now;
    s_n = s_at = 0;
    for (int guard = 0; guard < 0x10000; ++guard) {
        uint32_t head = psx_read_word(addr), n = head >> 24, at = 0;
        while (at < n) {
            uint32_t w[12], src = addr + 4 + at * 4;
            w[0] = psx_read_word(src);
            int op = (int)(w[0] >> 24), k = words_of(op);
            if (!k || at + (uint32_t)k > n) break;
            if (op >= 0x20 && op < 0x80) {
                for (int i = 1; i < k; ++i) w[i] = psx_read_word(src + (uint32_t)i * 4);
                add(w, op, src & 0x1FFFFF);
            }
            at += (uint32_t)k;
        }
        if (head & 0x800000) break;
        addr = 0x80000000u | (head & 0x1FFFFC);
    }
    int last = -1, bars = hud_start();
    if (bars >= 0) last = bars - 1;
    else for (int i = 0; i < s_n; ++i) if (s_p[i].kind == K_3D) last = i;
    for (int i = 0; i <= last; ++i) {
        int full = s_p[i].kind == K_2D && s_p[i].x0 <= 2 && s_p[i].x1 >= width - 2;
        s_p[i].kind = full ? K_FULL : K_3D;
        s_p[i].pivot = (float)width * 0.5f;
    }
    s_width = width;
    if (bars >= 0) hud(bars, width);
    else {
        if (last < 0) title(width);
        rows(last + 1, width);
        group(last + 1, width);
    }
    /* Logo BANDAI: satu gambar selayar penuh dengan latar hitam di dalamnya. */
    if (last < 0 && s_n && s_n <= 6 && krr_hd_shown(KRR_HD_LOGO)) {
        int all = 1;
        for (int i = 0; i < s_n; ++i) all &= s_p[i].kind == K_FULL;
        for (int i = 0; all && i < s_n; ++i) { s_p[i].kind = K_2D; s_p[i].pivot = (float)width * 0.5f; }
    }
    if (s_log < 0) s_log = getenv("KRR_WS_LOG") ? atoi(getenv("KRR_WS_LOG")) : 0;
    if (s_log > 2 || (s_log > 0 && !(s_now % 128))) {
        fprintf(stderr, "[ws] daftar %d primitif, 3D terakhir %d, lebar %d\n", s_n, last, width);
        for (int i = s_log > 1 ? 0 : last + 1; i < s_n; ++i)
            fprintf(stderr, "[ws]  %06x %02x %d,%d-%d,%d jenis %d kelompok %d tengah %.1f ulang %d rupa %08x warna %06x\n", s_p[i].src, s_p[i].op, s_p[i].x0, s_p[i].y0,
                    s_p[i].x1, s_p[i].y1, s_p[i].kind, i > last ? root(i) : -1, (double)s_p[i].pivot, s_p[i].period, s_p[i].look, s_p[i].tint);
    }
}

#define COPIES 6
static const Prim *s_roll;
static int s_copy;
static float s_roll_b;

void krr_ws_begin(uint32_t src, int offset_x)
{
    s_roll = NULL;
    krr_ws_a = 1.0f; krr_ws_b = 0.0f;
    if (src == 0xFFFFFFFFu) return;
    src &= 0x1FFFFF;
    for (int i = s_at; i < s_n; ++i) {
        if (s_p[i].src != src) continue;
        s_at = i + 1;
        if (s_p[i].kind == K_FULL) return;
        krr_ws_a = 0.75f;
        if (s_p[i].kind == K_ROLL) { s_roll = &s_p[i]; s_copy = -COPIES - 1; }
        krr_ws_b = (s_p[i].pivot + (float)offset_x) * 0.25f;
        s_roll_b = krr_ws_b;
        return;
    }
}
int krr_ws_again(void)
{
    if (!s_roll) return 0;
    const Prim *p = s_roll;
    const int side = s_width / 6 + 2;       /* yang terlihat di luar layar asli setelah dirampingkan */
    while (++s_copy <= COPIES) {
        int d = s_copy * p->period;
        if (!s_copy || p->x1 + d <= -side || p->x0 + d >= s_width + side) continue;
        if (p->x0 + d < p->hi - 1 && p->x1 + d > p->lo + 1) continue;          /* sudah ada di deretnya */
        krr_ws_b = s_roll_b + (float)d * 0.75f;
        return 1;
    }
    return 0;
}
void krr_ws_end(void) { krr_ws_a = 1.0f; krr_ws_b = 0.0f; s_roll = NULL; }
