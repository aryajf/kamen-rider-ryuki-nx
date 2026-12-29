/* Video pembuka HD (video.pak, dibuat tools/make_video.sh). Permainan tetap memutar
 * videonya sendiri; frame yang tampil dikenali dari isinya, lalu diganti versi HD-nya.
 * [KrrFmvHeader][KrrFmvFrame x frames][paket H.264 (Annex B), berurutan] */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define KRR_FMV_MAGIC "KRRFMV1"
#define KRR_FMV_KEY 1u
typedef struct { char magic[8]; uint32_t frames, width, height, reserved; } KrrFmvHeader;
typedef struct { uint32_t hash, size, offset, flags; } KrrFmvFrame;

/* Pengganti gambar 24-bit ini, atau NULL. BGRA, tetap berlaku sampai panggilan
 * berikutnya. *serial berubah hanya kalau gambarnya berubah. */
const uint32_t *krr_fmv_frame(const uint32_t *px, int w, int h, int *ow, int *oh, uint32_t *serial);
void krr_fmv_close(void);
#ifdef __cplusplus
}
#endif
