// A stand-in for ViceHook.dll and the game, to run ViceKeys.dll on the desktop. GPL-3.0.
// Basic mode: W, Enter, Space and a live remap to L. Scenario mode (FAKE_SCENARIO=1) runs as Darner:
// start menu, loading, world, pause, map, phone, start menu, world; script freezes; alt-tab; partial
// mapping rebuilds; hidden LB mapping lookups; mouse wheel and F14+F24.
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#define API extern "C" __declspec(dllexport)
static uint64_t id, arg[16], ret[16]; static int n, frame; static ULONGLONG t0; static uint8_t* image;
static ULONGLONG g_scenarioStart = 0; static std::atomic<uint32_t> g_state{0}; static std::atomic<bool> g_phone{false};
static int scenarioValue(); static bool scenarioMode();
static const char* const NAMES[] = {
    "INPUT_LOOK_BEHIND", "INPUT_JUMP", "INPUT_MOVE_UD", "INPUT_ATTACK",
    "INPUT_SPECIAL_ABILITY", "INPUT_OPEN_WHEEL_MENU", "INPUT_HUD_QUICK_SELECT_NEXT_ITEM",
    "INPUT_LOOK_LR", "INPUT_LOOK_UD"
};
static const int IDS[] = {0x37, 0x20, 0x21, 0x33, 0x90, 0x91, 0x92, 0x93, 0x94};
static const int ACTION_COUNT = int(sizeof NAMES / sizeof NAMES[0]);
static const uintptr_t LOOKUP = 0x05091FF0, LOOKUP_CALL = 0x001D688A;
static uint8_t action[0x35B][0x200]; static float rows[0x35B][16]; struct Set { float v; int at; }; static std::map<uint32_t, Set> given;
static uintptr_t fakeMappings[ACTION_COUNT][2]; alignas(16) static uint32_t fakeListMem[ACTION_COUNT][16];
static uintptr_t fakeOriginalLists[ACTION_COUNT]; static uintptr_t fakeNewMapping[ACTION_COUNT];
static uint8_t fakeDev = 3; static int fakeAttached = 0, fakeMarks = 0, fakeKeyEvents = 0;
static uint8_t fakeGetDev(uintptr_t) { return fakeDev; }
static void fakeAttach(uint8_t dev) { fakeDev = dev; if (image) image[0x0AB77B90 + 0x2558] = dev; fakeAttached++; }
static void* fakeAlloc(uintptr_t, uintptr_t size) { return HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, (SIZE_T)size); }
static void fakeMark(uintptr_t) { fakeMarks++; }
static void fakePush(uintptr_t, const uint32_t* ev) {
    fakeKeyEvents++;
    if (ev) {
        if (scenarioMode()) printf("PUSH t=%llu state=%X phone=%d code=%u %s\n", GetTickCount64() - g_scenarioStart, g_state.load(), int(bool(g_phone)), (ev[0] >> 8) & 0xFFu, (ev[1] == 7 || ev[1] == 8) ? "down" : "up");
        else printf("PUSH code=%u %s\n", (ev[0] >> 8) & 0xFFu, (ev[1] == 7 || ev[1] == 8) ? "down" : "up");
        fflush(stdout);
    }
}
static void putJump(uint8_t* at, void* to) { at[0] = 0x48; at[1] = 0xB8; memcpy(at + 2, &to, 8); at[10] = 0xFF; at[11] = 0xE0; }
static void (*g_inputDetour)() = nullptr; static unsigned long long g_inputCalls = 0;
static void fakeInputUpdate() {
    g_inputCalls++;
    for (int i = 0; i < ACTION_COUNT; i++) rows[IDS[i] + 1][1] = 0;   // the game's read has picked up no key for these actions yet
}
static uint32_t joaat(const char* s) { uint32_t h = 0; for (; *s; s++) { h += uint32_t(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s); h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static bool off(const char* e) { const char* v = getenv(e); return v && *v == '0'; }
static float value(uint32_t h) { if (!off("FAKE_NATIVE")) { auto i = given.find(h); if (i != given.end() && frame - i->second.at <= 1) return i->second.v; } if (!off("FAKE_WRITE")) for (int i = 0; i < ACTION_COUNT; i++) if (joaat(NAMES[i]) == h) return rows[IDS[i] + 1][1]; return 0; }
static uintptr_t resolve(uintptr_t, uint8_t, uint16_t index, uint8_t) { return reinterpret_cast<uintptr_t>(action[index]); }
static bool during(ULONGLONG a, ULONGLONG b) { auto t = GetTickCount64() - t0; return t > a && t < b; }
struct K { int vk; BYTE scan; ULONGLONG a, b; bool down; };
static K plan[] = {{'W', 0x11, 1700, 2700, false}, {VK_RETURN, 0x1C, 3200, 4200, false}, {VK_SPACE, 0x39, 4700, 5700, false}, {'L', 0x26, 7600, 8600, false}};
using Handler = void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL); static Handler handler;

// ---- scenario mode, running in a folder shaped like Darner's home ------------------------------------------
static int scenarioValue() { static int s = -1; if (s < 0) { const char* e = getenv("FAKE_SCENARIO"); s = e && *e ? atoi(e) : 0; } return s; }
static bool scenarioMode() { return scenarioValue() != 0; }
static std::atomic<bool> g_scriptAllowed{false};
static std::atomic<bool> g_front{true};
static std::atomic<int> g_wheel{0};
static std::atomic<float> g_mouseX{0.5f}, g_mouseY{0.5f};
static std::atomic<bool> g_loopStarted{false};
static std::map<int, bool> g_keys;
static uint32_t g_lastStateCode = 0xFFFFFFFFu;
static uint8_t hiddenMapping[0x40]; alignas(16) static uint32_t hiddenListMem[16]; static uintptr_t hiddenSlotValue = reinterpret_cast<uintptr_t>(hiddenMapping);
extern "C" uintptr_t fakeHiddenSlot = 0, fakeHiddenSite = 0; extern "C" const uint32_t* fakeHiddenKey = nullptr;
extern "C" __attribute__((naked)) uint64_t fakeHiddenLookupCall() {
    __asm__ __volatile__(
        "push %r12\n"
        "sub $8, %rsp\n"
        "mov fakeHiddenSlot(%rip), %r12\n"
        "mov fakeHiddenKey(%rip), %r8\n"
        "xor %ecx, %ecx\n"
        "xor %edx, %edx\n"
        "mov fakeHiddenSite(%rip), %rax\n"
        "call *%rax\n"
        "add $8, %rsp\n"
        "pop %r12\n"
        "ret\n");
}
static void setKey(int vk, bool down) { g_keys[vk] = down; }
static void reportActions() {
    static std::map<std::string, bool> was;
    for (int i = 0; i < ACTION_COUNT; i++) { const std::string name = NAMES[i] + 6; const bool on = value(joaat(NAMES[i])) != 0; if (on != was[name]) printf("ACTION t=%llu %s %s\n", GetTickCount64() - g_scenarioStart, name.c_str(), on ? "ON" : "off"), was[name] = on; }
    static float lastLr = 0, lastUd = 0;
    const float lr = value(joaat(NAMES[7])), ud = value(joaat(NAMES[8]));
    if (std::fabs(lr - lastLr) > 1e-5f || std::fabs(ud - lastUd) > 1e-5f) {
        if (std::fabs(lr) > 1e-5f || std::fabs(ud) > 1e-5f) printf("CAMERA t=%llu LOOK_LR=%.4f LOOK_UD=%.4f\n", GetTickCount64() - g_scenarioStart, lr, ud);
        lastLr = lr; lastUd = ud;
    }
    fflush(stdout);
}
static void scenarioFrame(ULONGLONG t) {
    uint32_t state = 0; bool phone = false, allow = true, front = true;
    if (t < 1600) { static const uint32_t startup[] = {0x3, 0x83, 0x84, 0x80, 0x84, 0x4, 0x2, 0x4}; state = startup[(t / 200) % 8]; allow = false; }
    else if (t < 2400) { allow = true; }
    else if (t < 3200) { state = 0x10; allow = !(t >= 2500 && t < 2800); }
    else if (t < 3800) { state = 0x8; allow = true; }
    else if (t < 4400) { allow = true; phone = true; }
    else if (t < 6400) { allow = true; }
    else if (t < 7200) { state = 0x4; allow = false; }
    else { allow = true; }
    if (t >= 4500 && t < 5200) setKey('W', true); else setKey('W', false);
    if (t >= 4600 && t < 4900) front = false;
    if (t >= 5000 && t < 5500) { setKey(VK_F14, true); setKey(VK_F24, true); } else { setKey(VK_F14, false); setKey(VK_F24, false); }
    if (t >= 5600 && t < 6200) setKey(VK_TAB, true); else setKey(VK_TAB, false);
    if (t >= 6000 && t < 6150) setKey(VK_SPACE, true); else setKey(VK_SPACE, false);
    int wheel = 0;
    for (ULONGLONG at : {250ull, 700ull, 1300ull, 2600ull, 2800ull, 5800ull, 6600ull, 7300ull}) if (t >= at) wheel += 120;
    for (ULONGLONG at : {3400ull, 4000ull}) if (t >= at) wheel -= 120;
    g_wheel = wheel;
    g_mouseX = t >= 1700 ? (t < 1780 ? 0.5f + 0.15f * float(t - 1700) / 80.f : 0.65f) : 0.5f;
    g_mouseY = t >= 5250 ? (t < 5330 ? 0.5f + 0.15f * float(t - 5250) / 80.f : 0.65f) : 0.5f;
    g_state = state; g_phone = phone; g_scriptAllowed = allow; g_front = front;
}
static DWORD WINAPI scenarioLoop(void*) {
    while (!g_loopStarted.exchange(true)) {}
    bool rebuildStarted = false, rebuildEnded = false, lastAllow = false, lastFront = true;
    wchar_t control[64] = L""; GetEnvironmentVariableW(L"DARNER_PC_CONTROLS", control, 64);
    printf("CONTROL DARNER_PC_CONTROLS=%ls\n", control); fflush(stdout);
    while (true) {
        const ULONGLONG t = GetTickCount64() - g_scenarioStart;
        if (!scenarioMode() || t > 9000) { g_scriptAllowed = true; Sleep(100); continue; }
        scenarioFrame(t);
        if (bool(g_scriptAllowed) != lastAllow) { lastAllow = bool(g_scriptAllowed); printf("SCRIPT t=%llu allowed=%d\n", t, int(lastAllow)); fflush(stdout); }
        if (bool(g_front) != lastFront) { lastFront = bool(g_front); printf("FRONT t=%llu inFront=%d\n", t, int(lastFront)); fflush(stdout); }
        if (g_state.load() != g_lastStateCode) {
            g_lastStateCode = g_state.load();
            printf("STATE t=%llu code=%X script=%d\n", t, g_lastStateCode, int(bool(g_scriptAllowed)));
            fflush(stdout);
        }
        setKey(VK_LBUTTON, false); setKey(VK_RBUTTON, false);
        // Pause menu navigation / accept / back while the script is alive, then a 300 ms freeze fallback.
        if (t >= 2900 && t < 2980) setKey(VK_LBUTTON, true);
        if (t >= 3000 && t < 3080) setKey(VK_BACK, true);
        // A lookup of LB from the mapping walk, for the hidden weapon-wheel mapping.
        if ((t >= 2700 && t < 2740) || (t >= 5830 && t < 5870)) fakeHiddenLookupCall();
        if (t >= 5900 && !rebuildStarted) { rebuildStarted = true; image[0x0AB77B90 + 0x2788] = 1; printf("REBUILD_START t=%llu\n", t); fflush(stdout); }
        if (t >= 5950 && !fakeNewMapping[1]) {   // the game rebuilds only JUMP's mapping
            auto* nm = static_cast<uint8_t*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 0x30));
            uintptr_t list = fakeOriginalLists[1]; memcpy(nm + 0x10, &list, 8);
            uint32_t binding = 0x1001; memcpy(nm + 0x18, &binding, 4);
            fakeNewMapping[1] = reinterpret_cast<uintptr_t>(nm); fakeMappings[1][0] = fakeNewMapping[1];
            printf("REBUILT t=%llu JUMP mapping\n", t); fflush(stdout);
        }
        if (t >= 5980 && !rebuildEnded) { rebuildEnded = true; image[0x0AB77B90 + 0x2788] = 0; printf("REBUILD_END t=%llu\n", t); fflush(stdout); }
        if (g_inputDetour) g_inputDetour();
        reportActions();
        Sleep(10);
    }
}
API void scriptRegister(HMODULE, void (*f)()) {
    if (scenarioMode()) {
        g_scenarioStart = GetTickCount64();
        CreateThread(nullptr, 0, scenarioLoop, nullptr, 0, nullptr);
        CreateThread(nullptr, 0, [](void* p) -> DWORD { reinterpret_cast<void (*)()>(p)(); return 0; }, reinterpret_cast<void*>(f), 0, nullptr);
        return;
    }
    t0 = GetTickCount64(); CreateThread(nullptr, 0, [](void* p) -> DWORD { reinterpret_cast<void (*)()>(p)(); return 0; }, reinterpret_cast<void*>(f), 0, nullptr);
}
API void keyboardHandlerRegister(Handler h) { handler = h; }
API void scriptWait(DWORD ms) {
    if (scenarioMode()) {
        while (!g_scriptAllowed.load()) Sleep(10);   // held at the start menu and during the 300 ms freeze
        Sleep(ms ? ms : 10);
        return;
    }
    static std::map<std::string, bool> was; for (int i = 0; i < ACTION_COUNT; i++) { auto* s = NAMES[i]; const bool on = value(joaat(s)) != 0; if (on != was[s]) printf("%5llu ms  the game: %s %s\n", GetTickCount64() - t0, s + 6, on ? "ON" : "off"), was[s] = on; } fflush(stdout);
    frame++; Sleep(ms ? ms : 10); for (auto& k : plan) if (during(k.a, k.b) != k.down) k.down = !k.down, handler(k.vk, 1, k.scan, FALSE, FALSE, !k.down, !k.down);
    if (g_inputDetour) g_inputDetour();   // one game frame: the game reads input, then the hook applies values
    static bool wrote; if (!wrote && during(6200, 10500)) { wrote = true; const char* cmd = getenv("FAKE_CHANGE_COMMAND"); if (cmd && *cmd) { std::vector<char> line(cmd, cmd + strlen(cmd) + 1); STARTUPINFOA si{ sizeof si }; PROCESS_INFORMATION pi{}; if (CreateProcessA(nullptr, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) { WaitForSingleObject(pi.hProcess, 8000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } } else if (!getenv("FAKE_NO_AUTO_WRITE")) { std::ifstream f("mods/ViceKeys/vicekeys.ini", std::ios::binary); std::stringstream s; s << f.rdbuf(); f.close(); std::string t = s.str(); auto i = t.find("Space = JUMP"); if (i != std::string::npos) t.replace(i, 12, "L = JUMP"); std::ofstream("mods/ViceKeys/vicekeys.ini", std::ios::binary) << t; } }
}
API BOOL keyIsDown(int vk) {
    if (scenarioMode()) { auto i = g_keys.find(vk); return i != g_keys.end() && i->second; }
    for (auto& k : plan) if (k.vk == vk) return k.down; return FALSE;
}
API BOOL getMouseState(void* m) {
    memset(static_cast<char*>(m) + 4, 0, 20);
    if (scenarioMode()) {
        float x = g_mouseX.load(), y = g_mouseY.load(); int w = g_wheel.load(), inside = 1;
        memcpy(static_cast<char*>(m) + 4, &x, 4); memcpy(static_cast<char*>(m) + 8, &y, 4); memcpy(static_cast<char*>(m) + 12, &inside, 4);
        memcpy(static_cast<char*>(m) + 20, &w, 4);
        return g_front.load();
    }
    return TRUE;
}
API int inputOwnerPush(HMODULE, const char*, uint32_t) { return 1; } API void inputOwnerPop(int) {} API void blockGameKey(int) {} API void blockGameInput(uint32_t) {}
API void drawText(const char*, float, float, float, uint32_t, int) {} API void drawRect(float, float, float, float, uint32_t) {} API void drawGradient(float, float, float, float, uint32_t, uint32_t, int, float, float) {}
API void drawTextFont(const char*, float, float, float, uint32_t, int, int) {} API float getTextWidthFont(const char*, float, int) { return 0; } API void drawPoly(const float*, int, uint32_t) {} API int createFont(const char*, int, BOOL) { return 6; }
API void clipBegin(float, float, float, float) {} API void clipEnd() {} API int layerBegin(int) { return 1; } API void layerEnd() {} API void layerDraw(int, float, float) {} API int keyToText(DWORD, char*, int) { return 0; }
API uint32_t gameState(uint32_t*) { return scenarioMode() ? g_state.load() : 0; }
API BOOL phoneScreenOpen() { return scenarioMode() && g_phone.load() ? TRUE : FALSE; }
API void nativeInit(uint64_t i) { id = i; n = 0; } API void nativePush64(uint64_t v) { arg[n++] = v; } API BOOL nativeExists(uint64_t) { return TRUE; }
API uint64_t* nativeCall() {
    memset(ret, 0, sizeof ret); float f;
    switch (id) {
        case 0x6471F11FF69D8A77ull: ret[0] = 7; ret[1] = 1; break;
        case 0x045C4FA1175DA798ull: { uint32_t b = uint32_t(arg[2]); memcpy(&f, &b, 4); given[uint32_t(arg[1])] = {f, frame}; ret[0] = 1; break; }
        case 0x6A8DA5B50C5DE432ull: ret[0] = value(uint32_t(arg[1])) != 0; break;
        case 0xACD84A9C13C36472ull: f = value(uint32_t(arg[1])); memcpy(ret, &f, 4); break;
        case 0x02FB2A5D701F2DB0ull: ret[0] = value(joaat(NAMES[0])) != 0; break;
        case 0x465FE2ABC5781BB4ull: if (arg[2]) *reinterpret_cast<uint32_t*>(arg[2]) = 0x1B06D571u; ret[0] = 1; break;   // a pistol
        case 0x114246A28FA41D68ull: ret[0] = arg[0] == 0x1B06D571u; break;
        case 0x6C660BB25792A0F9ull: {   // GET_ENTITY_COORDS: a stand-in position that moves when the game sees an action
            float x = value(joaat("INPUT_MOVE_LR")) * 2.0f, y = value(joaat("INPUT_MOVE_UD")) * 2.0f, z = value(joaat("INPUT_JUMP"));
            memcpy(ret, &x, 4); memcpy(reinterpret_cast<char*>(ret) + 4, &y, 4); memcpy(reinterpret_cast<char*>(ret) + 8, &z, 4);
            break;
        }
    }
    return ret;
}
API BOOL memRead(const void* a, void* o, size_t s) { SIZE_T g; return ReadProcessMemory(GetCurrentProcess(), a, o, s, &g); }
API BOOL memWrite(void* a, const void* i, size_t s) { SIZE_T g; return WriteProcessMemory(GetCurrentProcess(), a, i, s, &g); }
static uint64_t fakeLookup(uintptr_t, uintptr_t, const uint32_t*) { return 0; }
API int hookInstall(HMODULE, void* target, void* detour, void** original, const void* expected, int expectedSize) {
    if (!image) return 0;
    if (target == image + LOOKUP && expectedSize == 0) { putJump(image + LOOKUP, detour); *original = reinterpret_cast<void*>(&fakeLookup); return 2; }
    if (target != image + 0x41CB8E0 || expectedSize <= 0 || memcmp(target, expected, size_t(expectedSize))) { printf("fake hookInstall: bad target or bytes\n"); return 0; }
    { uint8_t* f = image + 0x501BDD0; void* to = reinterpret_cast<void*>(&resolve); f[0] = 0x48; f[1] = 0xB8; memcpy(f + 2, &to, 8); f[10] = 0xFF; f[11] = 0xE0; }   // now that the checked bytes were read, use the stand-in
    g_inputDetour = reinterpret_cast<void (*)()>(detour); *original = reinterpret_cast<void*>(&fakeInputUpdate); return 1;
}
API void* getGameImage(size_t* size) {   // the same places as in the game; a jump to resolve() takes the place of the checked bytes later
    *size = 0xB073000; if (image) return image;
    image = static_cast<uint8_t*>(VirtualAlloc(nullptr, *size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    static const uint8_t b[] = {
#include "../src/resolve_bytes.inc"
    };
    uint8_t* f = image + 0x501BDD0; memcpy(f, b, sizeof b);
    static const uint8_t input_bytes[] = {0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8d, 0x0d, 0xac, 0xc2, 0x9a, 0x06, 0xe8, 0x4f, 0x92, 0xe3, 0xfb, 0xe8, 0x7a, 0x99, 0x23, 0xfd, 0xe8, 0xe5};
    if (getenv("FAKE_INPUT_BAD")) memset(image + 0x41CB8E0, 0xCC, sizeof input_bytes);
    else memcpy(image + 0x41CB8E0, input_bytes, sizeof input_bytes);
    uint8_t* call = image + 0x223303A; call[0] = 0xE8; int32_t rel = 0x41CB8E0 - 0x0223303A - 5; memcpy(call + 1, &rel, 4);
    putJump(image + 0x054579F0, reinterpret_cast<void*>(&fakeGetDev));
    putJump(image + 0x041C9310, reinterpret_cast<void*>(&fakeAttach));
    putJump(image + 0x04D9C140, reinterpret_cast<void*>(&fakeAlloc));
    putJump(image + 0x01BA5250, reinterpret_cast<void*>(&fakeMark));
    putJump(image + 0x041C94D0, reinterpret_cast<void*>(&fakePush));
    image[LOOKUP] = 0xC3;   // a ret; the scenario replaces this with a jump when the lookup hook is installed
    uint8_t* cs = image + LOOKUP_CALL; cs[0] = 0xE8; int32_t lr = int32_t(LOOKUP - LOOKUP_CALL - 5); memcpy(cs + 1, &lr, 4); cs[5] = 0xC3;   // the test calls this site directly, so return after its call
    if (getenv("FAKE_CALL_REDIRECTED")) { uintptr_t other = reinterpret_cast<uintptr_t>(image + 0x200000); int32_t r2 = int32_t(other - (0x0223303A + 5)); memcpy(call + 1, &r2, 4); }
    uint8_t* pad = image + 0xAB778D0; void* any = image; memcpy(pad + 0x308, &any, 8);
    for (int i = 0; i < ACTION_COUNT; i++) {
        uint32_t h = joaat(NAMES[i]), one = 1; uint16_t index = uint16_t(IDS[i] + 1); uint8_t scheme = 1; float* r = rows[index];
        memcpy(image + 0x06191240 + 4 * IDS[i], &h, 4); memcpy(pad + 0x2A50 + 4 * IDS[i], &index, 2); memcpy(pad + 0x2A52 + 4 * IDS[i], &scheme, 1);
        memcpy(action[index] + 0xD4, &one, 4); memcpy(action[index] + 0xD8, &r, 8);
        const uintptr_t list = reinterpret_cast<uintptr_t>(fakeListMem[i]);
        uint32_t header[4] = {1, 1, 0, 0}; const uintptr_t entriesAt = list + 0x10; memcpy(&header[2], &entriesAt, 8); memcpy(reinterpret_cast<void*>(list), header, sizeof header);
        uint32_t entry[3] = {0x1001, 0xF000, 1}; memcpy(reinterpret_cast<void*>(list + 0x10), entry, sizeof entry);
        fakeMappings[i][0] = reinterpret_cast<uintptr_t>(&action[index][0x80]); fakeMappings[i][1] = 0;
        *reinterpret_cast<uintptr_t*>(action[index] + 0x80 + 0x10) = list; fakeOriginalLists[i] = list;
        memcpy(action[index] + 4, &one, 4); uintptr_t mp = reinterpret_cast<uintptr_t>(fakeMappings[i]); memcpy(action[index] + 8, &mp, 8);
    }
    if (getenv("FAKE_MANY")) {   // several hundred mappings for the hook's timing test
        for (int i = 0; i < ACTION_COUNT; i++) {
            const uint32_t n = 60; uintptr_t* array = static_cast<uintptr_t*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, n * sizeof(uintptr_t)));
            for (uint32_t j = 0; j < n; j++) {
                uint8_t* mapping = static_cast<uint8_t*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 0x30));
                uint32_t* list = static_cast<uint32_t*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 0x30));
                uint32_t header[2] = {1, 1}; uintptr_t entries = reinterpret_cast<uintptr_t>(list + 4);
                memcpy(list, header, 8); memcpy(list + 2, &entries, 8); uint32_t entry[3] = {0x1001 + j, 0xF000, 1}; memcpy(list + 4, entry, 12);
                uintptr_t lp = reinterpret_cast<uintptr_t>(list); uint32_t binding = 0x1001; memcpy(mapping + 0x10, &lp, 8); memcpy(mapping + 0x18, &binding, 4);
                array[j] = reinterpret_cast<uintptr_t>(mapping);
                if (j == 0) fakeOriginalLists[i] = lp;
            }
            const int index = IDS[i] + 1; memcpy(action[index] + 4, &n, 4); uintptr_t ap = reinterpret_cast<uintptr_t>(array); memcpy(action[index] + 8, &ap, 8);
        }
    }
    {   // a hidden LB mapping outside the action table (binding 0x202B5), found through the mapper lookup
        uint32_t* hl = hiddenListMem; uint32_t header[2] = {1, 1}; uintptr_t entries = reinterpret_cast<uintptr_t>(hl + 4); header[0] = 1; header[1] = 1;
        memcpy(hl, header, 8); memcpy(hl + 2, &entries, 8); uint32_t entry[3] = {0x3008, 0xF000, 1}; memcpy(hl + 4, entry, 12);
        memset(hiddenMapping, 0, sizeof hiddenMapping); uintptr_t list = reinterpret_cast<uintptr_t>(hl); memcpy(hiddenMapping + 0x10, &list, 8); uint32_t binding = 0x202B5; memcpy(hiddenMapping + 0x18, &binding, 4);
        static uint32_t hiddenKey = 0x3008; fakeHiddenKey = &hiddenKey; fakeHiddenSlot = reinterpret_cast<uintptr_t>(&hiddenSlotValue); fakeHiddenSite = reinterpret_cast<uintptr_t>(image + LOOKUP_CALL);
    }
    return image;
}
