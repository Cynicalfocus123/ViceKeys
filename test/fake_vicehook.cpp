// A stand-in for ViceHook.dll and the game, to try ViceKeys.dll on the desktop. GPL-3.0.
// Enter for 1 s, twice. Then vicekeys.ini puts the action on Mouse 4: Enter (nothing may happen), Mouse 4. FAKE_NATIVE=0: the game ignores way 1. The camera looks behind while it gets the action.
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#define API extern "C" __declspec(dllexport)
static uint64_t id, arg[16], ret[16]; static int n; static ULONGLONG t0; static int sentFrame = -9, frame;
static float rowValue[16]; static uint8_t action[0x200], *image;
static bool way1() { const char* e = getenv("FAKE_NATIVE"); return !e || *e != '0'; }
static bool behind() { return (way1() && frame - sentFrame <= 1) || rowValue[1] != 0; }
static uintptr_t resolve(uintptr_t, uint8_t, uint16_t, uint8_t) { return reinterpret_cast<uintptr_t>(action); }
API void scriptRegister(HMODULE, void (*f)()) { t0 = GetTickCount64(); CreateThread(nullptr, 0, [](void* p) -> DWORD { reinterpret_cast<void (*)()>(p)(); return 0; }, reinterpret_cast<void*>(f), 0, nullptr); }
using Handler = void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL); static Handler handler; static bool enterDown;
static bool during(ULONGLONG a, ULONGLONG b) { auto t = GetTickCount64() - t0; return t > a && t < b; }
static bool enter() { return during(500, 1500) || during(2000, 3000) || during(5500, 6500); }
API void keyboardHandlerRegister(Handler h) { handler = h; }
API void scriptWait(DWORD ms) {
    frame++; Sleep(ms ? ms : 10);
    if (enter() != enterDown) enterDown = !enterDown, handler(VK_RETURN, 1, 0x1C, FALSE, FALSE, !enterDown, !enterDown);
    static bool wrote; if (!wrote && during(3500, 9000)) { wrote = true; if (FILE* f = fopen("mods/ViceKeys/vicekeys.ini", "wb")) fputs("[options]\nopen_key = Minus\n[foot]\nMouse4 = LOOK_BEHIND\n", f), fclose(f); }
}
API BOOL keyIsDown(int vk) { return vk == VK_RETURN ? enter() : vk == VK_XBUTTON1 ? during(7000, 8000) : FALSE; }
API BOOL getMouseState(void* m) { memset(static_cast<char*>(m) + 4, 0, 20); return TRUE; }
API int inputOwnerPush(HMODULE, const char*, uint32_t) { return 1; }
API void inputOwnerPop(int) {}
API void blockGameKey(int) {}
API void drawGradient(float, float, float, float, uint32_t, uint32_t, int, float, float) {}
API void drawTextFont(const char*, float, float, float, uint32_t, int, int) {}
API float getTextWidthFont(const char*, float, int) { return 0; }
API void drawPoly(const float*, int, uint32_t) {}
API void drawText(const char*, float, float, float, uint32_t, int) {}
API void drawRect(float, float, float, float, uint32_t) {}
API void nativeInit(uint64_t i) { id = i; n = 0; }
API void nativePush64(uint64_t v) { arg[n++] = v; }
API BOOL nativeExists(uint64_t) { return TRUE; }
API uint64_t* nativeCall() {
    memset(ret, 0, sizeof ret); float f = behind() ? 180.f : 3.f;
    switch (id) {
        case 0x6471F11FF69D8A77ull: ret[0] = 7; ret[1] = 1; break;
        case 0x4C80A64DFE011982ull: ret[0] = arg[0] == 7 && arg[1] == 1; break;
        case 0x045C4FA1175DA798ull: if (n == 3 && arg[0] == 0 && arg[1] == 0x9959A6F0u && arg[2] == 0x3F800000u) sentFrame = frame, ret[0] = 1; break;
        case 0x6A8DA5B50C5DE432ull: case 0x02FB2A5D701F2DB0ull: ret[0] = behind(); break;
        case 0xFB7667553B540AC9ull: memcpy(ret, &f, 4); break;
    }
    return ret;
}
API BOOL memRead(const void* a, void* o, size_t s) { SIZE_T g; return ReadProcessMemory(GetCurrentProcess(), a, o, s, &g); }
API BOOL memWrite(void* a, const void* i, size_t s) { SIZE_T g; return WriteProcessMemory(GetCurrentProcess(), a, i, s, &g); }
API void* getGameImage(size_t* size) {   // the same places as in the game, with the lookup's first bytes and a jump to resolve() behind the check
    *size = 0xB073000;
    if (image) return image;
    image = static_cast<uint8_t*>(VirtualAlloc(nullptr, *size, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    static const uint8_t b[] = {
#include "../src/resolve_bytes.inc"
    };
    uint8_t* f = image + 0x501BDD0; memcpy(f, b, sizeof b);
    // the test reads the bytes once, then calls: by then a jump stands there
    CreateThread(nullptr, 0, [](void* p) -> DWORD { Sleep(400); auto* c = static_cast<uint8_t*>(p); void* to = reinterpret_cast<void*>(&resolve);
        c[0] = 0x48; c[1] = 0xB8; memcpy(c + 2, &to, 8); c[10] = 0xFF; c[11] = 0xE0; return 0; }, f, 0, nullptr);
    uint8_t* pad = image + 0xAB778D0; void* any = image; float* rows = rowValue; uint32_t one = 1; uint16_t index = 5; uint8_t scheme = 1;
    memcpy(pad + 0x308, &any, 8); memcpy(pad + 0x2A50 + 4 * 0x37, &index, 2); memcpy(pad + 0x2A50 + 4 * 0x37 + 2, &scheme, 1);
    memcpy(action + 0xD4, &one, 4); memcpy(action + 0xD8, &rows, 8);
    return image;
}
