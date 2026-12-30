// ViceKeys.dll: plays the keyboard and mouse as vicekeys.ini says, and shows and changes the keys in a window over the game. GPL-3.0.
// It draws and calls the game through ViceHook.dll. Way 2 of sending an action (writing its value) follows the action layout
// found by truekeys (github.com/FiveNine/truekeys, GPL-3.0).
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
#include <map>
#include <set>
#include <string>
#include <vector>
#include "keys.hpp"
#include "engine.hpp"
#include "ui.hpp"

namespace fs = std::filesystem;
namespace {
struct Mouse { uint32_t size; float x, y; BOOL inside; uint32_t buttons; int32_t wheel; };
using KeyHandler = void (*)(DWORD, WORD, BYTE, BOOL, BOOL, BOOL, BOOL);
#define EXPORTS(X) \
    X(scriptRegister, void, (HMODULE, void (*)())) X(scriptWait, void, (DWORD)) X(keyIsDown, BOOL, (int)) X(keyboardHandlerRegister, void, (KeyHandler)) \
    X(getMouseState, BOOL, (Mouse*)) X(inputOwnerPush, int, (HMODULE, const char*, uint32_t)) X(inputOwnerPop, void, (int)) X(blockGameKey, void, (int)) \
    X(drawGradient, void, (float, float, float, float, uint32_t, uint32_t, int, float, float)) X(drawTextFont, void, (const char*, float, float, float, uint32_t, int, int)) \
    X(getTextWidthFont, float, (const char*, float, int)) X(drawPoly, void, (const float*, int, uint32_t)) X(createFont, int, (const char*, int, BOOL)) X(clipBegin, void, (float, float, float, float)) X(clipEnd, void, ()) \
    X(layerBegin, int, (int)) X(layerEnd, void, ()) X(layerDraw, void, (int, float, float)) X(keyToText, int, (DWORD, char*, int)) X(blockGameInput, void, (uint32_t)) \
    X(gameState, uint32_t, (uint32_t*)) X(phoneScreenOpen, BOOL, ()) \
    X(drawText, void, (const char*, float, float, float, uint32_t, int)) X(drawRect, void, (float, float, float, float, uint32_t)) \
    X(nativeInit, void, (uint64_t)) X(nativePush64, void, (uint64_t)) X(nativeCall, uint64_t*, ()) X(nativeExists, BOOL, (uint64_t)) \
    X(memRead, BOOL, (const void*, void*, size_t)) X(memWrite, BOOL, (void*, const void*, size_t)) X(getGameImage, void*, (size_t*))
#define X(name, ret, args) ret (*p_##name) args = nullptr;
EXPORTS(X)
#undef X

struct Entity { uint64_t a = 0, b = 0; };
HMODULE self;
fs::path logFile;
keys::Tracker tracker;
std::vector<KeyPress> typed; std::atomic<bool> typing{false};
void onKey(DWORD vk, WORD, BYTE scan, BOOL extended, BOOL, BOOL was, BOOL up) {
    tracker.message(int(vk), scan, extended, up, GetTickCount64());
    if (!typing || up || was || typed.size() > 64) return;
    KeyPress k; k.key = keys::identify(int(vk), scan, extended); if (k.key.empty() || keys::isMouse(k.key)) return;
    k.ctrl = p_keyIsDown(VK_CONTROL); char t[16] = ""; if (!k.ctrl && p_keyToText(vk, t, sizeof t) > 0) k.text = t;
    typed.push_back(k);
}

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
constexpr uint64_t PLAYER_PED_ID = 0x6471F11FF69D8A77ull, SET_CONTROL_VALUE_NEXT_FRAME = 0x045C4FA1175DA798ull,
    IS_CONTROL_PRESSED = 0x6A8DA5B50C5DE432ull, GET_CONTROL_NORMAL = 0xACD84A9C13C36472ull, CAM_LOOKING_BEHIND = 0x02FB2A5D701F2DB0ull;

// ---- sending an action -------------------------------------------------------------------------------------------------
template <class T> bool rd(uintptr_t at, T& v) { return p_memRead(reinterpret_cast<const void*>(at), &v, sizeof v); }
template <class T> bool wr(uintptr_t at, const T& v) { return p_memWrite(reinterpret_cast<void*>(at), &v, sizeof v); }
constexpr uintptr_t PAD_ONE = 0x0AB778D0, RESOLVE_ACTION = 0x0501BDD0, HASHES = 0x06191240; constexpr int ACTIONS_IN_GAME = 0x35A;
const unsigned char RESOLVE_BYTES[] = {
#include "resolve_bytes.inc"
};
uintptr_t base; std::map<uint32_t, int> idOf; std::vector<uint32_t> hashOf;   // the game's own action table, only on the build it was found on
bool layoutKnown() {
    size_t size = 0; base = reinterpret_cast<uintptr_t>(p_getGameImage(&size)); unsigned char b[sizeof RESOLVE_BYTES];
    if (!base || size < PAD_ONE + 0x4000 || !p_memRead(reinterpret_cast<const void*>(base + RESOLVE_ACTION), b, sizeof b) || memcmp(b, RESOLVE_BYTES, sizeof b)) return false;
    std::vector<uint32_t> h(ACTIONS_IN_GAME); if (!p_memRead(reinterpret_cast<const void*>(base + HASHES), h.data(), h.size() * 4) || h[0x37] != LOOK_BEHIND) return false;
    hashOf = h; for (int i = 0; i < ACTIONS_IN_GAME; i++) if (h[i]) idOf.emplace(h[i], i);
    return true;
}
uint32_t hashFor(const std::string& action) {
    if (action.rfind("ID_", 0) == 0) { const size_t i = strtoul(action.c_str() + 3, nullptr, 16); return i < hashOf.size() ? hashOf[i] : 0; }   // an action whose name isn't known
    return joaat(("INPUT_" + action).c_str());
}
bool sendByNative(uint32_t hash, float v) { uint32_t bits; memcpy(&bits, &v, 4); return yes(SET_CONTROL_VALUE_NEXT_FRAME, {0, hash, bits}); }
bool writeValue(uint32_t hash, float value) {
    auto i = idOf.find(hash); if (i == idOf.end()) return false;
    const uintptr_t pad = base + PAD_ONE, binding = pad + 0x2A50 + 4 * uintptr_t(i->second);
    uintptr_t actions = 0; uint8_t scheme = 0, bindingScheme = 0; uint16_t index = 0;
    if (!rd(pad + 0x308, actions) || !rd(pad + 0x2A45, scheme) || !rd(binding, index) || !rd(binding + 2, bindingScheme) || !actions || !index || !bindingScheme) return false;
    const uintptr_t action = reinterpret_cast<uintptr_t (*)(uintptr_t, uint8_t, uint16_t, uint8_t)>(base + RESOLVE_ACTION)(actions, scheme, index, bindingScheme); if (!action) return false;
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

// ---- where the player is ------------------------------------------------------------------------------------------------
std::string stateNow(const Entity& me) {
    const Entity car = native<Entity>(0xE5D157829F6B52FEull, {me.a, me.b, 0}); if (!car.a && !car.b) return "foot";          // GET_VEHICLE_PED_IS_USING
    const Entity driver = native<Entity>(0x8F49AC9944BF22DDull, {car.a, car.b, 0xFFFFFFFFull});                                // GET_PED_IN_VEHICLE_SEAT
    if ((driver.a || driver.b) && (driver.a != me.a || driver.b != me.b)) return "passenger";
    const uint32_t model = native<uint32_t>(0x6DEF2C9A2589560Cull, {car.a, car.b});
    struct { uint64_t id; const char* state; } kinds[] = {{0x6241EB3F464A92E9ull, "heli"}, {0x535078529427C5E3ull, "plane"}, {0xA48BC4EA86630383ull, "boat"}, {0xB9874E62FB539C94ull, "boat"}, {0xD7CA5AE9D45F5198ull, "bicycle"}, {0xDEDA33888CCE42E0ull, "motorbike"}};
    for (auto& k : kinds) if (yes(k.id, {model})) return k.state;
    return "car";
}
uint32_t weaponNow(const Entity& me) { alignas(16) uint64_t out[2] = {}; return yes(0x465FE2ABC5781BB4ull, {me.a, me.b, reinterpret_cast<uint64_t>(out), 0, 0}) ? uint32_t(out[0]) : 0; }   // GET_CURRENT_PED_WEAPON
bool isGun(uint32_t weapon) { return !weapon || yes(0x114246A28FA41D68ull, {weapon}); }
// weapon:1 to 6, next and prev. Which groups a slot has is a guess from the game's older sister, so the log says what came of it.
constexpr uint32_t UNARMED = 0xA2719263u;
bool draw(const Entity& me, int slot) {
    static const std::vector<const char*> groups[] = {{}, {}, {"GROUP_MELEE"}, {"GROUP_PISTOL", "GROUP_REVOLVER", "GROUP_SMG"}, {"GROUP_HELD", "GROUP_LASSO", "GROUP_FISHINGROD", "GROUP_PETROLCAN"}, {"GROUP_RIFLE", "GROUP_SHOTGUN", "GROUP_REPEATER", "GROUP_SNIPER", "GROUP_MG"}, {"GROUP_THROWN", "GROUP_HEAVY", "GROUP_BOW"}};
    auto take = [&](uint32_t w) { native<uint32_t>(0xAB6883F352096D4Dull, {me.a, me.b, w, 1, 0, 0, 0, 0}); return true; };        // SET_CURRENT_PED_WEAPON
    if (slot == 1) return take(UNARMED);
    if (slot < 1 || slot > 6) return false;
    const uint32_t now = weaponNow(me); std::vector<uint32_t> have;
    for (auto* g : groups[slot]) { const uint32_t w = native<uint32_t>(0x6718391760986D62ull, {me.a, me.b, joaat(g), 0, 0}); if (w && w != UNARMED && std::find(have.begin(), have.end(), w) == have.end()) have.push_back(w); }   // the best one of a group
    if (have.empty()) return false;
    auto i = std::find(have.begin(), have.end(), now); return take(i == have.end() || i + 1 == have.end() ? have[0] : *(i + 1));
}

std::string clipboard() {
    std::string o; if (!OpenClipboard(nullptr)) return o;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (auto* w = static_cast<const wchar_t*>(GlobalLock(h))) { std::wstring t(w); if (t.size() < 2000) o = utf8(t); GlobalUnlock(h); }
    CloseClipboard(); return o;
}
bool gameSize(float& w, float& h) {
    static HWND at; RECT r{}; DWORD pid = 0;
    if (HWND f = GetForegroundWindow()) { GetWindowThreadProcessId(f, &pid); if (pid == GetCurrentProcessId()) at = f; }
    if (!at || !GetClientRect(at, &r) || r.right < 200 || r.bottom < 200) return false;
    w = float(r.right); h = float(r.bottom); return true;
}
void pointer(float x, float y, float w, float h) {
    CURSORINFO c{}; c.cbSize = sizeof c; if (GetCursorInfo(&c) && (c.flags & CURSOR_SHOWING)) return;   // Windows shows its own
    const float s = h / 1080; static const float p[] = {0, 0, 0, 20, 5, 15.5f, 8.5f, 23, 12, 21.5f, 8.7f, 14, 15, 14};
    auto part = [&](std::initializer_list<int> at, float grow, uint32_t rgba) { std::vector<float> v; for (int i : at) { v.push_back(x + (p[i * 2] + (p[i * 2] - 5) * grow) * s / w); v.push_back(y + (p[i * 2 + 1] + (p[i * 2 + 1] - 11) * grow) * s / h); } p_drawPoly(v.data(), int(v.size() / 2), rgba); };
    for (int i = 0; i < 2; i++) { const float g = i ? 0 : 0.16f; const uint32_t k = i ? 0xFFF3ECFF : 0x160E1FFF; part({0, 1, 2}, g, k); part({0, 2, 5}, g, k); part({0, 5, 6}, g, k); part({2, 3, 4, 5}, g, k); }
}

// ---- Darner's own keys: they work its menus, where no script runs, so they get the keys of the Menus tab ------------------
// Only while ViceKeys plays: otherwise Darner gets its own file back, and its keys play everything.
void menuKeys(const core::Model& m, const fs::path& mods, bool playing) {
    if (keys::host != keys::Host::Darner) return;
    std::string game = slurp(mods.parent_path() / "game-folder.txt", 4000); game = game.substr(0, game.find_first_of("\r\n")); if (game.empty()) return;
    const fs::path file = fs::u8path(game) / "native" / "bindings.ini", backup = mods / "ViceKeys" / "darner-keys-before.ini"; std::string t; std::error_code e;
    if (!playing) { if (fs::exists(backup, e)) { fs::copy_file(backup, file, fs::copy_options::overwrite_existing, e); if (!e) fs::remove(backup, e), log("Darner has its own keys back"); } return; }
    if (!Store::read(file, t)) return;
    const auto* menu = core::state("menu"); const auto v = core::stateView(m, *menu); auto doc = core::Doc::parse(t); int changed = 0;
    static const char* const to[][2] = {{"A", "FRONTEND_ACCEPT"}, {"B", "FRONTEND_CANCEL"}, {"X", "FRONTEND_X"}, {"Y", "FRONTEND_Y"}, {"LB", "FRONTEND_LB"}, {"RB", "FRONTEND_RB"}, {"LS", "FRONTEND_LS"}, {"RS", "FRONTEND_RS"}, {"Menu", "FRONTEND_PAUSE"}, {"View", "FRONTEND_SELECT"},
        {"DpadUp", "FRONTEND_UP"}, {"DpadDown", "FRONTEND_DOWN"}, {"DpadLeft", "FRONTEND_LEFT"}, {"DpadRight", "FRONTEND_RIGHT"}, {"MoveUp", "FRONTEND_NAV_UP"}, {"MoveDown", "FRONTEND_NAV_DOWN"}, {"MoveLeft", "FRONTEND_NAV_LEFT"}, {"MoveRight", "FRONTEND_NAV_RIGHT"}};
    for (auto& x : to) {
        std::string list; int n = 0;
        for (auto& [k, slot] : v.keys) { if (core::internalKey(k) || n == 2 || k.rfind("Wheel", 0) == 0) continue; bool has = false; for (auto& r : core::keyRows(m, slot)) has = has || (r.kind != core::Row::Also ? r.action == x[1] : std::find(r.members.begin(), r.members.end(), x[1]) != r.members.end());
            if (has) list += (n++ ? ", " : "") + (k == "LCtrl" ? std::string("Ctrl") : k == "LAlt" ? std::string("Alt") : k); }
        if (list.empty()) continue;
        for (int i = 0; i < int(doc.lines.size()); i++) if (doc.lines[i].kind == core::Line::Bind && doc.lines[i].key == x[0] && doc.lines[i].value != list) doc.edit(i, nullptr, &list), changed++;
    }
    if (!changed) return;
    if (!fs::exists(backup, e)) { fs::copy_file(file, backup, e); if (e) return; }
    Store s; log(s.write(file, doc.text()) ? "Darner's menu keys follow the Menus tab now (%d lines, the file before is kept)" : "Darner's menu keys can't be written (%d lines)", changed);
}

// ---- playing --------------------------------------------------------------------------------------------------------------
struct Player {
    Engine engine; int way = 0; bool way2 = false, clean = true; std::set<uint32_t> sent; std::map<std::string, int> tried; std::string state = "foot"; bool gun = true; ULONGLONG looked = 0; int probe = 0, seen = 0, behind = 0;
    std::string status = "Waiting for the game.";
    bool send(uint32_t h, float v) { return way == 1 ? sendByNative(h, v) : writeValue(h, v); }
    void letGo() { if (way == 2) for (auto h : sent) writeValue(h, 0); sent.clear(); engine.letGo(); }
    // Once, on foot: does the game take an action from here? Look behind for a few frames, first one way, then the other.
    bool findWay() {
        if (way || probe < 0) return way != 0;
        const int w = probe < 12 ? 1 : 2;
        if (w == 2 && !way2) { probe = -1; }
        else {
            const int step = probe++ % 12; if (step == 0) seen = behind = 0;
            if (step < 6) { if (w == 1) sendByNative(LOOK_BEHIND, 1); else writeValue(LOOK_BEHIND, 1); } else if (w == 2) writeValue(LOOK_BEHIND, 0);
            seen += yes(IS_CONTROL_PRESSED, {0, LOOK_BEHIND}); behind += yes(CAM_LOOKING_BEHIND, {});
            if (step < 11) return false;
            log("CHECK way %d: the game saw look behind in %d of 12 frames, the camera looked behind in %d", w, seen, behind);
            if (behind) way = w; else if (seen && !way) half = w;
            if (!way && w == 2) probe = -1;
        }
        if (probe < 0 && !way && half) way = half, log("the camera did not turn, but the game takes actions");
        if (way) status = "ViceKeys plays the keys.", log("RESULT: way %d works%s", way, clean ? ", without truekeys" : ""); else if (probe < 0) status = "The game takes no keys from ViceKeys. The emulator's own keys play.", log("RESULT: no way works, the emulator's own keys play");
        return way != 0;
    }
    int half = 0;
    void play(const Entity& me, ULONGLONG now) {
        if (now - looked > 100) { looked = now; const std::string s = stateNow(me); if (s != state) log("state: %s", s.c_str()), letGo(); state = s; gun = state != "foot" || isGun(weaponNow(me)); }
        const auto down = tracker.all(); auto out = engine.step(down, {state, gun}, now);
        std::set<uint32_t> next;
        for (auto& [name, v] : out.actions) {
            const uint32_t h = hashFor(name); if (!h || v == 0) continue;
            next.insert(h); send(h, v);
            int& n = tried[name]; if (n >= 0 && ++n > 3) { const float got = native<float>(GET_CONTROL_NORMAL, {0, h}); if (got != 0) log("%s: the game takes it (%s)", name.c_str(), state.c_str()), n = -1; else if (n == 20) log("%s: sent, the game does not show it (%s)", name.c_str(), state.c_str()), n = -1; }
        }
        if (way == 2) for (auto h : sent) if (!next.count(h)) writeValue(h, 0);
        sent = next;
        for (auto& w : out.weapons) {
            int slot = atoi(w.c_str()); bool ok = false;
            if (slot) ok = draw(me, slot); else for (int i = 0; i < 6 && !ok; i++) { at = (at + (w == "next" ? 1 : 5)) % 6; ok = draw(me, at + 1); }
            log("weapon %s: %s", w.c_str(), ok ? "asked for" : "nothing found");
            if (slot > 0 && slot < 7) at = slot - 1;
        }
        // the emulator doesn't get a key that ViceKeys plays
        bool mouse = false;
        for (auto& k : keys::TABLE) { const std::string n = k.name; if (n == "Esc" || (n[0] == 'F' && n.size() > 1) || !engine.uses(n)) continue; if (keys::isMouse(n)) mouse = true; else p_blockGameKey(k.vk); }
        for (auto& k : down) if (engine.uses(k) && !keys::isMouse(k) && k != "Esc") if (int vk = tracker.arrivedAs(k)) p_blockGameKey(vk);
        if (mouse) p_blockGameInput(4);
    }
    int at = 0;
};

void run() {
    const fs::path mine = logFile.parent_path(), mods = mine.parent_path(), home = mods.parent_path(); const bool isDarner = keys::host == keys::Host::Darner;
    Player player; const int copies = truekeysCopies(); const std::string mode = isDarner ? darnersMode(home) : "";
    const bool builtIn = isDarner && mode.find("TrueKeys has them") != std::string::npos; player.clean = !copies && !builtIn;
    log("emulator: %s", isDarner ? "Darner" : keys::host == keys::Host::Larp ? "larp or VODKA" : "another one"); if (isDarner) log("Darner says: %s", mode.empty() ? "nothing about the keyboard" : mode.c_str());
    log("truekeys files loaded: %d%s", copies, builtIn ? ", and Darner's built-in TrueKeys is on" : "");
    player.way2 = layoutKnown(); log("the game's action table is %s", player.way2 ? "the known one" : "not the known one, so only way 1 can be used");
    tracker.polled = [](int vk) { return p_keyIsDown(vk) != FALSE; }; p_phoneScreenOpen();

    int fonts[3] = {p_createFont("Segoe UI", 400, FALSE), p_createFont("Segoe UI", 600, FALSE), p_createFont("Bahnschrift", 700, FALSE)}; for (int& f : fonts) if (f < 0) f = 0;
    Canvas c;
    c.box = [](float x, float y, float w, float h, uint32_t k, float r) { p_drawGradient(x, y, w, h, k, k, 0, r, 0); };
    c.text = [&](const char* t, float x, float y, float s, uint32_t k, int al, int f) { p_drawTextFont(t, x, y, s, k, al, fonts[f]); };
    c.width = [&](const char* t, float s, int f) { return p_getTextWidthFont(t, s, fonts[f]); };
    c.clip = [](float x, float y, float w, float h) { p_clipBegin(x, y, w, h); }; c.unclip = [] { p_clipEnd(); }; c.clipboard = clipboard;
    UI ui; ui.start(mine); if (!ui.store.note.empty()) log("%s", ui.store.note.c_str());
    log(ui.loaded ? "ready, %s opens the window" : "%s", ui.loaded ? keys::label(ui.openKey).c_str() : ui.store.error.c_str());
    long long loadedAt = 0; auto reload = [&] { core::Doc d; if (ui.store.load(d)) { core::Model m(d); player.letGo(); player.engine.load(m); for (auto& i : m.issues) log("vicekeys.ini: %s", i.c_str()); if (player.way) menuKeys(m, mods, ui.play); } loadedAt = ui.store.stamp(); };
    if (ui.loaded) reload();

    int told = -1;   // whether Darner's menu keys follow the layout: not known yet, no, yes
    bool isOpen = false, ready = false; int owner = 0, layer = 0; uint32_t buttons = 0, lastState = 0; int32_t wheel = 0; float lx = -1, ly = -1, lw = 0, lh = 0; ULONGLONG checked = 0, shown = 0, closing = 0, back = 0, hint = 0;
    for (;; p_scriptWait(0)) {
        const ULONGLONG now = GetTickCount64(); Mouse m{}; m.size = sizeof m; const bool front = p_getMouseState(&m) != FALSE; tracker.frame(now, m.wheel, front);
        if (now - checked > 500) { checked = now; if (ui.loaded && ui.store.stamp() != loadedAt) log("the keys changed"), reload(); if (isOpen) ui.poll(); }
        const auto fresh = tracker.take(); const Entity me = native<Entity>(PLAYER_PED_ID, {}); const bool here = me.a || me.b;
        if (here && !ready) ready = true, hint = now + 12000, log("the player is in the world");

        if (!isOpen && !owner && std::find(fresh.begin(), fresh.end(), ui.openKey) != fresh.end()) {
            player.letGo(); typed.clear(); typing = true; ui.status = player.status; ui.show(here ? stateNow(me) : ""); isOpen = true; shown = now; buttons = m.buttons; wheel = m.wheel; hint = 0;
            owner = p_inputOwnerPush(self, "ViceKeys", 1 | 2 | 4 | 8); log("window opened"); continue;   // the game gets nothing while it is open
        }
        if (isOpen) {
            float w, h; const bool drawn = front && gameSize(w, h);
            if (drawn || !front) shown = now; else if (now - shown > 2000) ui.wantsClose = true, log("the game's window can't be found, so the key window closes");
            if (drawn) {
                Input in; in.x = m.x; in.y = m.y; in.held = m.buttons & 1; in.click = in.held && !(buttons & 1); const bool let = !in.held && (buttons & 1); buttons = m.buttons;
                in.wheel = (m.wheel - wheel) / 120; wheel += in.wheel * 120; in.keys.swap(typed);
                if (ui.mode != UI::Look && ui.dialog == UI::None) for (auto& k : fresh) if (keys::isMouse(k) && k != "Mouse1") in.keys.push_back({k, "", false}), in.wheel = 0;   // a mouse button as the new key
                if (!p_keyIsDown(VK_BACK)) back = 0; else if (!back) back = now + 400; else if (now > back) in.keys.push_back({"Backspace", "", false}), back = now + 40;
                if (ui.dirty || in.click || let || in.wheel || !in.keys.empty() || m.x != lx || m.y != ly || w != lw || h != lh || layer <= 0) {
                    const int l = p_layerBegin(layer > 0 ? layer : 0); ui.frame(c, in, w, h); if (l > 0) p_layerEnd();
                    layer = l; lx = m.x; ly = m.y; lw = w; lh = h;
                }
                if (layer > 0) p_layerDraw(layer, 0, 0);
                pointer(m.x, m.y, w, h);
                for (auto& d : ui.done) log("window: %s", d.c_str());
                ui.done.clear();
            }
            if (!ui.wantsClose) continue;
            isOpen = false; typing = false; closing = now; log("window closed");
        }
        // the game gets its input back once the keys are up, so what closed the window does nothing in the game
        if (owner) { if (now - closing > 60 && (tracker.all().empty() || now - closing > 3000)) p_inputOwnerPop(owner), owner = 0; continue; }

        const uint32_t s = p_gameState(nullptr); if (s != lastState) log("game state %X", s), lastState = s;
        const bool busy = s & (1 | 2 | 8 | 16 | 32 | 64 | 128 | 256 | 512 | 1024 | 2048);   // loading, faded, map, pause, switching, cutscene, dead, shop, phone, menu: the emulator's keys
        if (here && front && ui.play && player.clean && !busy && (player.way || stateNow(me) == "foot") && player.findWay()) player.play(me, now); else if (!player.sent.empty()) player.letGo();
        if (const int follow = player.way && ui.play && player.clean; ui.loaded && follow != told && (follow || player.probe < 0 || !ui.play || !player.clean)) { told = follow; core::Doc d; if (ui.store.load(d)) menuKeys(core::Model(d), mods, follow); }
        if (!player.clean) player.status = "truekeys is on, so ViceKeys leaves the keys alone.";
        if (now < hint) { p_drawRect(0.36f, 0.02f, 0.28f, 0.045f, 0x160E1FE0); p_drawText((player.clean ? "ViceKeys: press " + keys::label(ui.openKey) + " for your keys" : std::string("truekeys is on: ViceKeys only shows the keys")).c_str(), 0.5f, 0.031f, 0.021f, 0xFFF3ECFF, 1); }
    }
}
void scriptMain() {
    try { run(); } catch (const std::exception& e) { log("stopped: %s", e.what()); } catch (...) { log("stopped"); }
    for (;;) p_scriptWait(1000);
}
DWORD WINAPI waitForHook(void*) {
    std::error_code e; fs::create_directories(logFile.parent_path(), e); fs::remove(logFile, e);
    log("ViceKeys 0.4, waiting for ViceHook");
    for (int i = 0; i < 3000; i++, Sleep(100)) {
        HMODULE v = GetModuleHandleW(L"ViceHook.dll"); if (!v) continue;
        const char* missing = nullptr;
#define X(name, ret, args) if (!(p_##name = reinterpret_cast<ret(*) args>(reinterpret_cast<void*>(GetProcAddress(v, #name))))) missing = #name;
        EXPORTS(X)
#undef X
        if (missing) { log("this ViceHook has no %s", missing); return 0; }
        p_keyboardHandlerRegister(onKey); p_scriptRegister(self, scriptMain); log("ViceHook found, script registered");
        return 0;
    }
    log("ViceHook never came"); return 0;
}
}  // namespace

// Which emulator this is, by the folder ViceKeys is in. Darner reads its key mode some seconds after it loads the mods, so its
// built-in TrueKeys can be kept off from here, for this run only. A mode set on purpose stays.
void lookAround(const fs::path& mods) {
    std::error_code e; const fs::path up = mods.parent_path(); wchar_t exe[2048] = L""; GetModuleFileNameW(nullptr, exe, 2048);
    std::wstring name = fs::path(exe).filename().wstring(), folder = up.filename().wstring();
    for (auto* s : {&name, &folder}) for (auto& c : *s) if (c >= 'A' && c <= 'Z') c += 32;
    auto has = [&](const wchar_t* w) { return name.find(w) != std::wstring::npos || folder.find(w) != std::wstring::npos; };
    keys::host = has(L"darner") || fs::exists(up / "game-folder.txt", e) ? keys::Host::Darner : has(L"larp") || has(L"vodka") ? keys::Host::Larp : keys::Host::Other;
    if (keys::host == keys::Host::Darner && !GetEnvironmentVariableW(L"DARNER_PC_CONTROLS", nullptr, 0)) SetEnvironmentVariableW(L"DARNER_PC_CONTROLS", L"darner");
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    self = module; DisableThreadLibraryCalls(module);
    HMODULE pin; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(&waitForHook), &pin);
    wchar_t at[2048]; DWORD n = GetModuleFileNameW(module, at, 2048); if (!n || n >= 2048) return TRUE;
    try { logFile = fs::path(at).parent_path() / "ViceKeys" / "vicekeys.log"; lookAround(fs::path(at).parent_path()); } catch (...) { return TRUE; }
    if (HANDLE t = CreateThread(nullptr, 0, waitForHook, nullptr, 0, nullptr)) CloseHandle(t);
    return TRUE;
}
