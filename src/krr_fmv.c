/* Pemutar video.pak. Dekoder berjalan di thread sendiri (inti 1 atau 2 di Switch),
 * beberapa frame di depan permainan. Kalau berkasnya tidak ada atau sebuah frame belum
 * siap, video asli yang tampil. Lihat krr_fmv.h. */
#include "krr_fmv.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint32_t fmv_hash(const uint32_t *px, int w, int h)
{
    uint32_t a = 2166136261u, any = 0;
    /* Hanya gambarnya (320x180): bilah di atasnya berisi sisa VRAM yang berubah-ubah. */
    if (h >= 240) { px += (size_t)w * (h / 8); h -= h / 4; }
    for (int i = 0, n = w * h; i < n; ++i) {
        const uint32_t c = px[i] & 0xFFFFFFu;
        any |= c;
        a = (a ^ c) * 16777619u;
        a ^= a >> 15;
    }
    return any ? a | 1u : 0;            /* 0: hitam semua, tidak perlu pengganti */
}

#ifdef KRR_DEKO3D_SHIM
/* PC: KRR_FMV_DUMP=berkas menulis tiap frame baru: hash, w, h, piksel. */
static void fmv_dump(uint32_t hash, const uint32_t *px, int w, int h)
{
    static FILE *f;
    static uint32_t last;
    static int off;
    if (off || (!f && (!getenv("KRR_FMV_DUMP") || !(f = fopen(getenv("KRR_FMV_DUMP"), "wb"))))) { off = 1; return; }
    if (hash == last) return;
    last = hash;
    const uint32_t head[3] = { hash, (uint32_t)w, (uint32_t)h };
    fwrite(head, sizeof head, 1, f);
    fwrite(px, 4, (size_t)w * h, f);
    fflush(f);
}
#endif

#ifdef KRR_FMV
#include <libavcodec/avcodec.h>
#define SLOTS 8
#define BACK 14                         /* mundur lebih dari ini: isi slot sudah hilang, ulangi dari frame kunci */
enum { S_FREE, S_READY };
static struct { int state, index; uint32_t *px; } s_slot[SLOTS];
static KrrFmvHeader s_head;
static KrrFmvFrame *s_tab;
static FILE *s_file;
static pthread_t s_thread;
static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t s_cv = PTHREAD_COND_INITIALIZER;
static int s_state;                     /* 0 belum dibuka, 1 siap, -1 tidak ada */
static int s_want, s_quit, s_failed;
static int s_shown = -1;                /* slot yang sedang dipakai layar; tidak ditimpa */
static time_t s_asked;

static inline uint8_t clip8(int v) { return v < 0 ? 0 : v > 255 ? 255 : (uint8_t)v; }

/* YUV 4:2:0 rentang penuh, BT.601 (seperti JPEG). */
static void to_bgra(const AVFrame *f, uint32_t *out, int w, int h)
{
    for (int y = 0; y < h; ++y) {
        const uint8_t *Y = f->data[0] + y * f->linesize[0];
        const uint8_t *U = f->data[1] + (y >> 1) * f->linesize[1], *V = f->data[2] + (y >> 1) * f->linesize[2];
        uint8_t *o = (uint8_t *)(out + (size_t)y * w);
        for (int x = 0; x < w / 2; ++x) {
            const int u = U[x] - 128, v = V[x] - 128;
            const int r = (359 * v + 128) >> 8, g = (-88 * u - 183 * v + 128) >> 8, b = (454 * u + 128) >> 8;
            const int a = Y[x * 2], c = Y[x * 2 + 1];
            o[x * 8 + 0] = clip8(a + b); o[x * 8 + 1] = clip8(a + g); o[x * 8 + 2] = clip8(a + r); o[x * 8 + 3] = 255;
            o[x * 8 + 4] = clip8(c + b); o[x * 8 + 5] = clip8(c + g); o[x * 8 + 6] = clip8(c + r); o[x * 8 + 7] = 255;
        }
    }
}

/* Slot untuk frame berikutnya: kosong, atau isinya sudah lewat / jauh di depan. */
static int slot_for(int index)
{
    for (int i = 0; i < SLOTS; ++i) if (s_slot[i].state == S_FREE && i != s_shown) return i;
    if (index >= s_want + SLOTS - 2) return -1;
    for (int i = 0; i < SLOTS; ++i)
        if (i != s_shown && (s_slot[i].index < s_want || s_slot[i].index >= s_want + SLOTS)) return i;
    return -1;
}

static int store(const AVFrame *f)
{
    const int index = (int)f->pts, w = (int)s_head.width, h = (int)s_head.height;
    int k = -1;
    if (f->width != w || f->height != h || (f->format != AV_PIX_FMT_YUV420P && f->format != AV_PIX_FMT_YUVJ420P)) return -1;
    pthread_mutex_lock(&s_mx);
    const int want0 = s_want;
    while (!s_quit && index >= s_want && s_want >= want0 - 1 && (k = slot_for(index)) < 0) {
        struct timespec t;
        clock_gettime(CLOCK_REALTIME, &t);
        t.tv_sec += 1;
        pthread_cond_timedwait(&s_cv, &s_mx, &t);
        /* Tidak ada video lagi: siapkan awalnya untuk pemutaran berikutnya. */
        if (s_want && time(NULL) - s_asked > 2) s_want = 0;
    }
    if (k >= 0) { s_slot[k].state = S_FREE; s_slot[k].index = -1; }
    pthread_mutex_unlock(&s_mx);
    if (k < 0) return 0;                /* sudah lewat, atau diminta melompat */
    to_bgra(f, s_slot[k].px, w, h);
    pthread_mutex_lock(&s_mx);
    s_slot[k].index = index;
    s_slot[k].state = S_READY;
    pthread_mutex_unlock(&s_mx);
    return 0;
}

static void *fmv_thread(void *unused)
{
    (void)unused;
    AVCodecContext *c = NULL;
    AVPacket *pkt = av_packet_alloc();
    AVFrame *fr = av_frame_alloc();
    const AVCodec *codec = avcodec_find_decoder(AV_CODEC_ID_H264);
    int next = 0, biggest = 0, drained = 0;
    uint8_t *buf = NULL;
    for (uint32_t i = 0; i < s_head.frames; ++i) if ((int)s_tab[i].size > biggest) biggest = (int)s_tab[i].size;
    if (!codec || !pkt || !fr || !(buf = malloc((size_t)biggest + AV_INPUT_BUFFER_PADDING_SIZE)) ||
        !(c = avcodec_alloc_context3(codec))) goto fail;
    c->thread_count = 2;
    c->thread_type = FF_THREAD_FRAME;
    if (avcodec_open2(c, codec, NULL) < 0) goto fail;
    for (;;) {
        pthread_mutex_lock(&s_mx);
        while (!s_quit && next >= (int)s_head.frames && drained && s_want >= next - BACK) {
            struct timespec t;
            clock_gettime(CLOCK_REALTIME, &t);
            t.tv_sec += 1;
            pthread_cond_timedwait(&s_cv, &s_mx, &t);
            if (s_want && time(NULL) - s_asked > 2) s_want = 0;
        }
        const int want = s_want, quit = s_quit;
        pthread_mutex_unlock(&s_mx);
        if (quit) break;
        /* Mundur, atau melompat jauh ke depan: mulai lagi dari frame kunci. */
        if (want < next - BACK || want > next + 8) {
            int k = want;
            while (k > 0 && !(s_tab[k].flags & KRR_FMV_KEY)) --k;
            if (want < next || k > next) { next = k; drained = 0; avcodec_flush_buffers(c); }
        }
        if (next < (int)s_head.frames) {
            const KrrFmvFrame *e = &s_tab[next];
            if (fseek(s_file, (long)e->offset, SEEK_SET) || fread(buf, 1, e->size, s_file) != e->size) goto fail;
            memset(buf + e->size, 0, AV_INPUT_BUFFER_PADDING_SIZE);
            pkt->data = buf; pkt->size = (int)e->size; pkt->pts = pkt->dts = next;
            pkt->flags = e->flags & KRR_FMV_KEY ? AV_PKT_FLAG_KEY : 0;
            if (avcodec_send_packet(c, pkt) < 0) goto fail;
            ++next;
        } else if (!drained) {
            avcodec_send_packet(c, NULL);
            drained = 1;
        }
        while (avcodec_receive_frame(c, fr) == 0) {
            const int rc = store(fr);
            av_frame_unref(fr);
            if (rc < 0) goto fail;
        }
    }
    goto end;
fail:
    fprintf(stderr, "[fmv] dekoder berhenti, video asli yang dipakai\n");
    pthread_mutex_lock(&s_mx); s_failed = 1; pthread_mutex_unlock(&s_mx);
end:
    free(buf);
    av_frame_free(&fr);
    if (pkt) { pkt->data = NULL; pkt->size = 0; }
    av_packet_free(&pkt);
    avcodec_free_context(&c);
    return NULL;
}

static void fmv_open(void)
{
    const char *path = getenv("KRR_FMV_PAK") ? getenv("KRR_FMV_PAK") : "video.pak";
    s_state = -1;
    if (!(s_file = fopen(path, "rb"))) { fprintf(stderr, "[fmv] %s tidak ada, video asli yang dipakai\n", path); return; }
    if (fread(&s_head, sizeof s_head, 1, s_file) != 1 || memcmp(s_head.magic, KRR_FMV_MAGIC, 8) ||
        !s_head.frames || s_head.frames > 100000 || !s_head.width || s_head.width > 1920 || s_head.width % 2 ||
        !s_head.height || s_head.height > 1024) goto bad;
    if (!(s_tab = malloc(s_head.frames * sizeof *s_tab)) ||
        fread(s_tab, sizeof *s_tab, s_head.frames, s_file) != s_head.frames) goto bad;
    for (uint32_t i = 0; i < s_head.frames; ++i) if (s_tab[i].size > (8u << 20)) goto bad;
    for (int i = 0; i < SLOTS; ++i) {
        s_slot[i].index = -1;
        if (!(s_slot[i].px = malloc((size_t)s_head.width * s_head.height * 4))) goto bad;
    }
    s_asked = time(NULL);
    if (pthread_create(&s_thread, NULL, fmv_thread, NULL)) goto bad;
    fprintf(stderr, "[fmv] %s: %u frame %ux%u\n", path, s_head.frames, s_head.width, s_head.height);
    s_state = 1;
    return;
bad:
    fprintf(stderr, "[fmv] %s rusak atau memori kurang, video asli yang dipakai\n", path);
    for (int i = 0; i < SLOTS; ++i) { free(s_slot[i].px); s_slot[i].px = NULL; }
    free(s_tab); s_tab = NULL;
    fclose(s_file); s_file = NULL;
}

static int find(uint32_t hash, int last)
{
    const int n = (int)s_head.frames;
    if (last < 0) last = 0;
    for (int k = 0; k < n; ++k) { const int i = (last + k) % n; if (s_tab[i].hash == hash) return i; }
    return -1;
}

const uint32_t *krr_fmv_frame(const uint32_t *px, int w, int h, int *ow, int *oh, uint32_t *serial)
{
    static uint32_t hash0;
    static int cur = -1;
    static unsigned n_hd, n_old, n_late;
    const uint32_t hash = fmv_hash(px, w, h);
#ifdef KRR_DEKO3D_SHIM
    if (hash) fmv_dump(hash, px, w, h);
#endif
    if (!s_state) fmv_open();
    if (s_state < 0 || !hash) return NULL;
    const int fresh = hash != hash0;
    if (fresh) { cur = find(hash, cur); hash0 = hash; }
    if (cur < 0) { n_old += fresh; return NULL; }
    const uint32_t *out = NULL;
    int late = 0;
    pthread_mutex_lock(&s_mx);
    s_want = cur; s_asked = time(NULL);
    if (!s_failed) {
        int k = -1;
        for (int i = 0; i < SLOTS; ++i) if (s_slot[i].state == S_READY && s_slot[i].index == cur) k = i;
        /* Belum siap: tahan frame HD sebelumnya sebentar, jangan berkedip ke versi asli. */
        if (k < 0) { late = 1; if (s_shown >= 0 && s_slot[s_shown].index <= cur && s_slot[s_shown].index >= cur - 6) k = s_shown; }
        if (k >= 0) { s_shown = k; out = s_slot[k].px; *serial = (uint32_t)s_slot[k].index + 1; }
    }
    pthread_cond_signal(&s_cv);
    pthread_mutex_unlock(&s_mx);
    if (fresh) { n_hd += out != NULL; n_late += late; }
    if (fresh && (cur % 300 == 299 || cur == (int)s_head.frames - 1))
        fprintf(stderr, "[fmv] frame %d: %u HD, %u terlambat, %u tidak dikenal\n", cur + 1, n_hd, n_late, n_old);
    *ow = (int)s_head.width; *oh = (int)s_head.height;
    return out;
}

void krr_fmv_close(void)
{
    if (s_state != 1) return;
    pthread_mutex_lock(&s_mx); s_quit = 1; pthread_cond_signal(&s_cv); pthread_mutex_unlock(&s_mx);
    pthread_join(s_thread, NULL);
    s_state = -1;
}
#else
const uint32_t *krr_fmv_frame(const uint32_t *px, int w, int h, int *ow, int *oh, uint32_t *serial)
{
    (void)ow; (void)oh; (void)serial;
#ifdef KRR_DEKO3D_SHIM
    const uint32_t hash = fmv_hash(px, w, h);
    if (hash) fmv_dump(hash, px, w, h);
#else
    (void)px; (void)w; (void)h; (void)fmv_hash;
#endif
    return NULL;
}
void krr_fmv_close(void) {}
#endif
