/* Main menu, in-game menu, settings and FPS text (krr_menu.c), and the
 * updater (krr_update.c). */
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Main menu before the game: one frame. 0 = still open, 1 = start, 2 = exit. */
int  krr_menu_boot_frame(void);
/* In-game menu: open it (the caller pauses the game), then one frame while the
 * game is held; returns 0 once it has closed. */
void krr_menu_open_ingame(void);
int  krr_menu_ingame_open(void);
int  krr_menu_ingame_frame(void);
/* Menu music in place of the game's audio. 0 = not playing, buffer untouched. */
int  krr_menu_music(int16_t *stereo, int frames, int rate);
void krr_menu_music_want(int on);                   /* 0: menghilang perlahan */

/* For the renderer. */
int  krr_ui_scale(int docked);                      /* wanted internal scale */
int  krr_ui_dynamic(void);
int  krr_ui_vibration(void);                        /* 0..100 % */
int  krr_ui_fps(double fps, int scale, const uint32_t **px, int *w, int *h);

/* From krr_input.c: every controller together. */
uint16_t krr_input_ui(void);                        /* PSX bits held */
void     krr_rumble_preview(void);                  /* a short pulse at the current strength */
int      krr_input_combo(void);                     /* PLUS and MINUS */

/* The updater: the latest GitHub release of the repository in github.txt. */
typedef struct {
    char tag[64], url[512], name[128], sha256[65];
    long long size;
} KrrRelease;
typedef int (*KrrProgress)(long long done, long long total);   /* 1 = cancel */
/* 1 = a newer version is there, 0 = up to date, -1 = failed (err says why). */
int krr_update_check(const char *current, KrrRelease *out, char *err, size_t n);
int krr_update_install(const KrrRelease *r, KrrProgress progress, char *err, size_t n);  /* 0 = done */

#ifdef __cplusplus
}
#endif
