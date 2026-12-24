// RENAME with a free text. The game keeps a name as a 32-bit text label, never as text. So a typed name gets a label of ours
// (0x5AFC0001, 0x5AFC0002...: a new one each time, so that an older save keeps its own names), saved by the game like its own;
// the text is in saved_outfits_names.txt. The game finds every text with one function, called from two places: there we answer
// for our labels. (ViceHook's textLabelSet only replaces texts the game already has: a new label stayed blank.)
// The RENAME button (script "shared", g_ren in sites.h) asks us through a native instead of opening the list of ready-made names:
//   REN_ASK, then the character, then the item of the row: opens the box; REN_WAIT, every 100 ms: still open?; REN_DRAW: redraw?
#pragma once
#include "input_shield.h"
#include <vector>
#include <string>
#include <cmath>
namespace ren {
static const u32 KEY = 0x5AFC0000, GENERIC = 0xCBE62F7C;  // GENERIC: "Outfit", shown with the number + 1
static const int MAXLEN = 24;
static const u64 R_SETNAME = 0x27C4DA0, R_SETNUM = 0x27C4F50;  // (character, slot, value)
static const u8 S_SET[7] = {0x56,0x57,0x53,0x85,0xC9,0x0F,0x84};
typedef void (*SetCase)(u32, u32, u32);
typedef void (*KeyFn)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
struct VhPad { WORD buttons; BYTE leftTrigger, rightTrigger; SHORT thumbLX, thumbLY, thumbRX, thumbRY; };  // ViceHook's
static struct {
    void (*scriptRegister)(HMODULE, void (*)()); void (*scriptWait)(DWORD); void (*keyboardHandlerRegister)(KeyFn); void (*blockGameInput)(uint32_t);
    void (*drawRect)(float, float, float, float, uint32_t); void (*drawText)(const char*, float, float, float, uint32_t, int); float (*getTextWidth)(const char*, float);
    int (*textLabelGet)(uint32_t, char*, int);
    void (*nativeInit)(uint64_t); uint64_t* (*nativeCall)();  // may be missing: the box is then in English
    int (*createFont)(const char*, int, BOOL); void (*drawTextFont)(const char*, float, float, float, uint32_t, int, int); float (*getTextWidthFont)(const char*, float, int);  // may be missing: ViceHook's plain font
    BOOL (*getPadState)(VhPad*);  // may be missing: the other two readings stay
    void (*drawPoly)(const float*, int, uint32_t);  // may be missing: square keys
} V;
bool g_on = true; static HMODULE g_self = 0;
static volatile LONG g_ready = 0;  // ViceHook runs our loop: the box can open

// ---- names file ----
struct Name { u32 key; std::string text; };
static std::vector<Name> g_names; static u32 g_next = KEY + 1;
static std::string utf8(const std::wstring& w) { char b[256]; int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), b, 255, 0, 0); return std::string(b, std::max(0, n)); }
static std::wstring wide(const std::string& s) { wchar_t b[256]; int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), b, 255); return std::wstring(b, std::max(0, n)); }
static bool allowed(wchar_t c) { return c >= 32 && c != 127 && !(c >= 0x80 && c < 0xA0) && !(c >= 0xD800 && c < 0xE000) && c < 0xFFF0 && !wcschr(L"~<>{}\\%", c); }  // the rest could be read as formatting
static std::wstring clean(std::wstring w) {
    std::wstring r; for (wchar_t c : w) if (allowed(c) && r.size() < MAXLEN) r += c;
    while (!r.empty() && r.back() == L' ') r.pop_back(); while (!r.empty() && r[0] == L' ') r.erase(0, 1); return r;
}
static void file(char* f) { snprintf(f, MAX_PATH, "%ssaved_outfits_names.txt", g_dir); }
static void load() {
    char f[MAX_PATH], l[600]; file(f); FILE* i = fopen(f, "rb"); if (!i) return;
    while (fgets(l, sizeof l, i)) {
        u32 k; int at = 0; if (sscanf(l, "%8x=%n", &k, &at) != 1 || !at || (k & 0xFFFF0000) != KEY) continue;
        l[strcspn(l, "\r\n")] = 0; std::wstring t = clean(wide(l + at)); if (t.empty()) continue;
        g_names.push_back({k, utf8(t)}); g_next = std::max(g_next, k + 1);
    }
    fclose(i); say("rename: %d names in saved_outfits_names.txt", (int)g_names.size());
}
static const char* find(u32 key) { for (size_t i = g_names.size(); i--;) if (g_names[i].key == key) return g_names[i].text.c_str(); return 0; }
static bool save(u32 key, const std::string& t) {
    char f[MAX_PATH]; file(f); bool fresh = GetFileAttributesA(f) == INVALID_FILE_ATTRIBUTES; FILE* o = fopen(f, "ab"); if (!o) return false;
    if (fresh) fprintf(o, "# More Saved Outfits and Rename: the names you typed. The save game only holds the number: keep this file with your saves.\r\n");
    bool ok = fprintf(o, "%08X=%s\r\n", key, t.c_str()) > 0; return fclose(o) == 0 && ok;
}

// ---- texts, as the game's own text table gives them: { functions, words } ----
static const u64 R_TEXT = 0x37580D0, R_TEXT_AT[2] = {0xC3F5FB, 0x375D28C}, R_TEXT_VT = 0x6501A20, R_TEXT_WORDS = 0x3756770;  // [0]: menus, [1]: scripts
struct Text { void* vt; const char* words; };
static Text* volatile g_texts[0x10000]; static bool g_hooked = false;  // never freed: the menus keep the pointers
static volatile LONG g_shown[2] = {0, 0}; static volatile LONG g_last = 0;
typedef Text* (*FindText)(u64*, u32, u8, u64*);
template <int K> static Text* my_text(u64* ref, u32 key, u8 exact, u64* held) {
    Text* r = ((FindText)(g_game + R_TEXT))(ref, key, exact, held);
    if (!r && (key & 0xFFFF0000) == KEY && (r = g_texts[key & 0xFFFF])) { InterlockedIncrement(&g_shown[K]); g_last = (LONG)key; }
    return r;
}
static void give(u32 key, const char* words) {
    Text* t = new Text{g_game + R_TEXT_VT, _strdup(words)};
    InterlockedExchangePointer((void* volatile*)&g_texts[key & 0xFFFF], t);
}
static bool hook_texts() {
    __try {
        if (!g_page || !is_call(R_TEXT_AT[0], R_TEXT) || !is_call(R_TEXT_AT[1], R_TEXT) || *(u8**)(g_game + R_TEXT_VT + 8) != g_game + R_TEXT_WORDS) return false;
        void* f[2] = {(void*)my_text<0>, (void*)my_text<1>}; const u8 j[6] = {0xFF, 0x25, 0, 0, 0, 0}; long long d[2];
        for (int k = 0; k < 2; k++) { u8* s = g_page + 208 + 16 * k; memcpy(s, j, 6); memcpy(s + 6, &f[k], 8); d[k] = s - (g_game + R_TEXT_AT[k] + 5); if (d[k] > 0x7FFFFFFFLL || d[k] < -0x7FFFFFFFLL) return false; }
        FlushInstructionCache(GetCurrentProcess(), g_page, 256);
        for (int k = 0; k < 2; k++) {
            u8* c = g_game + R_TEXT_AT[k]; DWORD old; if (!VirtualProtect(c, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
            InterlockedExchange((LONG*)(c + 1), (LONG)d[k]); VirtualProtect(c, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), c, 5);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

static bool texts_ok() {  // both calls still lead to our stubs. (ViceHook's textLabelGet does not go through them: no use asking it.)
    for (int k = 0; k < 2; k++) {
        const u8* c = g_game + R_TEXT_AT[k]; u8 b[5]; int d; if (!peek(c, b, 5)) return false; memcpy(&d, b + 1, 4);
        if (b[0] != 0xE8 || c + 5 + d != g_page + 208 + 16 * k) return false;
    }
    return true;
}

// ---- the engine's storage ----
struct Case { u32 slot, outfit, name, number; };
static Case* cases(u32 who, int* n) {
    u8* e = *(u8**)(g_game + R_STORE); u16 c = *(u16*)(g_game + R_STORE + 8); if (!e || c > 16) return 0;
    for (int i = 0; i < c; i++, e += 0x948) if (*(u32*)e == who) { *n = *(u16*)(e + 0x18); return *n <= 256 ? *(Case**)(e + 0x10) : 0; }
    return 0;
}
static Case* one(u32 who, u32 slot) { int n; Case* c = cases(who, &n); for (int i = 0; c && i < n; i++) if (c[i].slot == slot) return &c[i]; return 0; }
static bool used(u32* k, int* n, int cap) {  // every label of ours in the storage
    *n = 0;
    __try { static const u32 W[2] = {0x072B3FF4, 0xD058819F}; for (u32 w : W) { int m; Case* c = cases(w, &m); for (int i = 0; c && i < m; i++) if ((c[i].name & 0xFFFF0000) == KEY && *n < cap) k[(*n)++] = c[i].name; } return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}

// ---- box: opened and read on the game's side, drawn and typed in on ViceHook's ----
enum { CLOSED, ASKED, OPEN, READY, CANCEL };
static volatile LONG g_state = CLOSED, g_draw = 0; static volatile LONG64 g_poll = 0;
static u32 g_who = 0, g_slot = 0, g_was = 0, g_new = 0;
static std::wstring g_start; static bool g_known = false;  // the text the box opened with, and whether that is what the outfit is called
static std::wstring g_text; static size_t g_caret = 0; static bool g_all = false; static wchar_t g_dead = 0; static bool g_fresh[256];

static bool open(u32 who, u32 item) {  // game thread: RENAME pressed
    if (!g_ready || g_state != CLOSED || !g_db) return false;
    __try {
        u8* m = my_find(g_db, item); if (!m || *(u32*)(m + 0xC) != TYPE_OUTFIT) { say("rename: %08X is not a saved outfit", item); return false; }
        u32 slot = *(u32*)(m + 0x28); Case* c = one(who, slot);
        if (!c || !c->name) { say("rename: nothing saved in %08X of %08X", slot, who); return false; }
        g_who = who; g_slot = slot; g_was = c->name;
    } __except (EXCEPTION_EXECUTE_HANDLER) { say("rename: error while opening"); return false; }
    g_draw = 0; g_poll = GetTickCount64(); InterlockedExchange(&g_state, ASKED); return true;
}
static void apply() {  // game thread
    __try {
        Case* c = one(g_who, g_slot); if (!c || !c->name) { say("rename: the outfit is gone"); return; }
        u32 num = 0;
        if (g_new == GENERIC) {  // first free number, as the game does
            int n; Case* a = cases(g_who, &n); u64 bits = 0;
            for (int i = 0; i < n; i++) if (a + i != c && a[i].name == GENERIC && a[i].number < 64) bits |= 1ull << a[i].number;
            while (num < 63 && (bits >> num & 1)) num++;
        }
        ((SetCase)(g_game + R_SETNUM))(g_who, g_slot, num); ((SetCase)(g_game + R_SETNAME))(g_who, g_slot, g_new);
        g_draw = c->name == g_new; say("rename: %08X %08X, name %08X -> %08X number %u%s", g_who, g_slot, g_was, g_new, num, g_draw ? "" : " NOT TAKEN");
    } __except (EXCEPTION_EXECUTE_HANDLER) { say("rename: error while writing the name"); }
}
static bool ask(u32 id, u8* out) {  // every call of the native goes through here; true = it was for us
    static DWORD thread = 0; static int step = 0; static u32 who = 0;
    if (id == REN_ASK) { thread = GetCurrentThreadId(); step = 1; *out = 0; return true; }
    if (id == REN_WAIT) {
        step = 0; g_poll = GetTickCount64(); LONG s = g_state;
        if (s == READY) { apply(); InterlockedExchange(&g_state, CLOSED); } else if (s == CANCEL) InterlockedExchange(&g_state, CLOSED);
        *out = s == ASKED || s == OPEN; return true;
    }
    if (id == REN_DRAW) { *out = (u8)InterlockedExchange(&g_draw, 0); return true; }
    if (!step || thread != GetCurrentThreadId()) return false;
    if (step == 1) { who = id; step = 2; *out = 0; } else { step = 0; *out = open(who, id); }
    return true;
}

static void insert(wchar_t c) {
    if (!allowed(c)) return;
    if (g_all) { g_text.clear(); g_caret = 0; g_all = false; }
    if (g_text.size() < MAXLEN) g_text.insert(g_caret++, 1, c);
}
static HKL layout() { HWND w = GetForegroundWindow(); return GetKeyboardLayout(w ? GetWindowThreadProcessId(w, 0) : 0); }
#ifndef REN_LAYOUT  // the tests give their own
#define REN_LAYOUT layout
#endif
#ifndef REN_UNICODE
#define REN_UNICODE ToUnicodeEx
#endif
// Caps Lock: Windows keeps it for each thread, and only refreshes it for the threads that read window messages, which this one does
// not. A thread that has just started begins with the current state.
static DWORD WINAPI caps_now(LPVOID) { return GetKeyState(VK_CAPITAL) & 1; }
static bool caps() {
    HANDLE t = CreateThread(0, 0, caps_now, 0, 0, 0); if (!t) return false;
    DWORD on = 0; bool ok = WaitForSingleObject(t, 200) == WAIT_OBJECT_0 && GetExitCodeThread(t, &on); CloseHandle(t); return ok && on == 1;
}
#ifndef REN_CAPS
#define REN_CAPS caps
#endif
static void type(DWORD vk, BYTE scan) {  // with the player's own layout, accents included
    u8 st[256] = {0}; auto held = [&](int k) { if (GetAsyncKeyState(k) < 0) st[k] = 0x80; };
    for (int k : {VK_SHIFT, VK_LSHIFT, VK_RSHIFT, VK_CONTROL, VK_LCONTROL, VK_RCONTROL, VK_MENU, VK_LMENU, VK_RMENU}) held(k);
    if (REN_CAPS()) st[VK_CAPITAL] = 1;
    HKL kl = REN_LAYOUT();
    wchar_t o[8]; int n = REN_UNICODE(vk, scan, st, o, 8, 4, kl);  // 4: does not touch the keyboard's own state
    static const wchar_t D[] = L"^\x00A8`\x00B4~\x02C6\x02DC'\"", M[] = L"\x0302\x0308\x0300\x0301\x0303\x0302\x0303\x0301\x0308";  // the last two: US-International
    // The game's own window may translate the key before we see it: Windows then has the ^ waiting already and gives it twice.
    if (n < 0 || (n == 2 && o[0] == o[1] && wcschr(D, o[0]))) { if (g_dead) { insert(g_dead); insert(o[0]); g_dead = 0; } else g_dead = o[0]; return; }
    for (int i = 0; i < n; i++) {
        wchar_t c = o[i];
        if (g_dead) {  // ^ then e: one accented letter
            const wchar_t* p = wcschr(D, g_dead); wchar_t two[2] = {c, p ? M[p - D] : L'\0'}, r[4]; wchar_t d = g_dead; g_dead = 0;
            if (p && c > 0xBF && FoldStringW(MAP_COMPOSITE, &c, 1, r, 4) == 2 && r[1] == two[1]) { insert(c); continue; }  // Windows has put them together already
            if ((d == L'\'' || d == L'"') && !wcschr(L"aeiouyAEIOUY", c)) {  // US-International: Lucia's keeps its 's, 'c is a c with a cedilla
                if (d == L'\'' && (c == L'c' || c == L'C')) { insert(c == L'c' ? L'\x00E7' : L'\x00C7'); continue; }
                p = 0;
            }
            if (p && c != L' ' && FoldStringW(MAP_PRECOMPOSED, two, 2, r, 4) == 1 && r[0] < 0x180) { insert(r[0]); continue; }
            insert(d == 0x02C6 ? L'^' : d); if (c == L' ') continue;
        }
        insert(c);
    }
}
// Ctrl+V: the first line of the clipboard.
static std::wstring clipboard() {
    std::wstring r; if (!OpenClipboard(0)) return r;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (const wchar_t* p = (const wchar_t*)GlobalLock(h)) { r.assign(p, wcsnlen(p, std::min<size_t>(GlobalSize(h) / 2, 1000))); GlobalUnlock(h); }
    CloseClipboard(); return r;
}
static bool held(int k) { return GetAsyncKeyState(k) < 0; }
#ifndef REN_CLIPBOARD  // the tests give their own
#define REN_CLIPBOARD clipboard
#endif
#ifndef REN_HELD
#define REN_HELD held
#endif
static void paste(std::wstring t) {
    t.erase(0, t.find_first_not_of(L" \t\r\n")); t.resize(std::min(t.size(), t.find_first_of(L"\r\n"))); if (t.empty()) return;
    wchar_t b[1100]; int n = FoldStringW(MAP_PRECOMPOSED, t.c_str(), (int)t.size(), b, 1100); if (n > 0) t.assign(b, n);  // e + accent: one letter
    g_dead = 0; for (wchar_t c : t) insert(c == L'\t' ? L' ' : c);
}
static int g_done = 0;  // 1 = Enter or A / Cross, 2 = Esc or B / Circle
// ---- controller: A / Cross saves, B / Circle cancels ----
// Three places, as none of them has every pad: what the shield hides from the game while the box is open; the game's own pads, where the
// layer puts all it reads (a DualSense read by LMB itself, too), as in Hair Control; and ViceHook's reading, for the pads XInput knows.
static const u64 R_PADS = 0x9AB1CE0, R_PAD_VT = 0x65F1CC0; static const int PAD_SIZE = 0x4B0, PADS_N = 4;  // {type, .., +45C connected, +4A8 buttons: 5 = B, 6 = A}
static const WORD PAD_A = 0x1000, PAD_B = 0x2000;  // XInput's
static WORD pads() {  // script thread: which of the two are down
    DWORD front = 0; GetWindowThreadProcessId(GetForegroundWindow(), &front); if (front != GetCurrentProcessId()) return 0;
    WORD r = 0; const LONG64 now = (LONG64)GetTickCount64(); if (now - shield::g_a < 150) r |= PAD_A; if (now - shield::g_b < 150) r |= PAD_B;
    for (int i = 0; g_game && i < PADS_N; i++) {
        u8 d[PAD_SIZE];
        if (!peek(g_game + R_PADS + i * PAD_SIZE, d, PAD_SIZE) || *(u64*)d != (u64)g_game + R_PAD_VT || !d[0x45C]) continue;
        const u32 b = *(u32*)(d + 0x4A8); if (b >> 6 & 1) r |= PAD_A; if (b >> 5 & 1) r |= PAD_B;
    }
    VhPad v = {}; if (V.getPadState && V.getPadState(&v)) r |= v.buttons & (PAD_A | PAD_B);
    return r;
}
static bool any_key() { for (int k = 1; k < 255; k++) if ((k < 0xC3 || k > 0xDA) && GetAsyncKeyState(k) < 0) return true; return false; }  // C3..DA: the pad's own
#ifndef REN_PADS  // the tests give their own
#define REN_PADS pads
#define REN_ANY_KEY any_key
#endif
static ULONGLONG g_up = 0; static bool g_armed = false;
static void pad_step(ULONGLONG now) {  // while the box is open. A press only counts once both have been up for a moment: A may still be down from opening the box
    const WORD b = REN_PADS(); if (REN_ANY_KEY()) { g_up = 0; g_armed = false; return; }  // the layers turn keys into pad buttons: typing must not close the box
    if (!b) { if (!g_up) g_up = now; if (now - g_up >= 100) g_armed = true; return; }
    if (g_armed && !g_done) g_done = b & PAD_B ? 2 : 1;
    g_up = 0; g_armed = false;
}
// The game's own BACK keys (Ctrl and Backspace on LMB) leave the box too, but only once there is no text left. Backspace: a new press,
// so that holding it down to clear the name does not close the box. Ctrl: when it is let go with no other key in between, for Ctrl+V.
static bool g_ctrl = false;
static bool is_ctrl(DWORD vk) { return vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL; }
static void on_key(DWORD vk, WORD, BYTE scan, BOOL, BOOL, BOOL was, BOOL up) {
    if (g_state != OPEN || vk > 255) return;
    if (up) {
        g_fresh[vk] = false;
        if (is_ctrl(vk) && g_ctrl) { g_ctrl = false; if (!g_done && g_text.empty()) g_done = 2; }
        return;
    }
    if (!was) g_fresh[vk] = true;
    if (!g_fresh[vk] || g_done) return;  // held since before the box opened (the RENAME key itself)
    if (is_ctrl(vk)) { if (!was) g_ctrl = true; return; }
    g_ctrl = false;
    if (vk == 'V' && REN_HELD(VK_CONTROL) && !REN_HELD(VK_MENU)) { if (!was) paste(REN_CLIPBOARD()); return; }
    switch (vk) {
        case VK_RETURN: g_done = 1; return;
        case VK_ESCAPE: g_done = 2; return;
        case VK_BACK: if (g_dead) { g_dead = 0; return; } if (g_text.empty()) { if (!was) g_done = 2; return; } if (g_all) { g_text.clear(); g_caret = 0; } else if (g_caret) g_text.erase(--g_caret, 1); g_all = false; return;
        case VK_DELETE: if (g_all) { g_text.clear(); g_caret = 0; } else if (g_caret < g_text.size()) g_text.erase(g_caret, 1); g_all = false; return;
        case VK_LEFT: if (g_all) g_caret = 0; else if (g_caret) g_caret--; g_all = false; return;
        case VK_RIGHT: if (g_all) g_caret = g_text.size(); else if (g_caret < g_text.size()) g_caret++; g_all = false; return;
        case VK_HOME: case VK_UP: g_caret = 0; g_all = false; return;
        case VK_END: case VK_DOWN: g_caret = g_text.size(); g_all = false; return;
        case VK_TAB: return;
    }
    if (vk < 0xC3 || vk > 0xDA) type(vk, scan);  // not the pad's buttons
}
// The box in the game's language (UTF-8, as bytes); English for the languages not listed. "Saved Outfits" and "Outfit" are the game's own
// words when it gives them. %s: "Outfit".
struct Words { const char *code, *page, *title, *hint, *save, *enter, *back, *esc; };
static const Words WORDS[] = {
    {"en", "SAVED OUTFITS", "RENAME OUTFIT", "Leave it empty for \"%s 1, 2, 3...\"", "SAVE", "ENTER", "BACK", "ESC"},
    {"fr", "TENUES ENREGISTR\u00C9ES", "RENOMMER LA TENUE", "Laisser vide pour \u00AB %s 1, 2, 3... \u00BB", "ENREGISTRER", "ENTR\u00C9E", "RETOUR", "\u00C9CHAP"},
    {"de", "GESPEICHERTE OUTFITS", "OUTFIT UMBENENNEN", "Leer lassen f\u00FCr \"%s 1, 2, 3...\"", "SPEICHERN", "EINGABE", "ZUR\u00DCCK", "ESC"},
    {"it", "COMPLETI SALVATI", "RINOMINA COMPLETO", "Lascia vuoto per \"%s 1, 2, 3...\"", "SALVA", "INVIO", "INDIETRO", "ESC"},
    {"es", "CONJUNTOS GUARDADOS", "CAMBIAR NOMBRE DEL CONJUNTO", "D\u00E9jalo vac\u00EDo para \"%s 1, 2, 3...\"", "GUARDAR", "INTRO", "ATR\u00C1S", "ESC"},
    {"mx", "CONJUNTOS GUARDADOS", "CAMBIAR NOMBRE DEL CONJUNTO", "D\u00E9jalo vac\u00EDo para \"%s 1, 2, 3...\"", "GUARDAR", "INTRO", "ATR\u00C1S", "ESC"},
    {"pt", "TRAJES SALVOS", "RENOMEAR TRAJE", "Deixe vazio para \"%s 1, 2, 3...\"", "SALVAR", "ENTER", "VOLTAR", "ESC"},
};
static const Words* g_words = WORDS;
static u32 joaat(const char* s) { u32 h = 0; for (; *s; s++) { h += (u8)*s; h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static void language() {  // script thread: the game gives the joaat of a code, "fr" or "fr-fr"
    g_words = WORDS; if (!V.nativeInit || !V.nativeCall) return;
    V.nativeInit(0x397CA033246E825AULL); uint64_t* r = V.nativeCall(); if (!r) return;  // GET_CURRENT_LANGUAGE
    for (auto& w : WORDS) for (const char* end : {"", "-fr", "-de", "-it", "-es", "-mx", "-br", "-pt"}) if ((u32)*r == joaat((std::string(w.code) + end).c_str())) g_words = &w;
}
// ---- drawing: the look of the game's own Saved Outfits page, measured on a 1920 x 1080 picture of it. All in pixels of that picture ----
struct Face { int id; float cap, top; };  // ViceHook's number; height of a capital and of the line above the baseline, in font sizes
static Face g_title = {2, 0.710f, 0.994f}, g_plain = {0, 0.700f, 1.079f};  // Bahnschrift Bold Condensed and Segoe UI, the closest of Windows' fonts to the game's
static float g_w = 1920, g_h = 1080, g_k = 1;  // the window, and its scale
static std::string g_page, g_hint;
static void fonts() {  // once: ViceHook's own Segoe UI is bold, the game's rows are not
    static bool done = false; if (done || !V.createFont || !V.drawTextFont || !V.getTextWidthFont) return;
    done = true; const int id = V.createFont("Segoe UI", 400, FALSE); if (id >= 64) g_plain.id = id; else say("rename: Segoe UI refused (%d), the bold one is used", id);
}
static void rect(float x, float y, float w, float h, u32 c) { V.drawRect(x / g_w, y / g_h, w / g_w, h / g_h, c); }
static float px(float v) { return floorf(v * g_k + 0.5f); }  // whole pixels: sharp edges
static float wide_of(const Face& f, const std::string& s, float cap) {  // a mark after the text: its own width is taken off, as trailing spaces are not always measured
    if (s.empty()) return 0; const float z = cap * g_k / f.cap / g_h; const std::string m = s + "|";
    return g_w * (V.drawTextFont && V.getTextWidthFont ? V.getTextWidthFont(m.c_str(), z, f.id) - V.getTextWidthFont("|", z, f.id) : V.getTextWidth(m.c_str(), z) - V.getTextWidth("|", z));
}
static void text(const Face& f, const std::string& s, float x, float base, float cap, u32 c, int align = 0) {  // x, base: in the window
    const bool any = V.drawTextFont && V.getTextWidthFont; const float z = cap * g_k / f.cap, top = any ? f.top : 1.079f;
    if (any) V.drawTextFont(s.c_str(), x / g_w, (base - top * z) / g_h, z / g_h, c, align, f.id); else V.drawText(s.c_str(), x / g_w, (base - top * z) / g_h, z / g_h, c, align);
}
static float key(const char* name, const char* cap, float right) {  // SAVE [ENTER]; gives its left edge
    const float kw = std::max(px(27), ceilf(wide_of(g_title, cap, 8.5f)) + px(13)), kh = px(26), x = floorf(right - kw), y = px(1024), r = px(5);
    if (V.drawPoly) {
        float p[48]; static const float C[4][2] = {{1, 0}, {1, 1}, {0, 1}, {0, 0}};
        for (int i = 0; i < 24; i++) { const float a = (-90 + (i / 6) * 90 + (i % 6) * 18) * 0.01745329f; const float* c = C[i / 6];
            p[2 * i] = (x + (c[0] ? kw - r : r) + r * cosf(a)) / g_w; p[2 * i + 1] = (y + (c[1] ? kh - r : r) + r * sinf(a)) / g_h; }
        V.drawPoly(p, 24, 0xFFFFFFFF);
    } else rect(x, y, kw, kh, 0xFFFFFFFF);
    text(g_title, cap, x + (kw - wide_of(g_title, cap, 8.5f)) / 2, y + kh / 2 + 4.25f * g_k, 8.5f, 0x15131BFF);
    const float lx = x - px(13) - wide_of(g_title, name, 19); text(g_title, name, lx, px(1046), 19, 0xFFFFFFFF); return lx;
}
static bool screen(SIZE* s) { RECT c = {}; HWND w = GetForegroundWindow(); if (!w || !GetClientRect(w, &c)) return false; s->cx = c.right; s->cy = c.bottom; return true; }
#ifndef REN_SCREEN  // the tests give their own
#define REN_SCREEN screen
#endif
static void draw() {
    SIZE c = {}; if (REN_SCREEN(&c) && c.cx >= 640 && c.cy >= 360) { g_w = (float)c.cx; g_h = (float)c.cy; g_k = g_h / 1080; }
    fonts();
    // the game's page behind, dimmed; its own prompts at the bottom hidden
    rect(0, 0, g_w, g_h, 0x0C0B11DB);
    { const float y = px(950), step = std::max(1.0f, px(2)), n = floorf(px(47) / step); for (float i = 0; i < n; i++) rect(0, y + i * step, g_w, step, 0x0C0B1100 | (u32)(255 * (i + 0.5f) / n)); rect(0, y + n * step, g_w, g_h - y - n * step, 0x0C0B11FF); }
    const float W = px(688), x = floorf((g_w - W) / 2), y = px(402);
    text(g_title, g_page + " /", x, y, 24, 0x8D8A94FF); text(g_title, g_words->title, x, y + px(47), 33, 0xFFFFFFFF);
    // the row: white, fading to the right as the game's, but never under the text
    const float ry = y + px(80), rh = px(63), tx = x + px(17); const std::string t = utf8(g_text); float cap = 19.5f, tw = wide_of(g_plain, t, cap); const float room = W - px(40);
    if (tw > room) { cap *= room / tw; tw = room; }  // never wider than the row
    const float from = std::min(W, floorf(std::max(W * 0.52f, tw + px(30)))), left = W - from, end = 0.34f + 0.56f * (1 - std::min(1.0f, left / (W * 0.48f)));
    rect(x, ry, from, rh, 0xFFFFFFFF); { const float step = std::max(1.0f, px(5)); for (float i = 0; i < left; i += step) rect(x + from + i, ry, std::min(step, left - i), rh, 0xFFFFFF00 | (u32)(255 * (1 - (1 - end) * (i + step / 2) / left))); }
    if (g_all && !t.empty()) rect(x + px(13), ry + px(13), tw + px(8), rh - px(26), 0x17151D2E);
    text(g_plain, t, tx, ry + rh / 2 + cap / 2 * g_k, cap, 0x17151DFF);
    if (!g_all && GetTickCount64() / 500 % 2 == 0) rect(floorf(tx + wide_of(g_plain, utf8(g_text.substr(0, g_caret)), cap) + px(1)), ry + px(15), std::max(1.0f, px(2)), rh - px(30), 0x17151DFF);
    char n[16]; snprintf(n, sizeof n, "%d", (int)g_text.size()); const float ny = y + px(190); text(g_plain, n, x + px(4), ny, 18, 0xFFFFFFFF);
    snprintf(n, sizeof n, "/  %d", MAXLEN); const float nx = x + px(4) + wide_of(g_plain, "24", 18) + px(14); text(g_plain, n, nx, ny, 18, 0x8D8A94FF);
    float hc = 16; const float hw = wide_of(g_plain, g_hint, hc), hr = x + W - nx - px(80); if (hw > hr) hc *= hr / hw; text(g_plain, g_hint, x + W, ny, hc, 0xA9A6B1FF, 2);
    key(g_words->save, g_words->enter, key(g_words->back, g_words->esc, g_w - px(40)) - px(28));
}

// Worker thread: a label of ours in the storage without a text (names file lost) reads "Outfit", not a blank row.
static void missing() {
    if (!g_hooked) return;
    u32 k[128]; int n; if (used(k, &n, 128)) for (int i = 0; i < n; i++) if (!g_texts[k[i] & 0xFFFF]) { give(k[i], "Outfit"); say("rename: %08X is missing from the names file, shown as \"Outfit\"", k[i]); }
    static bool told[2] = {false, false};
    for (int i = 0; i < 2; i++) if (g_shown[i] && !told[i]) { told[i] = true; say("rename: %s asked for a name of ours (%08X)", i ? "a script" : "a menu", g_last); }
}
// A text of the game may be unreadable: on some setups VISE finds its code changed and gives none. The box then does without.
static bool label_exists(u32 k) { char b[16]; return V.textLabelGet(k, b, sizeof b) > 0; }
static std::string game_text(u32 k, const char* none) { char b[128]; return V.textLabelGet(k, b, sizeof b) > 0 && b[0] ? b : none; }
static void begin() {
    language();
    std::wstring page = wide(game_text(0xC2C6A68B, g_words->page)); if (!page.empty()) CharUpperW(&page[0]); g_page = utf8(page);  // "Saved Outfits"
    char h[256]; snprintf(h, sizeof h, g_words->hint, game_text(GENERIC, "Outfit").c_str()); g_hint = h;
    g_text.clear(); g_dead = 0; g_done = 0; g_ctrl = false; g_up = 0; g_armed = false; memset(g_fresh, 0, sizeof g_fresh);
    char b[256] = ""; const char* t = find(g_was); if (!t && g_was != GENERIC && V.textLabelGet(g_was, b, sizeof b) > 0) t = b;
    if (t) g_text = clean(wide(t)); g_caret = g_text.size(); g_all = !g_text.empty();
    // empty for one of our names: the text is lost, Enter gives the outfit a number again. For a name of the game: just not readable here, leave it
    g_start = g_text; g_known = !g_text.empty() || (g_was & 0xFFFF0000) != KEY;
    static bool told = false; if (!told && !label_exists(GENERIC)) { told = true; say("rename: the game's texts are not readable here: its own names show as an empty box"); }
    shield::hold(300); int n = shield::up(g_game); say("rename: box opened, %d input functions held", n);
    InterlockedExchange(&g_state, OPEN);
}
static void finish() {
    std::wstring t = clean(g_text); std::string u = utf8(t);
    // same text: leave the outfit alone. A name of the game would stop following its language, "Outfit 5" could become "Outfit 2"
    if (g_done == 2 || (g_known && t == g_start)) { g_done = 0; InterlockedExchange(&g_state, CANCEL); return; }
    if (t.empty()) g_new = GENERIC;
    else {
        u32 held[128]; int n = 0; if (g_game && used(held, &n, 128)) for (int i = 0; i < n; i++) g_next = std::max(g_next, held[i] + 1);  // even if the names file was lost
        while ((g_next & 0xFFFF0000) == KEY && label_exists(g_next)) g_next++;  // a text of the game, by chance
        if ((g_next & 0xFFFF0000) != KEY || !save(g_next, u)) { say("rename: could not save the name, nothing changed"); g_done = 0; InterlockedExchange(&g_state, CANCEL); return; }
        g_new = g_next++; g_names.push_back({g_new, u}); give(g_new, u.c_str());
        say("rename: text of %08X ready%s", g_new, texts_ok() ? "" : ": UNEXPECTED, the game no longer asks the plugin for texts (another mod?)");
    }
    g_done = 0; if (g_state == OPEN) InterlockedExchange(&g_state, READY);
}
static void tick() {
    static ULONGLONG close = 0; static bool held = false; LONG s = g_state; ULONGLONG now = GetTickCount64();
    if (!g_ready) { g_ready = 1; say("rename: ready"); }
    if (s == ASKED) { begin(); s = OPEN; held = true; }
    if (s != CLOSED && now - (ULONGLONG)g_poll > 5000) { say("rename: the menu is gone, box closed"); InterlockedExchange(&g_state, CLOSED); s = CLOSED; }
    if (s == OPEN) pad_step(now);
    if (s == OPEN && g_done) { finish(); s = g_state; }
    if (s == OPEN) draw();
    if (s != CLOSED) close = now;
    if (!held) return;
    // the game gets its keys back once the keys that close the box are up again (5 s at most): Ctrl, Backspace and B / Circle are its BACK
    bool down = false; for (int k : {VK_RETURN, VK_ESCAPE, VK_BACK, VK_CONTROL, VK_LBUTTON}) down |= GetAsyncKeyState(k) < 0;
    down |= REN_PADS() != 0;
    if (s != CLOSED || now - close < 200 || (down && now - close < 5000)) { V.blockGameInput(1 | 2 | 4); shield::hold(150); }
    else { held = false; shield::down(); }
}
static void main_loop() {
    V.keyboardHandlerRegister(on_key);
    for (;;) { __try { tick(); } __except (EXCEPTION_EXECUTE_HANDLER) { static int n = 0; if (n++ < 5) say("rename: error in the box"); InterlockedExchange(&g_state, CLOSED); } V.scriptWait(0); }
}
static void start(HMODULE vh) {
    load(); g_hooked = hook_texts();  // first of all: names already typed must show, even with rename=0
    if (!g_hooked) { say("rename: text search not as expected (other game version, or another mod): RENAME stays as it was"); return; }
    for (auto& n : g_names) give(n.key, n.text.c_str());
    if (!g_on) { say("rename: off (rename=0)"); return; }
    const char* miss = 0;
#define GET(f) if (!(*(void**)&V.f = (void*)GetProcAddress(vh, #f))) miss = #f
    GET(scriptRegister); GET(scriptWait); GET(keyboardHandlerRegister); GET(blockGameInput); GET(drawRect); GET(drawText); GET(getTextWidth); GET(textLabelGet);
#undef GET
    *(void**)&V.nativeInit = (void*)GetProcAddress(vh, "nativeInit"); *(void**)&V.nativeCall = (void*)GetProcAddress(vh, "nativeCall");
    *(void**)&V.createFont = (void*)GetProcAddress(vh, "createFont"); *(void**)&V.drawTextFont = (void*)GetProcAddress(vh, "drawTextFont"); *(void**)&V.getTextWidthFont = (void*)GetProcAddress(vh, "getTextWidthFont");
    *(void**)&V.getPadState = (void*)GetProcAddress(vh, "getPadState");
    *(void**)&V.drawPoly = (void*)GetProcAddress(vh, "drawPoly");
    if (miss) { say("rename: this ViceHook has no %s: RENAME stays as it was", miss); return; }
    __try { if (memcmp(g_game + R_SETNAME, S_SET, 7) || memcmp(g_game + R_SETNUM, S_SET, 7)) { say("rename: engine code not as expected: RENAME stays as it was"); return; } }
    __except (EXCEPTION_EXECUTE_HANDLER) { say("rename: engine code not readable: RENAME stays as it was"); return; }
    V.scriptRegister(g_self, main_loop);
}
// Worker thread, all the time. base: script "shared", or 0. Like the slots, the button is only changed once it has been in memory,
// unchanged, for 5 seconds: writing while the game loads the script crashes it.
static void watch(u8* base, bool go) {
    static u8* was = 0; static int st = 0; static DWORD since = 0; static bool told = false;
    if (!base) { was = 0; return; }
    int x = look(base, g_ren); DWORD now = GetTickCount();
    if (base != was || x != st) { was = base; st = x; since = now; return; }
    if (x == 0 && !told && now - since > 10000) { told = true; say("rename: button not as expected (other game version, or another mod), left alone"); }
    if (x != 1 || !g_ready || !go || now - since < 5000) return;
    __try { put(base, g_ren); } __except (EXCEPTION_EXECUTE_HANDLER) { say("rename: button could not be changed"); }
    st = look(base, g_ren); since = now; say("rename: button changed: %s", st == 2 ? "checked OK" : "UNEXPECTED, read back differs");
}
}
