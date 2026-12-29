/* TEXTURES_HD (PNG) -> textures.pak (BC7 + mipmap) untuk renderer Switch.
 *   hdpack <TEXTURES_HD> <keluaran.pak> [thread]
 *   hdpack --info <TEXTURES_HD>          statistik alpha dan beda DEFAULT, tanpa menulis
 * Format berkas: lihat src/krr_hd.h. Gambar yang isinya sama disimpan sekali. */
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <thread>
#include <vector>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"
extern "C" {
#include "bc7enc.h"
}
#include "../../src/krr_hd_format.h"
namespace fs = std::filesystem;

/* Folder dikenali dari potongan namanya; urutan = nomor set di krr_hd_format.h. */
struct Rule { int set; const char *a, *b; };
static const Rule k_rules[] = {
    { KRR_SET_EN, "TRANSLATION", "ENGLISH" }, { KRR_SET_ID, "TRANSLATION", "INDONESIA" },
    { KRR_SET_JP, "TRANSLATION", "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E" },
    { KRR_SET_CAPELESS, "Capeless Femme", "" }, { KRR_SET_HIDE_CARDS, "Hide Rider Cards", "" },
    { KRR_SET_PORTRAIT, "Original Characters Portrait", "" }, { KRR_SET_PARTICLE, "Original Monster Particle", "" },
    { KRR_SET_BUTTON_EN, "Restore Button Prompt", "ENGLISH" }, { KRR_SET_BUTTON_ID, "Restore Button Prompt", "INDONESIA" },
    { KRR_SET_BUTTON_JP, "Restore Button Prompt", "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E" },
    { KRR_SET_TYPE_EN, "Restore Card Type", "/ENG" }, { KRR_SET_TYPE_JP, "Restore Card Type", "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E" },
    { KRR_SET_SWAP, "Swap Ryuki", "Cards & Skins" }, { KRR_SET_SWAP_EN, "Swap Ryuki", "/ENG" },
    { KRR_SET_SWAP_JP, "Swap Ryuki", "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E" },
};
static const char *k_jp_default = "\xE3\x83\x87\xE3\x83\x95\xE3\x82\xA9";   /* デフォ */

static int set_of(const std::string &dir)
{
    const bool def = dir.find("DEFAULT") != std::string::npos || dir.find(k_jp_default) != std::string::npos;
    if (dir.find("-texture-replacements") != std::string::npos) return KRR_SET_BASE;
    if (def) return dir.find("Restore Card Type") != std::string::npos && dir.find("/ENG") == std::string::npos
                        ? KRR_SET_TYPE_DEFAULT_JP : -1;
    for (const Rule &r : k_rules)
        if (dir.find(r.a) != std::string::npos && (!*r.b || dir.find(r.b) != std::string::npos)) return r.set;
    fprintf(stderr, "folder tidak dikenal: %s\n", dir.c_str());
    return -2;
}

static uint64_t fnv(const std::vector<uint8_t> &d)
{
    uint64_t h = 1469598103934665603ull;
    for (uint8_t b : d) h = (h ^ b) * 1099511628211ull;
    return h ^ d.size();
}

struct Pix { int w = 0, h = 0; std::vector<uint8_t> p; };

/* Warna di bawah piksel transparan diambil dari tetangganya, supaya penyaringan
 * dan mipmap tidak menarik tepi gelap ke dalam gambar. */
static void bleed(Pix &im)
{
    const int w = im.w, h = im.h;
    std::vector<uint8_t> known(size_t(w) * h);
    size_t clear = 0;
    for (size_t i = 0; i < known.size(); ++i) { known[i] = im.p[i * 4 + 3] != 0; clear += !known[i]; }
    if (!clear) return;
    for (int pass = 0; pass < 24 && clear; ++pass) {
        std::vector<uint8_t> next = known;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const size_t i = size_t(y) * w + x;
                if (known[i]) continue;
                int r = 0, g = 0, b = 0, n = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx) {
                        const int xx = x + dx, yy = y + dy;
                        if (xx < 0 || yy < 0 || xx >= w || yy >= h) continue;
                        const size_t j = size_t(yy) * w + xx;
                        if (!known[j]) continue;
                        r += im.p[j * 4]; g += im.p[j * 4 + 1]; b += im.p[j * 4 + 2]; ++n;
                    }
                if (!n) continue;
                im.p[i * 4] = uint8_t(r / n); im.p[i * 4 + 1] = uint8_t(g / n); im.p[i * 4 + 2] = uint8_t(b / n);
                next[i] = 1; --clear;
            }
        if (next == known) break;
        known.swap(next);
    }
}

static Pix half(const Pix &a)
{
    Pix o;
    o.w = std::max(1, a.w / 2); o.h = std::max(1, a.h / 2);
    o.p.resize(size_t(o.w) * o.h * 4);
    for (int y = 0; y < o.h; ++y)
        for (int x = 0; x < o.w; ++x) {
            int c[3] = { 0, 0, 0 }, wsum = 0, asum = 0, plain[3] = { 0, 0, 0 };
            for (int k = 0; k < 4; ++k) {
                const int xx = std::min(a.w - 1, x * 2 + (k & 1)), yy = std::min(a.h - 1, y * 2 + (k >> 1));
                const uint8_t *q = &a.p[(size_t(yy) * a.w + xx) * 4];
                for (int i = 0; i < 3; ++i) { c[i] += q[i] * q[3]; plain[i] += q[i]; }
                wsum += q[3]; asum += q[3];
            }
            uint8_t *d = &o.p[(size_t(y) * o.w + x) * 4];
            for (int i = 0; i < 3; ++i) d[i] = uint8_t(wsum ? (c[i] + wsum / 2) / wsum : plain[i] / 4);
            d[3] = uint8_t((asum + 2) / 4);
        }
    return o;
}

static void encode(const Pix &im, const bc7enc_compress_block_params &par, std::vector<uint8_t> &out)
{
    const int bw = (im.w + 3) / 4, bh = (im.h + 3) / 4;
    size_t at = out.size();
    out.resize(at + size_t(bw) * bh * 16);
    uint8_t px[64];
    for (int by = 0; by < bh; ++by)
        for (int bx = 0; bx < bw; ++bx, at += 16) {
            for (int y = 0; y < 4; ++y)
                for (int x = 0; x < 4; ++x)
                    memcpy(px + (y * 4 + x) * 4, &im.p[(size_t(std::min(im.h - 1, by * 4 + y)) * im.w +
                                                        std::min(im.w - 1, bx * 4 + x)) * 4], 4);
            bc7enc_compress_block(&out[at], px, &par);
        }
}

struct Src { std::vector<uint8_t> file; std::string path; KrrHdImage info{}; std::vector<uint8_t> data; };

int main(int argc, char **argv)
{
    const bool info = argc >= 3 && !strcmp(argv[1], "--info");
    if (argc < 3) { fprintf(stderr, "hdpack <TEXTURES_HD> <keluaran.pak> [thread]\n"); return 2; }
    const fs::path root = info ? argv[2] : argv[1];
    std::vector<Src> src;
    std::map<uint64_t, uint32_t> by_hash;
    std::vector<KrrHdEntry> entries;
    int per_set[KRR_SETS] = {};
    /* KRR_EXTRA: gambar tambahan buatan sendiri (tools/upscale), sebagai set dasar. */
    std::vector<fs::directory_entry> files;
    for (auto &e : fs::recursive_directory_iterator(root)) files.push_back(e);
    const size_t own = files.size();
    if (const char *x = getenv("KRR_EXTRA"))
        for (auto &e : fs::directory_iterator(x)) files.push_back(e);
    for (size_t fi = 0; fi < files.size(); ++fi) {
        const fs::directory_entry &e = files[fi];
        if (!e.is_regular_file()) continue;
        std::string name = e.path().filename().string();
        name.erase(std::remove(name.begin(), name.end(), ' '), name.end());   /* ada nama dengan spasi nyasar */
        unsigned t, p; int used = 0;
        if (sscanf(name.c_str(), "%8x-%8x.png%n", &t, &p, &used) != 2 || used != int(name.size())) {
            if (e.path().extension() == ".png") { fprintf(stderr, "nama aneh: %s\n", name.c_str()); return 1; }
            continue;
        }
        const int set = fi >= own ? int(KRR_SET_BASE) : set_of(fs::relative(e.path().parent_path(), root).string() + "/");
        if (set == -2) return 1;
        if (set < 0) continue;
        std::ifstream f(e.path(), std::ios::binary);
        std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), {});
        auto [it, fresh] = by_hash.try_emplace(fnv(d), uint32_t(src.size()));
        if (fresh) { src.push_back({}); src.back().file = std::move(d); src.back().path = e.path().string(); }
        entries.push_back({ t, p, uint32_t(set), it->second });
        per_set[set]++;
    }
    for (int i = 0; i < KRR_SETS; ++i) printf("set %2d: %d\n", i, per_set[i]);
    printf("%zu kunci, %zu gambar unik\n", entries.size(), src.size());
    if (src.empty()) return 1;

    bc7enc_compress_block_init();
    bc7enc_compress_block_params par;
    bc7enc_compress_block_params_init(&par);
    par.m_uber_level = 0;
    par.m_max_partitions_mode = 16;
    std::atomic<size_t> next{ 0 };
    std::atomic<int> bad{ 0 };
    auto work = [&] {
        for (size_t i; (i = next++) < src.size();) {
            Src &s = src[i];
            Pix im; int n;
            uint8_t *px = stbi_load_from_memory(s.file.data(), int(s.file.size()), &im.w, &im.h, &n, 4);
            if (!px || im.w > 16384 || im.h > 16384) { fprintf(stderr, "gagal: %s\n", s.path.c_str()); bad++; continue; }
            im.p.assign(px, px + size_t(im.w) * im.h * 4);
            stbi_image_free(px);
            std::vector<uint8_t>().swap(s.file);
            size_t zero = 0, full = 0, mid = 0;
            for (size_t k = 3; k < im.p.size(); k += 4) (im.p[k] == 0 ? zero : im.p[k] == 255 ? full : mid)++;
            if (info) printf("%s %dx%d a0=%zu a255=%zu lain=%zu\n", fs::path(s.path).filename().c_str(), im.w, im.h, zero, full, mid);
            s.info.width = uint32_t(im.w); s.info.height = uint32_t(im.h);
            s.info.flags = zero + mid ? KRR_HD_CUTOUT : 0;
            if (info) continue;
            bleed(im);
            uint32_t levels = 0;
            for (;;) {
                encode(im, par, s.data);
                ++levels;
                if (levels == KRR_HD_LEVELS || im.w < 8 || im.h < 8) break;
                im = half(im);
            }
            s.info.levels = levels;
            s.info.size = uint32_t(s.data.size());
        }
    };
    std::vector<std::thread> pool;
    const int nt = !info && argc > 3 ? atoi(argv[3]) : int(std::max(1u, std::thread::hardware_concurrency() - 1));
    for (int i = 0; i < nt; ++i) pool.emplace_back(work);
    for (auto &t : pool) t.join();
    if (bad) return 1;
    if (info) return 0;

    std::sort(entries.begin(), entries.end(), [](const KrrHdEntry &a, const KrrHdEntry &b) {
        return a.set != b.set ? a.set < b.set : a.texture != b.texture ? a.texture < b.texture : a.palette < b.palette; });
    KrrHdHeader h{};
    memcpy(h.magic, KRR_HD_MAGIC, 8);
    h.images = uint32_t(src.size()); h.entries = uint32_t(entries.size()); h.sets = KRR_SETS;
    uint64_t at = sizeof h + src.size() * sizeof(KrrHdImage) + entries.size() * sizeof(KrrHdEntry);
    for (Src &s : src) { at = (at + 4095) & ~4095ull; s.info.offset = at; at += s.info.size; }
    h.file_size = at;
    const std::string tmp = std::string(argv[2]) + ".part";
    FILE *f = fopen(tmp.c_str(), "wb");
    if (!f) { perror(tmp.c_str()); return 1; }
    fwrite(&h, sizeof h, 1, f);
    for (Src &s : src) fwrite(&s.info, sizeof s.info, 1, f);
    fwrite(entries.data(), sizeof entries[0], entries.size(), f);
    for (Src &s : src) {
        static const uint8_t pad[4096] = {};
        const uint64_t now = uint64_t(ftello(f));
        fwrite(pad, 1, size_t(s.info.offset - now), f);
        fwrite(s.data.data(), 1, s.data.size(), f);
    }
    if (ferror(f) || fclose(f) || rename(tmp.c_str(), argv[2])) { perror("tulis"); return 1; }
    printf("%s: %.1f MB\n", argv[2], double(at) / 1048576);
    return 0;
}
