#version 460
/* Poligon bertekstur HD (BC7 + mipmap). Bit 15 (STP) dari alpha gambar HD. */
layout(std140, binding = 0) uniform U {
    vec4  xf;    /* shift, x offset, x half extent, scale */
    ivec4 key;   /* semipass / stp pass, set-mask, tepi halus (campur alpha), 1 = gambar punya alpha */
    ivec4 twin;  /* texture window: mask x, mask y, offset x, offset y */
    ivec4 rect;
    ivec4 src;   /* ukuran gambar HD */
    vec4  uv;
    vec4  clampr;
    vec4  hd;    /* asal uv gambar, 1 / ukuran aslinya dalam teksel */
} u;
layout(location = 0) noperspective in vec2 v_uv;
layout(location = 1) noperspective in vec4 v_col;
layout(location = 2) flat in ivec4 v_page;
layout(location = 3) flat in ivec4 v_limits;
layout(location = 4) flat in ivec4 v_mode;
layout(location = 5) smooth in vec2 v_uv_p;
layout(binding = 0) uniform usampler2D u_vram;
layout(binding = 1) uniform sampler2D u_hd;
layout(location = 0) out vec4 frag;
int vram_at(int x, int y) { return int(texelFetch(u_vram, ivec2(x & 1023, y & 511), 0).r); }
ivec2 wrap_uv(ivec2 p) {
    p &= 255;
    if ((u.twin.x | u.twin.y) != 0) return (p & ~(u.twin.xy * 8)) | ((u.twin.zw & u.twin.xy) * 8);
    return clamp(p, v_limits.xy, v_limits.zw);
}
int fetch_texel(ivec2 p) {
    p = wrap_uv(p);
    if (v_mode.x == 0) {
        int px = vram_at(v_page.x + (p.x >> 2), v_page.y + p.y);
        return vram_at(v_page.z + ((px >> ((p.x & 3) * 4)) & 0xF), v_page.w);
    } else if (v_mode.x == 1) {
        int px = vram_at(v_page.x + (p.x >> 1), v_page.y + p.y);
        return vram_at(v_page.z + ((px >> ((p.x & 1) * 8)) & 0xFF), v_page.w);
    }
    return vram_at(v_page.x + p.x, v_page.y + p.y);
}
void main() {
    vec2 uv = (v_mode.z != 0) ? v_uv_p : v_uv;
    vec2 size = vec2(u.src.xy);
    vec2 dx = dFdx(uv) * u.hd.zw, dy = dFdy(uv) * u.hd.zw;
    vec2 q;
    if ((u.twin.x | u.twin.y) != 0) {
        q = vec2(wrap_uv(ivec2(floor(uv)))) + fract(uv);
    } else {
        /* Setengah teksel dari mip yang dipakai, supaya tetangga di atlas tidak ikut. */
        vec2 margin = 0.5 * max(vec2(1.0), max(abs(dx), abs(dy)) * size) / (size * u.hd.zw);
        vec2 lo = vec2(v_limits.xy) + margin, hi = vec2(v_limits.zw) + 1.0 - margin;
        q = clamp(uv, min(lo, hi), max(lo, hi));
    }
    /* Turunan implisit jauh lebih murah daripada textureGrad, yang hanya perlu
     * kalau texture window memutus uv. Diambil sebelum cabang di bawah. */
    vec2 at = (q - u.hd.xy) * u.hd.zw;
    vec4 c = (u.twin.x | u.twin.y) != 0 ? textureGrad(u_hd, at, dx, dy) : texture(u_hd, at);
    /* Poligon yang melewati tepi gambar HD: di luar gambar memakai teksel asli. */
    vec2 in_img = (floor(q) - u.hd.xy) * u.hd.zw;
    if (any(lessThan(in_img, vec2(0.0))) || any(greaterThanEqual(in_img, vec2(1.0) - u.hd.zw * 0.5))) {
        int t = fetch_texel(ivec2(floor(uv)));
        if (t == 0) discard;
        if (u.key.x == 1 && (t >> 15) == 1) discard;
        if (u.key.x == 2 && (t >> 15) == 0) discard;
        vec3 o = vec3(t & 31, (t >> 5) & 31, (t >> 10) & 31) / 31.0;
        if (v_mode.y == 0) o = clamp(o * v_col.rgb * 2.0, 0.0, 1.0);
        frag = vec4(o, (u.key.z != 0 || (t >> 15) == 1 || u.key.y == 1) ? 1.0 : 0.0);
        return;
    }
    /* Aturan Beetle PSX HW (rhi_tt.c, convert_tri_to_psx_into), tempat paket ini
     * dibuat: alpha 0 = kosong, 255 = padat walaupun poligonnya tembus pandang,
     * di antaranya = teksel yang dicampur (bit 15). Teksel asli tidak dipakai:
     * teks terjemahan bentuknya tidak sama dengan huruf aslinya. */
    int stp = 0;
    if (u.key.w != 0) {
        if (c.a < (u.key.z != 0 ? 0.02 : 0.25)) discard;
        if (u.key.x != 0 && c.a < 0.99) {
            /* Alpha yang sudah disaring tidak membedakan tepi huruf dari daerah
             * tembus pandang, jadi jenisnya dibaca dari gambar ukuran penuh. */
            float a = texelFetch(u_hd, ivec2(at * size), 0).a;
            if (a < 0.02) discard;
            stp = a < 0.99 ? 1 : 0;
        }
    }
    if (u.key.x == 1 && stp == 1) discard;
    if (u.key.x == 2 && stp == 0) discard;
    vec3 rgb = c.rgb;
    /* Poligon aditif: di PS1 warna pengali 0 berarti tidak terlihat, bukan hitam.
     * Teksel padat paket ini tidak aditif, jadi gelapnya dijadikan tembus pandang
     * (teks bantuan di pilih karakter memudar masuk dan keluar dengan cara ini). */
    float fade = 1.0;
    if (v_mode.y == 0) {
        vec3 tint = v_col.rgb * 2.0;
        if (u.key.z == 2) {
            fade = min(max(tint.r, max(tint.g, tint.b)), 1.0);
            if (fade < 0.004) discard;
            tint /= fade;
        }
        rgb = clamp(rgb * tint, 0.0, 1.0);
    }
    /* Paket ini menandai teksel campur dengan alpha 127. Di poligon padat teksel
     * itu tetap padat, jadi hanya di bawahnya alpha berarti tepi yang halus. */
    if (u.key.z != 0) frag = vec4(rgb, u.key.x == 0 ? min(c.a * 2.05, 1.0) : c.a * fade);
    else frag = vec4(rgb, (stp == 1 || u.key.y == 1) ? 1.0 : 0.0);
}
