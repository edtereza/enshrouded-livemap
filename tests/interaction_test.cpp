#include "interaction.h"
#include <array>
#include <cstring>
#include <cstdio>

int main() {
    alignas(8) std::array<unsigned char, 0x7600> frame{};
    alignas(8) std::array<unsigned char, 0x38> offer{};
    alignas(8) std::array<unsigned char, 0x18> event{};
    uint16_t index = 117;
    const uintptr_t sp = reinterpret_cast<uintptr_t>(frame.data());
    const uintptr_t bp = sp + 0x80;
    const auto put = [](uintptr_t at, auto value) { std::memcpy(reinterpret_cast<void*>(at), &value, sizeof value); };
    put(reinterpret_cast<uintptr_t>(event.data()) + 8, uint32_t{41});
    put(reinterpret_cast<uintptr_t>(event.data()) + 12, uint32_t{99});
    put(reinterpret_cast<uintptr_t>(offer.data()) + 16, uint32_t{1317200649});
    put(sp + 0x38, reinterpret_cast<uintptr_t>(offer.data()));
    put(sp + 0x48, uintptr_t{0x123400});
    put(bp + 0x7450, uintptr_t{0x456700});
    put(bp + 0x38, reinterpret_cast<uintptr_t>(&index));
    livemap::Interaction result;
    if (!livemap::read_interaction(reinterpret_cast<uintptr_t>(event.data()), sp, bp, false, result) ||
        result.entity != 99 || result.guest != 41 || result.verb != 1317200649 || result.offer_index != index ||
        result.record != 0x123400 || result.system != 0x456700) return 1;
    // Deliberately poison the legacy slots. The new layout must not read them.
    put(bp + 0x38, uintptr_t{0});
    put(sp + 0x48, uintptr_t{0});
    put(bp + 0x7410, uintptr_t{0x789a00});
    put(bp - 0x10, reinterpret_cast<uintptr_t>(&index));
    if (!livemap::read_interaction(reinterpret_cast<uintptr_t>(event.data()), sp, bp, true, result) ||
        result.entity != 99 || result.guest != 41 || result.verb != 1317200649 || result.offer_index != index ||
        result.record != 0 || result.system != 0x789a00) return 2;
    if (livemap::read_interaction(0, sp, bp, true, result)) return 3;
    put(bp - 0x10, uintptr_t{0});
    if (livemap::read_interaction(reinterpret_cast<uintptr_t>(event.data()), sp, bp, true, result)) return 4;
    std::puts("Legacy and SVN 1313305 interaction frames: OK");
}
