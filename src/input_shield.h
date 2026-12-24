// While our text box is open, keys must not reach the game. ViceHook's blockGameInput is not enough under LMB: it reads the
// keyboard itself (GetAsyncKeyState, Raw Input) and hands keys and pads to the game through GameInput. Those few functions
// are replaced when the box opens and put back when it closes. Method and parts of the code from Kerosene (src/pads.cpp), MIT
// License, Copyright (c) 2026 ACDevkit and the Kerosene contributors: see THIRD-PARTY.txt.
#pragma once
#include <intrin.h>
namespace shield {
static volatile LONG64 g_until = 0;
static bool active() { return (LONG64)GetTickCount64() < g_until; }
static SHORT (WINAPI* o_async)(int) = 0; static SHORT (WINAPI* o_key)(int) = 0; static BOOL (WINAPI* o_board)(PBYTE) = 0;
static UINT (WINAPI* o_raw)(HRAWINPUT, UINT, LPVOID, PUINT, UINT) = 0;
static SHORT WINAPI h_async(int vk) { return active() ? 0 : o_async(vk); }
static SHORT WINAPI h_key(int vk) { return active() ? 0 : o_key(vk); }
static BOOL WINAPI h_board(PBYTE s) { BOOL r = o_board(s); if (r && s && active()) for (int i = 0; i < 256; i++) s[i] &= 0x7F; return r; }
static UINT WINAPI h_raw(HRAWINPUT h, UINT cmd, LPVOID data, PUINT size, UINT head) {  // a press becomes nothing; a release always passes
    UINT r = o_raw(h, cmd, data, size, head);
    if (cmd != RID_INPUT || !data || r == UINT(-1) || r < sizeof(RAWINPUTHEADER) || !active()) return r;
    RAWINPUT* in = (RAWINPUT*)data;
    if (in->header.dwType == RIM_TYPEKEYBOARD && r >= sizeof(RAWINPUTHEADER) + sizeof(RAWKEYBOARD)) {
        if (!(in->data.keyboard.Flags & RI_KEY_BREAK)) { in->data.keyboard.VKey = 0xFF; in->data.keyboard.MakeCode = 0; in->data.keyboard.Message = WM_NULL; }
    } else if (in->header.dwType == RIM_TYPEMOUSE && r >= sizeof(RAWINPUTHEADER) + sizeof(RAWMOUSE)) {
        in->data.mouse.usButtonFlags &= RI_MOUSE_LEFT_BUTTON_UP | RI_MOUSE_RIGHT_BUTTON_UP | RI_MOUSE_MIDDLE_BUTTON_UP | RI_MOUSE_BUTTON_4_UP | RI_MOUSE_BUTTON_5_UP;
        if (!(in->data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) in->data.mouse.lLastX = in->data.mouse.lLastY = 0;
    }
    return r;
}
// GameInput readings, for calls made by the game only
static u64 g_lo = 0, g_hi = 0;
static bool from_game(void* ret) { return (u64)ret >= g_lo && (u64)ret < g_hi; }
static unsigned (WINAPI* o_count)(void*) = 0; static unsigned (WINAPI* o_keys)(void*, unsigned, void*) = 0; static bool (WINAPI* o_pad)(void*, unsigned*) = 0;
static unsigned WINAPI h_count(void* s) { return from_game(_ReturnAddress()) && active() ? 0 : o_count(s); }
static unsigned WINAPI h_keys(void* s, unsigned n, void* out) { return from_game(_ReturnAddress()) && active() ? 0 : o_keys(s, n, out); }
static volatile LONG64 g_a = 0, g_b = 0;  // when a pad last had A / Cross and B / Circle down: once hidden from the game, nobody else can tell
static void saw(unsigned buttons) { const LONG64 now = (LONG64)GetTickCount64(); if (buttons & 4) InterlockedExchange64(&g_a, now); if (buttons & 8) InterlockedExchange64(&g_b, now); }
static bool WINAPI h_pad(void* s, unsigned* st) { bool g = from_game(_ReturnAddress()); bool r = o_pad(s, st); if (r && st && g && active()) { saw(st[0]); memset(st, 0, 28); } return r; }

struct Slot { void** at; void* mine; void** orig; const char* name; bool in; };
static Slot g_s[7]; static int g_n = 0;
static bool write(void** at, void* v) {
    DWORD old; if (!VirtualProtect(at, 8, PAGE_READWRITE, &old)) return false;
    InterlockedExchangePointer(at, v); VirtualProtect(at, 8, old, &old); return true;
}
static void add(void** at, void* mine, void** orig, const char* name) {
    for (int i = 0; i < g_n; i++) if (g_s[i].orig == orig) return;
    if (g_n < 7) { *orig = *at; g_s[g_n++] = {at, mine, orig, name, false}; }
}
static void find_layer() {  // the layer's .exe
    u8* b = (u8*)GetModuleHandleW(0); auto* nt = (IMAGE_NT_HEADERS64*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew);
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT]; if (!dir.VirtualAddress) return;
    for (auto* d = (IMAGE_IMPORT_DESCRIPTOR*)(b + dir.VirtualAddress); d->Name; d++) {
        if (_stricmp((char*)(b + d->Name), "user32.dll") || !d->OriginalFirstThunk) continue;
        auto* n = (IMAGE_THUNK_DATA64*)(b + d->OriginalFirstThunk); auto* f = (IMAGE_THUNK_DATA64*)(b + d->FirstThunk);
        for (; n->u1.AddressOfData; n++, f++) {
            if (IMAGE_SNAP_BY_ORDINAL64(n->u1.Ordinal)) continue;
            const char* s = ((IMAGE_IMPORT_BY_NAME*)(b + n->u1.AddressOfData))->Name; void** at = (void**)&f->u1.Function;
            if (!strcmp(s, "GetAsyncKeyState")) add(at, (void*)h_async, (void**)&o_async, s);
            else if (!strcmp(s, "GetKeyState")) add(at, (void*)h_key, (void**)&o_key, s);
            else if (!strcmp(s, "GetKeyboardState")) add(at, (void*)h_board, (void**)&o_board, s);
            else if (!strcmp(s, "GetRawInputData")) add(at, (void*)h_raw, (void**)&o_raw, s);
        }
    }
}
typedef HRESULT (WINAPI* GiCreate)(void**);
static GiCreate find_create(u8* b) {  // the game's import of GameInputCreate (the layer empties the import directory: found by the DLL name)
    auto* nt = (IMAGE_NT_HEADERS64*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew); const u32 size = nt->OptionalHeader.SizeOfImage;
    static const char N[] = "GameInput.dll"; auto* sec = IMAGE_FIRST_SECTION(nt);
    for (int k = 0; k < nt->FileHeader.NumberOfSections; k++) {
        u32 c = sec[k].Characteristics, va = sec[k].VirtualAddress; if ((c & IMAGE_SCN_MEM_EXECUTE) || !(c & IMAGE_SCN_MEM_READ) || va >= size) continue;
        u8* lo = b + va; size_t len = std::min<size_t>(sec[k].Misc.VirtualSize, size - va);
        for (size_t i = 0; i + sizeof N <= len; i++) {
            if (lo[i] != 'G' || memcmp(lo + i, N, sizeof N)) continue;
            u32 rva = u32(lo + i - b);
            for (size_t j = 12; j + 8 <= len; j += 4) {
                if (*(u32*)(lo + j) != rva) continue;
                u32 ft = *(u32*)(lo + j + 4); if (!ft || ft >= size) continue;
                u64 fn = *(u64*)(b + ft); if (fn && (fn < (u64)b || fn >= (u64)b + size) && !(fn >> 63)) return (GiCreate)fn;
            }
        }
    }
    return 0;
}
static void find_gameinput(u8* game) {
    static void* input = 0; static bool looked = false; static GiCreate create = 0;
    if (!looked) { looked = true; auto* nt = (IMAGE_NT_HEADERS64*)(game + ((IMAGE_DOS_HEADER*)game)->e_lfanew); g_lo = (u64)game; g_hi = g_lo + nt->OptionalHeader.SizeOfImage; create = find_create(game); }
    if (!create || (o_keys && o_pad)) return;
    if (!input && (FAILED(create(&input)) || !input)) { input = 0; return; }
    void** iv = *(void***)input;
    for (int k = 0; k < 2; k++) {
        if (k ? o_pad != 0 : o_keys != 0) continue;
        void* rd = 0; if (FAILED(((HRESULT (WINAPI*)(void*, unsigned, void*, void**))iv[4])(input, k ? 0x40000u : 0x10u, 0, &rd)) || !rd) continue;
        void** v = *(void***)rd;
        if (k) add(&v[22], (void*)h_pad, (void**)&o_pad, "pad");
        else { add(&v[14], (void*)h_count, (void**)&o_count, "keys (count)"); add(&v[15], (void*)h_keys, (void**)&o_keys, "keys"); }
        ((ULONG (WINAPI*)(void*))v[2])(rd);
    }
}
static int up(u8* game) {  // when the box opens; the number of functions replaced
    __try { find_layer(); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    __try { find_gameinput(game); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    int n = 0;
    for (int i = 0; i < g_n; i++) __try {
        Slot& s = g_s[i];
        if (!s.in) { void* now = *s.at; if (now != s.mine) { *s.orig = now; s.in = write(s.at, s.mine); } }
        n += s.in;
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return n;
}
static void hold(unsigned ms) { InterlockedExchange64(&g_until, (LONG64)GetTickCount64() + ms); }
static void down() {  // put back; if someone hooked on top of us, we stay underneath and only pass calls on
    for (int i = 0; i < g_n; i++) __try { Slot& s = g_s[i]; if (s.in && *s.at == s.mine && write(s.at, *s.orig)) s.in = false; } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
}
