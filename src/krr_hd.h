/* Tekstur HD: isi textures.pak, pelacak unggahan VRAM, pencocokan per poligon,
 * dan thread pemuat. Sisi GPU ada di switch/deko3d/gpu_dk_renderer.c.
 * Kunci gambar mengikuti Beetle PSX HW: CRC-32 unggahan + CRC-32 CLUT. */
#pragma once
#include <stdint.h>
#include "krr_hd_format.h"
#ifdef __cplusplus
extern "C" {
#endif

enum { KRR_LANG_EN, KRR_LANG_ID, KRR_LANG_JP, KRR_LANGS };
enum { KRR_MISC_CAPELESS, KRR_MISC_HIDE_CARDS, KRR_MISC_PORTRAIT, KRR_MISC_PARTICLE,
       KRR_MISC_BUTTON, KRR_MISC_CARD_TYPE, KRR_MISC_SWAP, KRR_MISCS };

int  krr_hd_open(const char *path);                 /* 1 = siap; sekali saja */
void krr_hd_close(void);
int  krr_hd_available(void);
void krr_hd_configure(int on, int lang, unsigned misc);
int  krr_hd_active(void);
int  krr_hd_images(void);
const KrrHdImage *krr_hd_image(int index);
int  krr_hd_wanted(int index);                      /* dipakai pilihan set sekarang? */

typedef struct { int image, origin_u, origin_v, src_w, src_h; } KrrHdMatch;
/* limits: batas uv inklusif; window: GP0(E2h). vram: salinan CPU 1024x512. */
int  krr_hd_match(const uint16_t *vram, uint16_t tpage, uint16_t cx, uint16_t cy,
                  const int limits[4], const int window[4], KrrHdMatch *out);
/* op = GR_HD_NOTE_* (gpu_render.h). */
void krr_hd_note(const uint16_t *vram, int op, int x, int y, int w, int h, int sx, int sy);
#define KRR_HD_LOGO 0x7849542Eu                      /* gambar logo BANDAI */
int  krr_hd_shown(uint32_t texture);                /* unggahan ini masih di VRAM? */
void krr_hd_restage(const uint16_t *vram);          /* VRAM diganti seluruhnya */

/* Pemuat: thread utama mengisi `dst` + `image` lalu krr_hd_load_start(); thread
 * pemuat mengisi memori dan menaikkan state ke KRR_LOAD_DONE / _FAILED. */
enum { KRR_LOAD_FREE, KRR_LOAD_QUEUED, KRR_LOAD_DONE, KRR_LOAD_FAILED, KRR_LOAD_ON_GPU };
#define KRR_HD_SLOTS 3
typedef struct { uint8_t *dst; int image; int state; uint32_t frame; } KrrHdSlot;
extern KrrHdSlot krr_hd_slot[KRR_HD_SLOTS];
void krr_hd_load_start(int slot);
int  krr_hd_load_state(int slot);

/* Kemajuan muat, untuk splashscreen (byte). */
void krr_hd_progress(long long *done, long long *total);
void krr_hd_progress_set(long long done, long long total);
#ifdef __cplusplus
}
#endif
