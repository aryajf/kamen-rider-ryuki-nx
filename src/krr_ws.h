/* 16:9 penuh. Gambar 4:3 ditampilkan selebar layar, jadi semua yang tidak boleh
 * gepeng dirampingkan 3/4 saat digambar, per primitif, di renderer. Logika game,
 * GTE, dan RAM tidak tersentuh. Aturan pengelompokannya ada di krr_ws.c. */
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* x di layar = krr_ws_a * x + krr_ws_b, untuk primitif yang sedang digambar. */
extern float krr_ws_a, krr_ws_b;
void krr_ws_sxy(uint32_t word);                      /* gte.cpp: titik hasil proyeksi */
void krr_ws_list(uint32_t addr, int width, int height); /* dma.c: daftar gambar akan dijalankan */
void krr_ws_begin(uint32_t src, int offset_x);       /* gpu.c: sebelum satu primitif */
int  krr_ws_again(void);                             /* 1 = gambar sekali lagi (ulangan pita berjalan) */
void krr_ws_end(void);
#ifdef __cplusplus
}
#endif
