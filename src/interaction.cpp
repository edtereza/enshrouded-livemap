#include "interaction.h"
#include "memory.h"

namespace livemap {
bool read_interaction(uintptr_t event, uintptr_t sp, uintptr_t bp, bool december, Interaction& out) {
    Interaction value;
    uintptr_t offer = 0, accessor = 0;
    if (!read_u32(event + 0xc, value.entity) || !read_u32(event + 8, value.guest) ||
        !read_ptr(sp + 0x38, offer) || !read_u32(offer + 0x10, value.verb) ||
        !read_ptr(bp + (december ? 0x7410 : 0x7450), value.system) ||
        !read_ptr(december ? bp - 0x10 : bp + 0x38, accessor) || !read_u16(accessor, value.offer_index)) return false;
    if (!december && !read_ptr(sp + 0x48, value.record)) return false;
    out = value;
    return true;
}
}
