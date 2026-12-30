// Desktop tests: every key, the settings file, and the window used with mouse and keyboard. GPL-3.0.
// tests.exe FOLDER: writes its files and pictures of the window (svg) there.
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include "../src/window.hpp"
namespace fs = std::filesystem;
static int bad, good;
#define CHECK(x) ((x) ? void(good++) : void((bad++, printf("FAILED line %d: %s\n", __LINE__, #x))))
static std::string slurp(const fs::path& p) { std::ifstream f(p, std::ios::binary); std::ostringstream o; o << f.rdbuf(); return o.str(); }

static void everyKey() {
    std::set<std::string> names; std::set<int> vks;
    for (auto& k : keys::TABLE) { CHECK(names.insert(k.name).second); CHECK(keys::canonical(k.name) == k.name); CHECK(!keys::label(k.name).empty()); if (k.vk && std::string(k.name) != "NumEnter") CHECK(vks.insert(k.vk).second); }
    for (auto& k : keys::TABLE) if (k.vk && std::string(k.name) != "NumEnter") CHECK(keys::identify(k.vk, 0, false) == k.name);
    // each place on the keyboard, in every language installed here: always a key, and no two places the same
    HKL list[32]; int n = GetKeyboardLayoutList(32, list); int places = 0;
    for (int l = 0; l < n; l++) {
        std::map<std::string, int> at; int count = 0;
        for (int ext = 0; ext < 2; ext++) for (int sc = 1; sc < 0x80; sc++) {
            const int vk = int(MapVirtualKeyExW(UINT(sc | (ext ? 0xE000 : 0)), MAPVK_VSC_TO_VK_EX, list[l])); if (!vk || vk == 0xFF) continue;
            if (ext && (sc == 0x2A || sc == 0x36)) continue;   // the made-up Shift around Print Screen, no key
            const std::string k = keys::identify(vk, sc, ext); count++;
            CHECK(!k.empty()); CHECK(keys::canonical(k) == k);
            if (at.count(k) && !(k == "PrintScreen" || k == "Pause" || k == "NumLock")) printf("  language %08zX: %s is at %X and %X\n", size_t(list[l]) & 0xFFFFFFFF, k.c_str(), at[k], sc | ext << 8);
            at[k] = sc | ext << 8;
        }
        places += count;
        for (auto* k : {"A", "Q", "Z", "1", "0", "Enter", "NumEnter", "Num7", "NumDecimal", "Home", "Delete", "LShift", "RShift", "LCtrl", "RCtrl", "LAlt", "RAlt", "Grave", "Minus", "Semicolon"}) if (!at.count(k)) printf("  language %08zX has no %s\n", size_t(list[l]) & 0xFFFFFFFF, k);
        printf("language %08zX: %d places on the keyboard\n", size_t(list[l]) & 0xFFFFFFFF, count);
    }
    CHECK(places > 80);
    // the number pad with NumLock off, and the arrow keys beside it
    CHECK(keys::identify(VK_HOME, 0x47, false) == "Num7"); CHECK(keys::identify(VK_HOME, 0x47, true) == "Home"); CHECK(keys::identify(VK_CLEAR, 0x4C, false) == "Num5");
    CHECK(keys::identify(VK_DELETE, 0x53, false) == "NumDecimal"); CHECK(keys::identify(VK_RETURN, 0x1C, true) == "NumEnter"); CHECK(keys::identify(VK_RETURN, 0x1C, false) == "Enter");
    CHECK(keys::identify(VK_SHIFT, 0x36, false) == "RShift"); CHECK(keys::identify(VK_MENU, 0x38, true) == "RAlt"); CHECK(keys::identify(VK_SHIFT, 0, false).empty());
    CHECK(keys::identify(VK_PROCESSKEY, 0x1E, false) == "A"); CHECK(keys::identify(0xFF, 0x70, false) == "SC70"); CHECK(keys::canonical("sce01f") == "SCE01F"); CHECK(keys::canonical("Nope").empty()); CHECK(keys::identify(0xC3, 0, false).empty());
}
struct Hand {   // a player: a keyboard and a mouse
    keys::Tracker t; std::set<int> down; uint64_t now = 1000; int wheel = 0; Pointer p; Window win; Canvas c; std::ostringstream* svg = nullptr;
    static constexpr float SW = 1920, SH = 1200;
    Hand(Settings& s) {
        t.polled = [this](int vk) { return down.count(vk) != 0; }; win.set = &s;
        auto rgb = [](uint32_t c) { char b[48]; snprintf(b, sizeof b, "#%06X\" %s-opacity=\"%.2f", c >> 8, "fill", (c & 255) / 255.0); return std::string(b); };
        c.box = [=, this](float x, float y, float w, float h, uint32_t k, float r, float line) { if (!svg) return; char b[400]; char col[8]; snprintf(col, 8, "%06X", k >> 8);
            snprintf(b, sizeof b, line > 0 ? "<rect x='%.1f' y='%.1f' width='%.1f' height='%.1f' rx='%.1f' fill='none' stroke='#%s' stroke-opacity='%.2f' stroke-width='%.1f'/>\n" : "<rect x='%.1f' y='%.1f' width='%.1f' height='%.1f' rx='%.1f' fill='#%s' fill-opacity='%.2f'/>\n", x * SW, y * SH, w * SW, h * SH, r * SH, col, (k & 255) / 255.0, line * SH); *svg << b; };
        c.text = [=, this](const char* s, float x, float y, float size, uint32_t k, int al, int f) { if (!svg) return; std::string e; for (const char* q = s; *q; q++) e += *q == '<' ? "&lt;" : *q == '&' ? "&amp;" : std::string(1, *q); char b[900];
            snprintf(b, sizeof b, "<text x='%.1f' y='%.1f' font-size='%.1f' font-family='%s' font-weight='600' text-anchor='%s' fill='#%06X'>%s</text>\n", x * SW, (y + size) * SH, size * SH, f ? "Bahnschrift, sans-serif" : "Segoe UI, sans-serif", al == 1 ? "middle" : al ? "end" : "start", k >> 8, e.c_str()); *svg << b; };
        c.width = [](const char* s, float size, int) { size_t n = 0; for (; *s; s++) n += (*s & 0xC0) != 0x80; return n * size * 0.54f * SH / SW; };
        (void)rgb;
    }
    void frame(int n = 1) { while (n--) { now += 16; t.frame(now, wheel, true); if (win.isOpen) win.frame(c, p, t, now, SW, SH); } }
    void key(int vk, int sc, bool ext = false) { t.message(vk, sc, ext, false, now); down.insert(vk); frame(3); t.message(vk, sc, ext, true, now); down.erase(vk); frame(6); }
    void mouse(int vk) { down.insert(vk); if (vk == VK_LBUTTON) p.held = true; frame(3); down.erase(vk); if (vk == VK_LBUTTON) p.held = false; frame(6); }
    void to(const char* k) { CHECK(Window::place(k, SW, SH, p.x, p.y)); }
    void at(float x, float y) { const float u = std::min(SW / 1240, SH / 640) * 0.9f; p.x = ((SW - 1240 * u) / 2 + x * u) / SW; p.y = ((SH - 640 * u) / 2 + y * u) / SH; }
    void click(float x, float y) { at(x, y); mouse(VK_LBUTTON); }
    void drag(const char* a, const char* b) { to(a); frame(); down.insert(VK_LBUTTON); p.held = true; frame(2); p.x += 0.02f; frame(); if (b) to(b); frame(2); }
    void drop() { down.erase(VK_LBUTTON); p.held = false; frame(3); }
    void picture(const fs::path& f) { std::ostringstream o; o << "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 1920 1200'><rect width='1920' height='1200' fill='#3d5a52'/>\n"; svg = &o; frame(); svg = nullptr; o << "</svg>"; std::ofstream(f, std::ios::binary) << o.str(); }
    void open() { p.held = false; t.take(); win.open(p); frame(2); }
};
constexpr float DY = 84 + 290 + 56 + 34 + 18;   // the middle of the buttons for the picked key
static void theWindow(const fs::path& dir) {
    Settings s; s.actions.push_back({"JUMP", "Jump", "Space"}); s.open(dir / "w"); Hand h(s); h.open();
    h.picture(dir / "1-start.svg");
    // move: drag to a free key
    h.drag("Enter", "G"); h.picture(dir / "2-drag.svg"); h.drop(); CHECK(s.keyOf("LOOK_BEHIND") == "G"); CHECK(!s.on("Enter"));
    CHECK(slurp(dir / "w" / "vicekeys.ini").find("G = LOOK_BEHIND") != std::string::npos);
    // to a used key: asks, Cancel changes nothing, Swap swaps
    h.drag("G", "Space"); h.drop(); h.picture(dir / "3-swap.svg"); CHECK(s.keyOf("LOOK_BEHIND") == "G");
    h.click(620 + 90, 220 + 130); CHECK(s.keyOf("LOOK_BEHIND") == "G"); CHECK(s.keyOf("JUMP") == "Space");
    h.drag("G", "Space"); h.drop(); h.click(620 - 90, 220 + 130); CHECK(s.keyOf("LOOK_BEHIND") == "Space"); CHECK(s.keyOf("JUMP") == "G");
    h.click(1240 - 200, 38); CHECK(s.keyOf("LOOK_BEHIND") == "G"); CHECK(s.keyOf("JUMP") == "Space");   // Undo
    // let go beside the keys, or on Esc: nothing changes
    h.drag("G", nullptr); h.at(600, 560); h.frame(); h.drop(); CHECK(s.keyOf("LOOK_BEHIND") == "G");
    h.drag("G", "Esc"); h.drop(); CHECK(s.keyOf("LOOK_BEHIND") == "G"); h.drag("G", "Minus"); h.drop(); CHECK(s.keyOf("LOOK_BEHIND") == "G");
    // delete: the bin, the button, the Delete key
    h.drag("G", nullptr); h.at(1240 - 150, 84 + 290 + 18); h.frame(); h.drop(); CHECK(s.keyOf("LOOK_BEHIND").empty()); CHECK(slurp(dir / "w" / "vicekeys.ini").find("none = LOOK_BEHIND") != std::string::npos);
    h.picture(dir / "4-deleted.svg");
    // set: from "Without a key" by dragging, and on an empty key with the button
    h.at(30 + 116 + 30, 84 + 290 + 18); h.down.insert(VK_LBUTTON); h.p.held = true; h.frame(2); h.to("V"); h.frame(2); h.drop(); CHECK(s.keyOf("LOOK_BEHIND") == "V");
    h.to("V"); h.mouse(VK_LBUTTON); h.click(30 + 390 + 182 + 60, DY); CHECK(s.keyOf("LOOK_BEHIND").empty());
    h.to("X"); h.mouse(VK_LBUTTON); CHECK(h.win.selected == "X"); h.picture(dir / "5-set.svg"); h.click(30 + 390 + 44 + 30, DY); CHECK(s.keyOf("LOOK_BEHIND") == "X");
    h.key(VK_DELETE, 0x53, true); CHECK(s.keyOf("LOOK_BEHIND").empty()); h.click(1240 - 200, 38); CHECK(s.keyOf("LOOK_BEHIND") == "X");
    // push: every key of the table and each mouse button, one after another
    auto push = [&] { h.win.selected = s.keyOf("LOOK_BEHIND"); h.frame(); h.click(30 + 390 + 85, DY); CHECK(h.win.picking()); };
    push(); h.picture(dir / "6-press.svg"); h.key(VK_ESCAPE, 1); CHECK(!h.win.picking()); CHECK(h.win.isOpen); CHECK(s.keyOf("LOOK_BEHIND") == "X");
    int bound = 0;
    for (auto& k : keys::TABLE) {
        const std::string n = k.name; if (n == "Esc" || n == "Minus" || n == "Space") continue;
        push(); if (!h.win.picking()) { printf("not picking for %s\n", k.name); break; }
        if (n == "WheelUp" || n == "WheelDown") h.wheel += n == "WheelUp" ? 120 : -120, h.frame(12);
        else if (n == "PrintScreen") h.t.message(VK_SNAPSHOT, 0x37, true, true, h.now), h.frame(12);
        else if (n == "Insert" || n == "Grave") h.down.insert(k.vk), h.frame(3), h.down.erase(k.vk), h.frame(6);   // ViceHook sends no message for these
        else if (keys::isMouse(n)) h.mouse(k.vk);
        else h.key(k.vk, n == "Enter" || n == "NumEnter" ? 0x1C : 0, n == "NumEnter");
        if (s.keyOf("LOOK_BEHIND") != n) bad++, printf("FAILED to put it on %s, it is on %s (%s)\n", k.name, s.keyOf("LOOK_BEHIND").c_str(), h.win.message.c_str()); else bound++;
        if (h.win.isOpen == false) h.open();
    }
    printf("bound by pressing: %d of %zu keys (Esc, the window's key and Jump's are left out)\n", bound, keys::TABLE.size());
    push(); h.key(VK_LCONTROL, 0x1D); CHECK(s.keyOf("LOOK_BEHIND") == "LCtrl"); push(); h.t.message(VK_LCONTROL, 0x1D, false, false, h.now); h.t.message(VK_RMENU, 0x38, true, false, h.now); h.frame(8); CHECK(s.keyOf("LOOK_BEHIND") == "RAlt");   // AltGr
    h.t.message(VK_LCONTROL, 0x1D, false, true, h.now); h.t.message(VK_RMENU, 0x38, true, true, h.now); h.frame(8);
    // a key held from before doesn't count, and the window's own key is refused
    push(); h.key(VK_OEM_MINUS, 0x0C); CHECK(s.keyOf("LOOK_BEHIND") == "RAlt"); CHECK(h.win.isOpen);
    h.key(VK_OEM_MINUS, 0x0C); CHECK(!h.win.isOpen);
    int files = 0; for (auto& f : fs::directory_iterator(dir / "w" / "backups")) (void)f, files++; CHECK(files >= 50 && files <= 60);
    // a new start reads what was saved
    Settings again; again.actions = s.actions; again.open(dir / "w"); CHECK(again.keyOf("LOOK_BEHIND") == "RAlt"); CHECK(again.keyOf("JUMP") == "Space"); CHECK(again.notes.empty());
}
static void theFile(const fs::path& dir) {
    fs::create_directories(dir / "f"); auto with = [&](const char* t) { std::ofstream(dir / "f" / "vicekeys.ini", std::ios::binary) << t; Settings s; s.actions.push_back({"JUMP", "Jump", "Space"}); s.open(dir / "f"); return s; };
    auto s = with("[foot]\nEnter = LOOK_BEHIND\nLCtrl = LOOK_BEHIND\nSpace = JUMP\n"); CHECK(s.keyOf("LOOK_BEHIND") == "Enter"); CHECK(s.notes.size() == 1);
    s = with("[foot]\nG = LOOK_BEHIND\ng = JUMP\n"); CHECK(s.keyOf("LOOK_BEHIND") == "G"); CHECK(s.keyOf("JUMP").empty()); CHECK(s.notes.size() == 1);
    s = with("[options]\nopen_key = J\n[foot]\nmouse5 = LOOK_BEHIND # side\nnone = JUMP\n"); CHECK(s.keyOf("LOOK_BEHIND") == "Mouse5"); CHECK(s.openKey == "Minus"); CHECK(s.keyOf("JUMP").empty()); CHECK(s.notes.size() == 1);
    s = with("[foot]\nMinus = LOOK_BEHIND\nQwe = JUMP\n"); CHECK(s.openKey == "Equals"); CHECK(s.keyOf("JUMP") == "Space"); CHECK(s.notes.size() == 3);
}
int main(int c, char** v) {
    if (c < 2) return 2;
    const fs::path dir = v[1]; everyKey(); theFile(dir); theWindow(dir);
    printf("%d checks passed, %d failed\n", good, bad); return bad ? 1 : 0;
}
