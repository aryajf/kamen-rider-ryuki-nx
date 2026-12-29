#!/usr/bin/env bash
# Memasang jalur cepat (src/krr_fast.h) di hasil terjemahan: menyertakan
# headernya dan mengganti store tiga langkah dengan krr_sw/krr_sh/krr_sb.
# Dipanggil generate.sh; aman diulang.
set -euo pipefail
cd "${1:?folder generated}"
files=(SLPS_034.95_full_*.c overlays_static_0*.c)
sed -i -E 's/g_debug_last_store_pc = (0x[0-9A-F]+u); psx_store_cycle_barrier\(\); cpu->write_word\(/krr_sw(cpu, \1, /
s/g_debug_last_store_pc = (0x[0-9A-F]+u); psx_store_cycle_barrier\(\); cpu->write_half\(/krr_sh(cpu, \1, /
s/g_debug_last_store_pc = (0x[0-9A-F]+u); psx_store_cycle_barrier\(\); cpu->write_byte\(/krr_sb(cpu, \1, /
s/g_debug_last_store_pc = (0x[0-9A-F]+u); (\{.*)psx_store_cycle_barrier\(\); cpu->write_word\(/\2krr_sw(cpu, \1, /' "${files[@]}"
for f in SLPS_034.95_decls.h overlays_static_0*.c; do
    grep -q krr_fast.h "$f" || sed -i '0,/^#include "psx_runtime.h"/s//#include "psx_runtime.h"\n#include "krr_fast.h"/' "$f"
done
grep -q krr_game_step SLPS_034.95_dispatch.c || cat >> SLPS_034.95_dispatch.c <<'C'

/* tools/fast_path.sh: one step of the call chain in dirty_ram_interp.c
 * (krr_chain). 0 = not a compiled entry, take the full path. */
int krr_game_step(CPUState *cpu, uint32_t addr)
{
    extern uint32_t krr_text_epoch;
    extern int krr_text_clean(const uint32_t *lo_len_pairs, uint32_t count);
    extern int psx_vsync_query_hle_try(CPUState *cpu, uint32_t addr);
    static uint32_t clean_at[sizeof k_psx_game_dispatch / sizeof k_psx_game_dispatch[0]];
    const PsxGameDispatchEntry *entry = psx_game_find_entry(addr);
    if (!entry || !entry->range_count) return 0;
    if (clean_at[entry - k_psx_game_dispatch] != krr_text_epoch) {
        const uint32_t *ranges = &k_psx_game_code_ranges[entry->range_index].lo;
        if (krr_text_clean(ranges, entry->range_count)) clean_at[entry - k_psx_game_dispatch] = krr_text_epoch;
        else if (!dirty_ram_text_native_ok_ranges_from(ranges, entry->range_count, addr)) return 0;
    }
    cpu->pc = entry->resume_pc;
    if (!psx_vsync_query_hle_try(cpu, addr)) entry->fn(cpu);
    return 1;
}
C
grep -q 'krr_sw(' SLPS_034.95_full_00.c && grep -q krr_fast.h SLPS_034.95_decls.h
echo "jalur cepat: $(cat "${files[@]}" | grep -c 'krr_s[whb](') store, sisa $(cat "${files[@]}" | grep -c 'psx_store_cycle_barrier();' || true)"
