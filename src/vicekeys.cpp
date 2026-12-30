// ViceKeys.dll: plays the keyboard and mouse as vicekeys.ini says, and shows and changes the keys in a window over the game. GPL-3.0.
// It calls the game through ViceHook.dll. The action-row layout and native key device follow the reference key mod.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
#include "keys.hpp"
#include "engine.hpp"
#include "store.hpp"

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
    X(memRead, BOOL, (const void*, void*, size_t)) X(memWrite, BOOL, (void*, const void*, size_t)) X(getGameImage, void*, (size_t*)) \
    X(hookInstall, int, (HMODULE, void*, void*, void**, const void*, int))
#define X(name, ret, args) ret (*p_##name) args = nullptr;
EXPORTS(X)
#undef X

struct Entity { uint64_t a = 0, b = 0; };
struct Vec3 { float x = 0, y = 0, z = 0; };
HMODULE self;
fs::path logFile;
keys::Tracker tracker;
void onKey(DWORD vk, WORD, BYTE scan, BOOL extended, BOOL, BOOL was, BOOL up) {
    (void)was;
    tracker.message(int(vk), scan, extended, up, GetTickCount64());
}

void log(const char* f, ...) {
    char t[1024]; va_list v; va_start(v, f); vsnprintf(t, sizeof t, f, v); va_end(v);
    if (FILE* o = _wfopen(logFile.c_str(), L"ab")) {
        SYSTEMTIME s; GetLocalTime(&s);
        fprintf(o, "%04d-%02d-%02d %02d:%02d:%02d.%03d  %s\r\n", s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, s.wSecond, s.wMilliseconds, t);
        fclose(o);
    }
}
// The input hook must not touch the file system or take a sleeping lock. Messages raised from it
// go into this single-producer/single-consumer queue and are written by logWorker.
constexpr unsigned LOG_QUEUE = 256;
char deferredLogQueue[LOG_QUEUE][1024];
std::atomic<unsigned> deferredLogHead{0}, deferredLogTail{0};
void logDeferred(const char* f, ...) {
    char t[1024]; va_list v; va_start(v, f); vsnprintf(t, sizeof t, f, v); va_end(v);
    const unsigned head = deferredLogHead.load(std::memory_order_relaxed);
    const unsigned next = (head + 1) % LOG_QUEUE;
    if (next == deferredLogTail.load(std::memory_order_acquire)) return;
    memcpy(deferredLogQueue[head], t, sizeof t);
    deferredLogHead.store(next, std::memory_order_release);
}
void drainDeferredLogs() {
    for (;;) {
        const unsigned tail = deferredLogTail.load(std::memory_order_relaxed);
        if (tail == deferredLogHead.load(std::memory_order_acquire)) break;
        log("%s", deferredLogQueue[tail]);
        deferredLogTail.store((tail + 1) % LOG_QUEUE, std::memory_order_release);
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
constexpr uint64_t PLAYER_PED_ID = 0x6471F11FF69D8A77ull, CAM_LOOKING_BEHIND = 0x02FB2A5D701F2DB0ull, GET_ENTITY_COORDS = 0x6C660BB25792A0F9ull;

// ---- sending an action -------------------------------------------------------------------------------------------------
template <class T> bool rd(uintptr_t at, T& v) { if (at < 0x10000) return false; memcpy(&v, reinterpret_cast<const void*>(at), sizeof v); return true; }
template <class T> bool wr(uintptr_t at, const T& v) { if (at < 0x10000) return false; memcpy(reinterpret_cast<void*>(at), &v, sizeof v); return true; }
constexpr uintptr_t PAD_ONE = 0x0AB778D0, RESOLVE_ACTION = 0x0501BDD0, HASHES = 0x06191240;
constexpr uintptr_t INPUT_UPDATE = 0x041CB8E0, INPUT_UPDATE_CALL = 0x0223303A;
constexpr uintptr_t KEYBOARD_DEVICE = 0x09AB1BC0, GET_DEVICE_ID = 0x054579F0, ATTACH_DEVICE = 0x041C9310;
constexpr uintptr_t MAPPER = 0x0AB77B90, ALLOCATE = 0x04D9C140, MARK_ROUTING_DIRTY = 0x01BA5250, PUSH_KEY = 0x041C94D0;
constexpr uintptr_t LISTENERS_STALE = 0x0AB7B151, INPUT_CLOCK = 0x09AB1C74;
constexpr uintptr_t SOURCE_LOOKUP = 0x05091FF0;
constexpr uintptr_t SOURCE_LOOKUP_SITE = 0x001D688A;   // the mapping walk; 0x001D694B is the same walk in the other context
constexpr uint32_t HIDDEN_WHEEL_BINDING = 0x202B5, LB_SOURCE = 0x3008;
constexpr uint32_t ACTION_SOURCE = 0x00F000FFu;   // the source id used for input from this mod
constexpr int ACTIONS_IN_GAME = 0x35A;
const unsigned char RESOLVE_BYTES[] = {
#include "resolve_bytes.inc"
};
// The input update (build timestamp 1794606036): the function prologue and the call to it. ViceHook checks the prologue
// again in hookInstall; these bytes are also compared here before asking for a hook.
const unsigned char INPUT_UPDATE_BYTES[] = {
    0x56, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8d, 0x0d, 0xac, 0xc2, 0x9a, 0x06,
    0xe8, 0x4f, 0x92, 0xe3, 0xfb, 0xe8, 0x7a, 0x99, 0x23, 0xfd, 0xe8, 0xe5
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
uintptr_t actionForHash(uint32_t hash) {
    auto i = idOf.find(hash); if (i == idOf.end()) return false;
    const uintptr_t pad = base + PAD_ONE, binding = pad + 0x2A50 + 4 * uintptr_t(i->second);
    uintptr_t actions = 0; uint8_t scheme = 0, bindingScheme = 0; uint16_t index = 0;
    if (!rd(pad + 0x308, actions) || !rd(pad + 0x2A45, scheme) || !rd(binding, index) || !rd(binding + 2, bindingScheme) || !actions || !index || !bindingScheme) return 0;
    return reinterpret_cast<uintptr_t (*)(uintptr_t, uint8_t, uint16_t, uint8_t)>(base + RESOLVE_ACTION)(actions, scheme, index, bindingScheme);
}
bool writeValue(uint32_t hash, float value, float previous) {
    const uintptr_t action = actionForHash(hash); if (!action) return false;
    uint32_t count = 0; uintptr_t rows = 0; uint8_t flags = 0; uint32_t row[12]{};
    if (!rd(action + 0xD4, count) || !count || !rd(action + 0xD8, rows) || !rows || !rd(action + 0x158, flags) || !rd(rows, row)) return false;
    uint32_t nowBits = 0, prevBits = 0; memcpy(&nowBits, &value, 4); memcpy(&prevBits, &previous, 4);
    // Source IDs and the history ring are part of what some game code checks. Never replace the game's ring; append to it.
    row[0] = value != 0 ? ACTION_SOURCE : 0; row[1] = nowBits;
    row[2] = previous != 0 ? ACTION_SOURCE : 0; row[3] = prevBits;
    if (nowBits != prevBits) {
        const uint32_t cap = row[6], used = row[7]; const uint64_t ptr = uint64_t(row[8]) | (uint64_t(row[9]) << 32);
        if (cap && used <= cap && ptr > 0x10000) {
            const uint32_t slot = used < cap ? used : (row[10] + 1) % cap, clock = [&] { uint32_t c = 0; rd(base + INPUT_CLOCK, c); return c; }();
            const uint32_t entry[3] = {ACTION_SOURCE, nowBits, clock};
            if (p_memWrite(reinterpret_cast<void*>(ptr + uint64_t(slot) * 12), entry, sizeof entry)) { row[7] = std::min(cap, used + 1); row[10] = slot; }
        }
    }
    flags = value != 0 ? uint8_t((flags | 1) & ~0x10) : uint8_t(flags & ~5);
    if (value != 0) flags = previous == 0 ? flags | 4 : flags & ~4;
    return p_memWrite(reinterpret_cast<void*>(rows), row, sizeof row) && wr(action + 0x158, flags);
}

std::string slurp(const fs::path& p, size_t most);

constexpr uintptr_t GET_VEHICLE_PED_IS_USING = 0xE5D157829F6B52FEull,
    IS_WEAPON_A_GUN = 0x114246A28FA41D68ull, IS_PLAYER_FREE_AIMING = 0xB41E31626C906982ull,
    IS_PED_IN_MELEE_COMBAT = 0xE152AEA6B1DF64D3ull, IS_PED_PERFORMING_MELEE_ACTION = 0x0667F0282335E6E2ull,
    GET_ENTITY_SPEED = 0x5ACC207E04945AEFull, GET_ENTITY_HEADING = 0x91D0AAF83DCF226Aull, GET_ENTITY_ROTATION = 0x3CD34B701F635079ull,
    GET_PED_AMMO_TYPE_FROM_WEAPON = 0xCD94608B80152C74ull, GET_PED_AMMO_BY_TYPE = 0xAA86B93EC62DDFCEull;

bool mapperHasDevice(uint8_t dev) {
    for (int i = 0; i < 8; i++) { uint8_t at = 0; if (rd(base + MAPPER + 0x2558 + 0x30 * i, at) && at == dev) return true; }
    return false;
}
uint16_t codeOfKey(const std::string& key) {
    const std::string k = core::canonKey(key); const int vk = keys::vkOf(k); if (!vk) return 0;
    return uint16_t(vk);
}
struct MappingChange { uint32_t hash = 0; uintptr_t mapping = 0, originalList = 0, newList = 0; bool hidden = false; };
std::atomic<ULONGLONG> lastScriptPulse{0};
std::mutex hiddenLock; std::vector<uintptr_t> hiddenCaught;
void* sourceLookupOriginal = nullptr; int sourceLookupHook = 0;
std::atomic<bool> hiddenPending{false};
thread_local long long lookupDispatchTicks = 0;

// ---- is another key mod in the game? -------------------------------------------------------------------------------------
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
int otherKeyModCopies() {   // by what is in the file, since one of the copies has another DLL's name
    static const unsigned char bytes[] = {0x74,0x72,0x75,0x65,0x6b,0x65,0x79,0x73,0x5f,0x64,0x6c,0x6c,0x5f,0x6d,0x61,0x69,0x6e};
    const std::string mark(reinterpret_cast<const char*>(bytes), sizeof bytes);
    std::vector<HMODULE> m(1024); DWORD need = 0; int found = 0;
    if (!EnumProcessModules(GetCurrentProcess(), m.data(), DWORD(m.size() * sizeof(HMODULE)), &need)) { log("the list of loaded files can't be read"); return -1; }
    m.resize(std::min<size_t>(m.size(), need / sizeof(HMODULE)));
    for (HMODULE h : m) {
        wchar_t p[2048]; if (h == self || !GetModuleFileNameW(h, p, 2048)) continue;
        std::error_code e; auto size = fs::file_size(p, e); if (e || size > 12u << 20) continue;
        if (std::wstring(p).find(L"\\Windows\\") != std::wstring::npos) continue;
        if (slurp(p, size_t(size)).find(mark) != std::string::npos) found++, log("another key mod IS loaded: %s", utf8(p).c_str());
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
bool isGun(uint32_t weapon) { return weapon && weapon != 0xA2719263u && yes(IS_WEAPON_A_GUN, {weapon}); }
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

// ---- playing --------------------------------------------------------------------------------------------------------------
struct Player {
    Engine engine;
    mutable std::mutex lock;
    std::set<std::string> down;
    std::string state = "foot";
    bool gun = true, clean = true, enabled = false;
    std::set<uint32_t> sent;
    std::map<uint32_t, float> written;
    std::vector<std::string> pendingWeapons;
    int weaponAt = 0;
    std::map<uint32_t, uint16_t> nativeActionKeys, nativeSecondKeys;
    std::vector<MappingChange> mappingChanges;
    std::vector<std::pair<uint32_t, uintptr_t>> bindQueue;
    size_t bindBatchMaps = 0; int bindBatchActions = 0;
    std::set<uint16_t> nativeHeld;
    uint8_t kbDev = 0xFF;
    bool nativeInstalled = false, nativeDirty = false, kbMentioned = false, nativeMentioned = false;
    bool menuMode = false, menuLogged = false, scriptPausedLogged = false; std::string menuState = "menu";
    uint64_t hookTicks = 0; ULONGLONG lastNativeCheck = 0; bool pendingRebindWas = false;
    int wheelTotal = 0; bool wheelKnown = false; ULONGLONG wheelUpUntil = 0, wheelDownUntil = 0;
    bool inFront = true;
    float mouseSensitivity = 8.0f, mouseAimSensitivity = 5.0f;
    bool invertY = false, mouseCamera = true, mousePosKnown = false;
    float lastMouseX = 0, lastMouseY = 0, mouseDeltaX = 0, mouseDeltaY = 0;
    int relisten = 0;
    std::string status = "Waiting for the game.";

    void pushCodeLocked(uint16_t code, bool down) {
        if (kbDev >= 32) return;
        struct RawEvent { uint32_t packed, flags, zero; float value; };
        const RawEvent ev{(uint32_t(code) << 8) | kbDev, down ? 7u : 11u, 0, down ? 1.f : 0.f};
        auto push = reinterpret_cast<void (*)(uintptr_t, const RawEvent*)>(base + PUSH_KEY);
        push(base + MAPPER, &ev);
    }
    void nativeTickLocked(const std::set<std::string>& wanted) {
        if (relisten > 0) { wr(base + LISTENERS_STALE, uint8_t(1)); relisten--; }
        if (!nativeInstalled) return;
        std::set<uint16_t> want;
        for (auto& n : wanted) if (uint16_t c = codeOfKey(n)) want.insert(c);
        for (uint16_t c : want) if (!nativeHeld.count(c)) pushCodeLocked(c, true);
        for (uint16_t c : nativeHeld) if (!want.count(c)) pushCodeLocked(c, false);
        nativeHeld = want;
    }
    bool mappingStillOurs(const MappingChange& c) const {
        if (c.hidden) { uintptr_t list = 0; return rd(c.mapping + 0x10, list) && list == c.newList; }
        const uintptr_t action = actionForHash(c.hash); if (!action) return false;
        uint32_t count = 0; uintptr_t array = 0; if (!rd(action + 4, count) || count > 512 || !rd(action + 8, array) || !array) return false;
        bool present = false; for (uint32_t i = 0; i < count; i++) { uintptr_t m = 0; if (rd(array + 8ull * i, m) && m == c.mapping) { present = true; break; } }
        uintptr_t list = 0; return present && rd(c.mapping + 0x10, list) && list == c.newList;
    }
    void pruneNativeLocked() {
        if (mappingChanges.empty()) { nativeInstalled = false; return; }
        std::vector<char> alive(mappingChanges.size(), 0);
        std::unordered_map<uintptr_t, size_t> byMapping;
        std::set<uint32_t> hashes;
        for (size_t i = 0; i < mappingChanges.size(); i++) {
            byMapping[mappingChanges[i].mapping] = i;
            if (mappingChanges[i].hidden) {
                uintptr_t list = 0;
                if (rd(mappingChanges[i].mapping + 0x10, list) && list == mappingChanges[i].newList) alive[i] = 1;
            } else hashes.insert(mappingChanges[i].hash);
        }
        // One pass per action's mapping array, not one scan per mapping: several hundred mappings
        // stay well inside the input hook's budget.
        for (uint32_t hash : hashes) {
            const uintptr_t action = actionForHash(hash); if (!action) continue;
            uint32_t count = 0; uintptr_t array = 0;
            if (!rd(action + 4, count) || count > 512 || !rd(action + 8, array) || !array) continue;
            for (uint32_t i = 0; i < count; i++) {
                uintptr_t mapping = 0; uintptr_t list = 0;
                if (!rd(array + 8ull * i, mapping) || !mapping) continue;
                auto it = byMapping.find(mapping); if (it == byMapping.end()) continue;
                if (rd(mapping + 0x10, list) && list == mappingChanges[it->second].newList) alive[it->second] = 1;
            }
        }
        size_t w = 0;
        for (size_t i = 0; i < mappingChanges.size(); i++) if (alive[i]) { if (w != i) mappingChanges[w] = mappingChanges[i]; ++w; }
        mappingChanges.resize(w);
        if (mappingChanges.empty()) nativeInstalled = false;
    }
    void releaseNativeLocked() {
        bindQueue.clear(); bindBatchMaps = 0; bindBatchActions = 0;
        pruneNativeLocked();
        if (!mappingChanges.empty()) {
            for (uint16_t c : nativeHeld) pushCodeLocked(c, false);
            nativeHeld.clear();
            for (auto i = mappingChanges.rbegin(); i != mappingChanges.rend(); ++i) wr(i->mapping + 0x10, i->originalList);
            mappingChanges.clear(); relisten = 30;
            auto mark = reinterpret_cast<void (*)(uintptr_t)>(base + MARK_ROUTING_DIRTY); mark(base + MAPPER);
            logDeferred("native key source lists are back to the game's own (only mappings still owned by ViceKeys were restored)");
        }
        nativeInstalled = false;
    }
    void ensureHiddenLocked(bool& changed) {
        std::vector<uintptr_t> caught;
        { std::lock_guard<std::mutex> guard(hiddenLock); caught.swap(hiddenCaught); }
        if (caught.empty()) return;
        auto wheel = nativeActionKeys.find(hashFor("OPEN_WHEEL_MENU"));
        const uint16_t wheelCode = wheel == nativeActionKeys.end() ? 0 : wheel->second;
        if (!wheelCode) return;
        auto alloc = reinterpret_cast<uintptr_t (*)(uintptr_t, uintptr_t)>(base + ALLOCATE);
        for (uintptr_t mapping : caught) {
            if (!mapping) continue;
            bool known = false; for (auto& c : mappingChanges) if (c.mapping == mapping) known = true;
            if (known) continue;
            uintptr_t list = 0; uint32_t binding = 0, n = 0; uintptr_t entries = 0;
            if (!rd(mapping + 0x10, list) || !rd(mapping + 0x18, binding) || binding != HIDDEN_WHEEL_BINDING || !list || !rd(list + 4, n) || n == 0 || n > 4 || !rd(list + 8, entries) || !entries) continue;
            const uintptr_t mine = alloc(8, 0x10 + 12ull * n + 4); if (!mine) continue;
            const uint32_t header[2] = {n, n}; const uintptr_t entriesAt = mine + 0x10;
            if (!p_memWrite(reinterpret_cast<void*>(mine), header, sizeof header) || !wr(mine + 8, entriesAt)) continue;
            bool ok = true;
            for (uint32_t i = 0; i < n; i++) {
                uint32_t e[3]{}; if (!rd(entries + 12ull * i, e)) { ok = false; break; }
                // These mappings held LB only. Put the wheel's own key in every entry, keeping the count and flags.
                const uint32_t out[3] = {wheelCode, 0xF000, e[2]};
                if (!p_memWrite(reinterpret_cast<void*>(mine + 0x10 + 12ull * i), out, sizeof out)) { ok = false; break; }
            }
            if (!ok || !wr(mapping + 0x10, mine)) continue;
            mappingChanges.push_back({0, mapping, list, mine, true}); changed = true;
            logDeferred("hidden weapon-wheel mapping at game+0x05091FF0 was rebuilt immediately (binding 0x202B5 -> the wheel key)");
        }
    }
    void processBindQueue() {
        if (bindQueue.empty()) return;
        uint8_t pending = 0;
        if (rd(base + MAPPER + 0x2788, pending) && pending) { bindQueue.clear(); bindBatchMaps = 0; bindBatchActions = 0; return; }
        std::unordered_map<uintptr_t, char> known;
        for (auto& c : mappingChanges) known[c.mapping] = 1;
        LARGE_INTEGER freq{}, start{}; QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&start);
        auto alloc = reinterpret_cast<uintptr_t (*)(uintptr_t, uintptr_t)>(base + ALLOCATE);
        size_t done = 0;
        for (auto& task : bindQueue) {
            if (done && (done & 7) == 0) {
                LARGE_INTEGER now{}; QueryPerformanceCounter(&now);
                if (freq.QuadPart && (now.QuadPart - start.QuadPart) * 1000000 / freq.QuadPart >= 300) break;   // keep the hook under 1 ms
            }
            const uint32_t hash = task.first; const uintptr_t mapping = task.second;
            if (!mapping || known.count(mapping)) { ++done; continue; }
            uintptr_t list = 0; if (!rd(mapping + 0x10, list) || !list) { ++done; continue; }
            uint32_t n = 0; uintptr_t entries = 0; if (!rd(list + 4, n) || n == 0 || n > 4 || !rd(list + 8, entries) || !entries) { ++done; continue; }
            const uintptr_t mine = alloc(8, 0x10 + 12ull * n + 4); if (!mine) { ++done; continue; }
            const uint32_t header[2] = {n, n}; const uintptr_t entriesAt = mine + 0x10;
            if (!p_memWrite(reinterpret_cast<void*>(mine), header, sizeof header) || !wr(mine + 8, entriesAt)) { ++done; continue; }
            bool ok = true;
            for (uint32_t i = 0; i < n; i++) {
                uint32_t e[3]{}; if (!rd(entries + 12ull * i, e)) { ok = false; break; }
                uint32_t flags = e[2];
                if (n == 1 && e[1] == 0xF000 && e[0] >= 0x3010 && e[0] <= 0x3013 && (flags & 0xFF) == 1) flags &= 0xFFFFFF00u;
                auto second = nativeSecondKeys.find(hash);
                const uint16_t useCode = i > 0 && second != nativeSecondKeys.end() ? second->second : nativeActionKeys.find(hash)->second;
                const uint32_t out[3] = {useCode, 0xF000, flags};
                if (!p_memWrite(reinterpret_cast<void*>(mine + 0x10 + 12ull * i), out, sizeof out)) { ok = false; break; }
            }
            if (!ok || !wr(mapping + 0x10, mine)) { ++done; continue; }
            mappingChanges.push_back({hash, mapping, list, mine, false}); known[mapping] = 1;
            ++done;
        }
        bindQueue.erase(bindQueue.begin(), bindQueue.begin() + done);
        auto mark = reinterpret_cast<void (*)(uintptr_t)>(base + MARK_ROUTING_DIRTY); mark(base + MAPPER);
        relisten = 30; nativeInstalled = true;
        if (bindQueue.empty()) {
            logDeferred("native key bindings installed immediately on the input thread: %d actions, %zu mappings, every new list has the SAME length as the game's", bindBatchActions, bindBatchMaps);
            bindBatchMaps = 0; bindBatchActions = 0;
        }
    }
    void ensureNativeLocked(bool check = false) {
        if (nativeActionKeys.empty() && mappingChanges.empty()) {
            std::lock_guard<std::mutex> guard(hiddenLock); hiddenCaught.clear(); bindQueue.clear(); return;
        }
        if (nativeDirty) { releaseNativeLocked(); nativeDirty = false; }
        if (!bindQueue.empty()) { processBindQueue(); return; }
        if (nativeInstalled && !check) return;
        pruneNativeLocked();
        bool changed = false;
        ensureHiddenLocked(changed);
        if (changed) {
            auto mark = reinterpret_cast<void (*)(uintptr_t)>(base + MARK_ROUTING_DIRTY); mark(base + MAPPER);
            relisten = 30; nativeInstalled = true;
        }
        uint8_t pendingRebind = 0; if (rd(base + MAPPER + 0x2788, pendingRebind) && pendingRebind) { if (!mappingChanges.empty()) nativeInstalled = true; return; }
        std::unordered_map<uintptr_t, char> known;
        for (auto& c : mappingChanges) known[c.mapping] = 1;
        std::vector<std::pair<uint32_t, uintptr_t>> tasks;
        std::set<uint32_t> actions;
        for (auto& [hash, code] : nativeActionKeys) {
            const uintptr_t action = actionForHash(hash); if (!action) continue;
            uint32_t count = 0; uintptr_t array = 0; if (!rd(action + 4, count) || !count || count > 512 || !rd(action + 8, array) || !array) continue;
            for (uint32_t mi = 0; mi < count; mi++) {
                uintptr_t mapping = 0; if (!rd(array + 8ull * mi, mapping) || !mapping || known.count(mapping)) continue;
                tasks.push_back({hash, mapping}); known[mapping] = 1; actions.insert(hash);
            }
        }
        if (tasks.empty()) {
            if (!mappingChanges.empty()) nativeInstalled = true;
            else if (!nativeMentioned && !nativeActionKeys.empty()) { nativeMentioned = true; logDeferred("native key source lists: no new mapping was needed or found"); }
            return;
        }
        if (kbDev >= 32) {
            auto getId = reinterpret_cast<uint8_t (*)(uintptr_t)>(base + GET_DEVICE_ID);
            const uint8_t dev = getId(base + KEYBOARD_DEVICE);
            if (dev >= 32) { if (!kbMentioned) kbMentioned = true, logDeferred("native key bindings waiting: the game's keyboard device is not registered yet"); return; }
            if (!mapperHasDevice(dev)) { auto attach = reinterpret_cast<void (*)(uint8_t)>(base + ATTACH_DEVICE); attach(dev); }
            if (!mapperHasDevice(dev)) { if (!kbMentioned) kbMentioned = true, logDeferred("native key bindings waiting: game keyboard device id %u could not be attached to the player's mapper", dev); return; }
            kbDev = dev; logDeferred("native key bindings: game keyboard device id %u attached", dev);
        }
        bindQueue.swap(tasks); bindBatchMaps = bindQueue.size(); bindBatchActions = int(actions.size());
        processBindQueue();
    }

    void releaseLocked() {
        if (sent.empty()) return;
        for (auto h : sent) {
            auto i = written.find(h); const float old = i == written.end() ? 0.f : i->second;
            writeValue(h, 0, old); written.erase(h);
        }
        sent.clear();
    }
    // Runs in the game's input-update detour, right after the game has read this frame's input. No natives here.
    void afterInput() {
        std::lock_guard<std::mutex> guard(lock);
        ++hookTicks;
        const bool allowed = enabled;
        if (!allowed) {
            // Handback: release every value and native list before the worker puts Darner's file back.
            releaseLocked(); engine.letGo(); nativeTickLocked({}); releaseNativeLocked();
            lastNativeCheck = 0; pendingRebindWas = false;
            return;
        }
        const ULONGLONG now = GetTickCount64();
        uint8_t pendingFlag = 0;
        const bool pending = rd(base + MAPPER + 0x2788, pendingFlag) && pendingFlag;
        const bool edge = pending != pendingRebindWas; pendingRebindWas = pending;
        const bool hiddenNow = hiddenPending.exchange(false, std::memory_order_acq_rel);
        const bool scheduled = now - lastNativeCheck >= 500;
        if (edge || hiddenNow || scheduled || !bindQueue.empty()) {
            if (edge) logDeferred("mapping rebuild %s: checking all native bindings now", pending ? "started" : "ended");
            if (edge || hiddenNow || scheduled) lastNativeCheck = now;
            ensureNativeLocked(edge || hiddenNow || scheduled);
        }
        const uint32_t s = p_gameState(nullptr), menuBits = 8u | 16u | 32u | 64u | 128u | 256u | 512u | 1024u | 2048u;
        Engine::Now at{state, gun};
        if (s & (menuBits | 1u | 2u | 4u | 0x80000000u)) { at.state = (s & 8u) ? "map" : "menu"; at.gun = true; }
        else if (p_phoneScreenOpen()) { at.state = "menu"; at.gun = true; }
        const std::set<std::string> live = polledKeys(now);
        if (!inFront) {
            releaseLocked(); engine.letGo(); nativeTickLocked({});
            return;
        }
        auto out = engine.step(live, at, now);
        if (mouseCamera && at.state != "menu" && at.state != "map" && !out.actions.count("OPEN_WHEEL_MENU") && !out.actions.count("ID_34B")) {
            const bool aiming = out.actions.count("AIM") || out.actions.count("VEH_AIM") || out.actions.count("VEH_CAR_AIM") || out.actions.count("VEH_PASSENGER_AIM") || out.actions.count("VEH_BOAT_AIM") || out.actions.count("VEH_PLANE_AIM");
            const float scale = aiming ? mouseAimSensitivity : mouseSensitivity;
            float lr = std::max(-1.f, std::min(1.f, mouseDeltaX * scale));
            float ud = std::max(-1.f, std::min(1.f, -mouseDeltaY * scale));
            if (invertY) ud = -ud;
            if (std::fabs(lr) > 0.0001f) out.actions["LOOK_LR"] += lr;
            if (std::fabs(ud) > 0.0001f) out.actions["LOOK_UD"] += ud;
        }
        std::set<uint32_t> next;
        for (auto& [name, v] : out.actions) {
            const uint32_t h = hashFor(name); if (!h || v == 0) continue;
            auto was = written.find(h); const float old = was == written.end() ? 0.f : was->second;
            if (writeValue(h, v, old)) next.insert(h), written[h] = v;
        }
        for (auto h : sent) if (!next.count(h)) {
            auto i = written.find(h); const float old = i == written.end() ? 0.f : i->second;
            writeValue(h, 0, old); written.erase(h);
        }
        sent.swap(next);
        pendingWeapons.insert(pendingWeapons.end(), out.weapons.begin(), out.weapons.end());
        nativeTickLocked(out.nativeKeys);
    }
    void load(const core::Model& m) {
        // Build the heavy maps outside the input hook's lock, then swap them in quickly.
        Engine prepared; prepared.load(m);
        std::map<uint32_t, uint16_t> first, second;
        for (auto& row : m.native) {
            const uint16_t code = codeOfKey(row.key); if (!code) continue;
            for (auto& w : row.words) {
                std::string a = core::upper(w); if (a.rfind("INPUT_", 0) == 0) a = a.substr(6);
                if (a.empty() || a[0] == '@' || a.find(':') != std::string::npos) continue;
                const uint32_t h = hashFor(a); if (!h) continue;
                auto it = first.find(h);
                if (it == first.end()) first[h] = code;
                else if (it->second != code) second[h] = code;
            }
        }
        std::lock_guard<std::mutex> guard(lock);
        engine = std::move(prepared);
        pendingWeapons.clear();
        nativeDirty = nativeInstalled;
        nativeActionKeys.swap(first); nativeSecondKeys.swap(second);
        auto option = [&](const char* name, const char* fallback) {
            auto i = m.options.find(name); return i == m.options.end() ? std::string(fallback) : i->second.value;
        };
        mouseSensitivity = std::max(0.1f, std::min(100.f, float(atof(option("mouse_sensitivity", "8.0").c_str()))));
        mouseAimSensitivity = std::max(0.1f, std::min(100.f, float(atof(option("mouse_aim_sensitivity", "5.0").c_str()))));
        const std::string inv = core::upper(option("invert_y", "off"));
        invertY = inv == "ON" || inv == "TRUE" || inv == "1" || inv == "YES";
        const std::string cam = core::upper(option("mouse_camera", "on"));
        mouseCamera = !(cam == "OFF" || cam == "FALSE" || cam == "0" || cam == "NO");
    }
    void observe(const std::set<std::string>& keysDown, const std::string& what, bool armed) {
        std::lock_guard<std::mutex> guard(lock);
        down = keysDown; state = what; gun = armed;
    }
    void setEnabled(bool on) { std::lock_guard<std::mutex> guard(lock); enabled = on; }
    std::set<std::string> polledKeys(ULONGLONG now) {
        std::set<std::string> out;
        for (auto& k : keys::TABLE) { const std::string n = k.name; if (!k.vk) continue; if (p_keyIsDown(k.vk)) out.insert(n); }
        Mouse m{}; m.size = sizeof m;
        inFront = p_getMouseState(&m) != FALSE;
        mouseDeltaX = mouseDeltaY = 0;
        if (inFront) {
            if (m.inside) {
                if (mousePosKnown) { mouseDeltaX = m.x - lastMouseX; mouseDeltaY = m.y - lastMouseY; }
                lastMouseX = m.x; lastMouseY = m.y; mousePosKnown = true;
            } else mousePosKnown = false;
            if (!wheelKnown) { wheelTotal = m.wheel; wheelKnown = true; }
            int delta = m.wheel - wheelTotal;
            while (delta >= 120) { wheelUpUntil = now + 120; wheelTotal += 120; delta -= 120; }
            while (delta <= -120) { wheelDownUntil = now + 120; wheelTotal -= 120; delta += 120; }
        } else { wheelKnown = false; mousePosKnown = false; }
        if (now < wheelUpUntil) out.insert("WheelUp");
        if (now < wheelDownUntil) out.insert("WheelDown");
        return out;
    }
    void beforeInput(ULONGLONG now) {
        std::lock_guard<std::mutex> guard(lock);
        if (!enabled) { menuMode = false; return; }
        const uint32_t s = p_gameState(nullptr), menuBits = 8u | 16u | 32u | 64u | 128u | 256u | 512u | 1024u | 2048u;
        const bool stale = now - lastScriptPulse.load(std::memory_order_relaxed) > 150;
        if (stale && !scriptPausedLogged) { scriptPausedLogged = true; logDeferred("input hook: script pulse paused; polled keys and menus will keep playing without disabling the hook"); }
        if (!stale) scriptPausedLogged = false;
        if (s & (menuBits | 1u | 2u | 4u | 0x80000000u) || p_phoneScreenOpen()) {
            if (!menuMode) { engine.letGo(); menuMode = true; menuLogged = false; }
            menuState = (s & 8u) ? "map" : "menu";
            if (!menuLogged) { menuLogged = true; logDeferred("input hook: menu state %s is played on the input thread%s", menuState.c_str(), stale ? " (script paused)" : ""); }
        } else if (menuMode) { engine.letGo(); menuMode = false; menuLogged = false; logDeferred("input hook: menu state ended"); }
    }
    std::vector<std::string> used() const {
        std::lock_guard<std::mutex> guard(lock);
        std::vector<std::string> out;
        for (auto& k : keys::TABLE) { const std::string n = k.name; if (n != "Esc" && !(n.size() > 1 && n[0] == 'F') && engine.uses(n)) out.push_back(n); }
        return out;
    }
    std::vector<std::string> drainWeapons() {
        std::lock_guard<std::mutex> guard(lock);
        std::vector<std::string> out; out.swap(pendingWeapons); return out;
    }
    // Keep the emulator's own keyboard and mouse from acting on the keys ViceKeys is about to play, for this frame.
    void blockBeforeInput() {
        std::vector<int> vks; bool mouse = false;
        {
            std::lock_guard<std::mutex> guard(lock);
            if (!enabled) return;
            for (auto& k : keys::TABLE) {
                const std::string n = k.name;
                if (n == "Esc" || (n.size() > 1 && n[0] == 'F') || !engine.uses(n)) continue;
                if (keys::isMouse(n)) mouse = true;
                else if (k.vk) vks.push_back(k.vk);
            }
        }
        for (int vk : vks) p_blockGameKey(vk);
        if (mouse) p_blockGameInput(4);
    }
};

using UpdateFn = void (*)();
void* inputOriginal = nullptr;
std::atomic<bool> inputHookReady{false};
std::atomic<uint64_t> inputHookFrames{0};
Player* inputPlayer = nullptr;
int inputHookId = 0;

void inputUpdateDetour() {
    LARGE_INTEGER t0{}, t1{}, freq{}; QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&t0);
    if (inputHookReady.load(std::memory_order_acquire)) if (Player* player = inputPlayer) { player->beforeInput(GetTickCount64()); player->blockBeforeInput(); }
    LARGE_INTEGER beforeOriginal{}; QueryPerformanceCounter(&beforeOriginal);
    const long long lookupBefore = lookupDispatchTicks;
    auto original = reinterpret_cast<UpdateFn>(inputOriginal);
    if (original) original();
    LARGE_INTEGER originalDone{}; QueryPerformanceCounter(&originalDone);
    const long long lookupDuring = lookupDispatchTicks - lookupBefore;
    if (inputHookReady.load(std::memory_order_acquire)) if (Player* player = inputPlayer) player->afterInput();
    inputHookFrames.fetch_add(1, std::memory_order_relaxed);
    QueryPerformanceCounter(&t1);
    static std::atomic<long long> longest{0}, lastReport{0};
    // Only ViceKeys' before/after work: the game's original input update is deliberately left out.
    // Include our mapper-lookup hook, which runs inside the original input update.
    const long long ticks = (beforeOriginal.QuadPart - t0.QuadPart) + (t1.QuadPart - originalDone.QuadPart) + lookupDuring,
        us = freq.QuadPart ? ticks * 1000000 / freq.QuadPart : 0;
    long long old = longest.load(std::memory_order_relaxed); while (us > old && !longest.compare_exchange_weak(old, us, std::memory_order_relaxed)) {}
    const ULONGLONG now = GetTickCount64();
    if (now - lastReport.load(std::memory_order_relaxed) > 3000) {
        lastReport.store(now, std::memory_order_relaxed);
        logDeferred("HOOK own time: longest %.3f ms (%lld us), excluding the game's original input update but including sourceLookupDispatch; limit 1.000 ms %s", longest.load() / 1000.0, longest.load(), longest.load() < 1000 ? "PASS" : "FAIL");
    }
}

// The hidden weapon-wheel mappings are not in the action table. The game asks its mapper for
// per-source state through game+0x05091FF0; a lookup of LB from the mapping walk carries the
// mapping slot in r12. Record only that mapping now (no allocation or file work in this hook),
// and rebind it in afterInput on the same frame.
using SourceLookupFn = uint64_t (*)(uintptr_t, uintptr_t, const uint32_t*);
extern "C" uint64_t sourceLookupDispatch(uintptr_t table, uintptr_t out, const uint32_t* key, uintptr_t ret, uintptr_t slot) {
    LARGE_INTEGER begin{}, freq{}; QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&begin);
    if (key && base) {
        uint32_t source = 0;
        if (rd(reinterpret_cast<uintptr_t>(key), source) && source == LB_SOURCE) {
            const uintptr_t site = ret - base - 5;
            if (site == SOURCE_LOOKUP_SITE || site == SOURCE_LOOKUP_SITE + 0xC1) {
                uintptr_t mapping = 0; uint32_t binding = 0;
                if (slot > 0x10000 && (slot & 7) == 0 && rd(slot, mapping) && mapping > 0x10000 && rd(mapping + 0x18, binding) && binding == HIDDEN_WHEEL_BINDING) {
                    std::lock_guard<std::mutex> guard(hiddenLock);
                    if (hiddenCaught.size() < 32 && std::find(hiddenCaught.begin(), hiddenCaught.end(), mapping) == hiddenCaught.end()) { hiddenCaught.push_back(mapping); hiddenPending.store(true, std::memory_order_release); }
                }
            }
        }
    }
    auto original = reinterpret_cast<SourceLookupFn>(sourceLookupOriginal);
    const uint64_t result = original ? original(table, out, key) : 0;
    LARGE_INTEGER end{}; QueryPerformanceCounter(&end);
    if (freq.QuadPart) lookupDispatchTicks += (end.QuadPart - begin.QuadPart) * 1000000 / freq.QuadPart;
    return result;
}
extern "C" __attribute__((naked)) uint64_t sourceLookupDetour(uintptr_t, uintptr_t, const uint32_t*) {
    __asm__ __volatile__(
        "mov %r12, %r10\n"
        "mov (%rsp), %r9\n"
        "sub $0x28, %rsp\n"
        "mov %r10, 0x20(%rsp)\n"
        "call sourceLookupDispatch\n"
        "add $0x28, %rsp\n"
        "ret\n");
}

bool installInputHook() {
    if (inputHookId) return true;
    if (!layoutKnown()) { log("the game's action table is not the known one; the input-update hook was not installed and the emulator's keys play"); return false; }
    unsigned char call[5]{}; int32_t rel = 0;
    if (rd(base + INPUT_UPDATE_CALL, call)) {
        memcpy(&rel, call + 1, sizeof rel);
        if (call[0] == 0xE8) log("input-update call at game+0x%llX goes to game+0x%llX%s", static_cast<unsigned long long>(INPUT_UPDATE_CALL), static_cast<unsigned long long>(INPUT_UPDATE_CALL + 5 + rel), uintptr_t(INPUT_UPDATE_CALL + 5 + rel) == INPUT_UPDATE ? " (the stock target)" : " (redirected; that is allowed)");
        else log("input-update call at game+0x%llX is not E8 (first byte %02X); hooking the function itself anyway", static_cast<unsigned long long>(INPUT_UPDATE_CALL), call[0]);
    } else log("input-update call at game+0x%llX could not be read; hooking the function by its own checked bytes", static_cast<unsigned long long>(INPUT_UPDATE_CALL));
    unsigned char actual[sizeof INPUT_UPDATE_BYTES]{};
    if (!rd(base + INPUT_UPDATE, actual) || memcmp(actual, INPUT_UPDATE_BYTES, sizeof actual)) {
        char got[3 * sizeof INPUT_UPDATE_BYTES + 1] = "", want[3 * sizeof INPUT_UPDATE_BYTES + 1] = "";
        for (size_t i = 0; i < sizeof INPUT_UPDATE_BYTES; i++) { snprintf(got + 3 * i, 4, "%02X ", actual[i]); snprintf(want + 3 * i, 4, "%02X ", INPUT_UPDATE_BYTES[i]); }
        log("input-update function bytes differ at game+0x%llX (hook NOT installed; the emulator's keys play). Expected %s; got %s", static_cast<unsigned long long>(INPUT_UPDATE), want, got);
        return false;
    }
    inputOriginal = nullptr;
    const int id = p_hookInstall(self, reinterpret_cast<void*>(base + INPUT_UPDATE), reinterpret_cast<void*>(&inputUpdateDetour), &inputOriginal,
                                 INPUT_UPDATE_BYTES, static_cast<int>(sizeof INPUT_UPDATE_BYTES));
    if (!id || !inputOriginal) {
        inputOriginal = nullptr;
        log("ViceHook refused the input-update hook (already hooked, another mod changed it, or a different build); the emulator's keys play");
        return false;
    }
    inputHookId = id;
    inputHookReady.store(true, std::memory_order_release);
    log("input-update hook installed at game+0x%llX after checking the function's first %zu bytes; values are applied once per frame, right after input", static_cast<unsigned long long>(INPUT_UPDATE), sizeof INPUT_UPDATE_BYTES);
    sourceLookupOriginal = nullptr;
    sourceLookupHook = p_hookInstall(self, reinterpret_cast<void*>(base + SOURCE_LOOKUP), reinterpret_cast<void*>(&sourceLookupDetour), &sourceLookupOriginal, nullptr, 0);
    if (sourceLookupHook && sourceLookupOriginal)
        log("input mapper lookup hook installed at game+0x%llX: hidden LB mappings outside the action table are watched for the weapon wheel", static_cast<unsigned long long>(SOURCE_LOOKUP));
    else
        log("input mapper lookup at game+0x%llX could not be hooked; the hidden weapon-wheel mapping is unavailable", static_cast<unsigned long long>(SOURCE_LOOKUP));
    return true;
}

// Hook timing and state messages are written here, away from the input hook.
DWORD WINAPI logWorker(void*) {
    for (;;) { drainDeferredLogs(); Sleep(10); }
}

void run() {
    const fs::path mine = logFile.parent_path(), home = mine.parent_path(); const bool isDarner = keys::host == keys::Host::Darner;
    static Player* shared = nullptr;
    if (!shared) shared = new Player();
    Player& player = *shared; inputPlayer = &player;
    static bool logStarted = false;
    if (!logStarted) { logStarted = true; if (HANDLE t = CreateThread(nullptr, 0, logWorker, nullptr, 0, nullptr)) CloseHandle(t); }
    const int copies = otherKeyModCopies(); const std::string mode = isDarner ? darnersMode(home) : "";
    player.clean = !copies;
    log("emulator: %s", isDarner ? "Darner" : keys::host == keys::Host::Larp ? "larp or VODKA" : "another one");
    if (isDarner) log("Darner says: %s (ViceKeys sets DARNER_PC_CONTROLS=external for this run)", mode.empty() ? "no control-mode line found" : mode.c_str());
    log("other key mod files loaded: %d", copies);
    const bool known = layoutKnown(); log("the game's action table is %s", known ? "the known one" : "not the known one");
    const bool hooked = known && installInputHook();
    tracker.polled = [](int vk) { return p_keyIsDown(vk) != FALSE; }; p_phoneScreenOpen();
    Store store; store.open(mine); if (!store.note.empty()) log("%s", store.note.c_str());
    bool playOn = store.setting("play", "on") != "off";
    player.setEnabled(false);
    long long loadedAt = 0; core::Doc doc; bool loaded = false;
    auto reload = [&] {
        if (store.load(doc)) { loaded = true; core::Model m(doc); player.load(m); for (auto& i : m.issues) log("vicekeys.ini: %s", i.c_str()); }
        else { loaded = false; log("vicekeys.ini cannot be used: %s", store.error.c_str()); }
        player.setEnabled(loaded && playOn && player.clean && hooked);
        loadedAt = store.stamp();
    };
    reload();
    log(hooked && player.clean ? "ViceKeys is playing; there is no window inside the game" : "ViceKeys is not playing; Darner's keys stay in charge");

    struct Probe { std::string tag, key, kind, why; ULONGLONG start = 0, until = 0; float a = 0, b = 0, peak = 0, peak2 = 0; Vec3 v{}; Entity car{}; bool done = false, latched = false; };
    std::vector<Probe> probes; struct Look { bool on = false; std::string tag; ULONGLONG start = 0; }; Look look;
    struct FExit { bool on = false; std::string tag, from; ULONGLONG start = 0; }; FExit fExit;
    std::string noticeTag; bool ready = false, driving = false, toldFirstHookFrame = false, darnerLogged = false;
    uint32_t lastState = 0; ULONGLONG checked = 0, looked = 0, readyAt = 0;
    Vec3 prevPos{}, prevCarPos{}, prevRot{}; float prevSpeed = 0, prevHeading = 0; int prevAmmo = 0; bool prevValid = false;
    std::string state = "foot"; bool gun = true; uint32_t weapon = 0;
    const std::vector<std::string> proofKeys = {"W","A","S","D","Space","Enter","F","Mouse1","Mouse2","Mouse4","R","V","X","Num4","Num6"};
    auto ammoNow = [&](const Entity& me) {
        const uint32_t w = weaponNow(me), type = native<uint32_t>(GET_PED_AMMO_TYPE_FROM_WEAPON, {me.a, me.b, w});
        return type ? native<int>(GET_PED_AMMO_BY_TYPE, {me.a, me.b, type}) : 0;
    };
    auto pass = [&](const Probe& p, bool ok, const std::string& measure) {
        log("PROOF state=%s key=%s darner=external result=%s (%s)", p.tag.c_str(), p.key.c_str(), ok ? "PASS" : "FAIL", measure.c_str());
    };
    for (;; p_scriptWait(0)) {
        const ULONGLONG now = GetTickCount64(); Mouse m{}; m.size = sizeof m; const bool front = p_getMouseState(&m) != FALSE; tracker.frame(now, m.wheel, front);
        lastScriptPulse.store(now, std::memory_order_relaxed);
        if (now - checked > 500) {
            checked = now;
            if (store.stamp() != loadedAt) { log("the keys changed"); reload(); }
            const bool on = store.setting("play", "on") != "off"; if (on != playOn) { playOn = on; player.setEnabled(loaded && playOn && player.clean && hooked); log("ViceKeys is %s", on ? "on" : "off"); }
        }
        const auto fresh = tracker.take(); const Entity me = native<Entity>(PLAYER_PED_ID, {}); const bool here = me.a || me.b;
        if (here && !ready) ready = true, readyAt = now, log("the player is in the world");
        const uint32_t s = p_gameState(nullptr); if (s != lastState) log("game state %X", s), lastState = s;
        // The input hook owns every screen below the start menu, including pause, map and phone.
        // This thread only keeps the script heartbeat, state and proof probes alive.
        if (here && now - looked > 100) {
            looked = now; const std::string next = stateNow(me); const uint32_t w = weaponNow(me); const bool g = state != "foot" || isGun(w);
            if (next != state) {
                log("state: %s -> %s", state.c_str(), next.c_str());
                state = next; prevValid = false;
            }
            if (w != weapon || g != gun) { weapon = w; gun = g; log("weapon: 0x%08X %s (%s)", w, g ? "armed" : "unarmed", g ? "counts as a gun" : "does not count as a gun"); }
        }
        player.observe(tracker.all(), state, gun);
        const bool playable = front && playOn && player.clean && hooked && loaded;
        if (playable) {
            if (!driving) { driving = true; log("keys active: %s%s (input hook; all screens)", state.c_str(), state == "foot" ? (gun ? " (armed)" : " (unarmed)") : ""); }
            if (isDarner && !darnerLogged) darnerLogged = true, log("Darner isolation: DARNER_PC_CONTROLS=external for this run");
        } else if (driving) {
            driving = false;
            const char* why = !here ? "no player yet" : !front ? "the game is not in front" : !playOn ? "ViceKeys is off" : !player.clean ? "another key mod is on" : !hooked ? "the input hook is unavailable" : !loaded ? "vicekeys.ini is not usable" : "not playable";
            log("keys paused: %s", why);
        }
        if (playable) {
            for (auto& w : player.drainWeapons()) {
                const int slot = atoi(w.c_str()); bool ok = false;
                if (slot) ok = draw(me, slot); else for (int i = 0; i < 6 && !ok; i++) { player.weaponAt = (player.weaponAt + (w == "next" ? 1 : 5)) % 6; ok = draw(me, player.weaponAt + 1); }
                log("weapon %s: %s", w.c_str(), ok ? "asked for" : "nothing found");
                if (slot > 0 && slot < 7) player.weaponAt = slot - 1;
            }
        } else player.drainWeapons();
        if (hooked && !toldFirstHookFrame && inputHookFrames.load(std::memory_order_relaxed) > 0) {
            toldFirstHookFrame = true; log("input-update hook is running; its frames are counted by the hook itself");
        }
        // F state entry/exit proof is checked after stateNow above.
        if (fExit.on) {
            if (state != fExit.from) { log("PROOF state=%s key=F darner=external result=PASS (state changed to %s)", fExit.tag.c_str(), state.c_str()); fExit.on = false; }
            else if (now - fExit.start > 1400) { log("PROOF state=%s key=F darner=external result=FAIL (state did not change)", fExit.tag.c_str()); fExit.on = false; }
        }
        if (!playable) { probes.clear(); look.on = false; noticeTag.clear(); continue; }
        std::string tag = state;
        if (state == "foot") { if (tracker.down("Tab")) tag = "weapon_wheel"; else if (gun && tracker.down("Mouse2")) tag = "aiming"; else tag = gun ? "foot_armed" : "foot_unarmed"; }
        if (tag != noticeTag) { noticeTag = tag; probes.clear(); look.on = false; for (auto& k : proofKeys) log("PROOF state=%s key=%s darner=external result=NOT TESTED", tag.c_str(), k.c_str()); }
        const Entity car = native<Entity>(GET_VEHICLE_PED_IS_USING, {me.a, me.b, 0});
        const Vec3 pos = native<Vec3>(GET_ENTITY_COORDS, {me.a, me.b, 1});
        const Vec3 carPos = (car.a || car.b) ? native<Vec3>(GET_ENTITY_COORDS, {car.a, car.b, 1}) : pos;
        const float speed = (car.a || car.b) ? native<float>(GET_ENTITY_SPEED, {car.a, car.b}) : 0.f;
        const Vec3 rot = (car.a || car.b) ? native<Vec3>(GET_ENTITY_ROTATION, {car.a, car.b, 2}) : Vec3{};
        const float heading = (car.a || car.b) ? native<float>(GET_ENTITY_HEADING, {car.a, car.b}) : 0.f;
        auto newProbe = [&](const std::string& key, const std::string& kind) {
            const Vec3 basePos = prevValid ? prevPos : pos, baseCar = prevValid ? prevCarPos : carPos, baseRot = prevValid ? prevRot : rot;
            Probe p; p.tag = tag; p.key = key; p.kind = kind; p.start = now; p.until = now + 1200; p.v = (kind == "height_up" || kind == "height_down") ? baseCar : basePos;
            p.a = (kind == "ammo") ? float(prevValid ? prevAmmo : ammoNow(me)) : (kind == "speed" || kind == "slow") ? (prevValid ? prevSpeed : speed) : (kind == "pitch" || kind == "yaw" || kind == "roll") ? (kind == "pitch" ? baseRot.x : kind == "yaw" ? baseRot.z : baseRot.y) : (kind == "height_up" || kind == "height_down") ? baseCar.z : 0.f;
            p.b = prevValid ? prevHeading : heading; p.car = car; probes.push_back(p);
        };
        for (auto& key : fresh) {
            if (key == "F") { fExit = {true, tag, state, now}; continue; }
            if (key == "Enter") { look = {true, tag, now}; continue; }
            if (state == "foot") {
                if (key == "Mouse1") newProbe(key, gun ? "ammo" : "melee"); else if (key == "Mouse2") newProbe(key, "aim");
                else if (key == "W" || key == "A" || key == "S" || key == "D" || key == "Space") newProbe(key, "pos");
                else if (key == "R" || key == "V" || key == "X") newProbe(key, "unmeasured");
            } else if (state == "boat") {
                if (key == "W") newProbe(key, "speed"); else if (key == "S") newProbe(key, "slow"); else if (key == "A" || key == "D") newProbe(key, "heading"); else if (key == "Mouse2") newProbe(key, "aim"); else if (key == "Mouse1") newProbe(key, "ammo");
            } else if (state == "heli") {
                if (key == "Mouse1") newProbe(key, "height_up"); else if (key == "Mouse2") newProbe(key, "height_down");
                else if (key == "W" || key == "S") newProbe(key, "pitch"); else if (key == "A" || key == "D") newProbe(key, "yaw"); else if (key == "Num4" || key == "Num6") newProbe(key, "roll"); else if (key == "Mouse4") newProbe(key, "ammo");
            } else if (state == "plane") {
                if (key == "Mouse1") newProbe(key, "speed"); else if (key == "Mouse2") newProbe(key, "slow");
                else if (key == "W" || key == "S") newProbe(key, "pitch"); else if (key == "A" || key == "D") newProbe(key, "yaw"); else if (key == "Num4" || key == "Num6") newProbe(key, "roll"); else if (key == "Mouse4") newProbe(key, "ammo");
            } else if (state == "car" || state == "motorbike" || state == "bicycle") {
                if (key == "W") newProbe(key, "speed"); else if (key == "S") newProbe(key, "slow"); else if (key == "A" || key == "D") newProbe(key, "heading"); else if (key == "Space") newProbe(key, "unmeasured"); else if (key == "Mouse1") newProbe(key, "ammo"); else if (key == "Mouse2") newProbe(key, "aim");
            }
        }
        if (look.on) {
            if (yes(CAM_LOOKING_BEHIND, {})) { log("PROOF state=%s key=Enter darner=external result=PASS (camera is looking behind, CAM_LOOKING_BEHIND=1)", look.tag.c_str()); look.on = false; }
            else if (now - look.start > 1600) { log("PROOF state=%s key=Enter darner=external result=FAIL (camera never reported looking behind)", look.tag.c_str()); look.on = false; }
        }
        for (auto& p : probes) if (!p.done) {
            bool ok = false, measured = now >= p.until; std::string detail;
            if (p.kind == "pos") {
                const float dx = pos.x - p.v.x, dy = pos.y - p.v.y, dz = pos.z - p.v.z; p.peak = std::max(p.peak, std::sqrt(dx * dx + dy * dy)); p.peak2 = std::max(p.peak2, std::fabs(dz));
                ok = p.key == "Space" ? p.peak2 > 0.10f : p.peak > 0.08f; detail = "largest player move " + std::to_string(p.peak) + " m, largest height change " + std::to_string(p.peak2) + " m";
            } else if (p.kind == "ammo") { const int a = ammoNow(me); if (float(a) < p.a - 0.5f) p.latched = true; ok = p.latched; detail = "ammo started at " + std::to_string(int(p.a)); }
            else if (p.kind == "aim") { if (yes(IS_PLAYER_FREE_AIMING, {0})) p.latched = true; ok = p.latched; detail = ok ? "the game reported player free-aiming" : "the game never reported free aiming"; }
            else if (p.kind == "melee") { if (yes(IS_PED_IN_MELEE_COMBAT, {me.a, me.b}) || yes(IS_PED_PERFORMING_MELEE_ACTION, {me.a, me.b, 0, 0})) p.latched = true; ok = p.latched; detail = ok ? "the game reported a melee action in progress" : "no melee action was reported"; }
            else if (p.kind == "speed" || p.kind == "slow") { const float ds = speed - p.a; p.peak = std::max(p.peak, ds); p.peak2 = std::max(p.peak2, -ds); ok = p.kind == "speed" ? p.peak > 0.20f : p.peak2 > 0.20f; detail = "start speed " + std::to_string(p.a) + " m/s, largest change " + std::to_string(ok ? (p.kind == "speed" ? p.peak : p.peak2) : ds); }
            else if (p.kind == "height_up" || p.kind == "height_down") { const Vec3 c = native<Vec3>(GET_ENTITY_COORDS, {p.car.a, p.car.b, 1}); const float dz = c.z - p.v.z; p.peak = std::max(p.peak, dz); p.peak2 = std::max(p.peak2, -dz); ok = p.kind == "height_up" ? p.peak > 0.15f : p.peak2 > 0.15f; detail = "height change up " + std::to_string(p.peak) + " m, down " + std::to_string(p.peak2) + " m"; }
            else if (p.kind == "pitch" || p.kind == "yaw" || p.kind == "roll") { const float cur = p.kind == "pitch" ? rot.x : p.kind == "yaw" ? rot.z : rot.y; p.peak = std::max(p.peak, std::fabs(cur - p.a)); ok = p.peak > 0.5f; detail = p.kind + " largest change " + std::to_string(p.peak) + " deg"; }
            else if (p.kind == "heading") { float dh = heading - p.b; while (dh > 180) dh -= 360; while (dh < -180) dh += 360; p.peak = std::max(p.peak, std::fabs(dh)); ok = p.peak > 0.5f; detail = "heading largest change " + std::to_string(p.peak) + " deg"; }
            else if (p.kind == "unmeasured") { ok = false; detail = "no game-state measure is implemented for this key yet"; }
            if (measured) { p.done = true; pass(p, ok, detail.empty() ? p.kind : detail); }
        }
        if (probes.size() > 30) probes.erase(probes.begin(), probes.begin() + (probes.size() - 30));
        prevPos = pos; prevCarPos = carPos; prevRot = rot; prevSpeed = speed; prevHeading = heading; prevAmmo = ammoNow(me); prevValid = true;
    }
}
void scriptMain() {
    try { run(); } catch (const std::exception& e) { log("stopped: %s", e.what()); } catch (...) { log("stopped"); }
    if (inputPlayer) inputPlayer->setEnabled(false);
    for (;;) p_scriptWait(1000);
}
DWORD WINAPI waitForHook(void*) {
    std::error_code e; fs::create_directories(logFile.parent_path(), e); fs::remove(logFile, e);
    log("ViceKeys 0.6, waiting for ViceHook");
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
// built-in key mode is kept off from here, for this run only. A mode set on purpose stays.
void lookAround(const fs::path& mods) {
    std::error_code e; const fs::path up = mods.parent_path(); wchar_t exe[2048] = L""; GetModuleFileNameW(nullptr, exe, 2048);
    std::wstring name = fs::path(exe).filename().wstring(), folder = up.filename().wstring();
    for (auto* s : {&name, &folder}) for (auto& c : *s) if (c >= 'A' && c <= 'Z') c += 32;
    auto has = [&](const wchar_t* w) { return name.find(w) != std::wstring::npos || folder.find(w) != std::wstring::npos; };
    keys::host = has(L"darner") || fs::exists(up / "game-folder.txt", e) ? keys::Host::Darner : has(L"larp") || has(L"vodka") ? keys::Host::Larp : keys::Host::Other;
    if (keys::host == keys::Host::Darner) SetEnvironmentVariableW(L"DARNER_PC_CONTROLS", L"external");
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_DETACH) return TRUE;
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    self = module; DisableThreadLibraryCalls(module);
    HMODULE pin; GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, reinterpret_cast<LPCWSTR>(&waitForHook), &pin);
    wchar_t at[2048]; DWORD n = GetModuleFileNameW(module, at, 2048); if (!n || n >= 2048) return TRUE;
    try {
        logFile = fs::path(at).parent_path() / "ViceKeys" / "vicekeys.log"; lookAround(fs::path(at).parent_path());
    } catch (...) { return TRUE; }
    if (HANDLE t = CreateThread(nullptr, 0, waitForHook, nullptr, 0, nullptr)) CloseHandle(t);
    return TRUE;
}
