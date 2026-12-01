#include <windows.h>
#include <safetyhook.hpp>
#include <array>
#include <cstdio>
#include <cstdint>

extern "C" uintptr_t registry_fixture(uintptr_t, const uintptr_t*, uintptr_t, uintptr_t);

namespace {
using Fn = uintptr_t (*)(uintptr_t, const uintptr_t*, uintptr_t, uintptr_t);
Fn original = nullptr;
unsigned entry_calls = 0, body_calls = 0;
bool args_ok = true;
uintptr_t wanted_name = 0;
uintptr_t entry(uintptr_t a, const uintptr_t* b, uintptr_t c, uintptr_t d) {
    ++entry_calls;
    return original(a, b, c, d);
}
void body(SafetyHookContext& ctx) {
    ++body_calls;
    args_ok &= ctx.rcx == 11 && ctx.rdx == wanted_name && ctx.r8 == 33 && ctx.r9 == 44;
}
}

int main() {
    auto* memory = reinterpret_cast<unsigned char*>(&registry_fixture);
    std::array<uintptr_t,2> name{123, 15};
    wanted_name = reinterpret_cast<uintptr_t>(name.data());
    for (bool entry_first : {true, false}) {
        auto fn = reinterpret_cast<Fn>(memory);
        SafetyHookInline first;
        SafetyHookMid second;
        if (entry_first) {
            first = safetyhook::create_inline(fn, entry);
            original = first.original<Fn>();
            second = safetyhook::create_mid(memory + 16, body);
        } else {
            second = safetyhook::create_mid(memory + 16, body);
            first = safetyhook::create_inline(fn, entry);
            original = first.original<Fn>();
        }
        if (!first || !second || fn(11, name.data(), 33, 44) != 33 || !args_ok) return 2;
    }
    if (entry_calls != 2 || body_calls != 2) return 3;
    std::puts("Registry entry detour and Livemap body hook coexist in both installation orders: OK");
}
