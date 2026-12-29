#include "krr_hd.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __ARM_FEATURE_CRC32
#include <arm_acle.h>
#endif
#include "gpu_render.h"

int gr_hd_hook_active;                 /* gpu_render.c: kirim catatan VRAM ke renderer */

/* ---- textures.pak ------------------------------------------------------------ */
static KrrHdHeader s_head;
static KrrHdImage *s_images;
static KrrHdEntry *s_entries;
static char s_path[512];
static int s_open, s_on = 1, s_lang, s_configured;
static unsigned s_misc;
static uint8_t *s_wanted;

/* Kunci -> gambar untuk pilihan set sekarang, dan hash unggahan yang dikenal. */
#define MAP_SIZE 4096u
static struct { uint32_t tex, pal; int image; } s_map[MAP_SIZE];
static uint32_t s_known[MAP_SIZE];
static uint32_t s_epoch = 1;

static uint32_t mix(uint32_t a, uint32_t b) { a ^= b * 0x9E3779B1u; a ^= a >> 15; return a * 0x85EBCA77u >> 7; }

static void map_put(uint32_t tex, uint32_t pal, int image)
{
    uint32_t i = mix(tex, pal) & (MAP_SIZE - 1);
    while (s_map[i].image >= 0 && (s_map[i].tex != tex || s_map[i].pal != pal)) i = (i + 1) & (MAP_SIZE - 1);
    s_map[i].tex = tex; s_map[i].pal = pal; s_map[i].image = image;
}
static int map_get(uint32_t tex, uint32_t pal)
{
    uint32_t i = mix(tex, pal) & (MAP_SIZE - 1);
    while (s_map[i].image >= 0) {
        if (s_map[i].tex == tex && s_map[i].pal == pal) return s_map[i].image;
        i = (i + 1) & (MAP_SIZE - 1);
    }
    return -1;
}
static int known(uint32_t tex)
{
    uint32_t i = mix(tex, 1) & (MAP_SIZE - 1);
    while (s_known[i]) { if (s_known[i] == tex) return 1; i = (i + 1) & (MAP_SIZE - 1); }
    return 0;
}

int krr_hd_open(const char *path)
{
    if (s_open) return 1;
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "[hd] %s tidak ada: tekstur asli dipakai\n", path); return 0; }
    int ok = fread(&s_head, sizeof s_head, 1, f) == 1 && !memcmp(s_head.magic, KRR_HD_MAGIC, 8) &&
             s_head.sets == KRR_SETS && s_head.images && s_head.images < 4096 && s_head.entries < 8192;
    if (ok) {
        s_images = malloc(s_head.images * sizeof *s_images);
        s_entries = malloc(s_head.entries * sizeof *s_entries);
        s_wanted = calloc(s_head.images, 1);
        ok = s_images && s_entries && s_wanted &&
             fread(s_images, sizeof *s_images, s_head.images, f) == s_head.images &&
             fread(s_entries, sizeof *s_entries, s_head.entries, f) == s_head.entries &&
             !fseeko(f, 0, SEEK_END) && (uint64_t)ftello(f) == s_head.file_size;
        for (uint32_t i = 0; ok && i < s_head.entries; ++i)
            ok = s_entries[i].image < s_head.images && s_entries[i].set < KRR_SETS;
    }
    fclose(f);
    if (!ok) {
        fprintf(stderr, "[hd] %s rusak atau beda versi: tekstur asli dipakai\n", path);
        krr_hd_close();
        return 0;
    }
    snprintf(s_path, sizeof s_path, "%s", path);
    memset(s_known, 0, sizeof s_known);
    for (uint32_t e = 0; e < s_head.entries; ++e) {
        uint32_t t = s_entries[e].texture, i = mix(t, 1) & (MAP_SIZE - 1);
        while (s_known[i] && s_known[i] != t) i = (i + 1) & (MAP_SIZE - 1);
        s_known[i] = t;
    }
    s_open = 1;
    s_configured = 0;
    fprintf(stderr, "[hd] %s: %u gambar, %u kunci\n", path, s_head.images, s_head.entries);
    krr_hd_configure(s_on, s_lang, s_misc);
    return 1;
}

void krr_hd_close(void)
{
    free(s_images); free(s_entries); free(s_wanted);
    s_images = NULL; s_entries = NULL; s_wanted = NULL;
    s_open = 0; gr_hd_hook_active = 0;
}

int krr_hd_available(void) { return s_open; }
int krr_hd_active(void) { return s_open && s_on; }
int krr_hd_images(void) { return s_open ? (int)s_head.images : 0; }
const KrrHdImage *krr_hd_image(int i) { return &s_images[i]; }
int krr_hd_wanted(int i) { return s_wanted[i]; }

void krr_hd_configure(int on, int lang, unsigned misc)
{
    if (s_configured && on == s_on && lang == s_lang && misc == s_misc) return;
    s_on = on; s_lang = lang; s_misc = misc;
    if (!s_open) return;
    s_configured = 1;
    static const int button[] = { KRR_SET_BUTTON_EN, KRR_SET_BUTTON_ID, KRR_SET_BUTTON_JP };
    /* Paketnya tidak punya versi Indonesia untuk dua opsi ini. */
    static const int type[] = { KRR_SET_TYPE_EN, KRR_SET_TYPE_EN, KRR_SET_TYPE_JP };
    static const int swap[] = { KRR_SET_SWAP_EN, KRR_SET_SWAP_EN, KRR_SET_SWAP_JP };
    int order[16], n = 0;
    order[n++] = KRR_SET_BASE;
    order[n++] = KRR_SET_EN + lang;
    if (lang == KRR_LANG_JP) order[n++] = KRR_SET_TYPE_DEFAULT_JP;
    if (misc >> KRR_MISC_CAPELESS & 1) order[n++] = KRR_SET_CAPELESS;
    if (misc >> KRR_MISC_PORTRAIT & 1) order[n++] = KRR_SET_PORTRAIT;
    if (misc >> KRR_MISC_PARTICLE & 1) order[n++] = KRR_SET_PARTICLE;
    if (misc >> KRR_MISC_BUTTON & 1) order[n++] = button[lang];
    if (misc >> KRR_MISC_CARD_TYPE & 1) order[n++] = type[lang];
    if (misc >> KRR_MISC_SWAP & 1) { order[n++] = KRR_SET_SWAP; order[n++] = swap[lang]; }
    if (misc >> KRR_MISC_HIDE_CARDS & 1) order[n++] = KRR_SET_HIDE_CARDS;
    for (uint32_t i = 0; i < MAP_SIZE; ++i) s_map[i].image = -1;
    for (int k = 0; k < n; ++k)
        for (uint32_t e = 0; e < s_head.entries; ++e)
            if ((int)s_entries[e].set == order[k])
                map_put(s_entries[e].texture, s_entries[e].palette, (int)s_entries[e].image);
    memset(s_wanted, 0, s_head.images);
    for (uint32_t i = 0; i < MAP_SIZE; ++i) if (s_map[i].image >= 0) s_wanted[s_map[i].image] = 1;
    ++s_epoch;
    gr_hd_hook_active = 1;         /* pelacak tetap jalan walau dimatikan, supaya bisa dinyalakan lagi */
}

/* ---- CRC-32 (0xEDB88320), kata 16 bit little-endian --------------------------- */
#ifndef __ARM_FEATURE_CRC32
static uint32_t s_crc[8][256];
static void crc_init(void)
{
    if (s_crc[0][1]) return;
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
        s_crc[0][i] = c;
    }
    for (int t = 1; t < 8; ++t)
        for (int i = 0; i < 256; ++i) s_crc[t][i] = s_crc[t - 1][i] >> 8 ^ s_crc[0][s_crc[t - 1][i] & 255];
}
#endif
static uint32_t crc_words(uint32_t c, const uint16_t *w, size_t n)
{
#ifdef __ARM_FEATURE_CRC32
    for (; n >= 4; n -= 4, w += 4) { uint64_t v; memcpy(&v, w, 8); c = __crc32d(c, v); }
    for (; n; --n) c = __crc32h(c, *w++);
#else
    crc_init();
    for (; n >= 4; n -= 4, w += 4) {
        uint32_t a, b;
        memcpy(&a, w, 4); memcpy(&b, w + 2, 4);
        a ^= c;
        c = s_crc[7][a & 255] ^ s_crc[6][a >> 8 & 255] ^ s_crc[5][a >> 16 & 255] ^ s_crc[4][a >> 24] ^
            s_crc[3][b & 255] ^ s_crc[2][b >> 8 & 255] ^ s_crc[1][b >> 16 & 255] ^ s_crc[0][b >> 24];
    }
    for (; n; --n, ++w) { c = s_crc[0][(c ^ *w) & 255] ^ c >> 8; c = s_crc[0][(c ^ *w >> 8) & 255] ^ c >> 8; }
#endif
    return c;
}

/* ---- yang sedang ada di VRAM --------------------------------------------------- */
#define RES_MAX 256
#define HOLES 24
typedef struct { short x0, y0, x1, y1; } Box;            /* inklusif */
/* b = bagian yang masih ada; ox,oy = sudut kiri atas gambar utuhnya (bisa di luar
 * b setelah game memindahkan potongannya dengan salinan VRAM), w,h = ukuran utuh. */
typedef struct { Box b; uint32_t hash; short ox, oy, w, h; int holes; Box hole[HOLES]; } Res;
static Res s_res[RES_MAX];
static int s_nres;
static uint32_t s_tiles[16];                             /* petak 32x32 yang berisi tekstur */

static int hits(const Box *a, const Box *b) { return a->x0 <= b->x1 && b->x0 <= a->x1 && a->y0 <= b->y1 && b->y0 <= a->y1; }
static int inside(const Box *in, const Box *out)
{ return in->x0 >= out->x0 && in->x1 <= out->x1 && in->y0 >= out->y0 && in->y1 <= out->y1; }

static uint32_t tile_row(int x0, int x1) { return (0xFFFFFFFFu >> (31 - (x1 >> 5))) & (0xFFFFFFFFu << (x0 >> 5)); }
static void tiles_rebuild(void)
{
    memset(s_tiles, 0, sizeof s_tiles);
    for (int i = 0; i < s_nres; ++i)
        for (int t = s_res[i].b.y0 >> 5; t <= s_res[i].b.y1 >> 5; ++t) s_tiles[t] |= tile_row(s_res[i].b.x0, s_res[i].b.x1);
}

static void damage(const Box *d)
{
    uint32_t row = tile_row(d->x0, d->x1);
    int any = 0, gone = 0;
    for (int t = d->y0 >> 5; t <= d->y1 >> 5; ++t) any |= (s_tiles[t] & row) != 0;
    if (!any) return;
    for (int i = 0; i < s_nres; ++i) {
        Res *r = &s_res[i];
        if (!hits(&r->b, d)) continue;
        int seen = inside(&r->b, d);
        if (seen) { r->hash = 0; gone = 1; ++s_epoch; continue; }
        for (int k = 0; k < r->holes && !seen; ++k) seen = inside(d, &r->hole[k]);
        if (seen) continue;
        ++s_epoch;
        if (r->holes < HOLES) { r->hole[r->holes++] = *d; continue; }
        Box *h = &r->hole[HOLES - 1];                    /* penuh: lubang terakhir melebar */
        if (d->x0 < h->x0) h->x0 = d->x0;
        if (d->y0 < h->y0) h->y0 = d->y0;
        if (d->x1 > h->x1) h->x1 = d->x1;
        if (d->y1 > h->y1) h->y1 = d->y1;
    }
    if (gone) {
        int n = 0;
        for (int i = 0; i < s_nres; ++i) if (s_res[i].hash) { if (n != i) s_res[n] = s_res[i]; ++n; }
        s_nres = n;
        tiles_rebuild();
    }
}

static Res *res_add(const Box *b, uint32_t hash)
{
    if (s_nres == RES_MAX) { memmove(s_res, s_res + 1, sizeof s_res - sizeof s_res[0]); --s_nres; }
    Res *r = &s_res[s_nres++];
    r->b = *b; r->hash = hash; r->holes = 0;
    r->ox = b->x0; r->oy = b->y0;
    r->w = (short)(b->x1 - b->x0 + 1); r->h = (short)(b->y1 - b->y0 + 1);
    tiles_rebuild();
    ++s_epoch;
    return r;
}

static uint32_t rect_crc(const uint16_t *vram, const Box *b)
{
    uint32_t c = 0xFFFFFFFFu;
    for (int y = b->y0; y <= b->y1; ++y) c = crc_words(c, vram + (size_t)y * 1024 + b->x0, (size_t)(b->x1 - b->x0 + 1));
    return ~c;
}

/* Tempat tekstur yang pernah cocok beserta CRC isinya, supaya setelah savestate
 * teksturnya dikenali lagi. KRR_HD_LEARN=berkas menyimpannya antar run (hanya
 * untuk uji di PC; tanpa itu tidak ada biaya). */
#define LEARN_MAX 2048
typedef struct { Res r; uint32_t crc; } Learn;
static Learn *s_learn;
static int s_nlearn = -1;
static const char *s_learn_file;
static void learn_load(void)
{
    if (s_nlearn >= 0) return;
    s_nlearn = 0;
    if (!(s_learn_file = getenv("KRR_HD_LEARN")) || !(s_learn = calloc(LEARN_MAX, sizeof *s_learn))) { s_learn_file = NULL; return; }
    FILE *f = fopen(s_learn_file, "r");
    Learn l = { 0 };
    while (f && s_nlearn < LEARN_MAX && fscanf(f, "%hd %hd %hd %hd %hd %hd %hd %hd %x %x", &l.r.b.x0, &l.r.b.y0, &l.r.b.x1, &l.r.b.y1,
                                               &l.r.ox, &l.r.oy, &l.r.w, &l.r.h, &l.r.hash, &l.crc) == 10) s_learn[s_nlearn++] = l;
    if (f) fclose(f);
}
static void learn(const Res *r, uint32_t crc)
{
    learn_load();
    if (!s_learn_file || r->holes || s_nlearn == LEARN_MAX) return;
    for (int i = 0; i < s_nlearn; ++i)
        if (s_learn[i].crc == crc && !memcmp(&s_learn[i].r.b, &r->b, sizeof r->b)) return;
    s_learn[s_nlearn++] = (Learn){ *r, crc };
    FILE *f = fopen(s_learn_file, "a");
    if (!f) return;
    fprintf(f, "%d %d %d %d %d %d %d %d %x %x\n", r->b.x0, r->b.y0, r->b.x1, r->b.y1, r->ox, r->oy, r->w, r->h, r->hash, crc);
    fclose(f);
}

void krr_hd_restage(const uint16_t *vram)
{
    learn_load();
    s_nres = 0;
    tiles_rebuild();
    ++s_epoch;
    if (!s_open || !vram) return;
    for (int i = 0; i < s_nlearn; ++i)
        if (s_nres < RES_MAX && rect_crc(vram, &s_learn[i].r.b) == s_learn[i].crc) {
            Res *r = res_add(&s_learn[i].r.b, s_learn[i].r.hash);
            r->ox = s_learn[i].r.ox; r->oy = s_learn[i].r.oy; r->w = s_learn[i].r.w; r->h = s_learn[i].r.h;
        }
}

int krr_hd_shown(uint32_t t)
{
    for (int i = 0; i < s_nres; ++i) if (s_res[i].hash == t) return 1;
    return 0;
}

static Box cut(const Box *a, const Box *b)
{
    return (Box){ a->x0 > b->x0 ? a->x0 : b->x0, a->y0 > b->y0 ? a->y0 : b->y0,
                  a->x1 < b->x1 ? a->x1 : b->x1, a->y1 < b->y1 ? a->y1 : b->y1 };
}
static void shift(Box *b, int dx, int dy)
{ b->x0 = (short)(b->x0 + dx); b->x1 = (short)(b->x1 + dx); b->y0 = (short)(b->y0 + dy); b->y1 = (short)(b->y1 + dy); }

/* Salinan VRAM ke VRAM: potongan tekstur ikut pindah. Dipanggil sebelum isinya
 * disalin. Game memakainya untuk membagi gambar 320x480 ke beberapa halaman. */
static void copied(const uint16_t *vram, int sx, int sy, const Box *d)
{
    static Res piece[64];
    int n = 0, dx = d->x0 - sx, dy = d->y0 - sy;
    Box from = *d;
    shift(&from, -dx, -dy);
    if (sx >= 0 && sy >= 0 && from.x1 < 1024 && from.y1 < 512)
        for (int i = 0; i < s_nres && n < 64; ++i) {
            const Res *r = &s_res[i];
            if (!hits(&r->b, &from)) continue;
            Res *p = &piece[n++];
            p->b = cut(&r->b, &from); p->hash = r->hash; p->w = r->w; p->h = r->h; p->holes = 0;
            for (int k = 0; k < r->holes; ++k) {
                if (!hits(&r->hole[k], &p->b)) continue;
                Box h = cut(&r->hole[k], &p->b);
                if (inside(&p->b, &h)) { p->holes = -1; break; }
                p->hole[p->holes++] = h;
            }
            if (p->holes < 0) { --n; continue; }
            learn_load();
            uint32_t crc = s_learn_file && vram ? rect_crc(vram, &p->b) : 0;
            shift(&p->b, dx, dy);
            for (int k = 0; k < p->holes; ++k) shift(&p->hole[k], dx, dy);
            p->ox = (short)(r->ox + dx); p->oy = (short)(r->oy + dy);
            learn(p, crc);
        }
    damage(d);
    for (int i = 0; i < n; ++i) *res_add(&piece[i].b, piece[i].hash) = piece[i];
}

void krr_hd_note(const uint16_t *vram, int op, int x, int y, int w, int h, int sx, int sy)
{
    if (!s_open || w < 1 || h < 1 || op == GR_HD_NOTE_END_COPY) return;
    x &= 1023; y &= 511;
    if (w >= 1024 && h >= 512) { s_nres = 0; tiles_rebuild(); ++s_epoch; return; }
    if (x + w > 1024 || y + h > 512) {                  /* melipat: jarang, dan tidak pernah tekstur utuh */
        int w1 = x + w > 1024 ? 1024 - x : w, h1 = y + h > 512 ? 512 - y : h;
        krr_hd_note(vram, GR_HD_NOTE_INVALIDATE, x, y, w1, h1, 0, 0);
        if (w > w1) krr_hd_note(vram, GR_HD_NOTE_INVALIDATE, 0, y, w - w1, h1, 0, 0);
        if (h > h1) krr_hd_note(vram, GR_HD_NOTE_INVALIDATE, x, 0, w1, h - h1, 0, 0);
        if (w > w1 && h > h1) krr_hd_note(vram, GR_HD_NOTE_INVALIDATE, 0, 0, w - w1, h - h1, 0, 0);
        return;
    }
    Box b = { (short)x, (short)y, (short)(x + w - 1), (short)(y + h - 1) };
    if (op == GR_HD_NOTE_TRACK_UPLOAD && vram) {
        uint32_t c = rect_crc(vram, &b);
        for (int i = 0; i < s_nres; ++i)                 /* isi yang sama di tempat yang sama */
            if (s_res[i].hash == c && !s_res[i].holes && s_res[i].ox == b.x0 && s_res[i].oy == b.y0 && !memcmp(&s_res[i].b, &b, sizeof b)) return;
        damage(&b);
        if (known(c)) learn(res_add(&b, c), c);
        return;
    }
    if (op == GR_HD_NOTE_BEGIN_COPY) { copied(vram, sx, sy, &b); return; }
    damage(&b);
}

/* ---- pencocokan per poligon ----------------------------------------------------- */
typedef struct { uint32_t k0, k1, k2, epoch; uint64_t clut; KrrHdMatch m; } Cached;
static Cached s_cache[2048];

static uint64_t clut_sum(const uint16_t *vram, int depth, int cx, int cy)
{
    if (depth >= 2) return 0;
    int n = depth ? 256 : 16;
    if (cx + n > 1024) return 0;
    const uint16_t *p = vram + (size_t)(cy & 511) * 1024 + cx;
    uint64_t h = 0x9E3779B97F4A7C15ull;
    for (int i = 0; i < n; i += 4) { uint64_t v; memcpy(&v, p + i, 8); h = (h ^ v) * 0xFF51AFD7ED558CCDull; h ^= h >> 32; }
    return h;
}

int krr_hd_match(const uint16_t *vram, uint16_t tpage, uint16_t cx, uint16_t cy, const int lim[4],
                 const int tw[4], KrrHdMatch *out)
{
    if (!s_open || !s_on || !s_nres || !vram) return 0;
    int depth = tpage >> 7 & 3;
    if (depth == 3 || lim[0] < 0 || lim[1] < 0 || lim[2] > 255 || lim[3] > 255 || lim[0] > lim[2] || lim[1] > lim[3])
        return 0;
    uint32_t k0 = (tpage & 0x19Fu) | (uint32_t)(cx & 1023) << 9 | (uint32_t)(cy & 511) << 19;
    uint32_t k1 = (uint32_t)lim[0] | (uint32_t)lim[1] << 8 | (uint32_t)lim[2] << 16 | (uint32_t)lim[3] << 24;
    uint32_t k2 = (uint32_t)(tw[0] | tw[1] << 5 | tw[2] << 10 | tw[3] << 15);
    uint64_t clut = clut_sum(vram, depth, cx & 1023, cy);
    Cached *c = &s_cache[(mix(k0, k1) ^ k2) & 2047];
    if (c->epoch == s_epoch && c->k0 == k0 && c->k1 == k1 && c->k2 == k2 && c->clut == clut) {
        *out = c->m;
        return c->m.image >= 0;
    }
    c->k0 = k0; c->k1 = k1; c->k2 = k2; c->epoch = s_epoch; c->clut = clut;
    c->m.image = -1;
    int lo[2], hi[2];
    for (int a = 0; a < 2; ++a) {
        lo[a] = lim[a]; hi[a] = lim[a + 2];
        if (!tw[a]) continue;
        int first = 255, last = 0;
        for (int p = lim[a]; p <= lim[a + 2]; ++p) {
            int q = (p & ~(tw[a] * 8)) | (tw[a + 2] & tw[a]) * 8;
            if (q < first) first = q;
            if (q > last) last = q;
        }
        lo[a] = first; hi[a] = last;
    }
    int per = 4 >> depth, px = (tpage & 15) * 64, py = (tpage >> 4 & 1) * 256;
    Box q = { (short)(px + lo[0] / per), (short)(py + lo[1]), (short)(px + hi[0] / per), (short)(py + hi[1]) };
    if (q.x1 > 1023) return 0;
    static int log = -1;                    /* KRR_HD_LOG=1: poligon yang tidak punya tekstur HD */
    if (log < 0) log = getenv("KRR_HD_LOG") != NULL;
    uint32_t pal = 0;
    if (depth < 2) {
        int n = depth ? 256 : 16;
        if ((cx & 1023) + n > 1024) return 0;
        pal = ~crc_words(0xFFFFFFFFu, vram + (size_t)(cy & 511) * 1024 + (cx & 1023), (size_t)n);
    }
    int best = 0;       /* yang memuat seluruh poligon menang; lalu yang paling banyak menutupi */
    for (int i = s_nres - 1; i >= 0; --i) {
        const Res *r = &s_res[i];
        if (!hits(&q, &r->b)) continue;
        int in = inside(&q, &r->b), cover = 1 << 30;
        if (!in) {
            int x0 = q.x0 > r->b.x0 ? q.x0 : r->b.x0, x1 = q.x1 < r->b.x1 ? q.x1 : r->b.x1;
            int y0 = q.y0 > r->b.y0 ? q.y0 : r->b.y0, y1 = q.y1 < r->b.y1 ? q.y1 : r->b.y1;
            cover = (x1 - x0 + 1) * (y1 - y0 + 1);
            if (cover <= best) continue;
        }
        int hole = 0;
        for (int k = 0; k < r->holes && !hole; ++k) hole = hits(&q, &r->hole[k]);
        if (hole) continue;
        int im = map_get(r->hash, pal);
        if (im < 0) continue;
        c->m = (KrrHdMatch){ im, (r->ox - px) * per, r->oy - py, r->w * per, r->h };
        best = cover;
        if (in) break;
    }
    if (log && c->m.image < 0) {
        fprintf(stderr, "[hdlog] tp%03x lim %d,%d-%d,%d vram %d,%d-%d,%d pal %08x:", tpage & 0x19F, lim[0], lim[1], lim[2], lim[3],
                q.x0, q.y0, q.x1, q.y1, pal);
        for (int i = 0; i < s_nres; ++i)
            if (hits(&q, &s_res[i].b)) fprintf(stderr, " %08x@%d,%d-%d,%d/%d", s_res[i].hash, s_res[i].b.x0, s_res[i].b.y0, s_res[i].b.x1, s_res[i].b.y1, s_res[i].holes);
        for (int i = 0; i < s_nres; ++i)
            for (int k = 0; hits(&q, &s_res[i].b) && k < s_res[i].holes; ++k)
                fprintf(stderr, " lubang %d,%d-%d,%d", s_res[i].hole[k].x0, s_res[i].hole[k].y0, s_res[i].hole[k].x1, s_res[i].hole[k].y1);
        fputc('\n', stderr);
    }
    *out = c->m;
    return c->m.image >= 0;
}

/* ---- pemuat ---------------------------------------------------------------------- */
KrrHdSlot krr_hd_slot[KRR_HD_SLOTS];
static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_wake = PTHREAD_COND_INITIALIZER;
static int s_thread, s_queue[KRR_HD_SLOTS], s_nqueue;
static long long s_done, s_total;

static void *loader(void *arg)
{
    (void)arg;
    FILE *f = NULL;
    enum { PIECE = 256 << 10 };
    uint8_t *buf = malloc(PIECE);
    for (;;) {
        pthread_mutex_lock(&s_lock);
        while (!s_nqueue) pthread_cond_wait(&s_wake, &s_lock);
        int n = s_queue[0];
        --s_nqueue;
        memmove(s_queue, s_queue + 1, (size_t)s_nqueue * sizeof s_queue[0]);
        pthread_mutex_unlock(&s_lock);
        KrrHdSlot *s = &krr_hd_slot[n];
        const KrrHdImage *im = &s_images[s->image];
        if (!f && (f = fopen(s_path, "rb"))) setvbuf(f, NULL, _IONBF, 0);
        int ok = f && buf && !fseeko(f, (off_t)im->offset, SEEK_SET);
        for (uint32_t at = 0; ok && at < im->size; ) {
            uint32_t k = im->size - at < PIECE ? im->size - at : PIECE;
            ok = fread(buf, 1, k, f) == k;
            if (ok) memcpy(s->dst + at, buf, k);
            at += k;
        }
        if (!ok) { fprintf(stderr, "[hd] gambar %d gagal dibaca\n", s->image); if (f) fclose(f); f = NULL; }
        __atomic_store_n(&s->state, ok ? KRR_LOAD_DONE : KRR_LOAD_FAILED, __ATOMIC_RELEASE);
    }
    return NULL;
}

void krr_hd_load_start(int slot)
{
    pthread_mutex_lock(&s_lock);
    krr_hd_slot[slot].state = KRR_LOAD_QUEUED;
    s_queue[s_nqueue++] = slot;
    if (!s_thread) {
        pthread_t t;
        s_thread = 1;
        if (pthread_create(&t, NULL, loader, NULL)) {
            s_thread = 0; s_nqueue = 0;
            krr_hd_slot[slot].state = KRR_LOAD_FAILED;
        } else pthread_detach(t);
    }
    pthread_cond_signal(&s_wake);
    pthread_mutex_unlock(&s_lock);
}
int krr_hd_load_state(int slot) { return __atomic_load_n(&krr_hd_slot[slot].state, __ATOMIC_ACQUIRE); }

void krr_hd_progress(long long *done, long long *total) { *done = s_done; *total = s_total; }
void krr_hd_progress_set(long long done, long long total) { s_done = done; s_total = total; }
