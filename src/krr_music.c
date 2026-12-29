/* Musik menu utama: assets/menu/music.mp3 (ditanam di program), diputar berulang. Didekode
 * sedikit demi sedikit di callback audio, yang selama menu terbuka tidak dipakai permainan. */
#include "krr_menu.h"
#ifdef KRR_FMV
#include <libavcodec/avcodec.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

#define GAIN 1.0f
#define FADE 0.6f                       /* detik */
#define KEEP 4096
__asm__(".pushsection .rodata.music,\"a\",%progbits\n.balign 16\n.global krr_music_mp3\n.global krr_music_mp3_end\n"
        "krr_music_mp3:\n.incbin \"music.mp3\"\nkrr_music_mp3_end:\n.popsection\n");
extern const uint8_t krr_music_mp3[], krr_music_mp3_end[];

static pthread_mutex_t s_mx = PTHREAD_MUTEX_INITIALIZER;
static int s_wanted, s_dead;
static AVCodecContext *s_c;
static AVCodecParserContext *s_parser;
static AVPacket *s_pkt;
static AVFrame *s_fr;
static const uint8_t *s_at;
static float s_pcm[KEEP][2], s_vol;
static int s_n, s_loops;                /* sampel siap di s_pcm */
static double s_pos;

static void stop(void)
{
    if (s_parser) av_parser_close(s_parser);
    s_parser = NULL;
    avcodec_free_context(&s_c); av_packet_free(&s_pkt); av_frame_free(&s_fr);
    s_n = 0; s_pos = 0; s_vol = 0; s_loops = 0;
}

static int start(void)
{
    const AVCodec *codec = avcodec_find_decoder(AV_CODEC_ID_MP3);
    s_at = krr_music_mp3;
    if (codec && (s_c = avcodec_alloc_context3(codec)) && (s_parser = av_parser_init(AV_CODEC_ID_MP3)) &&
        (s_pkt = av_packet_alloc()) && (s_fr = av_frame_alloc())) {
        s_c->thread_count = 1;
        if (avcodec_open2(s_c, codec, NULL) == 0) return 1;
    }
    fprintf(stderr, "[musik] dekoder mp3 tidak bisa dibuka\n");
    stop();
    s_dead = 1;
    return 0;
}

static int more(void)
{
    for (int guard = 0; guard < 64; ++guard) {
        if (avcodec_receive_frame(s_c, s_fr) == 0) {
            int n = s_fr->nb_samples;
            const int ch = s_fr->ch_layout.nb_channels;
            if (s_fr->format != AV_SAMPLE_FMT_FLTP) return 0;
            if (n > KEEP - s_n) n = KEEP - s_n;
            for (int i = 0; i < n; ++i) {
                s_pcm[s_n + i][0] = ((const float *)s_fr->data[0])[i];
                s_pcm[s_n + i][1] = ((const float *)s_fr->data[ch > 1])[i];
            }
            s_n += n;
            return 1;
        }
        if (s_at >= krr_music_mp3_end) { s_at = krr_music_mp3; ++s_loops; fprintf(stderr, "[musik] ulang ke-%d\n", s_loops); }
        uint8_t *d; int size;
        const int left = (int)(krr_music_mp3_end - s_at);
        const int used = av_parser_parse2(s_parser, s_c, &d, &size, s_at, left > 4096 ? 4096 : left,
                                          AV_NOPTS_VALUE, AV_NOPTS_VALUE, 0);
        if (used < 0) return 0;
        s_at += used;
        if (size > 0) { s_pkt->data = d; s_pkt->size = size; avcodec_send_packet(s_c, s_pkt); }
    }
    return 0;
}

void krr_menu_music_want(int on) { __atomic_store_n(&s_wanted, on, __ATOMIC_RELAXED); }

int krr_menu_music(int16_t *out, int frames, int rate)
{
    const int want = __atomic_load_n(&s_wanted, __ATOMIC_RELAXED);
    if (s_dead || rate <= 0 || (!want && !s_c)) return 0;
    pthread_mutex_lock(&s_mx);
    if (!s_c && !start()) { pthread_mutex_unlock(&s_mx); return 0; }
    const float step = 1.0f / (FADE * (float)rate);
    memset(out, 0, (size_t)frames * 4);
    for (int i = 0; i < frames; ++i) {
        int k = (int)s_pos;
        while (k + 1 >= s_n) {
            const int drop = k < s_n ? k : s_n;
            memmove(s_pcm, s_pcm + drop, (size_t)(s_n - drop) * sizeof s_pcm[0]);
            s_n -= drop; s_pos -= drop; k -= drop;
            if (!more()) { stop(); s_dead = 1; pthread_mutex_unlock(&s_mx); return 1; }
        }
        s_vol += want ? step : -step;
        if (s_vol > 1.0f) s_vol = 1.0f;
        if (s_vol <= 0.0f) { stop(); break; }
        const float t = (float)(s_pos - k);
        for (int c = 0; c < 2; ++c) {
            float v = (s_pcm[k][c] + (s_pcm[k + 1][c] - s_pcm[k][c]) * t) * s_vol * GAIN * 32767.0f;
            out[i * 2 + c] = (int16_t)(v > 32767.0f ? 32767.0f : v < -32768.0f ? -32768.0f : v);
        }
        s_pos += (s_c->sample_rate > 0 ? s_c->sample_rate : 48000) / (double)rate;
    }
    pthread_mutex_unlock(&s_mx);
    return 1;
}
#else
void krr_menu_music_want(int on) { (void)on; }
int krr_menu_music(int16_t *out, int frames, int rate) { (void)out; (void)frames; (void)rate; return 0; }
#endif
