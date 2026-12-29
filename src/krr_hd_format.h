/* textures.pak: tekstur HD dalam BC7, dibuat tools/hdpack dari TEXTURES_HD.
 * [KrrHdHeader][KrrHdImage x images][KrrHdEntry x entries][data, rata 4096]
 * Data satu gambar: tiap tingkat mipmap berurutan, blok 4x4 baris demi baris. */
#pragma once
#include <stdint.h>
#define KRR_HD_MAGIC "KRRHD01"
#define KRR_HD_LEVELS 5
#define KRR_HD_CUTOUT 1u              /* ada piksel yang tidak sepenuhnya padat */

/* Set yang lebih belakang dalam urutan pemilihan (krr_hd.cpp) menimpa yang depan. */
enum {
    KRR_SET_BASE, KRR_SET_EN, KRR_SET_ID, KRR_SET_JP, KRR_SET_CAPELESS, KRR_SET_HIDE_CARDS, KRR_SET_PORTRAIT,
    KRR_SET_PARTICLE, KRR_SET_BUTTON_EN, KRR_SET_BUTTON_ID, KRR_SET_BUTTON_JP, KRR_SET_TYPE_EN, KRR_SET_TYPE_JP,
    KRR_SET_TYPE_DEFAULT_JP, KRR_SET_SWAP, KRR_SET_SWAP_EN, KRR_SET_SWAP_JP, KRR_SETS
};
typedef struct { char magic[8]; uint32_t images, entries, sets, reserved; uint64_t file_size; } KrrHdHeader;
typedef struct { uint64_t offset; uint32_t size, width, height, levels, flags, reserved; } KrrHdImage;
typedef struct { uint32_t texture, palette, set, image; } KrrHdEntry;
