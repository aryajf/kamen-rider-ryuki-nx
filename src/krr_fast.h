/* Jalur cepat untuk kode game hasil terjemahan (hanya generated/, bukan BIOS).
 * Disisipkan setelah psx_runtime.h oleh tools/fast_path.sh.
 *
 * Emulator aslinya meniru pipeline R3000A per instruksi dan memeriksa belasan
 * fitur debug di setiap load, store, dan cabang. Ryuki terkunci ke VSync, jadi
 * yang diperlukan hanya jumlah siklus yang masuk akal dan perangkat yang
 * dilayani tepat waktu:
 *   instruksi 1 siklus, load 6 siklus (loop tunggu PsyQ tetap selama aslinya),
 *   cache instruksi dan tunggu GTE/mul/div tidak dihitung.
 * Interupsi diperiksa di cabang yang sama seperti aslinya, tetapi jalur
 * lengkapnya hanya diambil saat ada tenggat perangkat, interupsi menunggu, atau
 * loop yang mungkin sedang menunggu (idle-skip). */
#pragma once
#include <string.h>
#include "psx_cyc.h"
#include "psx_memory.h"

extern uint32_t i_stat, i_mask;
extern uint64_t g_guest_store_count;
extern uint32_t g_guest_last_store_addr, g_guest_last_store_val;
extern uint32_t krr_edge_pc;
extern uint64_t krr_edge_stores;
extern uint8_t *const krr_scratchpad;
extern int s_defer_switch_pending;
extern uint32_t psx_read_word(uint32_t);
extern uint16_t psx_read_half(uint32_t);
extern uint8_t psx_read_byte(uint32_t);

/* Kode hanya ada di EXE (sampai 0x75000) dan overlay 0x80088000. Store ke sana
 * lewat jalur lengkap, karena framework melacak kode yang ditimpa. */
#define KRR_EXE_END  0x75000u
#define KRR_OVL_BASE 0x88000u
#ifndef KRR_OVL_END
#define KRR_OVL_END  0xA8000u
#endif
#define KRR_LOAD_CYCLES 6u
/* VSync() PsyQ: loop tunggunya punya cabang di dalam (game.toml, idle_skip). */
#define KRR_VSYNC_PC(pc) ((uint32_t)((pc) - 0x80045E08u) < 0x220u)

#define KRR_LIKELY(x) __builtin_expect(!!(x), 1)

#define KRR_INLINE static inline __attribute__((always_inline))
KRR_INLINE const uint8_t *krr_read_at(uint32_t addr)
{
    uint32_t phys = addr & 0x1FFFFFFFu;
    if (KRR_LIKELY(phys < 0x00800000u && addr < 0xC0000000u)) return g_psx_ram + (phys & g_psx_ram_mask);
    if (phys - 0x1F800000u < 0x400u && addr < 0xA0000000u) return krr_scratchpad + (phys - 0x1F800000u);
    return NULL;
}
KRR_INLINE uint8_t *krr_write_at(uint32_t addr)
{
    uint32_t phys = addr & 0x1FFFFFFFu;
    if (KRR_LIKELY(phys < 0x00800000u && addr < 0xC0000000u)) {
        phys &= g_psx_ram_mask;
        if (KRR_LIKELY(phys >= KRR_OVL_END || phys - KRR_EXE_END < KRR_OVL_BASE - KRR_EXE_END)) return g_psx_ram + phys;
        return NULL;
    }
    if (phys - 0x1F800000u < 0x400u && addr < 0xA0000000u) return krr_scratchpad + (phys - 0x1F800000u);
    return NULL;
}
#define KRR_LOAD(name, type, slow) \
    KRR_INLINE type name(uint32_t addr) \
    { \
        type v; \
        const uint8_t *p = krr_read_at(addr); \
        g_psx_cyc_batch += KRR_LOAD_CYCLES; \
        if (!KRR_LIKELY(p)) return slow(addr); \
        memcpy(&v, p, sizeof v); \
        return v; \
    }
KRR_LOAD(krr_lw, uint32_t, psx_read_word)
KRR_LOAD(krr_lh, uint16_t, psx_read_half)
KRR_LOAD(krr_lb, uint8_t, psx_read_byte)

#define KRR_STORE(name, type, method, track) \
    KRR_INLINE void name(CPUState *cpu, uint32_t pc, uint32_t addr, type v) \
    { \
        uint8_t *p = krr_write_at(addr); \
        if (!KRR_LIKELY(p)) { g_debug_last_store_pc = pc; cpu->method(addr, v); return; } \
        g_guest_store_count++; \
        track \
        memcpy(p, &v, sizeof v); \
    }
KRR_STORE(krr_sw, uint32_t, write_word, g_guest_last_store_addr = addr; g_guest_last_store_val = v;)
KRR_STORE(krr_sh, uint16_t, write_half, g_guest_last_store_addr = 0xFFFFFFFFu;)
KRR_STORE(krr_sb, uint8_t, write_byte, g_guest_last_store_addr = 0xFFFFFFFFu;)

KRR_INLINE void krr_irq_at(CPUState *cpu, uint32_t pc)
{
    if (KRR_LIKELY(psx_cycle_count + g_psx_cyc_batch < psx_next_service_cycle && !(i_stat & i_mask) &&
                   (pc != krr_edge_pc || g_guest_store_count != krr_edge_stores) && !KRR_VSYNC_PC(pc) && !s_defer_switch_pending)) {
        krr_edge_pc = pc;
        krr_edge_stores = g_guest_store_count;
        return;
    }
    (psx_check_interrupts_at)(cpu, pc);
}

#undef  psx_cyc_step
#define psx_cyc_step(cpu, mask) ((void)(g_psx_cyc_batch += 1u))
#undef  psx_icache_fetch
#define psx_icache_fetch(cpu, addr) ((void)0)
#define psx_cyc_load_word(cpu, addr, rt, mask) krr_lw(addr)
#define psx_cyc_load_half(cpu, addr, rt, mask) krr_lh(addr)
#define psx_cyc_load_byte(cpu, addr, rt, mask) krr_lb(addr)
#define psx_cyc_lwc2_read(cpu, addr) krr_lw(addr)
#define psx_muldiv_set(cpu, latency) ((void)0)
#define psx_muldiv_stall(cpu) ((void)0)
#define psx_gte_stall(cpu) ((void)0)
#define psx_check_interrupts_at(cpu, pc) krr_irq_at(cpu, pc)
#undef  psx_slice_block
#define psx_slice_block(cpu, addr, cycles, fx) (0)
#define psx_cyc_bb_defer_begin() ((void)0)
#define psx_cyc_bb_defer_flush() ((void)0)
static inline void krr_no_cleanup(int *guard) { (void)guard; }
#define psx_cyc_bb_defer_cleanup krr_no_cleanup

/* Register GTE. Isi CPUState selalu sudah bentuk baku (setiap tulis dan setiap
 * perintah menormalkannya), jadi cukup register yang ditulis. Nomor register
 * konstan, jadi switch hilang saat kompilasi. FIFO layar dan warna terkemas
 * lewat fungsi aslinya. */
static inline __attribute__((always_inline)) void krr_gte_wd(CPUState *cpu, uint8_t reg, uint32_t val)
{
    switch (reg) {
    case 7: case 16: case 17: case 18: case 19: cpu->gte_data[reg] = val & 0xFFFFu; return;
    case 1: case 3: case 5: case 8: cpu->gte_data[reg] = (uint32_t)(int32_t)(int16_t)val; return;
    case 0: case 2: case 4: case 6: case 20: case 21: case 22: case 23: case 24: case 25: case 26: case 27:
        cpu->gte_data[reg] = val; return;
    default: gte_write_data(cpu, reg, val); return;
    }
}
static inline __attribute__((always_inline)) void krr_gte_wc(CPUState *cpu, uint8_t reg, uint32_t val)
{
    switch (reg) {
    case 4: case 12: case 20: case 26: case 27: case 29: case 30: cpu->gte_ctrl[reg] = (uint32_t)(int32_t)(int16_t)val; return;
    case 31: gte_write_ctrl(cpu, reg, val); return;
    default: cpu->gte_ctrl[reg] = val; return;
    }
}
#define gte_write_data(cpu, reg, val) krr_gte_wd(cpu, reg, val)
#define gte_write_ctrl(cpu, reg, val) krr_gte_wc(cpu, reg, val)
