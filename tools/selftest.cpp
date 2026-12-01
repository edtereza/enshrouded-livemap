// Offline check: maps an enshrouded_server.exe from disk (without running it) and runs the same
// build check and pattern search the DLL runs inside the server.
//
// Usage: livemap_selftest <path\to\enshrouded_server.exe>
// Exit code 0 = the mod would hook this build, 1 = it would stay inactive, 2 = usage/load error.
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "scan.h"

int wmain(int argc, wchar_t** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: livemap_selftest <path\\to\\enshrouded_server.exe>\n");
        return 2;
    }
    HMODULE image = LoadLibraryExW(argv[1], nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (image == nullptr) {
        std::fprintf(stderr, "could not map %ls (error %lu)\n", argv[1], GetLastError());
        return 2;
    }
    auto base = reinterpret_cast<const uint8_t*>(image);
    livemap::Targets t;
    std::string error;
    if (!livemap::find_targets(base, t, error)) {
        std::printf("INACTIVE: %s\n", error.c_str());
        return 1;
    }
    const bool october_hotfix = std::strcmp(t.build, "26083076") == 0;
    const bool december = std::strcmp(t.build, "27054986") == 0 || std::strcmp(t.build, "27054636") == 0;
    const bool client = std::strcmp(t.build, "26430625") == 0 || std::strcmp(t.build, "27054636") == 0;
    const bool november = december || client || std::strcmp(t.build, "26430253") == 0;
    std::printf("server build %s\n", t.build);
    struct Site {
        const char* name;
        uintptr_t at;
        uintptr_t expected;
    };
    const Site sites[] = {
        {"player_table", t.player_table, december ? (client ? 0xe821f0ULL : 0x7c91d0ULL) : client ? 0xe627e0ULL : november ? 0x7bed90ULL : october_hotfix ? 0x7b5800ULL : 0x7b34c0ULL},
        {"movement", t.movement, december ? (client ? 0x285fcaULL : 0x9685aULL) : client ? 0x283b2aULL : november ? 0x9581aULL : october_hotfix ? 0x91d2aULL : 0x90e7aULL},
        {"daytime", t.daytime, december ? (client ? 0xee1c12ULL : 0x97b3d2ULL) : client ? 0xec1dc2ULL : november ? 0x969c62ULL : october_hotfix ? 0x95f842ULL : 0x95d1f2ULL},
        {"registry", t.registry, december ? (client ? 0x9e8f00ULL : 0x682370ULL) : client ? 0x9e2790ULL : november ? 0x67e730ULL : october_hotfix ? 0x677250ULL : 0x675e20ULL},
        {"mining", t.mining, november ? 0 : october_hotfix ? 0x2245a8ULL : 0x2236f8ULL},
        {"chest", t.chest, december ? (client ? 0x2aaf72ULL : 0xa7082ULL) : client ? 0x2a831aULL : november ? 0xa578aULL : october_hotfix ? 0xa1afaULL : 0xa0c4aULL},
        {"entity_lookup", t.interaction_entity_lookup, december ? (client ? 0x9b8d10ULL : 0x652070ULL) : 0},
        {"bases", t.bases, december ? (client ? 0x3324b0ULL : 0xf0310ULL) : client ? 0x32e700ULL : november ? 0xee3f0ULL : october_hotfix ? 0xea090ULL : 0xe91e0ULL},
        {"chat_post", t.chat_post, december ? (client ? 0xe8db80ULL : 0x9264d0ULL) : client ? 0xe6e1c0ULL : november ? 0x9151f0ULL : october_hotfix ? 0x90b330ULL : 0x908ce0ULL},
        {"player_death", t.player_death, december ? (client ? 0x237a90ULL : 0x53290ULL) : client ? 0x2355f0ULL : november ? 0x52430ULL : october_hotfix ? 0x4ee70ULL : 0x4dfc0ULL},
    };
    bool ok = true;
    for (const auto& s : sites) {
        uintptr_t rva = s.at ? s.at - reinterpret_cast<uintptr_t>(base) : 0;
        ok = ok && rva == s.expected;
        std::printf("%-13s rva 0x%llx%s\n", s.name, static_cast<unsigned long long>(rva),
                    rva == s.expected ? "" : "  (UNEXPECTED)");
    }
    if (november) {
        livemap::ChatSites chat;
        const auto image_base = reinterpret_cast<uintptr_t>(base);
        const uintptr_t join = december ? (client ? 0xe833f2 : 0x7ca3d2) : (client ? 0xe639e2 : 0x7bff92);
        const bool chat_ok = livemap::find_chat_sites(base, chat) &&
                             chat.join_call == image_base + join && chat.join_after == image_base + join + 5 &&
                             chat.chat_post == t.chat_post && !chat.shared;
        std::printf("chat join      %s (call 0x%llx, after 0x%llx)\n", chat_ok ? "OK" : "UNEXPECTED",
                    static_cast<unsigned long long>(chat.join_call ? chat.join_call - image_base : 0),
                    static_cast<unsigned long long>(chat.join_after ? chat.join_after - image_base : 0));
        ok = ok && chat_ok;
    }
    ok = ok && t.movement_entity_table_offset == (december ? 0x838 : november ? 0x830 : 0x828) &&
         t.legacy_knowledge_map == !november && t.local_game == client;
    // Reproduce a mod detouring the registry entry in a non-executable image copy.
    // The body hook must remain discoverable; arbitrary missing body bytes must fail.
    const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    std::vector<uint8_t> copy(nt->OptionalHeader.SizeOfImage);
    std::memcpy(copy.data(), base, nt->OptionalHeader.SizeOfHeaders);
    const auto sections = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        if (std::memcmp(sections[i].Name, ".text", 5) == 0)
            std::memcpy(copy.data() + sections[i].VirtualAddress, base + sections[i].VirtualAddress, sections[i].Misc.VirtualSize);
    }
    const auto registry_rva = t.registry - reinterpret_cast<uintptr_t>(base);
    std::memset(copy.data() + registry_rva - 16, 0x90, 16);
    copy[registry_rva - 16] = 0xe9;
    livemap::Targets shared;
    const bool shared_ok = livemap::find_targets(copy.data(), shared, error) &&
        shared.registry - reinterpret_cast<uintptr_t>(copy.data()) == registry_rva;
    copy[registry_rva] = 0xcc;
    livemap::Targets damaged;
    const bool damaged_ok = !livemap::find_targets(copy.data(), damaged, error);
    std::printf("registry with entry detour %s; damaged body rejected %s\n", shared_ok ? "OK" : "FAIL", damaged_ok ? "OK" : "FAIL");
    ok = ok && shared_ok && damaged_ok;
    std::printf(ok ? "OK: all expected hook sites found\n" : "FAIL: unexpected hook or layout\n");
    return ok ? 0 : 1;
}
