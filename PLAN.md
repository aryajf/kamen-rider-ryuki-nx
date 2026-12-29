# Rencana: Kamen Rider Ryuki (PS1) → Nintendo Switch

Status 30 Desember 2026: **1.0 berjalan 60 fps di Switch, handheld, clock standar** (`testing_logs/run4`: menu, pilih
karakter, pertarungan, Final Vent Zolda). Penurunan yang tersisa di log bertepatan dengan jeda loading. Perbaikan
tampilan sesudahnya (judul, posisi kartu, teks bantuan) baru diuji di PC. Yang tersisa ada di bagian 9.

## 1. Tujuan

Satu file `.nro` yang menjalankan game secara native lewat static recompilation, bukan emulator.

| # | Target | Dianggap selesai kalau |
|---|---|---|
| 1 | 60 fps pada 1080p di clock bawaan, tanpa overclock | Pertarungan 2 pemain stabil 60 fps selama 10 menit pada 1080p, di handheld dan docked, menurut log |
| 2 | Widescreen 16:9 | Arena terlihat lebih lebar; karakter, HUD, dan kartu tidak gepeng |
| 3 | Tekstur HD langsung aktif | Paket di `TEXTURES_HD/` tampil sejak pertama dibuka, tanpa menurunkan fps |
| 4 | 2 pemain, masing-masing satu Joy-Con | Dua Joy-Con miring bisa memainkan mode versus dari awal sampai akhir |
| 5 | Main menu dan splashscreen sendiri | Sesuai `assets/*-reference.png` |
| 6 | Update dari GitHub | Menu UPDATE GAME mengganti `.nro` dari GitHub Release |

Clock bawaan Switch: CPU 1020 MHz, GPU 307 MHz (handheld) dan 768 MHz (docked). Sudah dikonfirmasi pemilik.

## 2. Fakta yang sudah diperiksa

### Disc

| Item | Nilai |
|---|---|
| Game | SLPS-03495, Jepang, NTSC (60 Hz), 1 track |
| `.bin` | 169.943.760 byte, MD5 `6e26cd02c80aeacf1b270619cf90c6ba`, SHA-1 `0c062df9be0bc9147027cbac4fce27347546db03`, CRC32 `97cc32b2` |
| EXE | `SLPS_034.95`, muat di `0x80010000`, entry `0x80044E8C`, ukuran `0x65000`, stack `0x801FFFF0` |
| `RUDATA.BIN` (26 MB) | Arsip data dan kode overlay. Isinya tidak menyimpan nama file |
| `RY_XA00.XA`, `RY_STR00.STR` | Audio streaming dan video |
| Save | Memory card (libmcrd) |

- **Kode overlay** ada di `RUDATA.BIN` sekitar offset `0x2F6800`–`0x310000`. Tiga blok (`0x2F6800`, `0x2FC000`,
  `0x301800`) cocok dengan alamat muat yang sama, `0x80088000`.
- EXE menyebut tujuh overlay: `task_LOGO`, `TITLE`, `OPTIONMENU`, `CARDGET`, `CHARA_SELECT`, `CHALLE`, `SCORE`.
  Tidak ada overlay khusus pertarungan, jadi kode pertarungan kemungkinan ada di EXE utama.
- **Frame rate asli:** fungsi ganti-frame (`0x800176B0`) memanggil `VSync(0)` satu kali, dan tidak ditemukan
  `VSync(2)`. Hasil ukur: pertarungan berganti gambar 300 kali per 300 VBlank. Game aslinya **60 fps**, jadi tidak
  perlu patch frame rate.
- **Video** 320×240 dengan bilah hitam di dalam gambarnya. Isi sebenarnya 320×180, tepat 16:9.
  Versi HD 1280×720 ada di `video.pak` (H.264, 42 MB), dipasang `src/krr_fmv.c` menggantikan frame asli.

### Tekstur HD

| Item | Nilai |
|---|---|
| Isi | Paket dasar v1.3, terjemahan Inggris, Indonesia, Jepang, dan tujuh opsi MISCELLANEOUS |
| Format | Beetle PSX HW: `<hash tekstur>-<hash palet>.png` di folder berakhiran `-texture-replacements` |
| Hasil konversi | `textures.pak`: 1005 gambar BC7 dengan mipmap, 1,27 GB |
| Terbesar | 8 gambar 7680×1536, 47 MB per gambar |
| Yang dimuat | Satu bahasa: sekitar 660 MB. Batasnya 1024 MB |
| Cakupan | Disc berisi 521 gambar unik. 468 punya versi HD dan kuncinya cocok; 53 tidak ada di paket: tokoh layar judul, sebagian foto Rider Archives, beberapa kartu, efek kilau. 49 di antaranya dibesarkan dengan AI dari gambar disc (`tools/upscale`), 4 sisanya bidang polos atau sangat kecil |

Pembuat paket **melarang unggah ulang** dan minta dihubungi sebelum teksturnya dimodifikasi. Karena itu tekstur tidak
masuk repo atau GitHub Release, dan hasil konversinya hanya untuk konsol sendiri.

### Yang bisa dipakai dari Bishi Bashi Special NX

| Bagian | Dipakai ulang? |
|---|---|
| Framework psxrecomp `379565a6` + patch Switch | Ya, dengan checkout sendiri |
| Lapisan Horizon, renderer deko3d, tiruan deko3d untuk uji di PC | Ya |
| Updater GitHub (token, checksum, cadangan `.bak`) | Ya, ganti nama repo dan file |
| Pemetaan Joy-Con miring | Ya, disederhanakan dari 8 kursi multitap menjadi 2 port |
| Menu | Logikanya saja; tampilannya dibuat baru |
| Daftar overlay, idle-skip, hook 60 Hz | Tidak, alamatnya khusus game itu |

### Yang dibuat untuk Ryuki

1. **Tekstur HD di deko3d** (`src/krr_hd.c`, `switch/deko3d/`), dengan aturan transparansi Beetle.
2. **16:9 per primitif** (`src/krr_ws.c`). Gambar direntang ke 16:9; 3D, HUD, dan sprite dirapatkan ×0,75 supaya
   proporsinya benar. Latar dan strip berjalan mengisi lebar penuh.
3. **Jalur cepat CPU** (`src/krr_fast.h`, `tools/fast_path.sh`), lihat bagian 3 nomor 8.

### Lingkungan PC

WSL2 Ubuntu sudah berisi devkitPro, `uam`, CMake, Ninja, dan Clang. Proyek Bishi ada di `~/nx/bishi-nx`.

## 3. Keputusan teknis

1. **Renderer: deko3d.** Sudah terbukti lancar di Switch lewat Bishi. OpenGL di PC dipakai sebagai gambar acuan
   karena tekstur HD-nya sudah jalan di sana.
2. **Tekstur dikonversi di PC, bukan di Switch.** PNG diubah ke BC7 dengan mipmap dan digabung jadi satu file.
   Di Switch, tekstur dimuat oleh thread terpisah mulai dari splashscreen. Selama tekstur HD belum siap, tekstur asli
   yang tampil.
3. **Transparansi dikunci sebelum kompresi.** PS1 punya tiga kelas piksel (kosong, semi-transparan, padat). Nilainya
   dibulatkan dulu supaya BC7 tidak menggeser kelasnya.
4. **Semua overlay diterjemahkan sebelum build.** Di Bishi, overlay yang diinterpretasi adalah penyebab fps turun.
5. **BIOS: OpenBIOS** bawaan framework, jadi tidak perlu BIOS Sony.
6. **Pohon build di WSL** (`~/nx/ryuki-nx`) karena jauh lebih cepat daripada `/mnt/d`. Repo ini menyimpan sumber,
   konfigurasi, patch, dan hasil akhir.
8. **Kode game memakai hitungan siklus sederhana**: 1 per instruksi, 6 per load. Peniruan pipeline PS1 dari framework
   terlalu berat untuk Switch. Kode BIOS dan interpreter tetap memakai hitungan asli.

Beban thread utama di PC, build rilis, juta instruksi per frame. Angkanya termasuk putaran tunggu 60 fps, kira-kira
seperempat sampai separuhnya:

| Layar | Sebelum jalur cepat | Sesudah |
|---|---|---|
| Pertarungan Ryuki vs Knight (demo) | 45,1 | 17,4 |
| Pertarungan 1P | | 17,1 |
| Video pembuka | 29 | 19,3 |
| Judul, Story, Photo Hunt | | 9–12 |

Anggaran Switch sekitar 17 juta siklus per frame. Angka PC ini hanya petunjuk, bukan bukti 60 fps.

## 4. Alur layar

```
Buka .nro → Main menu ─ START GAME  → Splashscreen "Now Loading..." → Game
                       ├ SETTINGS
                       ├ UPDATE GAME → cek versi → unduh → minta buka ulang
                       └ EXIT GAME
Di dalam game: PLUS + MINUS → menu pause (Lanjut, Settings, Main Menu)
```

- **Main menu:** latar `main-menu.png`, logo `logo-main-menu.png`, empat tombol merah/hitam, dan teks
  "Port by Javscode v…" yang angkanya diambil dari `VERSION`. Bisa dikendalikan stik, D-pad, dan layar sentuh.
- `main-menu.png` tidak sama persis dengan referensinya: Ryuki lebih ke tengah dan retakan kaca ada di area tombol.
  Gambarnya digeser ke kanan dan sisi kiri digelapkan agar tombol terbaca. Ukurannya juga hanya 1280×720.
- **Splashscreen:** latar `splashscreen.png`, bar merah digambar oleh program. Bar mengikuti pekerjaan nyata (disc,
  indeks tekstur, tekstur awal), bukan animasi palsu.
- **Settings:** tampilkan FPS, tekstur HD on/off, bahasa tekstur (English bawaan, Indonesia, Jepang), on/off tiap opsi MISCELLANEOUS, resolusi handheld dan docked, resolusi dinamis (bawaan ON), getaran 0–100 % per 10 (bawaan 50).

## 5. Kontrol

Satu Joy-Con dipegang miring. SL/SR ada di atas:

| PS1 | Joy-Con kiri | Joy-Con kanan |
|---|---|---|
| Arah | stik | stik |
| ✕ / ○ / □ / △ | tombol bawah / kanan / kiri / atas | sama |
| L1 / R1 | SL / SR | SL / SR |
| L2 / R2 | L / ZL | R / ZR |
| START | MINUS | PLUS |
| SELECT | tekan stik | tekan stik |

- Fungsi tiap tombol dalam game **(perlu diperiksa)**. Kalau L2/R2 dipakai saat bertarung, pemetaannya diubah karena
  L/ZL dan R/ZR sulit dijangkau saat Joy-Con miring.
- Pemain 1 masuk port 1, pemain 2 masuk port 2. Pro Controller dan sepasang Joy-Con juga didukung.
- Saat Joy-Con terpasang di konsol, keduanya dihitung satu pemain. Untuk 2 pemain, lepas Joy-Con; layar pengaturan
  controller bisa dibuka dengan menahan START 2 detik.

## 6. Fase kerja

Setiap fase punya gerbang. Fase berikutnya tidak dimulai sebelum gerbangnya lolos.

### Fase 0: Fondasi
- [x] `git init`, dan `.gitignore` untuk disc, tekstur, `generated/`, `output/`, `*.nro`, `github.txt`
- [x] Checkout psxrecomp `379565a6` di `~/nx/ryuki-nx`, terapkan patch Bishi, buang bagian khusus Bishi
- [x] `game.toml` untuk SLPS-03495: 2 pemain, tanpa multitap

**Gerbang:** recompiler berjalan sampai selesai dan kode hasil terjemahannya bisa dikompilasi.

### Fase 1: Jalan di PC
- [x] Boot sampai judul, lalu pertarungan, dengan renderer OpenGL
- [x] Petakan ketujuh overlay di `RUDATA.BIN` dan tulis ke `aot/overlays.json`
- [ ] Periksa di Switch apakah video HD lancar (log `[fmv]`: jumlah frame terlambat)
- [ ] Periksa video, suara, save/load, dan semua mode

**Gerbang:** tiap mode bisa dibuka, satu pertarungan selesai, dan hampir tidak ada kode yang diinterpretasi.

### Fase 2: Ukur frame rate
- [x] Catat jarak antar pergantian frame di menu, pertarungan 1P, 2P, dan Final Vent
- [x] Cari loop tunggu VSync di Ryuki untuk idle-skip
- [x] Pilih jalur 60 fps: **sudah 60 fps, tidak perlu patch**

| Hasil ukur | Tindakan |
|---|---|
| Sudah 60 fps | Tidak perlu patch |
| Turun karena CPU PS1 kewalahan | Pakai `guest_cycle_scale` milik framework, lalu cek kecepatan game tetap benar |
| Logika terkunci 30 Hz | Logika tetap 30 Hz, posisi dan kamera diinterpolasi saat menggambar. Paling sulit |

**Gerbang:** pertarungan 60 fps di PC dengan kecepatan game, suara, dan timer ronde sama seperti aslinya.

### Fase 3: Jalan di Switch
- [x] Build `.nro`, hasilnya ke `output/switch/kamen-rider-ryuki-nx/`
- [x] Uji di konsol: `testing_logs/run2/` dan `run3/` (versi 0.1)
- [x] Uji ulang 1.0 di konsol: menu, pilih karakter, ledakan, Final Vent dan Advent Zolda (`run4`)
- [ ] Lihat di konsol: judul, posisi kartu, dan teks bantuan pilih karakter setelah diperbaiki

**Gerbang:** pertarungan berjalan di Switch dengan tekstur asli, 60 fps di clock standar. Anggarannya sekitar 17 juta
siklus CPU per frame. Kalau tidak cukup: idle-skip, lalu pindahkan perekaman perintah GPU ke core lain.

### Fase 4: Kontrol 2 pemain
- [x] Dua port, satu Joy-Con per pemain, layar pengaturan controller
- [x] Uji pemetaan di PC dengan libnx tiruan, termasuk controller putus dan sambung lagi
- [x] Getar mengikuti opsi VIBRATION (uji PC: ON 4 getaran, OFF 0)
- [ ] Uji dua Joy-Con asli dan rasa getarnya di Switch

**Gerbang:** satu pertandingan versus selesai dengan dua Joy-Con miring.

### Fase 5: Tekstur HD
- [x] Pastikan hash cocok dengan disc ini lewat OpenGL di PC, catat file yang tidak pernah terpakai
- [x] Alat konversi PNG → BC7, dan cek kelas transparansinya
- [x] Tambahkan tekstur HD ke renderer deko3d, thread pemuat, dan batas memori

**Gerbang:** gambar deko3d sama dengan acuan OpenGL, dan pertarungan 2 pemain tetap 60 fps tanpa sendatan.

### Fase 6: Widescreen
- [x] Lebarkan proyeksi 3D ke 16:9
- [x] Perbaiki HUD, kartu, sprite, dan latar yang ikut melebar; objek di tepi layar jangan hilang
- [x] Video, judul, pilih karakter, dan menu 2D memenuhi 16:9; tidak ada layar 4:3 atau bilah samping
- [ ] Periksa semua arena, Final Vent, dan Rider Archives

Layar yang gambarnya memang direntang dari 4:3: **foto latar di Story** (foto sebingkai penuh). Orang di foto itu
terlihat sekitar sepertiga lebih lebar. Teks dan tombol di atasnya tetap proporsional.

**Gerbang:** semua arena dan Final Vent diperiksa lewat screenshot 16:9, dengan gambar asli sebagai pembanding.

### Fase 7: Menu, splashscreen, update
- [x] Main menu, settings, menu pause, splashscreen dengan bar nyata
- [x] Updater dari GitHub Release, diuji dengan server tiruan: pasang, checksum salah, token salah
- [ ] Uji updater dengan GitHub Release asli

**Gerbang:** update dari versi lama ke baru berhasil di Switch, dan `.nro` lama bisa dikembalikan.

### Fase 8: Uji akhir dan rilis 1.0
- [ ] Semua karakter, arena, dan mode; main 1 jam tanpa crash; save tetap ada setelah update
- [x] Tag `v1.0` dan draft release
- [ ] Publikasikan `v1.0` setelah diuji di Switch

Fase 4 sampai 7 bisa ditukar urutannya setelah Fase 3 lolos.

## 7. Risiko

| Risiko | Penanganan |
|---|---|
| Logika game ternyata 30 Hz | Diketahui sejak Fase 2, sebelum kerja besar lain dimulai |
| Tekstur HD menghabiskan RAM atau membuat sendat | Batas memori, pemuatan di latar, perkecil gambar 7680×1536 |
| 1080p terlalu berat bagi GPU di clock bawaan, terutama handheld (307 MHz) | Kurangi kerja per piksel dulu; resolusi dinamis hanya jaring pengaman |
| HUD dan latar rusak di 16:9 | Pembuat paket tekstur juga melaporkan gambar gepeng. Diperbaiki per layar; tidak ada pilihan 4:3 (keputusan pengguna) |
| RAM kurang | Buka lewat Homebrew Menu dengan menahan **R** pada sebuah game, bukan dari Album |

## 8. Folder

```
assets/         gambar menu, splashscreen, ikon
TEXTURES_HD/    paket tekstur asli (tidak masuk git)
src/            menu, input, updater, hook game
switch/         lapisan Horizon dan renderer deko3d
tools/          konversi tekstur, pengemasan, uji
patches/        perubahan pada psxrecomp
output/switch/kamen-rider-ryuki-nx/    siap disalin ke SD card
testing_logs/runN/                     log, screenshot, dan catatan tiap uji
```

## 9. Yang masih terbuka

Sudah diputuskan pemilik: bahasa English bawaan dan bisa dipilih di Settings, repo `aryajf/kamen-rider-ryuki-nx`,
clock bawaan tanpa overclock pada 1080p, semua layar 16:9, musik menu utama dari
`assets/main-menu.mp3` diputar berulang (keputusan 29 Desember 2026, sebelumnya tanpa musik).

Hanya bisa dijawab di konsol dengan 1.0. Simpan log ke `testing_logs/run5/`:

1. Animasi judul, posisi kartu saat ledakan dan Final Vent, serta teks bantuan di pilih karakter.
2. Fps pertarungan 2 pemain pada 1080p, handheld dan docked. Nyalakan **Show FPS** di Settings.
3. Dua Joy-Con miring, termasuk melepas dan menyambung lagi saat bermain.
4. Update dari GitHub Release asli.

Belum diperiksa di PC: semua karakter dan arena, semua Final Vent, Rider Archives, dan sisa cerita.
