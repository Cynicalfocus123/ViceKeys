// See keys.hpp. GPL-3.0. The names are those of truekeys.ini, so an old layout can be read.
#include "keys.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace keys {
const std::vector<Key> TABLE = [] {
    std::vector<Key> t = {
        {"Mouse1", "Left click", VK_LBUTTON}, {"Mouse2", "Right click", VK_RBUTTON}, {"Mouse3", "Middle click", VK_MBUTTON},
        {"Mouse4", "Mouse 4 (side, back)", VK_XBUTTON1}, {"Mouse5", "Mouse 5 (side, front)", VK_XBUTTON2}, {"WheelUp", "Wheel up", 0}, {"WheelDown", "Wheel down", 0},
        {"Esc", "Esc", VK_ESCAPE}, {"Tab", "Tab", VK_TAB}, {"CapsLock", "Caps Lock", VK_CAPITAL}, {"Space", "Space", VK_SPACE}, {"Enter", "Enter", VK_RETURN}, {"Backspace", "Backspace", VK_BACK},
        {"LShift", "Left Shift", VK_LSHIFT}, {"RShift", "Right Shift", VK_RSHIFT}, {"LCtrl", "Left Ctrl", VK_LCONTROL}, {"RCtrl", "Right Ctrl", VK_RCONTROL},
        {"LAlt", "Left Alt", VK_LMENU}, {"RAlt", "Right Alt", VK_RMENU}, {"LWin", "Left Windows", VK_LWIN}, {"RWin", "Right Windows", VK_RWIN}, {"Menu", "Menu key", VK_APPS},
        {"Insert", "Insert", VK_INSERT}, {"Delete", "Delete", VK_DELETE}, {"Home", "Home", VK_HOME}, {"End", "End", VK_END}, {"PageUp", "Page Up", VK_PRIOR}, {"PageDown", "Page Down", VK_NEXT},
        {"Left", "Left arrow", VK_LEFT}, {"Up", "Up arrow", VK_UP}, {"Right", "Right arrow", VK_RIGHT}, {"Down", "Down arrow", VK_DOWN},
        {"PrintScreen", "Print Screen", VK_SNAPSHOT}, {"ScrollLock", "Scroll Lock", VK_SCROLL}, {"Pause", "Pause", VK_PAUSE}, {"NumLock", "Num Lock", VK_NUMLOCK},
        {"Num0", "Num 0", VK_NUMPAD0}, {"Num1", "Num 1", VK_NUMPAD1}, {"Num2", "Num 2", VK_NUMPAD2}, {"Num3", "Num 3", VK_NUMPAD3}, {"Num4", "Num 4", VK_NUMPAD4},
        {"Num5", "Num 5", VK_NUMPAD5}, {"Num6", "Num 6", VK_NUMPAD6}, {"Num7", "Num 7", VK_NUMPAD7}, {"Num8", "Num 8", VK_NUMPAD8}, {"Num9", "Num 9", VK_NUMPAD9},
        {"NumMul", "Num *", VK_MULTIPLY}, {"NumAdd", "Num +", VK_ADD}, {"NumSub", "Num -", VK_SUBTRACT}, {"NumDecimal", "Num .", VK_DECIMAL}, {"NumDiv", "Num /", VK_DIVIDE}, {"NumEnter", "Num Enter", VK_RETURN},
        {"Semicolon", ";", VK_OEM_1}, {"Equals", "=", VK_OEM_PLUS}, {"Comma", ",", VK_OEM_COMMA}, {"Minus", "-", VK_OEM_MINUS}, {"Period", ".", VK_OEM_PERIOD}, {"Slash", "/", VK_OEM_2},
        {"Grave", "` (left of 1)", VK_OEM_3}, {"LBracket", "[", VK_OEM_4}, {"Backslash", "\\", VK_OEM_5}, {"RBracket", "]", VK_OEM_6}, {"Quote", "'", VK_OEM_7}, {"Oem8", "Extra key", VK_OEM_8}, {"Oem102", "Key beside left Shift", VK_OEM_102},
        {"VolumeMute", "Mute", VK_VOLUME_MUTE}, {"VolumeDown", "Volume down", VK_VOLUME_DOWN}, {"VolumeUp", "Volume up", VK_VOLUME_UP},
        {"MediaNext", "Next track", VK_MEDIA_NEXT_TRACK}, {"MediaPrev", "Previous track", VK_MEDIA_PREV_TRACK}, {"MediaStop", "Stop", VK_MEDIA_STOP}, {"MediaPlay", "Play / pause", VK_MEDIA_PLAY_PAUSE},
        {"BrowserBack", "Browser back", VK_BROWSER_BACK}, {"BrowserForward", "Browser forward", VK_BROWSER_FORWARD}, {"BrowserRefresh", "Browser refresh", VK_BROWSER_REFRESH}, {"BrowserStop", "Browser stop", VK_BROWSER_STOP},
        {"BrowserSearch", "Browser search", VK_BROWSER_SEARCH}, {"BrowserFavorites", "Browser favorites", VK_BROWSER_FAVORITES}, {"BrowserHome", "Browser home", VK_BROWSER_HOME},
        {"LaunchMail", "Mail key", VK_LAUNCH_MAIL}, {"LaunchMedia", "Media key", VK_LAUNCH_MEDIA_SELECT}, {"LaunchApp1", "App key 1", VK_LAUNCH_APP1}, {"LaunchApp2", "App key 2", VK_LAUNCH_APP2}};
    static char names[60][4]; int n = 0;
    for (char c = 'A'; c <= 'Z'; c++) names[n][0] = c, t.push_back({names[n], names[n], c}), n++;
    for (char c = '0'; c <= '9'; c++) names[n][0] = c, t.push_back({names[n], names[n], c}), n++;
    for (int f = 1; f <= 24; f++) snprintf(names[n], 4, "F%d", f), t.push_back({names[n], names[n], VK_F1 + f - 1}), n++;
    return t;
}();

static const Key* find(const std::string& name) { for (auto& k : TABLE) if (!_stricmp(k.name, name.c_str())) return &k; return nullptr; }
static const Key* find(int vk) { for (auto& k : TABLE) if (k.vk == vk && vk) return &k; return nullptr; }

std::string identify(int vk, int scan, bool ext) {
    scan &= 0xFF;
    if (vk >= 0xC3 && vk <= 0xDA) return "";   // a pad's buttons
    if ((vk == VK_PROCESSKEY || vk == VK_PACKET || vk <= 0 || vk > 254) && scan) {   // an input method has the key: ask by its place
        int real = int(MapVirtualKeyW(UINT(scan | (ext ? 0xE000 : 0)), MAPVK_VSC_TO_VK_EX));
        if (real && real != vk && real != VK_PROCESSKEY && real != VK_PACKET) return identify(real, scan, ext);
        vk = 0;
    }
    switch (vk) {
        case VK_SHIFT: return scan == 0x36 ? "RShift" : scan == 0x2A ? "LShift" : "";   // these three also come with their side
        case VK_CONTROL: return !scan ? "" : ext ? "RCtrl" : "LCtrl";
        case VK_MENU: return !scan ? "" : ext ? "RAlt" : "LAlt";
        case VK_RETURN: return ext ? "NumEnter" : "Enter";
        case VK_CLEAR: return "Num5";
    }
    if (!ext && scan >= 0x47 && scan <= 0x53) {   // NumLock off, or Shift held: the number pad says Home, Up, ...
        static const std::map<int, const char*> pad = {{VK_HOME, "Num7"}, {VK_UP, "Num8"}, {VK_PRIOR, "Num9"}, {VK_LEFT, "Num4"}, {VK_RIGHT, "Num6"}, {VK_END, "Num1"}, {VK_DOWN, "Num2"}, {VK_NEXT, "Num3"}, {VK_INSERT, "Num0"}, {VK_DELETE, "NumDecimal"}};
        if (auto i = pad.find(vk); i != pad.end()) return i->second;
    }
    if (auto* k = find(vk)) return k->name;
    if (!scan) return "";
    char t[8]; snprintf(t, sizeof t, ext ? "SCE0%02X" : "SC%02X", scan); return t;
}
static bool byScan(const std::string& n) {
    return (n.size() == 4 || n.size() == 6) && !_strnicmp(n.c_str(), n.size() == 6 ? "SCE0" : "SC", n.size() - 2) && n.find_first_not_of("0123456789abcdefABCDEF", n.size() - 2) == std::string::npos;
}
std::string canonical(const std::string& n) {
    if (auto* k = find(n)) return k->name;
    if (!_stricmp(n.c_str(), "Escape")) return "Esc";
    if (!byScan(n)) return "";
    std::string u = n; for (char& c : u) if (c >= 'a' && c <= 'z') c -= 32;
    return u;
}
std::string label(const std::string& n) { auto* k = find(n); return k ? k->label : byScan(n) ? "Key " + n : n; }
int vkOf(const std::string& n) { auto* k = find(n); return k ? k->vk : 0; }
bool isMouse(const std::string& n) { return n.rfind("Mouse", 0) == 0 || n.rfind("Wheel", 0) == 0; }
Host host = Host::Darner;
const char* usedBy(const std::string& n) {
    static const std::map<std::string, const char*> all = {{"Insert", "ViceHook's reload"}, {"Grave", "ViceHook's console"}, {"LWin", "Windows"}, {"RWin", "Windows"}, {"PrintScreen", "Windows' screenshot"}, {"J", "another mod"}, {"Delete", "EnhancedGore's menu"}},
        darner = {{"F1", "Darner's menu"}, {"F2", "Darner"}, {"F3", "Darner's panel"}, {"F4", "Darner's FPS line"}, {"F5", "Kerosene"}, {"F6", "Kerosene's menu"}, {"F7", "Darner's first person"}, {"F8", "Kerosene"}, {"F9", "Darner's panel"},
            {"F10", "Darner's menu"}, {"F11", "Kerosene"}, {"F12", "Darner's screenshot"}, {"Home", "Kerosene"}},
        larp = {{"F1", "Kerosene"}, {"F3", "Kerosene"}, {"F4", "a mod menu"}, {"F5", "the emulator"}, {"F6", "the emulator"}, {"F7", "the emulator"}, {"F8", "the emulator"}, {"F9", "the emulator"}, {"F10", "the emulator's menu"}, {"F11", "Kerosene"}, {"F12", "Kerosene"}};
    auto i = all.find(n); if (i != all.end()) return i->second;
    if (host == Host::Other) return nullptr;
    auto& m = host == Host::Darner ? darner : larp; i = m.find(n); return i == m.end() ? nullptr : i->second;
}

void Tracker::press(const std::string& name, Hold h) {
    if (!held.count(name)) pressed.push_back(name);
    held[name] = h;
}
void Tracker::message(int vk, int scan, bool ext, bool up, uint64_t now) {
    const std::string n = identify(vk, scan, ext);
    if (n.empty() || isMouse(n)) return;   // the mouse is asked for, so a click never counts twice
    if (!up) { press(n, {vk, 0, false}); return; }
    if (!held.erase(n) && vk == VK_SNAPSHOT) pressed.push_back(n), pulses[n] = now + 120;   // Windows tells only that it was let go
}
void Tracker::frame(uint64_t now, int total, bool inFront) {
    for (auto i = pulses.begin(); i != pulses.end();) i = now >= i->second ? pulses.erase(i) : std::next(i);
    if (wheelKnown && inFront) for (int d = total - wheel; abs(d) >= 120; d = total - wheel) {
        const char* n = d > 0 ? "WheelUp" : "WheelDown"; pressed.push_back(n); pulses[n] = now + 120; wheel += d > 0 ? 120 : -120;
    }
    if (!wheelKnown || !inFront) wheel = total, wheelKnown = inFront;
    auto ask = [&](const char* n, int vk) {
        auto i = held.find(n);
        if (polled(vk)) { if (i == held.end()) press(n, {vk, 0, true}); } else if (i != held.end() && i->second.asked) held.erase(i);
    };
    for (auto* n : {"Mouse1", "Mouse2", "Mouse3", "Mouse4", "Mouse5"}) ask(n, vkOf(n));
    ask("Grave", VK_OEM_3); if (!held.count("Num0")) ask("Insert", VK_INSERT);   // ViceHook keeps the messages of these two
    for (auto i = held.begin(); i != held.end();) {   // a key let go in another window sends no message here
        auto& h = i->second; h.missed = h.asked || !h.vk || polled(h.vk) ? 0 : h.missed + 1;
        i = h.missed > 3 ? held.erase(i) : std::next(i);
    }
}
std::set<std::string> Tracker::all() const { std::set<std::string> s; for (auto& h : held) s.insert(h.first); for (auto& p : pulses) s.insert(p.first); return s; }

void Capture::start(const Tracker&, uint64_t now) { state = Waiting; key.clear(); since = now; }
void Capture::frame(Tracker& t, uint64_t now) {
    if (state != Waiting) return;
    for (auto& k : t.take()) {
        if (k == "Esc") { state = Cancelled; return; }
        if (key.empty()) key = k, at = now;
        else if (key == "LCtrl" && k == "RAlt") key = k;   // AltGr says left Ctrl first
    }
    if (!key.empty() && now - at >= 60) state = Got;
    else if (key.empty() && now - since > 20000) state = Cancelled;
}
}  // namespace keys
