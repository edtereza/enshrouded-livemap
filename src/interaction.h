#pragma once
#include <cstdint>

namespace livemap {
struct Interaction {
    uint32_t entity = 0, guest = 0, verb = 0;
    uint16_t offer_index = 0;
    uintptr_t record = 0, system = 0;
};
// The accepted event is in rdi on older builds, rcx on SVN 1313305.
// December's record must subsequently be resolved by the verified game lookup.
bool read_interaction(uintptr_t event, uintptr_t sp, uintptr_t bp, bool december, Interaction& out);
}
