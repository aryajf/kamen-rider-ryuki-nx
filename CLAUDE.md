# Kamen Rider Ryuki (port Switch)

Static recompilation PS1 *Kamen Rider Ryuki* (SLPS-03495, NTSC-J) ke Switch `.nro`, author Javscode.
Framework: [mstan/psxrecomp](https://github.com/mstan/psxrecomp) commit `379565a6` + patch di `patches/`.
Pengguna berbahasa Indonesia; jawab dalam bahasa Indonesia.

**Status: 1.0 berjalan 60 fps di Switch, handheld, clock standar (`testing_logs/run4`: menu, pertarungan, Final Vent
Zolda). Perbaikan tampilan sesudah run4 baru diuji di PC.** Urutan kerja, sisa pekerjaan, dan fakta disc ada di `PLAN.md`. Perbarui centang dan bagian ini setiap kali sebuah fase selesai.

## Target yang tidak boleh dikorbankan
- 60 fps di clock standar (CPU 1020 MHz, GPU 307 MHz handheld / 768 MHz docked), tanpa CPU boost
- **Semua** layar 16:9 penuh: 3D, video, menu, judul, pilih karakter. Tidak ada tampilan atau opsi 4:3, tidak ada bilah
  hitam di samping (keputusan pengguna). HUD dan karakter tidak boleh gepeng; layar 2D yang terpaksa diregangkan dicatat
- Tekstur HD aktif secara bawaan, juga di widescreen. Bahasa bawaan English
- 2 pemain, satu Joy-Con miring per pemain

## Aturan
- Jangan pernah commit disc, `TEXTURES_HD/` atau hasil konversinya, `generated/`, `psxrecomp/`, `output/`, `*.nro`.
- Tekstur tidak boleh ikut GitHub Release: pembuatnya melarang unggah ulang.
- NRO memuat kode terjemahan dari disc, jadi repo dan release harus **private**.
- Token GitHub hanya ada di `github.txt` di SD card. Jangan ditanam di NRO, log, atau arsip.
- Renderer Switch wajib **deko3d**. OpenGL di PC hanya gambar acuan.
- Jangan menulis ke Switch pengguna tanpa diminta.
- Jangan mengubah folder referensi Bishi Bashi atau `~/nx/bishi-nx`; salin yang diperlukan.
- Bedakan hasil uji PC dan hasil uji Switch. Jangan menyebut 60 fps tercapai tanpa log dari konsol.

## Folder
- `output/switch/kamen-rider-ryuki-nx/`: hasil akhir, siap disalin ke SD card
- `testing_logs/runN/`: satu folder per uji, berisi log, screenshot, dan `RINGKASAN.txt` (versi, perangkat, clock, hasil)
- `assets/`: gambar menu dan splashscreen. `*-reference.png` adalah contoh tampilan akhir, bukan aset
- `TEXTURES_HD/`: paket tekstur asli, jangan diubah
- Pohon build ada di WSL Ubuntu, `~/nx/ryuki-nx`. devkitPro di `/opt/devkitpro`

## Referensi: Bishi Bashi Special NX
`C:\Users\ThinkPad X13 G2\Downloads\bishi-bashi-special-nx`, dengan pohon build di `~/nx/bishi-nx`.
- `patches/psxrecomp-switch.patch`: perubahan framework agar jalan di Switch
- `switch/`: lapisan Horizon dan renderer deko3d
- `src/bbs_update.c`, `src/bbs_input.c`, `src/bbs_menu.c`: updater, Joy-Con, menu
- `tests/dk_shim/`: tiruan deko3d di atas OpenGL untuk uji di PC; `tests/input/`: libnx tiruan
- `aot/overlays.json`: contoh daftar overlay

Alamat, idle-skip, multitap, dan hook 60 Hz di sana khusus Bishi. Jangan disalin.

## Fakta teknis
- EXE `SLPS_034.95`: muat `0x80010000`, entry `0x80044E8C`, ukuran `0x65000`, stack `0x801FFFF0`
- Overlay `task_*.bin` ada di `RUDATA.BIN` (offset `0x2F6800`–`0x310000`), muat di `0x80088000` (hasil analisis
  statis). Yang tidak terdaftar di AOT akan diinterpretasi dan membuat fps turun
- `VSync` = `0x80045E08`; ganti-frame di `0x800176B0` memanggil `VSync(0)` sekali. Pertarungan asli 60 fps (terukur)
- `src/krr_fast.h` menganggap kode hanya ada di EXE (sampai `0x75000`) dan `0x88000`–`0xA8000`. Store di luar itu tidak
  dilacak. Kalau ditemukan kode di alamat lain, ubah batasnya
- `game.toml` memakai `aspect_ratio = "4:3"` dengan sengaja: 16:9 dikerjakan `src/krr_ws.c`, bukan framework
- Video HD (`src/krr_fmv.c`): permainan tetap memutar videonya, frame dikenali dari hash isinya lalu diganti.
  Tanpa `video.pak` video asli yang tampil
- Tekstur berformat Beetle PSX HW (`<hash tekstur>-<hash palet>.png`). psxrecomp membacanya di `hd_texture_pack.cpp`
  dan `gpu_hd_textures.cpp`, tetapi hanya renderer OpenGL yang menampilkannya
- Alfa tekstur HD: 0 kosong, 255 padat walau primitifnya semi-transparan, 127 = texel semi-transparan. Di primitif
  opaque, 127 harus digambar padat (`switch/deko3d/hd.frag`)
- `src/krr_ws.c`: HUD pertarungan dan layar judul punya titik tetap, jangan dikembalikan ke pengelompokan (kartu dan
  logo jadi berpindah). HUD dikenali dari bingkai bar nyawa 224x16. Lihat isinya dengan `KRR_WS_LOG=3`
- Poligon aditif bertekstur HD: warna pengali gelap berarti memudar, bukan hitam (`hd.frag`, `key.z == 2`)
- Getar: permainan memakai protokol lama SCPH-1150 (byte `40 01` di poll 0x42), bukan DualShock. Opsi VIBRATION
  tersimpan di `0x80193218` (0 = ON). Kekuatannya dari `krr_ui_vibration()`
- Resolusi dinamis (`scale_auto`, `scale_predict` di `gpu_dk_renderer.c`) memakai waktu GPU terukur, turun paling
  rendah ke 2x. Keluaran tetap 1080p. Simulasi di PC: `DKSHIM_GPU5`, `DKSHIM_VSYNC`, `DKSHIM_SLOW`
- Sidik jari SHA-256 disc disimpan di `disc/*.bin.sha256` (`sha256_file` di `mod_runtime.cpp`). Tanpa itu seluruh disc
  dibaca setiap start sebelum menu muncul
- Dokumentasi framework: `psxrecomp/docs/`, terutama `HD_TEXTURE_PACKS.md`, `WIDESCREEN.md`, `AOT_OVERLAY_PLAN.md`,
  `FRAME_RATE.md`

## Build dan uji
Semua di WSL. Skrip menyalin repo ke `~/nx/ryuki-nx` dulu (`tools/sync.sh`), jadi ubah sumber di repo, bukan di sana.
Kecuali `psxrecomp/`: ubah di pohon build, lalu jalankan `tools/make_patch.sh`.

| Perintah | Guna |
|---|---|
| `bash -l tools/generate.sh` | disc → `generated/`, lalu memasang jalur cepat (`tools/fast_path.sh`) |
| `tools/build_pc.sh gl` / `dk` / `rel` | acuan OpenGL / renderer Switch di atas tiruan / rilis untuk mengukur beban |
| `tools/build_switch.sh`, `tools/package_switch.sh --nro-only` | NRO → `output/` |
| `tools/make_textures.sh` | `TEXTURES_HD/` + `hd/extra` → `textures.pak` |
| `tools/make_video.sh` | frame hasil upscale → `video.pak`; langkahnya di `tools/upscale/README.md` |

- Beban CPU: jalankan `build-rel` dengan `DKSHIM_NULL=1 DKSHIM_FRAMES=600 PSX_LOAD_SLOT=n KRR_NO_MENU=1 KRR_STATE_ANY=1`.
  Angkanya termasuk putaran tunggu 60 fps
- `DKSHIM_NULL` tidak mengisi VRAM GPU: jangan menyimpan state dari mode itu untuk diperiksa gambarnya
- Kendali dari skrip: `tools/krtest.py`. Input Joy-Con: `tests/input/input_test.c`. Updater: `tests/mock_github.py`
