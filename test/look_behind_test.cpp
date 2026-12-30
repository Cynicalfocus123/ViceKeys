// ViceKeysTest.dll: one question, "can a mod make the game look behind with Enter, without truekeys?"
// On foot, Enter held = INPUT_LOOK_BEHIND. Everything it sees goes to mods\ViceKeys\look-behind-test.log. GPL-3.0.
// Way 2 (writing the action's value) follows the action layout found by truekeys (github.com/FiveNine/truekeys, GPL-3.0).
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <vector>

namespace fs = std::filesystem;
namespace {
#define EXPORTS(X) \
    X(scriptRegister, void, (HMODULE, void (*)())) X(scriptWait, void, (DWORD)) X(keyIsDown, BOOL, (int)) \
    X(drawText, void, (const char*, float, float, float, uint32_t, int)) X(drawRect, void, (float, float, float, float, uint32_t)) \
    X(nativeInit, void, (uint64_t)) X(nativePush64, void, (uint64_t)) X(nativeCall, uint64_t*, ()) X(nativeExists, BOOL, (uint64_t)) \
    X(memRead, BOOL, (const void*, void*, size_t)) X(memWrite, BOOL, (void*, const void*, size_t)) X(getGameImage, void*, (size_t*))
#define X(name, ret, args) ret (*p_##name) args = nullptr;
EXPORTS(X)
#undef X

struct Entity { uint64_t a = 0, b = 0; };
HMODULE self;
fs::path logFile;

void log(const char* f, ...) {
    char t[1024]; va_list v; va_start(v, f); vsnprintf(t, sizeof t, f, v); va_end(v);
    if (FILE* o = _wfopen(logFile.c_str(), L"ab")) {
        SYSTEMTIME s; GetLocalTime(&s);
        fprintf(o, "%04d-%02d-%02d %02d:%02d:%02d.%03d  %s\r\n", s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, s.wSecond, s.wMilliseconds, t);
        fclose(o);
    }
}
constexpr uint32_t joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; s++) { h += uint32_t(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s); h += h << 10; h ^= h >> 6; }
    h += h << 3; h ^= h >> 11; return h + (h << 15);
}
constexpr uint32_t LOOK_BEHIND = joaat("INPUT_LOOK_BEHIND");
static_assert(LOOK_BEHIND == 0x9959A6F0u, "the game's name hash");

template <class R> R native(uint64_t id, std::initializer_list<uint64_t> args) {
    R out{}; if (!p_nativeExists(id)) return out;
    p_nativeInit(id); for (auto a : args) p_nativePush64(a);
    if (auto* r = p_nativeCall()) memcpy(&out, r, sizeof out);
    return out;
}
bool yes(uint64_t id, std::initializer_list<uint64_t> args) { return native<uint32_t>(id, args) & 0xFF; }
constexpr uint64_t PLAYER_PED_ID = 0x6471F11FF69D8A77ull, IS_PED_ON_FOOT = 0x4C80A64DFE011982ull, SET_CONTROL_VALUE_NEXT_FRAME = 0x045C4FA1175DA798ull,
    IS_CONTROL_PRESSED = 0x6A8DA5B50C5DE432ull, CAM_LOOKING_BEHIND = 0x02FB2A5D701F2DB0ull, CAM_RELATIVE_HEADING = 0xFB7667553B540AC9ull;

// ---- way 1: the game's own function for scripts ------------------------------------------------------------------------
bool sendByNative() {
    const float v = 1.0f; uint32_t bits; memcpy(&bits, &v, 4);
    return yes(SET_CONTROL_VALUE_NEXT_FRAME, {0, LOOK_BEHIND, bits});
}

// ---- way 2: the action's value, written where the game keeps it ----------------------------------------------------------
template <class T> bool rd(uintptr_t at, T& v) { return p_memRead(reinterpret_cast<const void*>(at), &v, sizeof v); }
template <class T> bool wr(uintptr_t at, const T& v) { return p_memWrite(reinterpret_cast<void*>(at), &v, sizeof v); }
constexpr uintptr_t PAD_ONE = 0x0AB778D0, RESOLVE_ACTION = 0x0501BDD0;
constexpr int LOOK_BEHIND_ID = 0x37;
const unsigned char RESOLVE_BYTES[] = {
#include "resolve_bytes.inc"
};
uintptr_t base;
bool layoutKnown() {   // only on the game build these places were found on
    size_t size = 0; base = reinterpret_cast<uintptr_t>(p_getGameImage(&size));
    unsigned char b[sizeof RESOLVE_BYTES];
    return base && size > PAD_ONE + 0x4000 && p_memRead(reinterpret_cast<const void*>(base + RESOLVE_ACTION), b, sizeof b) && !memcmp(b, RESOLVE_BYTES, sizeof b);
}
uintptr_t lookBehindAction() {
    const uintptr_t pad = base + PAD_ONE, binding = pad + 0x2A50 + 4 * LOOK_BEHIND_ID;
    uintptr_t actions = 0; uint8_t scheme = 0, bindingScheme = 0; uint16_t index = 0;
    if (!rd(pad + 0x308, actions) || !rd(pad + 0x2A45, scheme) || !rd(binding, index) || !rd(binding + 2, bindingScheme) || !actions || !index || !bindingScheme) return 0;
    auto resolve = reinterpret_cast<uintptr_t (*)(uintptr_t, uint8_t, uint16_t, uint8_t)>(base + RESOLVE_ACTION);
    return resolve(actions, scheme, index, bindingScheme);
}
bool writeValue(float value) {
    const uintptr_t action = lookBehindAction(); if (!action) return false;
    uint32_t count = 0; uintptr_t rows = 0; float old = 0; uint8_t flags = 0;
    if (!rd(action + 0xD4, count) || !count || !rd(action + 0xD8, rows) || !rows || !rd(rows + 4, old) || !rd(action + 0x158, flags)) return false;
    flags = value != 0 ? uint8_t((flags | 1) & ~0x10) : uint8_t(flags & ~5);
    if (value != 0) flags = old == 0 ? flags | 4 : flags & ~4;
    return wr(rows + 12, old) && wr(rows + 4, value) && wr(action + 0x158, flags);
}

// ---- is truekeys in the game? ------------------------------------------------------------------------------------------
std::string utf8(const std::wstring& w) {
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), nullptr, 0, nullptr, nullptr); std::string o(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), int(w.size()), &o[0], n, nullptr, nullptr); return o;
}
std::string slurp(const fs::path& p, size_t most) {
    std::string s; HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return s;
    s.resize(most); DWORD n = 0; if (!ReadFile(h, &s[0], DWORD(most), &n, nullptr)) n = 0;
    CloseHandle(h); s.resize(n); return s;
}
int truekeysCopies() {   // by what is in the file, since one of the copies has another DLL's name
    static const std::string mark = std::string("truekeys_") + "dll_main";
    std::vector<HMODULE> m(1024); DWORD need = 0; int found = 0;
    if (!EnumProcessModules(GetCurrentProcess(), m.data(), DWORD(m.size() * sizeof(HMODULE)), &need)) { log("the list of loaded files can't be read"); return -1; }
    m.resize(std::min<size_t>(m.size(), need / sizeof(HMODULE)));
    for (HMODULE h : m) {
        wchar_t p[2048]; if (h == self || !GetModuleFileNameW(h, p, 2048)) continue;
        std::error_code e; auto size = fs::file_size(p, e); if (e || size > 12u << 20) continue;
        if (std::wstring(p).find(L"\\Windows\\") != std::wstring::npos) continue;
        if (slurp(p, size_t(size)).find(mark) != std::string::npos) found++, log("truekeys IS in the game: %s", utf8(p).c_str());
    }
    return found;
}
std::string darnersMode(const fs::path& darner) {   // Darner's newest log says who has the keyboard
    fs::path newest; fs::file_time_type at{}; std::error_code e;
    for (auto& f : fs::directory_iterator(darner / "logs", e)) {
        auto n = f.path().filename().wstring(); std::error_code e2; auto t = f.last_write_time(e2);
        if (n.find(L"darner-play-") == 0 && n.find(L"-native") != std::wstring::npos && !e2 && (newest.empty() || t > at)) newest = f.path(), at = t;
    }
    std::string s = slurp(newest, 4u << 20);
    for (const char* k : {"mouse and keyboard: ", "input: external keyboard and mouse", "input: a mod brings its own keyboard"}) {
        size_t i = s.find(k); if (i != std::string::npos) return s.substr(i, s.find_first_of("\r\n", i) - i);
    }
    return "";
}

// ---- the test ------------------------------------------------------------------------------------------------------------
void run() {
    const fs::path darner = logFile.parent_path().parent_path().parent_path();
    const int copies = truekeysCopies(); const std::string mode = darnersMode(darner);
    const bool builtIn = mode.empty() || mode.find("TrueKeys has them") != std::string::npos, clean = copies == 0 && !builtIn;
    log("truekeys files loaded: %d", copies);
    log("Darner says: %s", mode.empty() ? "(no line about the keyboard found in its log)" : mode.c_str());
    log(clean ? "CLEAN: no truekeys in this game" : "NOT CLEAN: truekeys is on, so this run does not prove it works without it");
    for (auto id : {PLAYER_PED_ID, IS_PED_ON_FOOT, SET_CONTROL_VALUE_NEXT_FRAME, IS_CONTROL_PRESSED, CAM_LOOKING_BEHIND, CAM_RELATIVE_HEADING})
        if (!p_nativeExists(id)) log("the game has no function %016llX", static_cast<unsigned long long>(id));
    const bool way2 = layoutKnown(); log("way 2 (writing the value) %s", way2 ? "can be used on this game build" : "can't be used: another game build");

    int way = 1, press = 0, frames = 0, sent = 0, seen = 0, behind = 0; bool held = false, wasBehind = false, ready = false; float before = 0, turned = 0; ULONGLONG since = 0;
    std::string last = "Hold Enter on foot for 1 second";
    for (;; p_scriptWait(0)) {
        const Entity me = native<Entity>(PLAYER_PED_ID, {});
        if (!me.a && !me.b) { held = false; continue; }
        if (!ready) ready = true, log("the player is in the world, Enter can be tested");
        const bool foot = yes(IS_PED_ON_FOOT, {me.a, me.b}), down = p_keyIsDown(VK_RETURN) && foot;
        if (down && !held) {
            held = true; press++; frames = sent = seen = behind = 0; turned = 0; since = GetTickCount64();
            before = native<float>(CAM_RELATIVE_HEADING, {}); wasBehind = yes(CAM_LOOKING_BEHIND, {});
            log("press %d, way %d: camera at %.1f degrees, looking behind already: %s", press, way, before, wasBehind ? "yes" : "no");
        }
        if (down) {
            frames++; if (way == 1 ? sendByNative() : writeValue(1)) sent++;
            if (yes(IS_CONTROL_PRESSED, {0, LOOK_BEHIND})) seen++;
            if (yes(CAM_LOOKING_BEHIND, {})) behind++;
            float d = native<float>(CAM_RELATIVE_HEADING, {}) - before; while (d > 180) d -= 360; while (d < -180) d += 360;
            if (d < 0) d = -d;
            if (d > turned) turned = d;
        } else if (held) {
            held = false; if (way == 2) writeValue(0);
            const auto ms = GetTickCount64() - since; const bool ok = behind > 0 && !wasBehind;
            log("press %d let go after %llu ms, %d frames: sent %d, game saw the action %d, game says looking behind %d, camera turned up to %.1f degrees", press, static_cast<unsigned long long>(ms), frames, sent, seen, behind, turned);
            char t[160];
            if (ok) snprintf(t, sizeof t, "Way %d WORKED: the game looked behind", way), log("RESULT press %d: way %d WORKED%s", press, way, clean ? ", without truekeys" : " (but truekeys was on)");
            else if (ms < 500) snprintf(t, sizeof t, "Too short, hold Enter for 1 second"), log("RESULT press %d: too short to tell", press);
            else {
                log("RESULT press %d: way %d did NOT look behind", press, way);
                snprintf(t, sizeof t, "Way %d did not work", way);
                if (way2) way = 3 - way, snprintf(t + strlen(t), sizeof t - strlen(t), ". Hold Enter again to try way %d", way);
            }
            last = t;
        }
        p_drawRect(0.01f, 0.012f, 0.40f, 0.062f, 0x101418D0);
        p_drawText(clean ? "ViceKeys test: truekeys is OFF" : "ViceKeys test: truekeys is still ON", 0.018f, 0.018f, 0.022f, clean ? 0x8CE99AFF : 0xFFB454FF, 0);
        p_drawText(foot ? last.c_str() : "Get out and stand on foot", 0.018f, 0.044f, 0.022f, 0xFFFFFFFF, 0);
    }
}
void scriptMain() {
    try { run(); } catch (const std::exception& e) { log("stopped: %s", e.what()); } catch (...) { log("stopped"); }
    for (;;) p_scriptWait(1000);
}
DWORD WINAPI waitForHook(void*) {
    std::error_code e; fs::create_directories(logFile.parent_path(), e); fs::remove(logFile, e);
    log("ViceKeys look behind test 1, waiting for ViceHook");
    for (int i = 0; i < 3000; i++, Sleep(100)) {
        HMODULE v = GetModuleHandleW(L"ViceHook.dll"); if (!v) continue;
        const char* missing = nullptr;
#define X(name, ret, args) if (!(p_##name = reinterpret_cast<ret(*) args>(reinterpret_cast<void*>(GetProcAddress(v, #name))))) missing = #name;
        EXPORTS(X)
#undef X
        if (missing) { log("this ViceHook has no %s", missing); return 0; }
        p_scriptRegister(self, scriptMain); log("ViceHook found, script registered");
        return 0;
    }
    log("ViceHook never came"); return 0;
}
}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    self = module; DisableThreadLibraryCalls(module);
    HMODULE pin; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(&waitForHook), &pin);
    wchar_t at[2048]; DWORD n = GetModuleFileNameW(module, at, 2048); if (!n || n >= 2048) return TRUE;
    try { logFile = fs::path(at).parent_path() / "ViceKeys" / "look-behind-test.log"; } catch (...) { return TRUE; }
    if (HANDLE t = CreateThread(nullptr, 0, waitForHook, nullptr, 0, nullptr)) CloseHandle(t);
    return TRUE;
}
