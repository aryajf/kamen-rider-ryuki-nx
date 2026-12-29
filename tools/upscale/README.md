# Gambar dan video yang tidak ada di paket tekstur

Dibesarkan 4x dengan Real-ESRGAN (`realesrgan-ncnn-vulkan`, rilis resmi xinntao/Real-ESRGAN v0.2.5.0) di PC. Python
di WSL perlu numpy dan pillow. Hasilnya turunan dari disc, jangan diunggah.

**Gambar** (tokoh layar judul, foto Rider Archives, beberapa kartu, efek kilau):
1. `prep.py in <pohon>/hd/textures.pak <disc.bin>`; kalau pak sudah berisi hasil lama, tambahkan `<pohon>/hd/extra`
2. `realesrgan-ncnn-vulkan -i in -o out -n realesrgan-x4plus -s 4`
3. `fin.py out <pohon>/hd/extra in`, lalu `tools/make_textures.sh`

Kalau gambar asli dari pembuat paket ditemukan (`459330c7-*.png`, `15423e36-*.png`), ganti file yang sama di `hd/extra`.

**Video pembuka** (satu-satunya video di disc, 320x180, 30 fps):
1. Jalankan `build-rel` dari awal dengan `DKSHIM_NULL=1 KRR_NO_MENU=1 KRR_FMV_DUMP=fmv.raw`
2. `video.py extract fmv.raw fr`
3. `realesrgan-ncnn-vulkan -i fr -o vout -n realesr-animevideov3 -s 4 -f jpg` (pindahkan dulu `hash.txt`)
4. `tools/make_video.sh vout fr`
