// A stand-in for ViceHook.dll and the game, to run ViceKeys.dll on the desktop. GPL-3.0.
// W for 1 s, Enter for 1 s, then vicekeys.ini changes jump to L: Space, then L. FAKE_NATIVE=0: the game ignores way 1. Both 0: it ignores way 2 too.
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#define API extern "C" __declspec(dllexport)
static uint64_t id, arg[16], ret[16]; static int n, frame; static ULONGLONG t0; static uint8_t* image; static const char* const NAMES[] = {"INPUT_LOOK_BEHIND", "INPUT_JUMP", "INPUT_MOVE_UD", "INPUT_ATTACK"}; static const int IDS[] = {0x37, 0x20, 0x21, 0x33};
static uint8_t action[0x35B][0x200]; static float rows[0x35B][16]; struct Set { float v; int at; }; static std::map<uint32_t, Set> given;
static uint32_t joaat(const char* s) { uint32_t h = 0; for (; *s; s++) { h += uint32_t(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s); h += h << 10; h ^= h >> 6; } h += h << 3; h ^= h >> 11; return h + (h << 15); }
static bool off(const char* e) { const char* v = getenv(e); return v && *v == '0'; }
static float value(uint32_t h) { if (!off("FAKE_NATIVE")) { auto i = given.find(h); if (i != given.end() && frame - i->second.at <= 1) return i->second.v; } if (!off("FAKE_WRITE")) for (int i = 0; i < 4; i++) if (joaat(NAMES[i]) == h) return rows[IDS[i] + 1][1]; return 0; }
static uintptr_t resolve(uintptr_t, uint8_t, uint16_t index, uint8_t) { return reinterpret_cast<uintptr_t>(action[index]); }
static bool during(ULONGLONG a, ULONGLONG b) { auto t = GetTickCount64() - t0; return t > a && t < b; }
struct K { int vk; BYTE scan; ULONGLONG a, b; bool down; }; static K plan[] = {{'W', 0x11, 1500, 2500, false}, {VK_RETURN, 0x1C, 3000, 4000, false}, {VK_SPACE, 0x39, 5500, 6200, false}, {'L', 0x26, 6800, 7800, false}};
using Handler = void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL); static Handler handler;
API void scriptRegister(HMODULE, void (*f)()) { t0 = GetTickCount64(); CreateThread(nullptr, 0, [](void* p) -> DWORD { reinterpret_cast<void (*)()>(p)(); return 0; }, reinterpret_cast<void*>(f), 0, nullptr); }
API void keyboardHandlerRegister(Handler h) { handler = h; }
API void scriptWait(DWORD ms) {
    static std::map<std::string, bool> was; for (auto* s : NAMES) { const bool on = value(joaat(s)) != 0; if (on != was[s]) printf("%5llu ms  the game: %s %s\n", GetTickCount64() - t0, s + 6, on ? "ON" : "off"), was[s] = on; } fflush(stdout);
    frame++; Sleep(ms ? ms : 10); for (auto& k : plan) if (during(k.a, k.b) != k.down) k.down = !k.down, handler(k.vk, 1, k.scan, FALSE, FALSE, !k.down, !k.down);
    static bool wrote; if (!wrote && during(4500, 9000)) { wrote = true; std::ifstream f("mods/ViceKeys/vicekeys.ini", std::ios::binary); std::stringstream s; s << f.rdbuf(); f.close(); std::string t = s.str(); auto i = t.find("Space = JUMP"); if (i != std::string::npos) t.replace(i, 12, "L = JUMP"); std::ofstream("mods/ViceKeys/vicekeys.ini", std::ios::binary) << t; }
}
API BOOL keyIsDown(int vk) { for (auto& k : plan) if (k.vk == vk) return k.down; return FALSE; }
API BOOL getMouseState(void* m) { memset(static_cast<char*>(m) + 4, 0, 20); return TRUE; }
API int inputOwnerPush(HMODULE, const char*, uint32_t) { return 1; } API void inputOwnerPop(int) {} API void blockGameKey(int) {} API void blockGameInput(uint32_t) {}
API void drawText(const char*, float, float, float, uint32_t, int) {} API void drawRect(float, float, float, float, uint32_t) {} API void drawGradient(float, float, float, float, uint32_t, uint32_t, int, float, float) {}
API void drawTextFont(const char*, float, float, float, uint32_t, int, int) {} API float getTextWidthFont(const char*, float, int) { return 0; } API void drawPoly(const float*, int, uint32_t) {} API int createFont(const char*, int, BOOL) { return 6; }
API void clipBegin(float, float, float, float) {} API void clipEnd() {} API int layerBegin(int) { return 1; } API void layerEnd() {} API void layerDraw(int, float, float) {} API int keyToText(DWORD, char*, int) { return 0; } API uint32_t gameState(uint32_t*) { return 0; } API BOOL phoneScreenOpen() { return FALSE; }
API void nativeInit(uint64_t i) { id = i; n = 0; } API void nativePush64(uint64_t v) { arg[n++] = v; } API BOOL nativeExists(uint64_t) { return TRUE; }
API uint64_t* nativeCall() {
    memset(ret, 0, sizeof ret); float f;
    switch (id) {
        case 0x6471F11FF69D8A77ull: ret[0] = 7; ret[1] = 1; break;
        case 0x045C4FA1175DA798ull: { uint32_t b = uint32_t(arg[2]); memcpy(&f, &b, 4); given[uint32_t(arg[1])] = {f, frame}; ret[0] = 1; break; }
        case 0x6A8DA5B50C5DE432ull: ret[0] = value(uint32_t(arg[1])) != 0; break;
        case 0xACD84A9C13C36472ull: f = value(uint32_t(arg[1])); memcpy(ret, &f, 4); break;
        case 0x02FB2A5D701F2DB0ull: ret[0] = value(joaat(NAMES[0])) != 0; break;
    }
    return ret;
}
API BOOL memRead(const void* a, void* o, size_t s) { SIZE_T g; return ReadProcessMemory(GetCurrentProcess(), a, o, s, &g); }
API BOOL memWrite(void* a, const void* i, size_t s) { SIZE_T g; return WriteProcessMemory(GetCurrentProcess(), a, i, s, &g); }
API void* getGameImage(size_t* size) {   // the same places as in the game; a jump to resolve() takes the place of the checked bytes later
    *size = 0xB073000; if (image) return image;
    image = static_cast<uint8_t*>(VirtualAlloc(nullptr, *size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    static const uint8_t b[] = {
#include "../src/resolve_bytes.inc"
    };
    uint8_t* f = image + 0x501BDD0; memcpy(f, b, sizeof b);
    CreateThread(nullptr, 0, [](void* p) -> DWORD { Sleep(100); auto* c = static_cast<uint8_t*>(p); void* to = reinterpret_cast<void*>(&resolve); c[0] = 0x48; c[1] = 0xB8; memcpy(c + 2, &to, 8); c[10] = 0xFF; c[11] = 0xE0; return 0; }, f, 0, nullptr);
    uint8_t* pad = image + 0xAB778D0; void* any = image; memcpy(pad + 0x308, &any, 8);
    for (int i = 0; i < 4; i++) { uint32_t h = joaat(NAMES[i]), one = 1; uint16_t index = uint16_t(IDS[i] + 1); uint8_t scheme = 1; float* r = rows[index]; memcpy(image + 0x06191240 + 4 * IDS[i], &h, 4); memcpy(pad + 0x2A50 + 4 * IDS[i], &index, 2); memcpy(pad + 0x2A52 + 4 * IDS[i], &scheme, 1); memcpy(action[index] + 0xD4, &one, 4); memcpy(action[index] + 0xD8, &r, 8); }
    return image;
}
