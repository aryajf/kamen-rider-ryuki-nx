# Kamen Rider Ryuki — Nintendo Switch

Port by **Javscode**. Static recompilation game PS1 *Kamen Rider Ryuki* (Jepang, SLPS-03495) untuk Nintendo Switch.

> **Status: 1.0.** Versi 0.1 sudah berjalan di Switch: pertarungan 60 fps, tetapi menu dan Final Vent masih turun.
> 1.0 memperbaikinya dan baru diuji di PC, jadi 60 fps di semua layar belum terbukti. Lihat [PLAN.md](PLAN.md).

> **Untuk pemakaian pribadi.** Repo ini tidak berisi disc atau tekstur. File `.nro` hasil build memuat kode yang
> diterjemahkan dari disc, jadi jangan dibagikan dan biarkan repo tetap **private**.

## Fitur

- Target 60 fps pada 1080p di clock standar Switch, tanpa overclock
- Semua layar widescreen 16:9 penuh. Foto latar di Story direntang dari 4:3, layar lain tetap proporsional
- Tekstur HD langsung aktif, dengan bahasa English, Indonesia, atau Jepang dan tujuh opsi tambahan di Settings
- 2 pemain, masing-masing cukup satu Joy-Con
- Resolusi dinamis: saat adegan berat, resolusi 3D turun sebentar supaya tetap 60 fps. Bisa dimatikan di Settings
- Getar Joy-Con mengikuti opsi VIBRATION di dalam game. Kekuatannya 0–100 % di Settings (bawaan 50 %)
- Main menu, splashscreen, dan update game dari GitHub

## Yang dibutuhkan

- Switch dengan custom firmware dan Homebrew Menu
- Disc *Kamen Rider Ryuuki (Japan)* milik sendiri, `.bin` + `.cue` (MD5 `.bin`: `6e26cd02c80aeacf1b270619cf90c6ba`)
- Paket *Kamen Rider Ryuki PS1 HD Texture* v1.3

## Pasang di Switch

1. Salin folder `output/switch/kamen-rider-ryuki-nx/` ke `sdmc:/switch/`.
2. Buka Homebrew Menu dengan menahan **R** saat membuka sebuah game, bukan dari Album, supaya memori cukup.
3. Pilih **Kamen Rider Ryuki**.

## Kontrol

| PS1 | Satu Joy-Con (miring) | Pro Controller / sepasang Joy-Con |
|---|---|---|
| Arah | stik | stik kiri / D-pad |
| ✕ ○ □ △ | tombol bawah, kanan, kiri, atas | B, A, Y, X |
| L1 / R1 | SL / SR | L / R |
| L2 / R2 | L / ZL atau R / ZR | ZL / ZR |
| START | MINUS atau PLUS | PLUS |
| SELECT | tekan stik | MINUS |

- **Menu di dalam game:** PLUS + MINUS bersamaan. Semua setelan, termasuk tekstur, berlaku tanpa restart. Dengan dua Joy-Con miring, tiap pemain menekan satu tombol.
- **Main berdua:** lepas kedua Joy-Con dari konsol, lalu tahan START 2 detik untuk membuka pengaturan controller.

## Update game

Menu **UPDATE GAME** mengambil `.nro` dari GitHub Release terbaru.

### Persiapan, sekali saja

1. Di GitHub: **Settings → Developer settings → Fine-grained tokens → Generate new token**.
2. Pilih hanya repo ini, dengan izin **Contents: Read-only**.
3. Buat file `github.txt` di `sdmc:/switch/kamen-rider-ryuki-nx/`:

```
token=github_pat_ISI_TOKEN_ANDA
repo=aryajf/kamen-rider-ryuki-nx
```

Jangan commit atau membagikan file ini.

### Merilis versi baru

1. Naikkan angka di `VERSION`, lalu build ulang.
2. Buat GitHub Release dengan tag yang sama, misalnya `v1.1`.
3. Lampirkan `kamen-rider-ryuki-nx.nro`, lalu **Publish release**.

Draft tidak terlihat oleh menu UPDATE GAME sampai dipublikasikan. `textures.pak` tidak ikut update; kalau berubah,
salin sendiri ke SD card.

Versi lama disimpan sebagai `.nro.bak`. Update hanya mengganti `.nro`; disc, tekstur, dan save tidak berubah.

## Build dari source

Dijalankan di WSL2 Ubuntu dengan devkitPro (`switch-dev`, `switch-sdl2`, `switch-curl`, `deko3d`, `uam`), CMake, Ninja,
GCC, dan Python 3. Pohon build ada di `~/nx/ryuki-nx`, terpisah dari repo ini.

Sekali saja:

```
git clone https://github.com/mstan/psxrecomp ~/nx/ryuki-nx/psxrecomp
git -C ~/nx/ryuki-nx/psxrecomp checkout 379565a6
patch -d ~/nx/ryuki-nx/psxrecomp -p1 < patches/psxrecomp-switch.patch
mkdir ~/nx/ryuki-nx/disc    # lalu salin .bin dan .cue ke sini
```

Kemudian dari folder repo:

```
tools/generate.sh           # disc -> kode C
tools/make_textures.sh      # TEXTURES_HD/ -> textures.pak
                            # gambar tambahan dan video HD: tools/upscale/README.md
tools/build_switch.sh       # -> .nro
tools/package_switch.sh     # -> output/switch/kamen-rider-ryuki-nx/
```

Setelah mengubah kode saja, cukup `build_switch.sh` lalu `package_switch.sh --nro-only`.

## Kredit

- Framework: [mstan/psxrecomp](https://github.com/mstan/psxrecomp), lisensi PolyForm Noncommercial
- Tekstur HD dan terjemahan: pembuat *Kamen Rider Ryuki PS1 HD Texture & English + Indonesia Patch*
  ([video](https://youtu.be/QmLUrtsu2VA)). Paketnya tidak boleh diunggah ulang.
- Kamen Rider Ryuki © Ishimori Productions, Toei. Game oleh Bandai dan Digifloyd.
