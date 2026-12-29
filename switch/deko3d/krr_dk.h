/* deko3d renderer (gpu_dk_renderer.c) and its start guard (switch_platform.c). */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define DK_MAX_SCALE 8            /* 8192x4096: the GPU's limit is 16384 */

/* May this run use deko3d? Two starts in a row that never got a picture up
 * leave it off, and OpenGL draws, until deko3d-starts.txt is deleted. */
int  krr_dk_allowed(void);
void krr_dk_presented(void);      /* a frame reached the screen */
void krr_dk_failed(void);         /* the GPU said no: OpenGL from the next start */
void krr_dk_hd_changed(void);      /* pilihan tekstur HD berubah */
/* A menu (ARGB, at x y on the 1920x1080 screen) over black, or over the last
 * game picture. */
void krr_dk_show(const uint32_t *argb, int w, int h, int x, int y, int over_game);
#ifdef __cplusplus
}
#endif
