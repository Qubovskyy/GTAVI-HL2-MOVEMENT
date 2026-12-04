// The game's own first-person view, switched on while HL2 movement is (the same way as GTAVI-FPP does it).
// The follow camera has view modes; mode 2 is first person at eye level. The current mode is +0x98 of a camera
// settings record the game keeps in a hash table; the game's "is the view first person" check says where.
#pragma once
#include <cstdint>
#include <string>

#include "viloader.hpp"

namespace first_person {

// `push...; call view_settings; mov ebp, [rax+98h]; mov rsi, rax; call camera_manager; cmp byte [rax+0BEEh], 1`.
constexpr const char* FP_CHECK = "56 57 55 53 48 83 EC 28 E8 ?? ?? ?? ?? 8B A8 98 00 00 00 48 89 C6 E8 ?? ?? ?? ?? "
                                 "80 B8 EE 0B 00 00 01";
constexpr uintptr_t VIEW_MODE = 0x98;
constexpr int32_t FIRST_PERSON = 2;

// The record's lookup, redone with safe reads: a hash table of 16-slot groups (16 control bytes, then 16 {key,
// value} pairs, 0x110 bytes) starting at group `start`.
struct Lookup {
    uintptr_t h2 = 0, size = 0, table = 0;
    uint32_t start = 0, key = 0;
};
inline Lookup lookup;
inline uintptr_t held = 0;  // the record whose mode is ours
inline int32_t saved = 0;   // the game's mode before

inline uintptr_t record() {
    auto h2 = vi::read<uint8_t>(lookup.h2);
    auto size = vi::read<uint32_t>(lookup.size);
    auto table = vi::read<uintptr_t>(lookup.table);
    if (!h2 || !size || !table || !*table || *size == 0 || (*size & (*size - 1)) != 0) return 0;
    for (uint32_t probe = 0, g = lookup.start; probe < *size; probe++, g++) {
        g &= *size - 1;
        uintptr_t group = *table + static_cast<uintptr_t>(g) * 0x110;
        for (int k = 0; k < 16; k++) {
            auto control = vi::read<uint8_t>(group + k);
            if (!control) return 0;
            if (*control != *h2 || vi::read<uint32_t>(group + 0x10 + k * 16) != lookup.key) continue;
            return vi::read<uintptr_t>(group + 0x18 + k * 16).value_or(0);
        }
    }
    return 0;
}

// Finds the lookup from the game's check: `vpbroadcastb xmm0, [h2]; mov edx, [size]; mov rax, [table];
// mov ecx, start; ...; cmp dword [r8+r11], key`. False if this build has another shape.
inline bool init() {
    auto check = vi::find(FP_CHECK);
    if (!check) return false;
    uintptr_t fn = vi::rip_relative(*check + 8, 1, 5).value_or(0);
    auto code = [&](size_t at) { return vi::read<uint8_t>(fn + at).value_or(0); };
    if (code(0) == 0xE9) fn = vi::rip_relative(fn, 1, 5).value_or(0);  // a jmp to the lookup
    if (code(0) != 0xC4 || code(4) != 0x05 || code(9) != 0x8B || code(15) != 0x48 || code(17) != 0x05 || code(22) != 0xB9)
        return false;
    lookup.h2 = vi::rip_relative(fn, 5, 9).value_or(0);
    lookup.size = vi::rip_relative(fn + 9, 2, 6).value_or(0);
    lookup.table = vi::rip_relative(fn + 15, 3, 7).value_or(0);
    lookup.start = vi::read<uint32_t>(fn + 23).value_or(0);
    for (size_t at = 27; at < 0x80; at++) {
        if (code(at) == 0x43 && code(at + 1) == 0x81 && code(at + 2) == 0x3C && code(at + 3) == 0x18) {
            lookup.key = vi::read<uint32_t>(fn + at + 4).value_or(0);
            return true;
        }
    }
    return false;
}

inline void set_mode(uintptr_t rec, int32_t mode) { vi::api()->write_memory(vi::api(), rec + VIEW_MODE, &mode, 4); }

// Every frame: `on` keeps the view in first person, off gives the game its mode back once.
inline void keep(bool on) {
    uintptr_t rec = lookup.table ? record() : 0;
    if (held && (!on || rec != held)) {
        if (vi::read<int32_t>(held + VIEW_MODE)) set_mode(held, saved);
        held = 0;
    }
    if (!on || !rec) return;
    auto mode = vi::read<int32_t>(rec + VIEW_MODE);
    if (!mode) return;
    if (!held) held = rec, saved = *mode;
    if (*mode != FIRST_PERSON) set_mode(rec, FIRST_PERSON);
}

}  // namespace first_person
