// ViceKeys.exe: the standalone Darner keybind window. GPL-3.0.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "editor.hpp"
#include "keys.hpp"

namespace fs = std::filesystem;
using std::wstring;
using std::string;
using std::vector;

namespace {
const COLORREF BG = RGB(21, 23, 26), CARD = RGB(31, 34, 38), RAISED = RGB(44, 48, 54), HOVER = RGB(59, 65, 73), EDGE = RGB(63, 69, 77),
    INK = RGB(245, 242, 236), SOFT = RGB(182, 186, 192), DIM = RGB(138, 144, 152), ORANGE = RGB(255, 127, 69), ORANGE_LIGHT = RGB(255, 196, 90),
    BAD = RGB(255, 160, 140), GOOD = RGB(149, 210, 160), DARK = RGB(22, 19, 15), REDBACK = RGB(85, 38, 31), WELL = RGB(15, 17, 20), KEYBG = RGB(37, 40, 45);
const wchar_t* APP = L"ViceKeys";
const wchar_t* FILTER = L"ViceKeys key files (*.ini)\0*.ini\0All files (*.*)\0*.*\0";

enum ScrollKind { SCROLL_ACTIONS = 1, SCROLL_KEYS = 2, SCROLL_PRESETS = 3, SCROLL_PICKER = 4, SCROLL_PROBLEMS = 5, SCROLL_GROUPS = 6 };

wstring w(const std::string& s) { if (s.empty()) return L""; int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0); wstring o(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &o[0], n); return o; }
std::string u8(const wstring& s) { if (s.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr); std::string o(n, 0); WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), &o[0], n, nullptr, nullptr); return o; }
wstring wnum(double v, int decimals = 1) { wchar_t b[64]; swprintf(b, 64, L"%.*f", decimals, v); return b; }
void dropLastUtf8(std::string& s) { while (!s.empty()) { unsigned char c = s.back(); s.pop_back(); if ((c & 0xC0) != 0x80) break; } }
void dropLastW(wstring& s) { if (s.empty()) return; wchar_t c = s.back(); s.pop_back(); if ((c & 0xFC00) == 0xDC00 && !s.empty() && (s.back() & 0xFC00) == 0xD800) s.pop_back(); }
bool existsFolder(const fs::path& p) { std::error_code e; return fs::is_directory(p, e); }
bool existsFile(const fs::path& p) { std::error_code e; return fs::is_regular_file(p, e); }
bool sameName(const string& a, const string& b) { return core::upper(a) == core::upper(b); }
int clampInt(int v, int lo, int hi) { return std::max(lo, std::min(hi, v)); }

struct K { std::string name, cap; float x, y, w, h; };
const std::vector<K>& keyboard() {
    static const std::vector<K> keys = [] {
        std::vector<K> o;
        struct I { const char* n; const char* c = nullptr; float w = 40; };
        auto row = [&](float x, float y, std::initializer_list<I> l) { for (auto& k : l) { if (*k.n == '+') { x += k.w; continue; } o.push_back({k.n, k.c ? k.c : k.n, x, y, k.w, 40}); x += k.w + 4; } };
        row(0, 0, {{"Esc"}, {"+", "", 44}, {"F1"}, {"F2"}, {"F3"}, {"F4"}, {"+", "", 22}, {"F5"}, {"F6"}, {"F7"}, {"F8"}, {"+", "", 22}, {"F9"}, {"F10"}, {"F11"}, {"F12"}});
        o.push_back({"PrintScreen", "Print Screen", 660, 0, 54, 40}); o.push_back({"ScrollLock", "Scroll Lock", 718, 0, 54, 40}); o.push_back({"Pause", "Pause", 776, 0, 44, 40});
        row(0, 52, {{"Grave", "`"}, {"1"}, {"2"}, {"3"}, {"4"}, {"5"}, {"6"}, {"7"}, {"8"}, {"9"}, {"0"}, {"Minus", "-"}, {"Equals", "="}, {"Backspace", "Backspace", 84}});
        row(0, 96, {{"Tab", "Tab", 62}, {"Q"}, {"W"}, {"E"}, {"R"}, {"T"}, {"Y"}, {"U"}, {"I"}, {"O"}, {"P"}, {"LBracket", "["}, {"RBracket", "]"}, {"Backslash", "\\", 62}});
        row(0, 140, {{"CapsLock", "Caps Lock", 73}, {"A"}, {"S"}, {"D"}, {"F"}, {"G"}, {"H"}, {"J"}, {"K"}, {"L"}, {"Semicolon", ";"}, {"Quote", "'"}, {"Enter", "Enter", 95}});
        row(0, 184, {{"LShift", "Left Shift", 95}, {"Z"}, {"X"}, {"C"}, {"V"}, {"B"}, {"N"}, {"M"}, {"Comma", ","}, {"Period", "."}, {"Slash", "/"}, {"RShift", "Right Shift", 117}});
        row(0, 228, {{"LCtrl", "Left Ctrl", 62}, {"LWin", "Left Win"}, {"LAlt", "Left Alt", 51}, {"Space", "Space", 282}, {"RAlt", "Right Alt", 51}, {"RWin", "Right Win"}, {"Menu", "Menu", 44}, {"RCtrl", "Right Ctrl", 54}});
        row(680, 52, {{"Insert"}, {"Home"}, {"PageUp", "Page Up"}}); row(680, 96, {{"Delete"}, {"End"}, {"PageDown", "Page Down"}});
        row(724, 184, {{"Up"}}); row(680, 228, {{"Left"}, {"Down"}, {"Right"}});
        row(824, 52, {{"NumLock", "Num Lock"}, {"NumDiv", "/"}, {"NumMul", "*"}, {"NumSub", "-"}});
        row(824, 96, {{"Num7", "7"}, {"Num8", "8"}, {"Num9", "9"}}); row(824, 140, {{"Num4", "4"}, {"Num5", "5"}, {"Num6", "6"}});
        row(824, 184, {{"Num1", "1"}, {"Num2", "2"}, {"Num3", "3"}}); row(824, 228, {{"Num0", "0", 84}, {"NumDecimal", "."}});
        o.push_back({"NumAdd", "+", 956, 96, 40, 84}); o.push_back({"NumEnter", "Enter", 956, 184, 40, 84});
        return o;
    }();
    return keys;
}

struct App {
    ViceEditor ed;
    HWND hwnd = nullptr;
    int W = 1280, H = 860, mx = -1, my = -1;
    UINT dpi = 96;
    float scale = 1.f, lastScale = 1.f;
    HBRUSH bgBrush = nullptr;
    HFONT regular = nullptr, semibold = nullptr, hero = nullptr, small = nullptr, smallBold = nullptr, tiny = nullptr, micro = nullptr, nano = nullptr, heading = nullptr, mono = nullptr;
    struct Hot { RECT r{}; std::wstring id; int cursor = 0; };
    std::vector<Hot> hots;
    struct Zone { RECT outer{}, rows{}, track{}; int kind = 0, maxScroll = 0, pageStep = 0, rowStep = 0, thumbTop = 0, thumbH = 0, trackTop = 0, trackH = 0; };
    std::vector<Zone> zones;
    int hoverZoneKind = 0, dragKind = 0, dragStartY = 0, dragStartScroll = 0;
    enum Page { Actions, KeysPage, PresetsPage, MousePage } page = Actions;
    int scrollActions = 0, scrollKeys = 0, scrollPresets = 0, scrollPicker = 0, scrollProblem = 0, scrollGroups = 0;
    bool searchFocus = false, pickerFocus = false, movingKey = false;
    string movingFrom, pickerQuery;
    enum Dlg { None, Duplicate, ResetAll, ResetAction, ImportDlg, Message, PresetName, DeletePreset, AddAction } dlg = None;
    wstring dlgTitle, dlgBody, presetNameText, presetNameTarget;
    int presetNameMode = 0;
    ImportPreview importPreview;
    int mouseField = -1;
    wstring mouseEditText;

    int S(float v) const { return std::max(1, int(std::lround(v * scale))); }
    RECT R(float x, float y, float w, float h) const { return RECT{ S(x), S(y), S(x + w), S(y + h) }; }
    bool inside(const RECT& r) const { return mx >= r.left && mx < r.right && my >= r.top && my < r.bottom; }
    int& scrollOf(int kind) {
        switch (kind) {
            case SCROLL_ACTIONS: return scrollActions;
            case SCROLL_KEYS: return scrollKeys;
            case SCROLL_PRESETS: return scrollPresets;
            case SCROLL_PICKER: return scrollPicker;
            case SCROLL_PROBLEMS: return scrollProblem;
            default: return scrollGroups;
        }
    }
    void dropFonts() {
        HFONT* all[] = {&regular, &semibold, &hero, &small, &smallBold, &tiny, &micro, &nano, &heading, &mono};
        for (auto* p : all) if (*p) { DeleteObject(*p); *p = nullptr; }
    }
    void makeFonts() {
        auto mk = [&](int px, int weight, const wchar_t* face) { return CreateFontW(-S(float(px)), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face); };
        dropFonts();
        regular = mk(14, FW_NORMAL, L"Segoe UI"); semibold = mk(14, FW_SEMIBOLD, L"Segoe UI Semibold");
        hero = mk(21, FW_BOLD, L"Bahnschrift"); heading = mk(19, FW_SEMIBOLD, L"Bahnschrift");
        small = mk(12, FW_NORMAL, L"Segoe UI"); smallBold = mk(12, FW_SEMIBOLD, L"Segoe UI Semibold");
        tiny = mk(10, FW_NORMAL, L"Segoe UI"); micro = mk(9, FW_SEMIBOLD, L"Segoe UI Semibold"); nano = mk(8, FW_SEMIBOLD, L"Segoe UI Semibold");
        mono = mk(14, FW_SEMIBOLD, L"Consolas");
        lastScale = scale;
    }
};
App* app = nullptr;

void fillRect(HDC dc, const RECT& r, COLORREF c) { HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b); }
void roundBox(HDC dc, const RECT& r, COLORREF fill, COLORREF border, int radius) {
    int rad = std::max(0, radius);
    HBRUSH b = CreateSolidBrush(border); HPEN p = CreatePen(PS_SOLID, 1, border); auto ob = SelectObject(dc, b), op = SelectObject(dc, p);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, rad, rad);
    SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
    if (r.right - r.left > 2 && r.bottom - r.top > 2) {
        RECT in{r.left + 1, r.top + 1, r.right - 1, r.bottom - 1}; b = CreateSolidBrush(fill); p = CreatePen(PS_SOLID, 1, fill);
        ob = SelectObject(dc, b); op = SelectObject(dc, p); RoundRect(dc, in.left, in.top, in.right, in.bottom, std::max(0, rad - 2), std::max(0, rad - 2));
        SelectObject(dc, ob); SelectObject(dc, op); DeleteObject(b); DeleteObject(p);
    }
}
void label(HDC dc, const wstring& t, RECT r, COLORREF c, HFONT f, UINT flags) {
    if (t.empty()) return; SelectObject(dc, f); SetTextColor(dc, c); SetBkMode(dc, TRANSPARENT);
    DrawTextW(dc, t.c_str(), -1, &r, flags | DT_NOPREFIX);
}
int labelW(HDC dc, const wstring& t, HFONT f) { if (t.empty()) return 0; SelectObject(dc, f); SIZE sz{}; GetTextExtentPoint32W(dc, t.c_str(), int(t.size()), &sz); return sz.cx; }
int textHeight(HDC dc, const wstring& t, HFONT f, int width) {
    if (t.empty()) return 0; SelectObject(dc, f); RECT r{0, 0, std::max(1, width), 0}; DrawTextW(dc, t.c_str(), -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX); return std::max(1, int(r.bottom - r.top));
}
void wrapLabel(HDC dc, const wstring& t, const RECT& r, COLORREF c, HFONT f) { label(dc, t, r, c, f, DT_WORDBREAK | DT_LEFT | DT_TOP); }
void addHot(App& a, const RECT& r, const wstring& id, int cursor = 0) { a.hots.push_back({ r, id, cursor }); }
void pixelButton(HDC dc, App& a, const RECT& r, const wstring& text, const wstring& id, HFONT font = nullptr, bool primary = false, bool enabled = true, bool danger = false) {
    bool hover = enabled && a.inside(r);
    roundBox(dc, r, !enabled ? CARD : primary ? (hover ? RGB(255, 148, 96) : ORANGE) : danger ? (hover ? REDBACK : RAISED) : (hover ? HOVER : RAISED),
             !enabled ? EDGE : primary ? ORANGE : danger ? RGB(120, 65, 55) : (hover ? ORANGE_LIGHT : EDGE), a.S(8));
    label(dc, text, r, !enabled ? DIM : (primary ? DARK : danger ? BAD : INK), font ? font : a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
    if (enabled) addHot(a, r, id, 0);
}
void buttonFont(HDC dc, App& a, float x, float y, float w, float h, const wstring& text, const wstring& id, HFONT font = nullptr, bool primary = false, bool enabled = true, bool danger = false) {
    pixelButton(dc, a, a.R(x, y, w, h), text, id, font ? font : a.semibold, primary, enabled, danger);
}
void button(HDC dc, App& a, float x, float y, float w, float h, const wstring& text, const wstring& id, bool primary = false, bool enabled = true, bool danger = false) {
    buttonFont(dc, a, x, y, w, h, text, id, a.semibold, primary, enabled, danger);
}
void field(HDC dc, App& a, const RECT& r, const wstring& text, const wstring& hint, bool focused, const wstring& id) {
    roundBox(dc, r, RGB(20, 22, 25), focused ? ORANGE : EDGE, a.S(9));
    RECT inner{r.left + a.S(11), r.top, r.right - a.S(11), r.bottom};
    label(dc, text.empty() && !focused ? hint : text + (focused ? L"|" : L""), inner, text.empty() && !focused ? DIM : INK, a.regular, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    addHot(a, r, id, 1);
}

int scrollGutter(const App& a) { return std::max(20, a.S(20)); }
RECT scrollRowsRect(const App& a, const RECT& outer) { RECT r = outer; r.right -= scrollGutter(a) + a.S(3); return r; }
void drawScrollZone(HDC dc, App& a, const RECT& outer, int kind, int contentH, int rowStep) {
    int& scroll = a.scrollOf(kind);
    int viewH = std::max(1, int(outer.bottom - outer.top));
    int maxScroll = std::max(0, contentH - viewH);
    scroll = clampInt(scroll, 0, maxScroll);
    int gutter = scrollGutter(a);
    RECT track{ outer.right - gutter, outer.top, outer.right, outer.bottom };
    int pad = a.S(3), trackTop = track.top + pad, trackH = std::max(1, int(track.bottom - track.top - pad * 2));
    int thumbH = std::max(a.S(36), int((long long)trackH * viewH / std::max(1, contentH))); if (thumbH > trackH) thumbH = trackH;
    int thumbTop = trackTop + (trackH - thumbH) * scroll / std::max(1, maxScroll);
    roundBox(dc, RECT{ track.left + a.S(3), track.top + a.S(2), track.right - a.S(3), track.bottom - a.S(2) }, WELL, WELL, a.S(7));
    RECT thumb{ track.left + a.S(4), thumbTop, track.right - a.S(4), thumbTop + thumbH };
    if (maxScroll > 0) roundBox(dc, thumb, ORANGE, ORANGE, a.S(6));
    App::Zone z; z.outer = outer; z.rows = scrollRowsRect(a, outer); z.track = track; z.kind = kind; z.maxScroll = maxScroll; z.pageStep = std::max(rowStep, viewH - rowStep);
    z.rowStep = rowStep; z.thumbTop = thumbTop; z.thumbH = thumbH; z.trackTop = trackTop; z.trackH = trackH;
    a.zones.push_back(z);
    addHot(a, track, L"scroll:track:" + std::to_wstring(kind), 0);
    if (maxScroll > 0) addHot(a, thumb, L"scroll:thumb:" + std::to_wstring(kind), 0);
}
App::Zone* zoneAt(App& a, int x, int y) { for (auto& z : a.zones) if (x >= z.outer.left && x < z.outer.right && y >= z.outer.top && y < z.outer.bottom) return &z; return nullptr; }
App::Zone* zoneByKind(App& a, int kind) { for (auto& z : a.zones) if (z.kind == kind) return &z; return nullptr; }
App::Zone* keyboardZone(App& a) {
    App::Zone* z = zoneAt(a, a.mx, a.my);
    if (!z && a.hoverZoneKind) z = zoneByKind(a, a.hoverZoneKind);
    if (!z && !a.zones.empty()) z = &a.zones.front();
    return z;
}
bool scrollKey(App& a, int vk) {
    if (vk != VK_UP && vk != VK_DOWN && vk != VK_PRIOR && vk != VK_NEXT && vk != VK_HOME && vk != VK_END) return false;
    App::Zone* z = keyboardZone(a); if (!z) return false;
    int& s = a.scrollOf(z->kind);
    if (vk == VK_UP) s -= z->rowStep; else if (vk == VK_DOWN) s += z->rowStep;
    else if (vk == VK_PRIOR) s -= z->pageStep; else if (vk == VK_NEXT) s += z->pageStep;
    else if (vk == VK_HOME) s = 0; else s = z->maxScroll;
    s = clampInt(s, 0, z->maxScroll); a.hoverZoneKind = z->kind;
    return true;
}

void dialogCard(HDC dc, App& a, int W, int H);
void draw(HDC dc, App& a, int W, int H);
void paint(HWND hwnd) {
    PAINTSTRUCT ps; HDC dc0 = BeginPaint(hwnd, &ps); RECT rc{}; GetClientRect(hwnd, &rc);
    App& a = *app; a.W = rc.right; a.H = rc.bottom;
    typedef UINT(WINAPI* DpiFn)(HWND); static DpiFn dpiFn = reinterpret_cast<DpiFn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow")));
    UINT dpi = dpiFn ? dpiFn(hwnd) : 96;
    if (dpi != a.dpi || !a.regular) { a.dpi = dpi; a.scale = float(dpi) / 96.f; a.makeFonts(); }
    HDC mem = CreateCompatibleDC(dc0); HBITMAP bmp = CreateCompatibleBitmap(dc0, std::max(1, a.W), std::max(1, a.H)); auto old = SelectObject(mem, bmp);
    a.hots.clear(); draw(mem, a, a.W, a.H);
    BitBlt(dc0, 0, 0, a.W, a.H, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem); EndPaint(hwnd, &ps);
}

constexpr float PAGE_SWITCH_W = 256;   // "Actions | Keyboard layout"
void drawPageStrip(HDC dc, App& a, float x, float y, float w, float h) {
    roundBox(dc, a.R(x, y, w, h), CARD, EDGE, a.S(11));
    float sw = PAGE_SWITCH_W, sx = x + 6, sy = y + 5, sh = h - 10;
    RECT seg = a.R(sx, sy, sw, sh); roundBox(dc, seg, WELL, EDGE, a.S(9));
    auto segBtn = [&](const wchar_t* text, const wchar_t* id, bool on, float bx, float bw) {
        RECT r = a.R(bx, sy + 3, bw, sh - 6); bool hov = a.inside(r);
        roundBox(dc, r, on ? ORANGE : (hov ? RAISED : WELL), on ? ORANGE : (hov ? EDGE : WELL), a.S(7));
        label(dc, text, r, on ? DARK : SOFT, on ? a.semibold : a.regular, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        addHot(a, r, id);
    };
    segBtn(L"Actions", L"nav:actions", a.page == App::Actions, sx + 3, 96);
    segBtn(L"Keyboard layout", L"nav:keys", a.page == App::KeysPage, sx + 101, 152);
    float px = sx + sw + 8;
    auto tab = [&](const wchar_t* text, const wchar_t* id, bool on, float bw) {
        RECT r = a.R(px, sy, bw, sh); bool hov = a.inside(r);
        roundBox(dc, r, on ? HOVER : (hov ? RAISED : CARD), on ? ORANGE : (hov ? ORANGE_LIGHT : EDGE), a.S(9));
        label(dc, text, r, on ? ORANGE_LIGHT : INK, on ? a.semibold : a.regular, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        addHot(a, r, id); px += bw + 8;
    };
    tab(L"Presets", L"page:presets", a.page == App::PresetsPage, 92);
    tab(L"Mouse settings", L"page:mouse", a.page == App::MousePage, 138);
}

int actionKeysHeight(HDC dc, App& a, const wstring& title, const wstring& sub, int width, int minH) {
    int h1 = textHeight(dc, title, a.semibold, std::max(1, width));
    int h2 = textHeight(dc, sub, a.small, std::max(1, width));
    return std::max(minH, a.S(10) + h1 + a.S(3) + h2 + a.S(10));
}

void drawActionsPage(HDC dc, App& a, float margin, float bodyY, float bodyH, float bodyW) {
    float sideW = std::max(176.f, std::min(216.f, bodyW * 0.18f)), gap = 12.f;
    float rest = bodyW - sideW - gap * 2; float listW = std::max(330.f, std::min(440.f, rest * 0.43f));
    float listX = margin + sideW + gap, detailX = listX + listW + gap, detailW = bodyW - sideW - gap * 2 - listW;
    RECT side = a.R(margin, bodyY, sideW, bodyH); roundBox(dc, side, CARD, EDGE, a.S(11));
    label(dc, L"GROUPS", a.R(margin + 14, bodyY + 9, sideW - 28, 18), DIM, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    float btnH = 30, btnGap = 6, gridPad = 10;
    float gridY = bodyY + bodyH - (btnH * 2 + btnGap) - gridPad;
    float groupTop = bodyY + 34, groupBottom = gridY - 8;
    RECT gOuter = a.R(margin + 7, groupTop, sideW - 14, std::max(30.f, groupBottom - groupTop));
    RECT gRows = scrollRowsRect(a, gOuter);
    int gRowH = a.S(32), gStep = a.S(36);
    int gTotal = int(ViceEditor::groupIds().size()) * gStep - a.S(4);
    int& gScroll = a.scrollGroups; gScroll = clampInt(gScroll, 0, std::max(0, gTotal - int(gRows.bottom - gRows.top)));
    HRGN gClip = CreateRectRgn(gRows.left, gRows.top, gRows.right, gRows.bottom); SelectClipRgn(dc, gClip);
    int gy = gRows.top - gScroll;
    for (auto gid : ViceEditor::groupIds()) {
        const GroupView* g = nullptr; for (auto& v : a.ed.views) if (v.id == gid) g = &v; if (!g) { gy += gStep; continue; }
        if (gy + gRowH > gRows.top && gy < gRows.bottom) {
            RECT r{ gRows.left, gy, gRows.right, gy + gRowH }; bool hov = a.inside(r), on = a.ed.group == gid;
            if (on) roundBox(dc, r, HOVER, ORANGE, a.S(7)); else if (hov) roundBox(dc, r, RAISED, EDGE, a.S(7));
            if (on) { RECT dot{ r.left + a.S(8), r.top + gRowH / 2 - a.S(3), r.left + a.S(14), r.top + gRowH / 2 + a.S(3) }; roundBox(dc, dot, ORANGE, ORANGE, a.S(3)); }
            RECT tr{ r.left + a.S(22), r.top, r.right - a.S(6), r.bottom };
            label(dc, w(g->title), tr, on ? INK : SOFT, on ? a.semibold : a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            addHot(a, r, L"group:" + w(gid));
        }
        gy += gStep;
    }
    SelectClipRgn(dc, nullptr); DeleteObject(gClip);
    drawScrollZone(dc, a, gOuter, SCROLL_GROUPS, gTotal, gStep);
    float bw = (sideW - 20 - btnGap) / 2, bx1 = margin + 10, bx2 = bx1 + bw + btnGap, by1 = gridY, by2 = by1 + btnH + btnGap;
    buttonFont(dc, a, bx1, by1, bw, btnH, L"Save as", L"saveas", a.smallBold, false, a.ed.loaded);
    buttonFont(dc, a, bx2, by1, bw, btnH, L"Import", L"import", a.smallBold, false, a.ed.loaded);
    buttonFont(dc, a, bx1, by2, bw, btnH, L"Export", L"export", a.smallBold, false, a.ed.loaded);
    buttonFont(dc, a, bx2, by2, bw, btnH, L"Reset all", L"resetall", a.smallBold, false, a.ed.loaded, true);

    RECT listCard = a.R(listX, bodyY, listW, bodyH); roundBox(dc, listCard, CARD, EDGE, a.S(11));
    const GroupView* cg = a.ed.currentGroup(); bool searching = !a.ed.query.empty();
    wstring heading = searching ? wstring(L"Search") : (cg ? w(cg->title) : L"Actions");
    label(dc, heading, a.R(listX + 14, bodyY + 10, listW - 104, 28), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    wstring countText = searching ? std::to_wstring(a.ed.searchResults.size()) + L" results" : (cg ? std::to_wstring(cg->actions.size()) + L" actions" : L"");
    label(dc, countText, a.R(listX + listW - 128, bodyY + 14, 112, 20), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    RECT outer = a.R(listX + 7, bodyY + 44, listW - 14, bodyH - 52);
    RECT rowsR = scrollRowsRect(a, outer);
    int textW = std::max(1, int(rowsR.right - rowsR.left) - a.S(24));

    struct Entry { bool header = false, advanced = false, lent = false; wstring text; const ActionView* av = nullptr; const SearchHit* hit = nullptr; int h = 0; };
    vector<Entry> entries; bool addedCommon = false, addedAdvanced = false, addedLent = false;
    auto addHeader = [&](bool adv) { Entry e; e.header = true; e.advanced = adv; e.text = adv ? L"ADVANCED" : L"COMMON"; e.h = a.S(28); entries.push_back(e); };
    auto addLent = [&] { Entry e; e.header = e.advanced = e.lent = true; e.text = L"FROM OTHER GROUPS"; e.h = a.S(28); entries.push_back(e); };
    auto addAction = [&](const ActionView* av, const SearchHit* hit, bool adv, const wstring& title, const wstring& sub) {
        Entry e; e.advanced = adv; e.av = av; e.hit = hit; e.h = actionKeysHeight(dc, a, title, sub, textW, a.S(64)); entries.push_back(e);
    };
    if (searching) {
        for (auto& hit : a.ed.searchResults) {
            bool adv = ViceEditor::commonRank(hit.action) < 0;
            if (!adv && !addedCommon) { addHeader(false); addedCommon = true; }
            if (adv && !addedAdvanced) { addHeader(true); addedAdvanced = true; }
            wstring groupTitle; for (auto& g : a.ed.views) if (g.id == hit.group) groupTitle = w(g.title);
            addAction(nullptr, &hit, adv, w(hit.label), groupTitle + L"  ·  " + (hit.keys.empty() ? wstring(L"No key") : w(hit.keys)));
        }
    } else if (cg) {
        for (auto& av : cg->actions) {
            if (!av.from.empty() && av.keys.empty()) { if (!addedLent) { addLent(); addedLent = true; } addAction(&av, nullptr, true, w(av.label), L"No key set  ·  from " + w(av.from)); continue; }
            bool adv = ViceEditor::commonRank(av.name) < 0;
            if (!adv && !addedCommon) { addHeader(false); addedCommon = true; }
            if (adv && !addedAdvanced) { addHeader(true); addedAdvanced = true; }
            wstring keysText; for (auto& k : av.keys) keysText += (keysText.empty() ? L"" : L"   ·   ") + w(keys::label(k));
            addAction(&av, nullptr, adv, w(av.label), av.keys.empty() ? wstring(L"No key set") : keysText);
        }
    }
    int totalH = 0; for (auto& e : entries) totalH += e.h;
    int viewH = std::max(1, int(rowsR.bottom - rowsR.top)); int& scroll = a.scrollActions; scroll = clampInt(scroll, 0, std::max(0, totalH - viewH));
    int y = int(rowsR.top) - scroll;
    HRGN clip = CreateRectRgn(rowsR.left, rowsR.top, rowsR.right, rowsR.bottom); SelectClipRgn(dc, clip);
    for (auto& e : entries) {
        if (y + e.h <= rowsR.top) { y += e.h; continue; } if (y >= rowsR.bottom) break;
        if (e.header) {
            label(dc, e.text, RECT{ rowsR.left + a.S(8), y + a.S(4), rowsR.right - a.S(8), y + e.h - a.S(2) }, e.advanced ? ORANGE_LIGHT : ORANGE, a.micro, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        } else {
            RECT r{ rowsR.left, y + a.S(2), rowsR.right, y + e.h - a.S(2) }; bool hov = a.inside(r);
            if (e.hit) {
                auto& hit = *e.hit; bool on = a.ed.selected == hit.action && a.ed.group == hit.group;
                roundBox(dc, r, on ? HOVER : (hov ? RAISED : CARD), on ? ORANGE : (hov ? EDGE : CARD), a.S(8));
                RECT tr{ r.left + a.S(12), r.top + a.S(8), r.right - a.S(10), r.bottom - a.S(6) };
                int labelH = textHeight(dc, w(hit.label), a.semibold, int(tr.right - tr.left) - a.S(6));
                label(dc, w(hit.label), RECT{ tr.left, tr.top, tr.right, tr.top + labelH }, INK, a.semibold, DT_WORDBREAK | DT_LEFT | DT_TOP);
                wstring groupTitle; for (auto& g : a.ed.views) if (g.id == hit.group) groupTitle = w(g.title);
                wstring sub = groupTitle + L"  ·  " + (hit.keys.empty() ? wstring(L"No key") : w(hit.keys));
                label(dc, sub, RECT{ tr.left, tr.top + labelH + a.S(3), tr.right, r.bottom - a.S(6) }, hit.keys.empty() ? DIM : SOFT, a.small, DT_WORDBREAK | DT_LEFT | DT_TOP);
                addHot(a, r, L"searchhit:" + w(hit.group) + L":" + w(hit.action));
            } else if (e.av) {
                auto& av = *e.av; bool on = a.ed.selected == av.name;
                roundBox(dc, r, on ? HOVER : (hov ? RAISED : CARD), on ? ORANGE : (hov ? EDGE : CARD), a.S(8));
                if (on) fillRect(dc, RECT{ r.left, r.top + a.S(7), r.left + a.S(3), r.bottom - a.S(7) }, ORANGE);
                RECT tr{ r.left + a.S(12), r.top + a.S(8), r.right - a.S(10), r.bottom - a.S(6) };
                int labelH = textHeight(dc, w(av.label), on ? a.semibold : a.regular, int(tr.right - tr.left) - a.S(6));
                label(dc, w(av.label), RECT{ tr.left, tr.top, tr.right, tr.top + labelH }, INK, on ? a.semibold : a.regular, DT_WORDBREAK | DT_LEFT | DT_TOP);
                wstring keysText; for (auto& k : av.keys) keysText += (keysText.empty() ? L"" : L"   ·   ") + w(keys::label(k));
                label(dc, !av.keys.empty() ? keysText : av.from.empty() ? wstring(L"No key set") : L"No key set  ·  from " + w(av.from), RECT{ tr.left, tr.top + labelH + a.S(3), tr.right, r.bottom - a.S(6) }, av.keys.empty() ? DIM : SOFT, a.small, DT_WORDBREAK | DT_LEFT | DT_TOP);
                addHot(a, r, L"act:" + w(av.name));
            }
        }
        y += e.h;
    }
    SelectClipRgn(dc, nullptr); DeleteObject(clip);
    if (entries.empty()) label(dc, searching ? L"No actions or keys match that search." : L"No actions in this group.", RECT{ rowsR.left + a.S(12), rowsR.top + a.S(16), rowsR.right - a.S(12), rowsR.top + a.S(42) }, DIM, a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    drawScrollZone(dc, a, outer, SCROLL_ACTIONS, totalH, a.S(64));

    RECT detail = a.R(detailX, bodyY, detailW, bodyH); roundBox(dc, detail, CARD, EDGE, a.S(11));
    const ActionView* av = a.ed.selectedAction();
    if (!av) label(dc, L"Pick an action to change its keys.", a.R(detailX + 20, bodyY + 22, detailW - 40, 30), SOFT, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    else {
        float dx = detailX + 20, dw = detailW - 40, dy = bodyY + 18;
        label(dc, w(av->label), a.R(dx, dy, dw, 34), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        wstring groupTitle; for (auto& g : a.ed.views) if (g.id == av->group) groupTitle = w(g.title);
        RECT badge = a.R(dx, dy + 38, std::min(dw, float(labelW(dc, groupTitle, a.smallBold)) / a.scale + 24), 24); roundBox(dc, badge, RAISED, EDGE, a.S(12)); label(dc, groupTitle, badge, ORANGE_LIGHT, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        RECT desc = a.R(dx, dy + 70, dw, 48); wrapLabel(dc, w(av->description), desc, SOFT, a.small);
        float ky = dy + 124; label(dc, L"KEYS FOR THIS ACTION", a.R(dx, ky, dw, 20), DIM, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        const bool narrow = dw < 330; float buttonY = bodyY + bodyH - (narrow ? 114 : 94);
        const float addW = std::min(132.f, (dw - 10) / 2), resetW = std::min(142.f, (dw - 10) / 2);
        float cy = ky + 28, cx = dx; float rowLimit = dx + dw;
        for (auto& k : av->keys) {
            wstring kl = w(keys::label(k)); int tw = labelW(dc, kl, a.semibold); float cw = float(tw) / a.scale + 46;
            if (cx + cw > rowLimit && cx > dx) { cx = dx; cy += 40; }
            if (cy + 34 > buttonY - 8) break;
            RECT chip = a.R(cx, cy, cw, 34); bool hov = a.inside(chip); roundBox(dc, chip, hov ? HOVER : RAISED, hov ? ORANGE_LIGHT : EDGE, a.S(8));
            RECT kr{ chip.left + a.S(9), chip.top, chip.right - a.S(28), chip.bottom }; label(dc, kl, kr, INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            RECT xr{ chip.right - a.S(26), chip.top + a.S(2), chip.right - a.S(2), chip.bottom - a.S(2) }; label(dc, L"×", xr, SOFT, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
            addHot(a, xr, L"rm:" + w(av->name) + L"|" + w(k));
            cx += cw + 8;
        }
        if (av->keys.empty()) label(dc, L"No key set. Click Add key and press the key you want.", a.R(dx, cy, dw, 32), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        button(dc, a, dx, buttonY, addW, 38, a.ed.capturing ? L"Press a key…" : L"Add key", L"addkey", true, true);
        button(dc, a, dx + addW + 10, buttonY, resetW, 38, L"Reset action", L"resetaction", false, true);
        wrapLabel(dc, L"Add as many keys as you like. If a key is already used, choose Keep both or move this action.", a.R(dx, buttonY + 43, dw, narrow ? 64 : 44), DIM, a.small);
    }
}

void drawKeycapLabel(HDC dc, App& a, const RECT& r, const wstring& text, bool selected, bool active) {
    RECT inner{ r.left + a.S(2), r.top + a.S(1), r.right - a.S(2), r.bottom - a.S(1) };
    int iw = std::max(1, int(inner.right - inner.left)), ih = std::max(1, int(inner.bottom - inner.top));
    COLORREF col = selected ? DARK : (active ? SOFT : DIM);
    HFONT fonts[] = {a.tiny, a.micro, a.nano};
    auto fits = [&](const wstring& t) {   // one line if it fits, else one word per line, never cut off
        for (HFONT f : fonts) if (labelW(dc, t, f) <= iw) { label(dc, t, inner, col, f, DT_SINGLELINE | DT_VCENTER | DT_CENTER); return true; }
        const size_t gap = t.find(L' '); if (gap == wstring::npos) return false;
        for (HFONT f : fonts) {
            const int h = textHeight(dc, t, f, iw); if (labelW(dc, t.substr(0, gap), f) > iw || labelW(dc, t.substr(gap + 1), f) > iw || h > ih) continue;
            RECT tr = inner; tr.top += std::max(0, (ih - h) / 2); label(dc, t, tr, col, f, DT_WORDBREAK | DT_CENTER | DT_TOP); return true;
        }
        return false;
    };
    if (fits(text)) return;
    // The names printed on real keyboards, for a key too small for its full name.
    static const std::map<wstring, wstring> cap = {{L"Print Screen", L"PrtSc"}, {L"Scroll Lock", L"ScrLk"}, {L"Pause", L"Pse"}, {L"Backspace", L"Bksp"}, {L"Insert", L"Ins"}, {L"Home", L"Hm"}, {L"Page Up", L"Pg\u2191"}, {L"Page Down", L"Pg\u2193"}, {L"Delete", L"Del"},
        {L"Num Lock", L"NL"}, {L"Caps Lock", L"Caps"}, {L"Left Shift", L"Shift"}, {L"Right Shift", L"Shift"}, {L"Left Ctrl", L"Ctrl"}, {L"Right Ctrl", L"Ctrl"}, {L"Left Win", L"Win"}, {L"Right Win", L"Win"}, {L"Left Alt", L"Alt"}, {L"Right Alt", L"Alt"},
        {L"Up", L"\u2191"}, {L"Down", L"\u2193"}, {L"Left", L"\u2190"}, {L"Right", L"\u2192"}, {L"Enter", L"\u21B5"}, {L"Menu", L"\u2261"}};
    inner = r; iw = std::max(1, int(r.right - r.left)); auto c = cap.find(text); if (c != cap.end() && fits(c->second)) return;
    label(dc, text, inner, col, a.nano, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
}

void legendRow(HDC dc, App& a, const RECT& r, const wstring& text, const string& key, bool on) {
    bool hov = a.inside(r);
    roundBox(dc, r, on ? ORANGE : (hov ? HOVER : RAISED), on ? ORANGE : (hov ? ORANGE_LIGHT : EDGE), a.S(8));
    label(dc, text, RECT{ r.left + a.S(9), r.top, r.right - a.S(42), r.bottom }, on ? DARK : INK, on ? a.smallBold : a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    int n = int(a.ed.keyActions(a.ed.group, key, a.ed.doc).size());
    label(dc, std::to_wstring(n), RECT{ r.right - a.S(40), r.top, r.right - a.S(7), r.bottom }, on ? DARK : DIM, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    addHot(a, r, L"vk:" + w(key));
}

void drawKeysPage(HDC dc, App& a, float margin, float bodyY, float bodyH, float bodyW) {
    const GroupView* cg = a.ed.currentGroup();
    float gx = margin + 8, gwAvailable = bodyW - 16; vector<std::pair<const GroupView*, float>> gws; float total = 0;
    for (auto& gid : ViceEditor::groupIds()) {
        const GroupView* g = nullptr; for (auto& v : a.ed.views) if (v.id == gid) g = &v; if (!g) continue;
        float tw = float(labelW(dc, w(g->title), a.smallBold)) / a.scale + 20; gws.push_back({g, tw}); total += tw + 5;
    }
    // as many rows as the names need: no name is cut off
    int rows = 1; { float x = 0; for (auto& p : gws) { if (x > 0 && x + p.second > gwAvailable) rows++, x = 0; x += p.second + 5; } }
    const float stripH = 6 + 30 * float(rows); (void)total; float gy = bodyY + 5;
    roundBox(dc, a.R(margin, bodyY, bodyW, stripH), CARD, EDGE, a.S(10));
    for (auto& p : gws) {
        if (gx > margin + 8 && gx + p.second > margin + 8 + gwAvailable) gx = margin + 8, gy += 30;
        RECT r = a.R(gx, gy, p.second, 26); bool on = a.ed.group == p.first->id, hov = a.inside(r);
        roundBox(dc, r, on ? ORANGE : (hov ? HOVER : RAISED), on ? ORANGE : (hov ? ORANGE_LIGHT : EDGE), a.S(7));
        label(dc, w(p.first->title), r, on ? DARK : (hov ? INK : SOFT), on ? a.smallBold : a.small, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
        addHot(a, r, L"group:" + w(p.first->id)); gx += p.second + 5;
    }

    float gap = 12, contentY = bodyY + stripH + 6, contentH = bodyH - stripH - 6;
    float leftW = (bodyW - gap) * 0.62f, rightX = margin + leftW + gap, rightW = bodyW - leftW - gap;
    RECT left = a.R(margin, contentY, leftW, contentH); roundBox(dc, left, CARD, EDGE, a.S(11));
    label(dc, L"KEYBOARD + MOUSE", a.R(margin + 14, contentY + 9, 240, 20), INK, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    wstring keyName = w(keys::label(a.ed.selectedKey));
    float pillW = std::min(leftW - 180, float(labelW(dc, keyName, a.semibold)) / a.scale + 28);
    RECT pill = a.R(margin + leftW - pillW - 12, contentY + 6, pillW, 26); roundBox(dc, pill, ORANGE, ORANGE, a.S(13));
    label(dc, keyName, pill, DARK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
    label(dc, a.movingKey ? L"Now press or click the key to move to. Esc cancels." : L"Click a key or mouse button, or press the key you want.", a.R(margin + 14, contentY + 33, leftW - 28, 20), a.movingKey ? ORANGE_LIGHT : DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);

    float kbX = margin + 10, kbY = contentY + 58, kbW = leftW - 20;
    float scaleK = (kbW - 8) / 1016.f; if (scaleK < 0.4f) scaleK = 0.4f;
    float kbH = 268 * scaleK + 8;
    RECT kbArea = a.R(kbX, kbY, kbW, kbH); roundBox(dc, kbArea, WELL, EDGE, a.S(9));
    std::set<string> bound; if (cg) for (auto& av : cg->actions) for (auto& k : av.keys) bound.insert(k);
    float kox = kbX + 4 + (kbW - 8 - 1016 * scaleK) / 2, koy = kbY + 4;
    for (auto& k : keyboard()) {
        RECT r = a.R(kox + k.x * scaleK, koy + k.y * scaleK, k.w * scaleK, k.h * scaleK);
        bool on = a.ed.selectedKey == k.name || (a.movingKey && a.movingFrom == k.name), hov = a.inside(r), active = bound.count(k.name) != 0;
        COLORREF fill = on ? ORANGE : (hov ? HOVER : (active ? KEYBG : RGB(25, 28, 32)));
        COLORREF edge = on ? ORANGE : (hov ? ORANGE_LIGHT : (active ? RGB(112, 91, 74) : RGB(48, 53, 60)));
        roundBox(dc, r, fill, edge, std::max(a.S(2), a.S(4 * scaleK)));
        drawKeycapLabel(dc, a, r, w(k.cap), on, active);
        addHot(a, r, L"vk:" + w(k.name));
    }
    float mouseTop = kbY + kbH + 9, mouseBottom = contentY + contentH - 10, mouseAvail = mouseBottom - mouseTop;
    if (mouseAvail > 70) {
        RECT innerA = a.R(kbX, mouseTop, kbW, mouseAvail); roundBox(dc, innerA, WELL, EDGE, a.S(9));
        float mw = std::max(92.f, std::min(140.f, kbW * 0.21f)), mh = std::min(mouseAvail - 18, 190.f); if (mh < 68) mh = std::max(54.f, mouseAvail - 12);
        float mx0 = kbX + 32, my0 = mouseTop + (mouseAvail - mh) / 2;
        RECT body = a.R(mx0, my0, mw, mh); roundBox(dc, body, RGB(49, 53, 60), EDGE, a.S(mw * 0.42f));
        auto region = [&](const RECT& r, const string& key, const wstring& txt, HFONT font) {
            bool on = a.ed.selectedKey == key || (a.movingKey && a.movingFrom == key), hov = a.inside(r);
            roundBox(dc, r, on ? ORANGE : (hov ? HOVER : RAISED), on ? ORANGE : (hov ? ORANGE_LIGHT : EDGE), a.S(std::min((r.right - r.left) / 3, (r.bottom - r.top) / 3)));
            label(dc, txt, r, on ? DARK : SOFT, font, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
            addHot(a, r, L"vk:" + w(key));
        };
        float bTop = my0 + 5, bBot = my0 + mh * 0.39f, cf = mx0 + mw * 0.5f;
        region(a.R(mx0 + 5, bTop, mw * 0.5f - 7, bBot - bTop), "Mouse1", L"L", a.smallBold);
        region(a.R(cf + 2, bTop, mw * 0.5f - 7, bBot - bTop), "Mouse2", L"R", a.smallBold);
        float wheelH = std::max(32.f, mh * 0.23f), wheelW = 15.f, wx = cf - wheelW / 2, wy = my0 + 14;
        region(a.R(wx, wy, wheelW, wheelH / 2 - 1), "WheelUp", L"▲", a.tiny);
        region(a.R(wx, wy + wheelH / 2 + 1, wheelW, wheelH / 2 - 1), "WheelDown", L"▼", a.tiny);
        region(a.R(cf - 18, wy + wheelH + 5, 36, 20), "Mouse3", L"M3", a.tiny);
        float sideY = my0 + mh * 0.47f;
        region(a.R(mx0 - 11, sideY, 23, 24), "Mouse4", L"4", a.tiny);
        region(a.R(mx0 - 11, sideY + 28, 23, 24), "Mouse5", L"5", a.tiny);
        struct MK { const char* key; const wchar_t* label; };
        MK mk[] = {{"Mouse1", L"Left click"}, {"Mouse2", L"Right click"}, {"Mouse3", L"Middle click"}, {"Mouse4", L"Mouse 4"}, {"Mouse5", L"Mouse 5"}, {"WheelUp", L"Wheel up"}, {"WheelDown", L"Wheel down"}};
        float lx = mx0 + mw + 26, lw = kbX + kbW - 10 - lx;
        if (lw > 120) {
            float rowGap = 5, rh = std::min(27.f, (mouseAvail - 18 - 6 * rowGap) / 7.f), ly = mouseTop + (mouseAvail - (rh * 7 + rowGap * 6)) / 2;
            for (auto& m : mk) { legendRow(dc, a, a.R(lx, ly, lw, rh), m.label, m.key, a.ed.selectedKey == m.key); ly += rh + rowGap; }
        }
    }

    RECT right = a.R(rightX, contentY, rightW, contentH); roundBox(dc, right, CARD, EDGE, a.S(11));
    label(dc, keyName, a.R(rightX + 16, contentY + 8, rightW - 150, 30), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    vector<const ActionView*> acts = a.ed.currentKeyActions();
    wstring count = std::to_wstring(acts.size()) + (acts.size() == 1 ? L" action" : L" actions") + L" in " + (cg ? w(cg->title) : wstring(L"this group"));
    label(dc, count, a.R(rightX + 16, contentY + 34, rightW - 32, 18), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);

    struct Btn { const wchar_t* text; const wchar_t* id; bool primary, enabled, danger; float w; };
    bool any = !acts.empty();
    Btn btns[] = {
        {L"Add action", L"key:addaction", true, !a.movingKey && cg != nullptr, false, 0},
        {a.movingKey ? L"Click new key…" : L"Move to another key", L"key:move", false, any, false, 0},
        {L"Unbind key", L"key:unbind", false, any && !a.movingKey, true, 0},
        {L"Reset to default", L"key:reset", false, any && !a.movingKey && a.ed.keyDiffersFromDefault(a.ed.group, a.ed.selectedKey), false, 0}
    };
    float fgap = 7, fpad = 14, sum = 0;
    for (auto& b : btns) { b.w = float(labelW(dc, b.text, a.smallBold)) / a.scale + fpad * 2; sum += b.w + fgap; }
    sum -= fgap;
    float innerW = rightW - 28; bool singleRow = sum <= innerW;
    float bh = 34, footerH = singleRow ? bh + 10 : bh * 2 + fgap + 10;
    float footerY = contentY + contentH - footerH;
    RECT outer = a.R(rightX + 7, contentY + 54, rightW - 14, std::max(30.f, footerY - contentY - 60));
    RECT rowsR = scrollRowsRect(a, outer);
    int rowH = a.S(64), gapRow = 0, textW = std::max(1, int(rowsR.right - rowsR.left) - a.S(102));
    vector<int> heights; heights.reserve(acts.size()); int totalH = 0;
    for (auto* av : acts) { int h = actionKeysHeight(dc, a, w(av->label), ViceEditor::commonRank(av->name) >= 0 ? L"Common action" : L"Advanced action", textW, rowH); heights.push_back(h); totalH += h + gapRow; }
    if (totalH > 0) totalH -= gapRow;
    int viewH = std::max(1, int(rowsR.bottom - rowsR.top)); int& scroll = a.scrollKeys; scroll = clampInt(scroll, 0, std::max(0, totalH - viewH));
    int y = int(rowsR.top) - scroll;
    HRGN clip2 = CreateRectRgn(rowsR.left, rowsR.top, rowsR.right, rowsR.bottom); SelectClipRgn(dc, clip2);
    for (size_t i = 0; i < acts.size(); i++) {
        int h = heights[i];
        if (y + h > rowsR.top && y < rowsR.bottom) {
            RECT r{ rowsR.left, y, rowsR.right, y + h }; bool hov = a.inside(r);
            roundBox(dc, r, hov ? RAISED : RGB(35, 38, 43), hov ? EDGE : RGB(50, 54, 58), a.S(8));
            int removeW = a.S(84), removeH = std::max(a.S(32), a.S(34));
            RECT labelR{ r.left + a.S(11), r.top + a.S(7), r.right - removeW - a.S(12), r.bottom - a.S(6) };
            addHot(a, labelR, L"keyact:" + w(acts[i]->name));
            int lh = textHeight(dc, w(acts[i]->label), a.semibold, std::max(1, int(labelR.right - labelR.left) - a.S(4)));
            label(dc, w(acts[i]->label), RECT{ labelR.left, labelR.top, labelR.right, labelR.top + lh }, INK, a.semibold, DT_WORDBREAK | DT_LEFT | DT_TOP);
            label(dc, ViceEditor::commonRank(acts[i]->name) >= 0 ? L"Common action" : L"Advanced action", RECT{ labelR.left, labelR.top + lh + a.S(3), labelR.right, r.bottom - a.S(5) }, ViceEditor::commonRank(acts[i]->name) >= 0 ? ORANGE_LIGHT : DIM, a.small, DT_WORDBREAK | DT_LEFT | DT_TOP);
            RECT rem{ r.right - removeW - a.S(7), r.top + (h - removeH) / 2, r.right - a.S(7), r.top + (h - removeH) / 2 + removeH };
            pixelButton(dc, a, rem, L"Remove", L"keyrm:" + w(acts[i]->name), a.smallBold, false, !a.movingKey, true);
        }
        y += h + gapRow;
    }
    SelectClipRgn(dc, nullptr); DeleteObject(clip2);
    if (acts.empty()) {
        label(dc, L"No actions on this key.", a.R(rightX + 20, contentY + 76, rightW - 40, 26), INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        wrapLabel(dc, L"Click Add action to bind one. You can put as many actions on a key as you like.", a.R(rightX + 20, contentY + 104, rightW - 40, 44), DIM, a.small);
    }
    drawScrollZone(dc, a, outer, SCROLL_KEYS, totalH, rowH + gapRow);
    float bx = rightX + 14, bY1 = footerY + 6, bY2 = bY1 + bh + fgap;
    if (singleRow) {
        for (auto& b : btns) { buttonFont(dc, a, bx, bY1, b.w, bh, b.text, b.id, a.smallBold, b.primary, b.enabled, b.danger); bx += b.w + fgap; }
    } else {
        float colW = (innerW - fgap) / 2;
        buttonFont(dc, a, rightX + 14, bY1, colW, bh, btns[0].text, btns[0].id, a.smallBold, btns[0].primary, btns[0].enabled, btns[0].danger);
        buttonFont(dc, a, rightX + 14 + colW + fgap, bY1, colW, bh, btns[1].text, btns[1].id, a.smallBold, btns[1].primary, btns[1].enabled, btns[1].danger);
        buttonFont(dc, a, rightX + 14, bY2, colW, bh, btns[2].text, btns[2].id, a.smallBold, btns[2].primary, btns[2].enabled, btns[2].danger);
        buttonFont(dc, a, rightX + 14 + colW + fgap, bY2, colW, bh, btns[3].text, btns[3].id, a.smallBold, btns[3].primary, btns[3].enabled, btns[3].danger);
    }
}

bool presetExists(const App& a, const string& name) { for (auto& f : a.ed.store.presets()) if (sameName(f.name, name)) return true; return false; }
void drawPresetsPage(HDC dc, App& a, float margin, float bodyY, float bodyH, float bodyW) {
    RECT card = a.R(margin, bodyY, bodyW, bodyH); roundBox(dc, card, CARD, EDGE, a.S(11));
    label(dc, L"Presets", a.R(margin + 18, bodyY + 12, 300, 30), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    float btnAreaW = 218 + 10 + 92, descW = std::max(260.f, bodyW - 40 - btnAreaW - 24);
    wrapLabel(dc, L"Switch between complete key layouts. Using one saves your current keys and makes a backup first.", a.R(margin + 18, bodyY + 42, descW, 38), SOFT, a.small);
    button(dc, a, margin + bodyW - 18 - 92 - 10 - 218, bodyY + 14, 218, 36, L"Save current keys as preset", L"preset:savecurrent", true, a.ed.loaded);
    button(dc, a, margin + bodyW - 18 - 92, bodyY + 14, 92, 36, L"Import", L"preset:import", false, a.ed.loaded);
    fillRect(dc, RECT{ card.left + a.S(14), card.top + a.S(86), card.right - a.S(14), card.top + a.S(87) }, EDGE);
    label(dc, L"YOUR PRESETS", a.R(margin + 18, bodyY + 94, 200, 18), DIM, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    label(dc, std::to_wstring(a.ed.presetViews.size()) + (a.ed.presetViews.size() == 1 ? L" preset" : L" presets"), a.R(margin + bodyW - 138, bodyY + 94, 120, 18), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    RECT outer = a.R(margin + 12, bodyY + 118, bodyW - 24, bodyH - 132);
    RECT rowsR = scrollRowsRect(a, outer);
    int textW = std::max(1, int(rowsR.right - rowsR.left) - a.S(28) - a.S(326) - a.S(90) - a.S(8));
    int rowGap = a.S(6); vector<int> heights; int totalH = 0;
    for (auto& p : a.ed.presetViews) { int h = std::max(a.S(74), a.S(12) + textHeight(dc, w(p.name), a.semibold, textW) + a.S(12)); heights.push_back(h); totalH += h + rowGap; }
    if (totalH > 0) totalH -= rowGap;
    int viewH = std::max(1, int(rowsR.bottom - rowsR.top)); int& scroll = a.scrollPresets; scroll = clampInt(scroll, 0, std::max(0, totalH - viewH));
    int y = int(rowsR.top) - scroll;
    HRGN clip = CreateRectRgn(rowsR.left, rowsR.top, rowsR.right, rowsR.bottom); SelectClipRgn(dc, clip);
    for (size_t i = 0; i < a.ed.presetViews.size(); i++) {
        auto& p = a.ed.presetViews[i]; int h = heights[i];
        if (y + h > rowsR.top && y < rowsR.bottom) {
            RECT r{ rowsR.left, y, rowsR.right, y + h }; bool hov = a.inside(r);
            roundBox(dc, r, p.inUse ? RGB(48, 43, 36) : (hov ? RGB(36, 39, 44) : RGB(35, 38, 43)), p.inUse ? ORANGE : (hov ? EDGE : RGB(50, 54, 60)), a.S(9));
            if (p.inUse) { RECT dot{ r.left + a.S(12), r.top + a.S(22), r.left + a.S(19), r.top + a.S(29) }; roundBox(dc, dot, ORANGE, ORANGE, a.S(4)); }
            RECT nr{ r.left + a.S(28), r.top + a.S(10), r.right - a.S(326) - a.S(90) - a.S(8), r.bottom - a.S(8) };
            wrapLabel(dc, w(p.name), nr, p.inUse ? ORANGE_LIGHT : INK, a.semibold);
            int badgeR = r.right - a.S(326) - a.S(6), badgeL = r.right - a.S(326) - a.S(90);
            if (p.inUse || p.modified) {
                wstring b = p.inUse ? L"IN USE" : L"MODIFIED"; int bw = labelW(dc, b, a.smallBold) + a.S(16);
                RECT br{ std::max(badgeL, badgeR - bw), r.top + (h - a.S(24)) / 2, badgeR, r.top + (h + a.S(24)) / 2 };
                roundBox(dc, br, p.inUse ? ORANGE : RAISED, p.inUse ? ORANGE : ORANGE_LIGHT, a.S(12));
                label(dc, b, br, p.inUse ? DARK : ORANGE_LIGHT, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
            }
            int bx = r.right - a.S(326), bTop = r.top + (h - a.S(34)) / 2;
            pixelButton(dc, a, RECT{ bx, bTop, bx + a.S(72), bTop + a.S(34) }, p.inUse ? L"In use" : L"Use", L"preset:use:" + w(p.name), a.smallBold, false, !p.inUse);
            bx += a.S(80); pixelButton(dc, a, RECT{ bx, bTop, bx + a.S(78), bTop + a.S(34) }, L"Rename", L"preset:rename:" + w(p.name), a.smallBold);
            bx += a.S(86); pixelButton(dc, a, RECT{ bx, bTop, bx + a.S(74), bTop + a.S(34) }, L"Export", L"preset:export:" + w(p.name), a.smallBold);
            bx += a.S(82); pixelButton(dc, a, RECT{ bx, bTop, bx + a.S(70), bTop + a.S(34) }, L"Delete", L"preset:delete:" + w(p.name), a.smallBold, false, true, true);
        }
        y += h + rowGap;
    }
    SelectClipRgn(dc, nullptr); DeleteObject(clip);
    if (a.ed.presetViews.empty()) {
        label(dc, L"No presets yet.", RECT{ rowsR.left + a.S(20), rowsR.top + a.S(60), rowsR.right - a.S(20), rowsR.top + a.S(90) }, INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        label(dc, L"Save your current keys as a preset, then use it whenever you want this layout back.", RECT{ rowsR.left + a.S(20), rowsR.top + a.S(94), rowsR.right - a.S(20), rowsR.top + a.S(118) }, SOFT, a.small, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
    }
    drawScrollZone(dc, a, outer, SCROLL_PRESETS, totalH, a.S(80));
}

void drawMousePage(HDC dc, App& a, float margin, float bodyY, float bodyH, float bodyW) {
    RECT card = a.R(margin, bodyY, bodyW, bodyH); roundBox(dc, card, CARD, EDGE, a.S(11));
    label(dc, L"Mouse settings", a.R(margin + 20, bodyY + 14, 340, 32), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    label(dc, L"Tune how the mouse moves the camera and aim. These values live in [options] of vicekeys.ini.", a.R(margin + 20, bodyY + 46, bodyW - 40, 24), SOFT, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    float ix = margin + 18, iw = bodyW - 36, blockH = 100, gap = 12, by = bodyY + 84;
    auto sensitivity = [&](int which, const wchar_t* title, const wchar_t* desc) {
        const auto& n = ViceEditor::mouseNumber(which);
        RECT b = a.R(ix, by, iw, blockH); roundBox(dc, b, RAISED, EDGE, a.S(10));
        double val = a.ed.numberOption(n.option, n.usual);
        float tx = ix + 16;
        label(dc, title, a.R(tx, by + 10, iw - 330, 24), INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        label(dc, desc, a.R(tx, by + 34, iw - 340, 22), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        float plusW = 38, valW = 88, minusX = ix + iw - 16 - plusW - 8 - valW - 8 - plusW;
        pixelButton(dc, a, a.R(minusX, by + 14, plusW, 36), L"−", L"mouse:dec:" + std::to_wstring(which), a.semibold);
        RECT valR = a.R(minusX + plusW + 8, by + 14, valW, 36); bool focused = a.mouseField == which;
        roundBox(dc, valR, RGB(20, 22, 25), focused ? ORANGE : EDGE, a.S(8));
        label(dc, focused ? a.mouseEditText + L"|" : wnum(val), valR, focused ? ORANGE_LIGHT : INK, a.mono, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        addHot(a, valR, L"mouse:value:" + std::to_wstring(which), 1);
        pixelButton(dc, a, a.R(minusX + plusW + 8 + valW + 8, by + 14, plusW, 36), L"+", L"mouse:inc:" + std::to_wstring(which), a.semibold);
        RECT sr = a.R(tx, by + 64, iw - 32, 22); float trackL = float(sr.left) + a.S(7), trackR = float(sr.right) - a.S(7), cyTrack = float(sr.top) + a.S(9);
        fillRect(dc, RECT{ int(trackL), int(cyTrack) - a.S(2), int(trackR), int(cyTrack) + a.S(2) }, RGB(24, 27, 31));
        double frac = std::max(0.0, std::min(1.0, val / n.slider)); float kn = trackL + (trackR - trackL) * float(frac);
        fillRect(dc, RECT{ int(trackL), int(cyTrack) - a.S(2), int(kn), int(cyTrack) + a.S(2) }, ORANGE);
        RECT knob{ int(kn - a.S(6)), int(cyTrack - a.S(6)), int(kn + a.S(6)), int(cyTrack + a.S(6)) }; roundBox(dc, knob, a.inside(sr) || focused ? ORANGE_LIGHT : ORANGE, ORANGE, a.S(6));
        addHot(a, sr, L"mouse:slider:" + std::to_wstring(which));
        label(dc, L"0.1", a.R(tx + 2, by + 82, 36, 14), DIM, a.tiny, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        label(dc, (L"Slider 0.1–" + std::to_wstring(int(n.slider)) + (which == 2 ? L" · 1.0 is the same speed as left / right" : L" · exact value 0.1–100")), a.R(tx + 38, by + 81, 330, 16), DIM, a.tiny, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        by += blockH + gap;
    };
    sensitivity(0, L"Mouse sensitivity", L"How far the camera turns when you are not aiming.");
    sensitivity(1, L"Aim sensitivity", L"How far the camera turns while aiming or looking down sights.");
    sensitivity(2, L"Up / down speed", L"How fast the camera goes up and down, next to left and right.");
    RECT b = a.R(ix, by, iw, 86); roundBox(dc, b, RAISED, EDGE, a.S(10));
    label(dc, L"Invert mouse up / down", a.R(ix + 16, by + 10, 220, 24), INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    label(dc, L"Off: mouse up looks up. On: mouse up looks down.", a.R(ix + 16, by + 36, iw - 260, 24), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    string invRaw = a.ed.optionValue("invert_y", "off"); string invU = core::upper(invRaw);
    bool inv = invU == "ON" || invU == "TRUE" || invU == "1" || invU == "YES";
    float offX = ix + iw - 16 - 72 - 8 - 72;
    RECT onR = a.R(offX + 80, by + 24, 72, 36), offR = a.R(offX, by + 24, 72, 36);
    bool onHov = a.inside(onR), offHov = a.inside(offR);
    roundBox(dc, offR, !inv ? ORANGE : (offHov ? HOVER : RAISED), !inv ? ORANGE : (offHov ? ORANGE_LIGHT : EDGE), a.S(8)); label(dc, L"Off", offR, !inv ? DARK : INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_CENTER); addHot(a, offR, L"mouse:invert:off");
    roundBox(dc, onR, inv ? ORANGE : (onHov ? HOVER : RAISED), inv ? ORANGE : (onHov ? ORANGE_LIGHT : EDGE), a.S(8)); label(dc, L"On", onR, inv ? DARK : INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_CENTER); addHot(a, onR, L"mouse:invert:on");
    if (by + 94 + 42 <= bodyY + bodyH) wrapLabel(dc, L"Higher sensitivity is faster. Values are read by ViceKeys.dll while the game runs; use Save to keep them.", a.R(ix + 4, by + 94, iw - 8, 42), DIM, a.small);
}

void draw(HDC dc, App& a, int W, int H) {
    fillRect(dc, RECT{0, 0, W, H}, BG);
    a.zones.clear();
    const float margin = 18;
    RECT logo = a.R(margin, 10, 32, 32); roundBox(dc, logo, ORANGE, ORANGE, a.S(9)); label(dc, L"VK", logo, DARK, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    label(dc, L"ViceKeys", a.R(margin + 42, 3, 320, 25), INK, a.hero, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    const bool waiting = a.ed.unsaved();
    label(dc, waiting ? L"Not saved yet. Click Save to use your new keys. No game restart needed." : L"Change your keys and click Save. They work right away, no game restart needed.", a.R(margin + 43, 29, 510, 18), waiting ? ORANGE_LIGHT : SOFT, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    float rightEdge = float(W) / a.scale - margin;
    RECT pathRect = a.R(std::max(560.f, rightEdge - 350.f), 10, std::min(350.f, rightEdge - std::max(560.f, rightEdge - 350.f)), 26);
    if (pathRect.right > pathRect.left) label(dc, w(Store::utf8(a.ed.store.ini)), pathRect, DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_PATH_ELLIPSIS);

    drawPageStrip(dc, a, margin, 50, rightEdge - margin, 42);
    float saveW = 64, undoW = 60, redoW = 60, topGap = 8;
    float redoX = rightEdge - redoW - 6, undoX = redoX - topGap - undoW, saveX = undoX - topGap - saveW;
    button(dc, a, saveX, 55, saveW, 32, L"Save", L"save", true, a.ed.loaded && a.ed.unsaved());
    button(dc, a, undoX, 55, undoW, 32, L"Undo", L"undo", false, a.ed.canUndo());
    button(dc, a, redoX, 55, redoW, 32, L"Redo", L"redo", false, a.ed.canRedo());
    if (a.page == App::Actions) {
        float searchX = margin + 6 + PAGE_SWITCH_W + 8 + 92 + 8 + 138 + 14, searchW = saveX - 12 - searchX;
        if (searchW > 120) field(dc, a, a.R(searchX, 55, searchW, 32), w(a.ed.query), L"Search actions or keys…", a.searchFocus, L"search");
    }

    float bodyY = 102, bodyH = float(H) / a.scale - bodyY - 32, bodyW = float(W) / a.scale - margin * 2;
    if (a.page == App::Actions) drawActionsPage(dc, a, margin, bodyY, bodyH, bodyW);
    else if (a.page == App::KeysPage) drawKeysPage(dc, a, margin, bodyY, bodyH, bodyW);
    else if (a.page == App::PresetsPage) drawPresetsPage(dc, a, margin, bodyY, bodyH, bodyW);
    else drawMousePage(dc, a, margin, bodyY, bodyH, bodyW);

    RECT statusR = a.R(margin, float(H) / a.scale - 25, bodyW, 20); fillRect(dc, RECT{ statusR.left, statusR.top - a.S(5), statusR.right, statusR.top - a.S(5) + 1 }, EDGE);
    wstring status = a.ed.capturing ? L"Press a key or mouse button. Esc cancels." : a.movingKey ? L"Press or click the new key. Esc cancels the move." : w(a.ed.message);
    label(dc, status, statusR, (a.ed.capturing || a.movingKey) ? ORANGE_LIGHT : (a.ed.good ? SOFT : BAD), a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    if (a.ed.unsaved()) label(dc, L"Unsaved changes", statusR, ORANGE_LIGHT, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    if (a.dlg != App::None) dialogCard(dc, a, W, H);
}

vector<const ActionView*> pickerActions(App& a, bool withThose = false) {   // withThose: also what the key does already
    vector<const ActionView*> out; const GroupView* g = a.ed.currentGroup(); if (!g) return out;
    vector<string> already = a.ed.keyActions(a.ed.group, a.ed.selectedKey, a.ed.doc), tokens;
    string wd; for (unsigned char c : a.pickerQuery) { if (std::isspace(c)) { if (!wd.empty()) tokens.push_back(wd), wd.clear(); } else wd += char(std::tolower(c)); } if (!wd.empty()) tokens.push_back(wd);
    for (auto& av : g->actions) {
        bool there = false; for (auto& k : already) if (k == av.name) there = true; if (there && !withThose) continue;
        string hay = av.label + " " + av.name + " " + av.description; for (char& c : hay) c = char(std::tolower((unsigned char)c));
        bool ok = true; for (auto& t : tokens) if (hay.find(t) == string::npos) { ok = false; break; }
        if (ok) out.push_back(&av);
    }
    return out;
}

int dialogTitleBlock(HDC dc, App& a, float dx, float dy, float dw, const wstring& title, const wstring& body) {
    label(dc, title, a.R(dx + 22, dy + 14, dw - 44, 30), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    int bh = textHeight(dc, body, a.small, int(float(dw - 44) * a.scale));
    RECT br = a.R(dx + 22, dy + 46, dw - 44, float(bh + 8) / a.scale);
    wrapLabel(dc, body, br, SOFT, a.small);
    return int(std::lround((46.f + float(bh + 8) / a.scale + 10.f) * a.scale));
}

void drawPicker(HDC dc, App& a, float dx, float dy, float dw, float dh) {
    int top = dialogTitleBlock(dc, a, dx, dy, dw, L"Add action to " + w(keys::label(a.ed.selectedKey)),
        w(a.ed.currentGroupTitle()) + L"  ·  Pick any action. It will be added to " + w(keys::label(a.ed.selectedKey)) + L"; existing actions stay.");
    float sy = float(dy) + float(top) / a.scale;
    RECT sr = a.R(dx + 22, sy, dw - 44, 34);
    field(dc, a, sr, w(a.pickerQuery), L"Search actions…", a.pickerFocus, L"picker:search");
    RECT outer = a.R(dx + 16, sy + 42, dw - 32, std::max(30.f, dy + dh - (sy + 42) - 54));
    RECT rowsR = scrollRowsRect(a, outer);
    vector<const ActionView*> list = pickerActions(a, true); const vector<string> already = a.ed.keyActions(a.ed.group, a.ed.selectedKey, a.ed.doc);
    int textW = std::max(1, int(rowsR.right - rowsR.left) - a.S(170)), gap = a.S(5);
    vector<int> heights; int totalH = 0;
    for (auto* av : list) { int h = actionKeysHeight(dc, a, w(av->label), ViceEditor::commonRank(av->name) >= 0 ? L"Common" : L"Advanced", textW, a.S(46)); heights.push_back(h); totalH += h + gap; }
    if (totalH > 0) totalH -= gap;
    int viewH = std::max(1, int(rowsR.bottom - rowsR.top)); int& scroll = a.scrollPicker; scroll = clampInt(scroll, 0, std::max(0, totalH - viewH));
    int y = int(rowsR.top) - scroll;
    HRGN clip = CreateRectRgn(rowsR.left, rowsR.top, rowsR.right, rowsR.bottom); SelectClipRgn(dc, clip);
    for (size_t i = 0; i < list.size(); i++) {
        int h = heights[i]; auto* av = list[i];
        if (y + h > rowsR.top && y < rowsR.bottom) {
            bool has = false; for (auto& k : already) has = has || k == av->name;
            RECT r{ rowsR.left, y, rowsR.right, y + h }; bool hov = !has && a.inside(r);
            roundBox(dc, r, hov ? HOVER : RGB(35, 38, 43), hov ? ORANGE_LIGHT : RGB(50, 54, 60), a.S(8));
            RECT lr{ r.left + a.S(11), r.top + a.S(7), r.right - a.S(162), r.bottom - a.S(6) };
            int lh = textHeight(dc, w(av->label), a.regular, std::max(1, int(lr.right - lr.left) - a.S(4)));
            label(dc, w(av->label), RECT{ lr.left, r.top + (h - lh) / 2, lr.right, r.top + (h - lh) / 2 + lh }, has ? DIM : INK, a.regular, DT_WORDBREAK | DT_LEFT | DT_TOP);
            label(dc, has ? wstring(L"Already on this key") : !av->from.empty() ? L"From " + w(av->from) : ViceEditor::commonRank(av->name) >= 0 ? wstring(L"Common") : wstring(L"Advanced"), RECT{ r.right - a.S(156), r.top, r.right - a.S(12), r.bottom }, has ? SOFT : av->from.empty() && ViceEditor::commonRank(av->name) >= 0 ? ORANGE_LIGHT : DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
            if (!has) addHot(a, r, L"pick:" + w(av->name));
        }
        y += h + gap;
    }
    SelectClipRgn(dc, nullptr); DeleteObject(clip);
    if (list.empty()) label(dc, L"No action matches. Try another word.", RECT{ rowsR.left + a.S(10), rowsR.top + a.S(16), rowsR.right - a.S(10), rowsR.top + a.S(40) }, DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    drawScrollZone(dc, a, outer, SCROLL_PICKER, totalH, a.S(52));
    button(dc, a, dx + dw - 22 - 96, dy + dh - 50, 96, 36, L"Cancel", L"dlg:cancel");
}

void drawPresetName(HDC dc, App& a, float dx, float dy, float dw, float dh) {
    bool rename = a.presetNameMode == 1, importing = a.presetNameMode == 2;
    wstring title = rename ? L"Rename preset" : importing ? L"Save import as preset" : L"Save current keys as preset";
    wstring body = rename ? L"Type the new name. The keys inside the preset stay the same." : importing ? L"Keep the imported keys under a name. Your current keys stay as they are." : L"Keep a copy of the keys currently on screen under a name.";
    int top = dialogTitleBlock(dc, a, dx, dy, dw, title, body);
    float sy = float(dy) + float(top) / a.scale;
    string n = Store::cleanName(u8(a.presetNameText));
    bool exists = !n.empty() && presetExists(a, n) && !(rename && sameName(n, u8(a.presetNameTarget)));
    bool conflict = rename && exists;
    RECT fr = a.R(dx + 22, sy, dw - 44, 42); field(dc, a, fr, a.presetNameText, L"Preset name", true, L"dlg:namefocus");
    if (rename && exists) label(dc, L"There is already a preset with that name.", a.R(dx + 22, sy + 48, dw - 44, 20), BAD, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    else if (exists && !rename) label(dc, L"This will replace the existing preset with that name.", a.R(dx + 22, sy + 48, dw - 44, 20), ORANGE_LIGHT, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    else if (a.presetNameText.empty()) label(dc, L"Enter a name to continue.", a.R(dx + 22, sy + 48, dw - 44, 20), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    wstring okText = rename ? L"Rename" : exists ? L"Replace" : importing ? L"Save as preset" : L"Save preset";
    button(dc, a, dx + dw - 22 - 148, dy + dh - 52, 148, 36, okText, L"preset:ok", true, !n.empty() && !conflict);
    button(dc, a, dx + dw - 22 - 148 - 8 - 96, dy + dh - 52, 96, 36, L"Cancel", L"preset:cancel");
}

void dialogCard(HDC dc, App& a, int W, int H) {
    fillRect(dc, RECT{0, 0, W, H}, RGB(11, 13, 15));
    // The modal surface owns the pointer and the keyboard scroll zones.
    a.zones.clear();
    a.hots.erase(std::remove_if(a.hots.begin(), a.hots.end(), [](const App::Hot& h) { return h.id.rfind(L"scroll:", 0) == 0; }), a.hots.end());
    float sw = float(W) / a.scale, sh = float(H) / a.scale;
    auto card = [&](float dw, float dh, float& dx, float& dy) {
        dw = std::min(dw, sw - 28); dh = std::min(dh, sh - 24); dx = (sw - dw) / 2; dy = (sh - dh) / 2;
        roundBox(dc, a.R(dx, dy, dw, dh), CARD, EDGE, a.S(12));
    };
    float dx = 0, dy = 0, dw = 0, dh = 0;
    if (a.dlg == App::Duplicate) {
        int lines = std::min(3, int(a.ed.dupWith.size()));
        dw = std::min(736.f, sw - 28); dh = std::min(float(284 + (lines > 1 ? (lines - 1) * 25 : 0) + (a.ed.dupWith.size() > 3 ? 26 : 0)), sh - 24);
        card(dw, dh, dx, dy);
        float x = dx + 24, y = dy + 16, iw = dw - 48;
        label(dc, L"That key is already used", a.R(x, y, iw, 30), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        y += 38;
        wstring kname = w(keys::label(a.ed.dupKey)), gtitle = w(a.ed.currentGroupTitle());
        label(dc, kname + L" already does these actions in " + gtitle + L":", a.R(x, y, iw, 22), SOFT, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS); y += 25;
        int shown = 0; for (auto& other : a.ed.dupWith) { if (shown >= 3) break; label(dc, L"•  " + w(a.ed.actionLabel(other)), a.R(x + 4, y, iw - 4, 24), INK, a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS); y += 25; shown++; }
        if (a.ed.dupWith.size() > 3) { label(dc, L"and " + std::to_wstring(a.ed.dupWith.size() - 3) + L" more", a.R(x + 4, y, iw - 4, 24), ORANGE_LIGHT, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT); y += 25; }
        y += 4; wrapLabel(dc, L"Keep both to leave the other actions alone. Removing takes this key off every other action listed above; you can undo it.", a.R(x, y, iw, 40), DIM, a.small);
        float by = dy + dh - 52;
        int n = int(a.ed.dupWith.size()); wstring removeText = L"Remove from the other " + std::to_wstring(n) + (n == 1 ? L" action" : L" actions");
        float keepW = 132, cancelW = 86; float removeW = std::min(iw - keepW - cancelW - 20, float(labelW(dc, removeText, a.semibold)) / a.scale + 34);
        button(dc, a, x, by, keepW, 38, L"Keep both", L"dlg:keep", true, true);
        button(dc, a, x + keepW + 10, by, removeW, 38, removeText, L"dlg:replace", false, true);
        button(dc, a, x + iw - cancelW, by, cancelW, 38, L"Cancel", L"dlg:cancel");
    } else if (a.dlg == App::ImportDlg) {
        dw = std::min(700.f, sw - 28); dh = std::min(560.f, sh - 24); card(dw, dh, dx, dy);
        float x = dx + 24, y = dy + 16, iw = dw - 48;
        label(dc, L"Import preview", a.R(x, y, iw, 30), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT); y += 38;
        wstring fname = a.importPreview.fileName.empty() ? wstring(L"(no file)") : w(a.importPreview.fileName);
        int nameH = textHeight(dc, fname, a.semibold, int(iw * a.scale));
        wrapLabel(dc, fname, a.R(x, y, iw, float(nameH) / a.scale + 2), INK, a.semibold); y += float(nameH) / a.scale + 4;
        label(dc, w(Store::utf8(a.importPreview.file)), a.R(x, y, iw, 20), DIM, a.tiny, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_PATH_ELLIPSIS); y += 26;
        RECT stat = a.R(x, y, iw, 64); roundBox(dc, stat, RAISED, a.importPreview.valid ? ORANGE : EDGE, a.S(9));
        wstring big = !a.importPreview.valid ? L"Import blocked" : a.importPreview.changedKeys == 0 ? L"No keys will change" : std::to_wstring(a.importPreview.changedKeys) + (a.importPreview.changedKeys == 1 ? L" key will change" : L" keys will change");
        label(dc, big, RECT{ stat.left + a.S(14), stat.top + a.S(3), stat.right - a.S(14), stat.top + a.S(34) }, a.importPreview.valid ? ORANGE_LIGHT : BAD, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        wstring sub;
        if (!a.importPreview.valid) sub = L"The file has problems, so nothing can be used until they are fixed.";
        else if (a.importPreview.changedKeyNames.empty()) sub = L"These keys already match your current layout.";
        else { sub = L"Changes include "; for (size_t i = 0; i < a.importPreview.changedKeyNames.size() && i < 3; i++) sub += (i ? L", " : L"") + w(a.importPreview.changedKeyNames[i]); if (a.importPreview.changedKeyNames.size() > 3) sub += L", and " + std::to_wstring(a.importPreview.changedKeyNames.size() - 3) + L" more"; }
        label(dc, sub, RECT{ stat.left + a.S(14), stat.top + a.S(34), stat.right - a.S(14), stat.bottom - a.S(2) }, SOFT, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        y += 74;
        if (!a.importPreview.problems.empty()) {
            label(dc, L"PROBLEMS FOUND (" + std::to_wstring(a.importPreview.problems.size()) + L")", a.R(x, y, iw, 20), BAD, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT); y += 24;
            RECT outer = a.R(x, y, iw, std::max(52.f, dy + dh - 60 - y)); RECT rowsR = scrollRowsRect(a, outer);
            roundBox(dc, outer, RGB(36, 27, 25), RGB(96, 52, 45), a.S(8));
            int textW = std::max(1, int(rowsR.right - rowsR.left) - a.S(18)), gap = a.S(4);
            vector<int> heights; int totalH = 0;
            for (auto& pb : a.importPreview.problems) { int h = std::max(a.S(24), a.S(8) + textHeight(dc, w(pb), a.small, textW) + a.S(8)); heights.push_back(h); totalH += h + gap; }
            if (totalH > 0) totalH -= gap;
            int viewH = std::max(1, int(rowsR.bottom - rowsR.top)); int& scroll = a.scrollProblem; scroll = clampInt(scroll, 0, std::max(0, totalH - viewH));
            int py = int(rowsR.top) - scroll;
            HRGN clip = CreateRectRgn(rowsR.left, rowsR.top, rowsR.right, rowsR.bottom); SelectClipRgn(dc, clip);
            for (size_t i = 0; i < a.importPreview.problems.size(); i++) {
                int h = heights[i];
                if (py + h > rowsR.top && py < rowsR.bottom) wrapLabel(dc, w(a.importPreview.problems[i]), RECT{ rowsR.left + a.S(9), py + a.S(8), rowsR.right - a.S(9), py + h - a.S(6) }, BAD, a.small);
                py += h + gap;
            }
            SelectClipRgn(dc, nullptr); DeleteObject(clip);
            drawScrollZone(dc, a, outer, SCROLL_PROBLEMS, totalH, a.S(28));
        } else {
            label(dc, L"No problems found.", a.R(x, y, iw, 24), GOOD, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT); y += 28;
            wrapLabel(dc, L"Use now replaces your keys and makes a backup first. Save as preset keeps your current keys and stores the import for later.", a.R(x, y, iw, 44), DIM, a.small);
        }
        float by = dy + dh - 52;
        button(dc, a, x, by, 108, 38, L"Use now", L"dlg:usenow", true, a.importPreview.valid);
        button(dc, a, x + 118, by, 148, 38, L"Save as preset", L"dlg:savepreset", false, a.importPreview.valid);
        button(dc, a, x + iw - 92, by, 92, 38, L"Cancel", L"dlg:cancel");
    } else if (a.dlg == App::AddAction) {
        dw = std::min(620.f, sw - 28); dh = std::min(600.f, sh - 24); card(dw, dh, dx, dy); drawPicker(dc, a, dx, dy, dw, dh);
    } else if (a.dlg == App::PresetName) {
        dw = std::min(500.f, sw - 28); dh = 280; card(dw, dh, dx, dy); drawPresetName(dc, a, dx, dy, dw, dh);
    } else if (a.dlg == App::DeletePreset) {
        dw = std::min(520.f, sw - 28); dh = 226; card(dw, dh, dx, dy);
        int top = dialogTitleBlock(dc, a, dx, dy, dw, L"Delete " + a.presetNameTarget + L"?", L"The preset file is removed. Your keys in the game stay as they are. You can undo this.");
        (void)top;
        button(dc, a, dx + dw - 22 - 140, dy + dh - 52, 140, 38, L"Delete preset", L"dlg:deletepreset", true, true, true);
        button(dc, a, dx + dw - 22 - 140 - 8 - 96, dy + dh - 52, 96, 38, L"Cancel", L"dlg:cancel");
    } else if (a.dlg == App::Message) {
        dw = std::min(540.f, sw - 28); int bodyPx = textHeight(dc, a.dlgBody, a.small, std::max(1, int((dw - 44) * a.scale)));
        dh = std::max(226.f, (46.f + float(bodyPx + 8) / a.scale + 10.f + 62.f)); card(dw, dh, dx, dy);
        dialogTitleBlock(dc, a, dx, dy, dw, a.dlgTitle, a.dlgBody);
        button(dc, a, dx + dw - 22 - 108, dy + dh - 52, 108, 38, L"OK", L"dlg:ok", true, true);
    } else {
        bool all = a.dlg == App::ResetAll; dw = std::min(510.f, sw - 28); dh = 230; card(dw, dh, dx, dy);
        const ActionView* av = a.ed.selectedAction();
        wstring title = all ? L"Reset every action?" : L"Reset this action?";
        wstring body = all ? L"Every key goes back to the default layout. You can undo this." : (av ? w(av->label) : wstring(L"This action")) + L" goes back to its default keys. You can undo this.";
        dialogTitleBlock(dc, a, dx, dy, dw, title, body);
        button(dc, a, dx + dw - 22 - 150, dy + dh - 52, 150, 38, all ? L"Reset everything" : L"Reset action", all ? L"dlg:resetall" : L"dlg:resetaction", true, true, true);
        button(dc, a, dx + dw - 22 - 150 - 8 - 96, dy + dh - 52, 96, 38, L"Cancel", L"dlg:cancel");
    }
}

void showMessage(App& a, const wstring& title, const wstring& body) { a.dlg = App::Message; a.dlgTitle = title; a.dlgBody = body; InvalidateRect(a.hwnd, nullptr, FALSE); }

const App::Hot* hotAt(const App& a, int x, int y) { for (auto i = a.hots.rbegin(); i != a.hots.rend(); ++i) if (x >= i->r.left && x < i->r.right && y >= i->r.top && y < i->r.bottom) return &*i; return nullptr; }
bool pickFile(HWND hwnd, bool save, wstring& out, const wchar_t* title, const wchar_t* defName = L"vicekeys.ini") {
    wchar_t buf[MAX_PATH] = L""; if (defName) wcsncpy(buf, defName, MAX_PATH - 1);
    OPENFILENAMEW o{}; o.lStructSize = sizeof o; o.hwndOwner = hwnd; o.lpstrFilter = FILTER; o.lpstrFile = buf; o.nMaxFile = MAX_PATH; o.lpstrTitle = title; o.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    if (save ? !GetSaveFileNameW(&o) : !GetOpenFileNameW(&o)) return false; out = buf; return true;
}
bool pickFolder(HWND hwnd, wstring& out) {
    BROWSEINFOW bi{}; bi.hwndOwner = hwnd; bi.lpszTitle = L"Choose your Darner mods folder (the one with ViceHook.dll)"; bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE id = SHBrowseForFolderW(&bi); if (!id) return false; wchar_t buf[MAX_PATH]; bool ok = SHGetPathFromIDListW(id, buf) != FALSE; CoTaskMemFree(id); if (!ok) return false; out = buf; return true;
}
bool saveBmp(HDC dc, HBITMAP bmp, int W, int H, const fs::path& file) {
    BITMAPINFOHEADER bi{}; bi.biSize = sizeof bi; bi.biWidth = W; bi.biHeight = -H; bi.biPlanes = 1; bi.biBitCount = 32; bi.biCompression = BI_RGB;
    std::vector<unsigned char> pix(size_t(W) * size_t(H) * 4);
    BITMAPINFO bmi{}; bmi.bmiHeader = bi;
    if (!GetDIBits(dc, bmp, 0, UINT(H), pix.data(), &bmi, DIB_RGB_COLORS)) return false;
    BITMAPFILEHEADER bf{}; bf.bfType = 0x4D42; bf.bfOffBits = sizeof bf + sizeof bi; bf.bfSize = bf.bfOffBits + DWORD(pix.size());
    std::ofstream f(file, std::ios::binary | std::ios::trunc); if (!f) return false;
    f.write(reinterpret_cast<const char*>(&bf), sizeof bf); f.write(reinterpret_cast<const char*>(&bi), sizeof bi); f.write(reinterpret_cast<const char*>(pix.data()), std::streamsize(pix.size())); return bool(f);
}
void shot(App& a, const fs::path& dir, const wchar_t* name, int W, int H) {
    HDC screen = GetDC(nullptr); HDC mem = CreateCompatibleDC(screen); HBITMAP bmp = CreateCompatibleBitmap(screen, W, H); auto old = SelectObject(mem, bmp);
    fillRect(mem, RECT{0, 0, W, H}, BG); a.hots.clear(); draw(mem, a, W, H); saveBmp(screen, bmp, W, H, dir / name);
    SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem); ReleaseDC(nullptr, screen);
}
void renderShots(App& a, const fs::path& dir) {
    std::error_code e; fs::create_directories(dir, e); int W = 1400, H = 900; a.W = W; a.H = H; a.scale = 1; a.dpi = 96; a.makeFonts();
    ViceEditor seed = a.ed;
    auto hasPreset = [&](const string& n) { for (auto& f : seed.store.presets()) if (sameName(f.name, n)) return true; return false; };
    a.ed = seed; a.dlg = App::None;
    if (!hasPreset("My keys")) a.ed.saveCurrentAsPreset("My keys");
    if (!hasPreset("Roof jump")) { a.ed = seed; a.ed.addActionToKey("foot", "F6", "JUMP"); a.ed.saveCurrentAsPreset("Roof jump"); }
    if (!hasPreset("Sprint on F7")) { a.ed = seed; a.ed.addActionToKey("foot", "F7", "SPRINT"); a.ed.saveCurrentAsPreset("Sprint on F7"); }
    a.ed = seed; a.ed.usePreset("My keys"); ViceEditor base = a.ed;
    auto resetBase = [&] { a.ed = base; a.dlg = App::None; a.pickerQuery.clear(); a.searchFocus = false; a.mouseField = -1; a.movingKey = false; a.scrollActions = a.scrollKeys = a.scrollPresets = a.scrollProblem = a.scrollPicker = a.scrollGroups = 0; a.pickerFocus = false; a.hoverZoneKind = 0; };
    resetBase(); a.page = App::Actions; a.ed.selectGroup("foot"); a.ed.selectAction("JUMP"); shot(a, dir, L"01-actions.bmp", W, H);
    resetBase(); a.page = App::KeysPage; a.ed.selectGroup("foot"); a.ed.selectKey("C"); shot(a, dir, L"02-keys.bmp", W, H);
    resetBase(); a.page = App::PresetsPage; shot(a, dir, L"03-presets.bmp", W, H);
    resetBase(); ViceEditor imp = seed; imp.addActionToKey("foot", "F6", "JUMP"); imp.addActionToKey("foot", "F7", "SPRINT"); imp.addActionToKey("foot", "F8", "AIM");
    fs::path tmp = a.ed.store.dir / "night-run.ini"; imp.exportFile(tmp);
    a.page = App::Actions; a.importPreview = a.ed.previewImport(tmp); a.dlg = App::ImportDlg; a.scrollProblem = 0; shot(a, dir, L"04-import-preview.bmp", W, H);
    resetBase(); a.page = App::Actions; a.ed.selectGroup("foot"); a.ed.selectAction("RELOAD"); if (a.ed.startCapture()) a.ed.pressKey("Mouse1"); a.dlg = a.ed.dupWith.empty() ? App::None : App::Duplicate; shot(a, dir, L"05-key-already-used.bmp", W, H);
    resetBase(); a.page = App::MousePage; shot(a, dir, L"06-mouse-settings.bmp", W, H);
    // the same pages on a screen set to 125 and 150 percent, where letters are bigger
    for (int dpi : {120, 144}) {
        a.dropFonts(); a.dpi = dpi; a.scale = float(dpi) / 96.f; a.makeFonts(); const int w2 = 1574, h2 = 900; a.W = w2; a.H = h2; const wstring at = std::to_wstring(dpi * 100 / 96) + L"-";
        resetBase(); a.page = App::Actions; a.ed.selectGroup("aim"); a.ed.selectAction("SNIPER_ZOOM_IN_SECONDARY"); shot(a, dir, (at + L"actions.bmp").c_str(), w2, h2);
        resetBase(); a.page = App::KeysPage; a.ed.selectGroup("foot"); a.ed.selectKey("Tab"); shot(a, dir, (at + L"keys.bmp").c_str(), w2, h2);
        a.ed.selectGroup("aim"); a.ed.selectKey("Mouse1"); a.dlg = App::AddAction; a.pickerQuery = "attack"; shot(a, dir, (at + L"add-action.bmp").c_str(), w2, h2);
        resetBase(); a.page = App::PresetsPage; shot(a, dir, (at + L"presets.bmp").c_str(), w2, h2);
        resetBase(); a.page = App::MousePage; shot(a, dir, (at + L"mouse.bmp").c_str(), w2, h2);
    }
}

UINT dpiOfWindow(HWND hwnd) { typedef UINT(WINAPI* DpiFn)(HWND); static DpiFn f = reinterpret_cast<DpiFn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"))); return f && hwnd ? f(hwnd) : 96; }
UINT dpiOfSystem() { typedef UINT(WINAPI* DpiFn)(); static DpiFn f = reinterpret_cast<DpiFn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForSystem"))); return f ? f() : 96; }
int settingInt(const App& a, const char* key, int fallback) { string s = a.ed.store.setting(key, ""); if (s.empty()) return fallback; char* end = nullptr; long long v = strtoll(s.c_str(), &end, 10); return end == s.c_str() ? fallback : int(v); }
void saveWindow(App& a) {
    if (!a.hwnd || !a.ed.loaded) return;
    WINDOWPLACEMENT wp{ sizeof wp }; if (!GetWindowPlacement(a.hwnd, &wp)) return;
    bool maxed = wp.showCmd == SW_SHOWMAXIMIZED || IsZoomed(a.hwnd);
    RECT r = wp.rcNormalPosition;
    a.ed.store.setSetting("window_saved", "on"); a.ed.store.setSetting("window_x", std::to_string(r.left)); a.ed.store.setSetting("window_y", std::to_string(r.top));
    a.ed.store.setSetting("window_w", std::to_string(r.right - r.left)); a.ed.store.setSetting("window_h", std::to_string(r.bottom - r.top));
    a.ed.store.setSetting("window_max", maxed ? "on" : "off");
}
}  // namespace

LRESULT CALLBACK windowProc(HWND, UINT, WPARAM, LPARAM);
int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int show) {
    typedef BOOL(WINAPI* SetDpiCtx)(DPI_AWARENESS_CONTEXT);
    if (auto set = reinterpret_cast<SetDpiCtx>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext")))) set(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    else SetProcessDPIAware();
    wstring folder, shots, change;
    wchar_t env[MAX_PATH * 2] = L""; if (GetEnvironmentVariableW(L"VICEKEYS_FOLDER", env, _countof(env)) && existsFolder(env)) folder = env;
    int argc = 0; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) for (int i = 1; i < argc; ++i) { wstring s = argv[i]; if (s.rfind(L"--folder=", 0) == 0) folder = s.substr(9); else if (s.rfind(L"--shots=", 0) == 0) shots = s.substr(8); else if (s.rfind(L"--change=", 0) == 0) change = s.substr(9); }
    LocalFree(argv);
    wchar_t exePath[MAX_PATH * 2] = L""; GetModuleFileNameW(nullptr, exePath, _countof(exePath));
    fs::path exeDir = fs::path(exePath).parent_path();
    if (folder.empty()) {
        fs::path mods = exeDir.parent_path();
        if (existsFile(exeDir / L"vicekeys.ini") || existsFile(mods / L"ViceHook.dll") || existsFile(mods / L"ViceKeys.dll") || existsFile(mods / L"ViceKeys.asi")) folder = exeDir.wstring();
    }
    if (folder.empty()) {
        wchar_t local[MAX_PATH] = L""; GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAX_PATH); fs::path p = fs::path(local) / L"darner";
        if (existsFolder(p)) { fs::path d = p / L"mods" / L"ViceKeys"; folder = d.wstring(); }
        else if (existsFolder(p / L"mods")) folder = (p / L"mods" / L"ViceKeys").wstring();
    }
    if (folder.empty()) {
        fs::path d = exeDir;
        if (existsFile(d / L"vicekeys.ini")) folder = d.wstring();
        else if (existsFile(d / L"mods" / L"ViceKeys" / L"vicekeys.ini")) folder = (d / L"mods" / L"ViceKeys").wstring();
    }
    if (folder.empty()) {
        wstring picked; if (!pickFolder(nullptr, picked)) return 0;
        fs::path p = picked; if (p.filename() != L"ViceKeys") p /= L"ViceKeys"; folder = p.wstring();
    }
    App a; app = &a; a.bgBrush = CreateSolidBrush(BG);
    if (!a.ed.openFolder(folder)) { MessageBoxW(nullptr, (L"ViceKeys could not open that folder.\n\n" + w(a.ed.message)).c_str(), APP, MB_ICONERROR | MB_OK); return 1; }
    if (!a.ed.store.note.empty()) a.ed.message = a.ed.store.note;
    if (!change.empty()) {
        size_t p1 = change.find(L'/'), p2 = p1 == wstring::npos ? wstring::npos : change.find(L'/', p1 + 1);
        if (p1 == wstring::npos || p2 == wstring::npos) return 2;
        a.ed.selectGroup(u8(change.substr(0, p1))); a.ed.selectAction(u8(change.substr(p1 + 1, p2 - p1 - 1)));
        if (!a.ed.startCapture()) return 3; ViceEditor::AddResult r = a.ed.pressKey(u8(change.substr(p2 + 1)));
        if (r != ViceEditor::Added && r != ViceEditor::AlreadyThere) return 4;
        return a.ed.save() ? 0 : 5;
    }
    if (!shots.empty()) { renderShots(a, fs::path(shots)); a.dropFonts(); if (a.bgBrush) DeleteObject(a.bgBrush); return 0; }
    WNDCLASSEXW wc{}; wc.cbSize = sizeof wc; wc.hInstance = inst; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hbrBackground = a.bgBrush; wc.lpszClassName = L"ViceKeysEditor"; wc.lpfnWndProc = windowProc;
    if (!RegisterClassExW(&wc)) return 1;
    RECT work{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0); int workW = work.right - work.left, workH = work.bottom - work.top;
    a.dpi = dpiOfSystem(); a.scale = float(a.dpi) / 96.f;
    int minW = a.S(980), minH = a.S(680);
    int ww = std::max(minW, int(std::lround(workW * 0.82))), wh = std::max(minH, int(std::lround(workH * 0.82)));
    ww = std::min(ww, workW); wh = std::min(wh, workH);
    int wx = work.left + (workW - ww) / 2, wy = work.top + (workH - wh) / 2;
    bool maxed = false;
    if (a.ed.store.setting("window_saved", "") == "on") {
        int sx = settingInt(a, "window_x", INT_MIN), sy = settingInt(a, "window_y", INT_MIN), sw = settingInt(a, "window_w", 0), sh = settingInt(a, "window_h", 0);
        if (sx != INT_MIN && sy != INT_MIN && sw >= 360 && sh >= 260) {
            RECT v{}; v.left = GetSystemMetrics(SM_XVIRTUALSCREEN); v.top = GetSystemMetrics(SM_YVIRTUALSCREEN); v.right = v.left + GetSystemMetrics(SM_CXVIRTUALSCREEN); v.bottom = v.top + GetSystemMetrics(SM_CYVIRTUALSCREEN);
            RECT want{ sx, sy, sx + sw, sy + sh }; if (want.right > v.left + 120 && want.left < v.right - 120 && want.bottom > v.top + 80 && want.top < v.bottom - 80) { wx = sx; wy = sy; ww = sw; wh = sh; }
        }
        maxed = a.ed.store.setting("window_max", "off") == "on";
    }
    a.hwnd = CreateWindowExW(0, L"ViceKeysEditor", L"ViceKeys", WS_OVERLAPPEDWINDOW, wx, wy, ww, wh, nullptr, nullptr, inst, nullptr);
    if (!a.hwnd) return 1;
    a.dpi = dpiOfWindow(a.hwnd); a.scale = float(a.dpi) / 96.f; a.makeFonts();
    ShowWindow(a.hwnd, maxed ? SW_SHOWMAXIMIZED : show); UpdateWindow(a.hwnd);
    MSG msg{}; while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    a.dropFonts(); if (a.bgBrush) DeleteObject(a.bgBrush);
    return 0;
}

// ---------- input helpers and window procedure ----------
namespace {
void refreshWin(App& a) { InvalidateRect(a.hwnd, nullptr, FALSE); }
void captured(App& a, const std::string& key) {
    if (!a.ed.capturing) return;
    ViceEditor::AddResult r = a.ed.pressKey(key);
    a.dlg = r == ViceEditor::Duplicate ? App::Duplicate : App::None;
    refreshWin(a);
}
void searchChar(App& a, wchar_t ch) { a.ed.query += u8(wstring(1, ch)); a.ed.setQuery(a.ed.query); a.scrollActions = 0; refreshWin(a); }
void searchBack(App& a) { dropLastUtf8(a.ed.query); a.ed.setQuery(a.ed.query); a.scrollActions = 0; refreshWin(a); }
void chooseKey(App& a, const string& key, bool fromPicture = false) {
    string k = core::canonKey(key); if (k.empty()) return;
    if (a.movingKey) { string from = a.movingFrom; a.movingKey = false; a.ed.moveKeyTo(a.ed.group, from, k); }
    else { a.ed.selectKey(k); a.ed.message = "Showing every action on " + keys::label(k) + " in " + a.ed.currentGroupTitle() + "."; a.ed.good = true; if (fromPicture) a.scrollKeys = 0; }
    refreshWin(a);
}
void beginMove(App& a) { if (a.ed.currentKeyActions().empty()) return; a.movingKey = true; a.movingFrom = a.ed.selectedKey; a.ed.message = "Press or click the new key. Esc cancels."; a.ed.good = true; refreshWin(a); }
void openAddAction(App& a) { a.dlg = App::AddAction; a.pickerQuery.clear(); a.scrollPicker = 0; a.pickerFocus = true; a.searchFocus = false; a.mouseField = -1; a.hoverZoneKind = 0; refreshWin(a); }
void openImport(App& a, HWND hwnd) {
    wstring f; if (!pickFile(hwnd, false, f, L"Choose a ViceKeys .ini file", nullptr)) return;
    a.importPreview = a.ed.previewImport(fs::path(f)); a.scrollProblem = 0; a.dlg = App::ImportDlg; a.searchFocus = false; a.hoverZoneKind = 0; refreshWin(a);
}
void suggestImportName(App& a) {
    string base = Store::cleanName(Store::utf8(a.importPreview.file.stem())); if (base.empty()) base = "Imported keys";
    auto exists = [&](const string& n) { for (auto& f : a.ed.store.presets()) if (sameName(f.name, n)) return true; return false; };
    if (exists(base)) base += " keys";
    string candidate = base; for (int i = 2; exists(candidate); i++) candidate = base + " " + std::to_string(i);
    a.presetNameText = w(candidate); a.presetNameMode = 2; a.presetNameTarget.clear();
}
void openPresetName(App& a, int mode, const string& target = "") {
    a.presetNameMode = mode; a.presetNameTarget = w(target);
    if (mode == 1) a.presetNameText = w(target); else if (mode == 0) a.presetNameText = w(a.ed.suggestedPresetName()); else suggestImportName(a);
    a.dlg = App::PresetName; a.searchFocus = false; a.mouseField = -1; a.hoverZoneKind = 0; refreshWin(a);
}
void submitPresetName(App& a) {
    string n = u8(a.presetNameText); bool ok = false;
    if (a.presetNameMode == 1) ok = a.ed.renamePreset(u8(a.presetNameTarget), n);
    else if (a.presetNameMode == 2) ok = a.ed.applyImport(a.importPreview, true, n);
    else ok = a.ed.saveCurrentAsPreset(n);
    if (ok) { a.dlg = App::None; if (a.presetNameMode == 2) { a.page = App::PresetsPage; a.scrollPresets = 0; } refreshWin(a); }
    else { a.dlg = App::Message; a.dlgTitle = a.presetNameMode == 1 ? L"Could not rename the preset" : L"Could not save the preset"; a.dlgBody = w(a.ed.message); refreshWin(a); }
}
void applyMouseField(App& a) {
    if (a.mouseField < 0) return;
    wstring t = a.mouseEditText; for (auto& c : t) if (c == L',') c = L'.';
    wchar_t* end = nullptr; double v = wcstod(t.c_str(), &end);
    bool valid = end != t.c_str() && *end == 0 && std::isfinite(v) && v >= 0.1 && v <= 100.0;
    if (!valid) { a.ed.message = "Enter a number from 0.1 to 100, then press Enter."; a.ed.good = false; refreshWin(a); return; }
    int which = a.mouseField; a.mouseField = -1; a.ed.setMouseSensitivity(which, v); refreshWin(a);
}
void mouseStep(App& a, int which, int way) {
    const auto& n = ViceEditor::mouseNumber(which); double cur = a.ed.numberOption(n.option, n.usual), delta = way * n.step;
    double next = std::round(std::max(0.1, std::min(100.0, cur + delta)) * 10.0) / 10.0; a.ed.setMouseSensitivity(which, next); refreshWin(a);
}
void mouseSlider(App& a, int which, const RECT& r, int mx) {
    int left = r.left + a.S(7), right = r.right - a.S(7);
    double frac = std::max(0.0, std::min(1.0, double(mx - left) / std::max(1, right - left)));
    double v = std::round((0.1 + frac * (ViceEditor::mouseNumber(which).slider - 0.1)) * 10.0) / 10.0; a.ed.setMouseSensitivity(which, v); refreshWin(a);
}
bool handleScrollHit(App& a, HWND hwnd, const wstring& id) {
    if (id.rfind(L"scroll:", 0) != 0) return false;
    if (id.rfind(L"scroll:thumb:", 0) == 0) {
        int kind = _wtoi(id.c_str() + 13); App::Zone* z = zoneByKind(a, kind); if (!z || z->maxScroll <= 0) return true;
        a.dragKind = kind; a.dragStartY = a.my; a.dragStartScroll = a.scrollOf(kind); SetCapture(hwnd); return true;
    }
    if (id.rfind(L"scroll:track:", 0) == 0) {
        int kind = _wtoi(id.c_str() + 13); App::Zone* z = zoneByKind(a, kind); if (!z) return true;
        int& s = a.scrollOf(kind);
        if (a.my < z->thumbTop) s -= z->pageStep; else if (a.my >= z->thumbTop + z->thumbH) s += z->pageStep;
        s = clampInt(s, 0, z->maxScroll); a.hoverZoneKind = kind; refreshWin(a); return true;
    }
    return true;
}
bool dialogClick(App& a, HWND hwnd, const wstring& id) {
    if (id == L"dlg:cancel") { a.dlg = App::None; a.movingKey = false; refreshWin(a); return true; }
    if (id == L"dlg:ok") { a.dlg = App::None; refreshWin(a); return true; }
    if (id == L"dlg:keep" || id == L"dlg:replace") { a.ed.resolveDuplicate(id == L"dlg:replace"); a.dlg = App::None; refreshWin(a); return true; }
    if (id == L"dlg:resetall") { a.ed.resetAll(); a.dlg = App::None; refreshWin(a); return true; }
    if (id == L"dlg:resetaction") { if (a.ed.selectedAction()) a.ed.resetAction(a.ed.selected); a.dlg = App::None; refreshWin(a); return true; }
    if (id == L"dlg:usenow") { if (a.ed.applyImport(a.importPreview, false)) a.dlg = App::None; else { a.dlg = App::Message; a.dlgTitle = L"Import failed"; a.dlgBody = w(a.ed.message); } refreshWin(a); return true; }
    if (id == L"dlg:savepreset") { openPresetName(a, 2); return true; }
    if (id == L"preset:ok") { submitPresetName(a); return true; }
    if (id == L"preset:cancel") { a.dlg = App::None; refreshWin(a); return true; }
    if (id == L"dlg:deletepreset") { string target = u8(a.presetNameTarget); a.ed.deletePreset(target); a.presetNameTarget.clear(); a.dlg = App::None; refreshWin(a); return true; }
    if (id.rfind(L"pick:", 0) == 0) { a.ed.addActionToKey(a.ed.group, a.ed.selectedKey, u8(id.substr(5))); a.dlg = App::None; a.pickerFocus = false; refreshWin(a); return true; }
    (void)hwnd; return false;
}
}  // namespace

LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    App& a = *app;
    switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: paint(hwnd); return 0;
        case WM_SIZE: InvalidateRect(hwnd, nullptr, FALSE); return 0;
        case WM_GETMINMAXINFO: { auto* mm = reinterpret_cast<MINMAXINFO*>(lp); MONITORINFO mi{}; mi.cbSize = sizeof mi;   // never larger than the screen
            LONG w0 = a.S(980), h0 = a.S(680); if (GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi)) { w0 = std::min(w0, mi.rcWork.right - mi.rcWork.left); h0 = std::min(h0, mi.rcWork.bottom - mi.rcWork.top); }
            mm->ptMinTrackSize.x = w0; mm->ptMinTrackSize.y = h0; return 0; }
        case WM_DPICHANGED: {
            a.dpi = HIWORD(wp); a.scale = float(a.dpi) / 96.f; a.makeFonts();
            const RECT* r = reinterpret_cast<const RECT*>(lp); if (r) SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            InvalidateRect(hwnd, nullptr, FALSE); return 0;
        }
        case WM_MOUSEMOVE: {
            a.mx = GET_X_LPARAM(lp); a.my = GET_Y_LPARAM(lp);
            if (a.dragKind) {
                if (App::Zone* z = zoneByKind(a, a.dragKind)) {
                    int travel = std::max(1, z->trackH - z->thumbH); int& s = a.scrollOf(a.dragKind);
                    s = clampInt(a.dragStartScroll + (a.my - a.dragStartY) * z->maxScroll / travel, 0, z->maxScroll);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
            if (App::Zone* z = zoneAt(a, a.mx, a.my)) a.hoverZoneKind = z->kind;
            { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, hwnd, 0 }; TrackMouseEvent(&t); }
            InvalidateRect(hwnd, nullptr, FALSE); return 0;
        }
        case WM_MOUSELEAVE: if (!a.dragKind) { a.mx = a.my = -1; InvalidateRect(hwnd, nullptr, FALSE); } return 0;
        case WM_CAPTURECHANGED: a.dragKind = 0; return 0;
        case WM_LBUTTONUP: if (a.dragKind) { a.dragKind = 0; ReleaseCapture(); return 0; } break;
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (a.ed.capturing) { captured(a, delta > 0 ? "WheelUp" : "WheelDown"); return 0; }
            POINT p{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) }; ScreenToClient(hwnd, &p);
            App::Zone* z = zoneAt(a, p.x, p.y);
            if (z) {
                int& s = a.scrollOf(z->kind);
                s = clampInt(s - (delta > 0 ? 1 : -1) * z->rowStep * 2, 0, z->maxScroll);
                a.hoverZoneKind = z->kind; InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_SETCURSOR: if (LOWORD(lp) == HTCLIENT) { POINT p{}; GetCursorPos(&p); ScreenToClient(hwnd, &p); const auto* h = hotAt(a, p.x, p.y); if (h) { SetCursor(LoadCursor(nullptr, h->cursor == 1 ? IDC_IBEAM : IDC_HAND)); return TRUE; } } break;
        case WM_LBUTTONDOWN: {
            a.mx = GET_X_LPARAM(lp); a.my = GET_Y_LPARAM(lp);
            if (a.ed.capturing) { captured(a, "Mouse1"); return 0; }
            const App::Hot* hh = hotAt(a, a.mx, a.my);
            if (hh) {
                if (hh->id.rfind(L"scroll:", 0) == 0) { handleScrollHit(a, hwnd, hh->id); return 0; }
                if (a.dlg != App::None) { dialogClick(a, hwnd, hh->id); return 0; }
                if (a.movingKey) {
                    if (hh->id.rfind(L"vk:", 0) == 0) { chooseKey(a, u8(hh->id.substr(3)), true); return 0; }
                    a.movingKey = false; a.ed.message = "Move cancelled. Nothing changed."; a.ed.good = true;
                }
                wstring id = hh->id;
                if (id == L"search") { a.searchFocus = true; a.mouseField = -1; refreshWin(a); return 0; }
                if (id == L"nav:actions") { a.page = App::Actions; a.searchFocus = false; a.mouseField = -1; refreshWin(a); return 0; }
                if (id == L"nav:keys") { a.page = App::KeysPage; a.searchFocus = false; a.mouseField = -1; refreshWin(a); return 0; }
                if (id == L"page:presets") { a.page = App::PresetsPage; a.searchFocus = false; a.mouseField = -1; refreshWin(a); return 0; }
                if (id == L"page:mouse") { a.page = App::MousePage; a.searchFocus = false; refreshWin(a); return 0; }
                if (id == L"save") { a.searchFocus = false; if (!a.ed.save() && !a.ed.good) showMessage(a, L"Could not save", w(a.ed.message)); refreshWin(a); return 0; }
                if (id == L"saveas") { wstring f; if (pickFile(hwnd, true, f, L"Save ViceKeys keys as")) { if (!a.ed.saveAs(fs::path(f)) && !a.ed.good) showMessage(a, L"Could not save", w(a.ed.message)); } refreshWin(a); return 0; }
                if (id == L"import") { openImport(a, hwnd); return 0; }
                if (id == L"export") { wstring f; if (pickFile(hwnd, true, f, L"Export ViceKeys keys", L"ViceKeys-export.ini")) { if (!a.ed.exportFile(fs::path(f)) && !a.ed.good) showMessage(a, L"Could not export", w(a.ed.message)); } refreshWin(a); return 0; }
                if (id == L"undo") { a.searchFocus = false; a.pickerFocus = false; a.mouseField = -1; a.movingKey = false; a.ed.undo(); refreshWin(a); return 0; }
                if (id == L"redo") { a.searchFocus = false; a.pickerFocus = false; a.mouseField = -1; a.movingKey = false; a.ed.redo(); refreshWin(a); return 0; }
                if (id == L"resetall") { a.dlg = App::ResetAll; refreshWin(a); return 0; }
                if (id == L"resetaction") { if (a.ed.selectedAction()) { a.dlg = App::ResetAction; refreshWin(a); } return 0; }
                if (id.rfind(L"group:", 0) == 0) { a.ed.selectGroup(u8(id.substr(6))); a.searchFocus = false; a.mouseField = -1; a.movingKey = false; a.scrollActions = 0; a.scrollKeys = 0; refreshWin(a); return 0; }
                if (id.rfind(L"act:", 0) == 0) { a.ed.selectAction(u8(id.substr(4))); refreshWin(a); return 0; }
                if (id.rfind(L"searchhit:", 0) == 0) { wstring rest = id.substr(10); size_t c = rest.find(L':'); if (c != wstring::npos) { SearchHit hit; hit.group = u8(rest.substr(0, c)); hit.action = u8(rest.substr(c + 1)); a.ed.selectSearchHit(hit); a.scrollActions = 0; a.searchFocus = false; } refreshWin(a); return 0; }
                if (id.rfind(L"rm:", 0) == 0) { wstring rest = id.substr(3); size_t c = rest.find(L'|'); if (c != wstring::npos) a.ed.removeKey(u8(rest.substr(0, c)), u8(rest.substr(c + 1))); refreshWin(a); return 0; }
                if (id == L"addkey") { if (a.ed.startCapture()) a.searchFocus = false; refreshWin(a); return 0; }
                if (id.rfind(L"vk:", 0) == 0) { chooseKey(a, u8(id.substr(3)), true); return 0; }
                if (id == L"key:addaction") { openAddAction(a); return 0; }
                if (id == L"key:move") { if (a.movingKey) { a.movingKey = false; a.ed.message = "Move cancelled. Nothing changed."; a.ed.good = true; refreshWin(a); } else beginMove(a); return 0; }
                if (id == L"key:unbind") { a.movingKey = false; a.ed.unbindKey(a.ed.group, a.ed.selectedKey); refreshWin(a); return 0; }
                if (id == L"key:reset") { a.movingKey = false; a.ed.resetKey(a.ed.group, a.ed.selectedKey); refreshWin(a); return 0; }
                if (id.rfind(L"keyrm:", 0) == 0) { a.ed.removeActionFromKey(a.ed.group, a.ed.selectedKey, u8(id.substr(6))); refreshWin(a); return 0; }
                if (id.rfind(L"keyact:", 0) == 0) { a.ed.selectAction(u8(id.substr(7))); a.page = App::Actions; a.scrollActions = 0; refreshWin(a); return 0; }
                if (id == L"preset:savecurrent") { openPresetName(a, 0); return 0; }
                if (id == L"preset:import") { openImport(a, hwnd); return 0; }
                if (id.rfind(L"preset:use:", 0) == 0) { a.ed.usePreset(u8(id.substr(11))); refreshWin(a); return 0; }
                if (id.rfind(L"preset:rename:", 0) == 0) { openPresetName(a, 1, u8(id.substr(14))); return 0; }
                if (id.rfind(L"preset:export:", 0) == 0) { string name = u8(id.substr(14)); wstring def = w(Store::cleanName(name) + ".ini"), f; if (pickFile(hwnd, true, f, L"Export preset as", def.c_str())) a.ed.exportPreset(name, fs::path(f)); refreshWin(a); return 0; }
                if (id.rfind(L"preset:delete:", 0) == 0) { a.presetNameTarget = w(u8(id.substr(14))); a.dlg = App::DeletePreset; refreshWin(a); return 0; }
                if (id.rfind(L"mouse:dec:", 0) == 0) { mouseStep(a, id.back() - L'0', -1); return 0; }
                if (id.rfind(L"mouse:inc:", 0) == 0) { mouseStep(a, id.back() - L'0', 1); return 0; }
                if (id.rfind(L"mouse:value:", 0) == 0) { a.mouseField = id.back() - L'0'; { const auto& n = ViceEditor::mouseNumber(a.mouseField); a.mouseEditText = wnum(a.ed.numberOption(n.option, n.usual)); } a.searchFocus = false; refreshWin(a); return 0; }
                if (id.rfind(L"mouse:slider:", 0) == 0) { mouseSlider(a, id.back() - L'0', hh->r, a.mx); return 0; }
                if (id == L"mouse:invert:off") { a.ed.setInvertY(false); refreshWin(a); return 0; }
                if (id == L"mouse:invert:on") { a.ed.setInvertY(true); refreshWin(a); return 0; }
                if (id == L"picker:search") { a.pickerFocus = true; refreshWin(a); return 0; }
                refreshWin(a); return 0;
            }
            if (a.dlg != App::None) return 0;
            if (a.movingKey) { a.movingKey = false; a.ed.message = "Move cancelled. Nothing changed."; a.ed.good = true; }
            a.searchFocus = false; refreshWin(a); return 0;
        }
        case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_XBUTTONDOWN: {
            const char* key = msg == WM_RBUTTONDOWN ? "Mouse2" : msg == WM_MBUTTONDOWN ? "Mouse3" : (GET_XBUTTON_WPARAM(wp) == XBUTTON1 ? "Mouse4" : "Mouse5");
            if (a.ed.capturing) { captured(a, key); return 0; }
            if (a.dlg == App::None && !a.movingKey && (a.page == App::KeysPage || a.page == App::Actions) && !a.searchFocus && a.mouseField < 0) { a.page = App::KeysPage; chooseKey(a, key, true); return 0; }
            break;
        }
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            if (lp & (1 << 30)) return 0;
            int vk = int(wp);
            if (a.ed.capturing) { if (vk == VK_ESCAPE) { a.ed.cancelCapture(); refreshWin(a); return 0; } std::string k = keys::identify(vk, (lp >> 16) & 0xFF, (lp & (1 << 24)) != 0); if (!k.empty()) captured(a, k); return 0; }
            if (a.dlg == App::PresetName) {
                if (vk == VK_RETURN) submitPresetName(a);
                else if (vk == VK_ESCAPE) { a.dlg = App::None; refreshWin(a); }
                else if (vk == VK_BACK) { dropLastW(a.presetNameText); refreshWin(a); }
                return 0;
            }
            if (a.dlg == App::AddAction) {
                if (scrollKey(a, vk)) { refreshWin(a); return 0; }
                if (vk == VK_ESCAPE) { a.dlg = App::None; refreshWin(a); }
                else if (vk == VK_RETURN) { auto list = pickerActions(a); if (!list.empty()) { a.ed.addActionToKey(a.ed.group, a.ed.selectedKey, list.front()->name); a.dlg = App::None; refreshWin(a); } }
                else if (vk == VK_BACK) { dropLastUtf8(a.pickerQuery); a.scrollPicker = 0; refreshWin(a); }
                return 0;
            }
            if (a.dlg != App::None) {
                if (a.dlg == App::ImportDlg && scrollKey(a, vk)) { refreshWin(a); return 0; }
                if (vk == VK_ESCAPE && a.dlg != App::Message) { a.dlg = App::None; refreshWin(a); }
                else if (vk == VK_RETURN) { if (a.dlg == App::Message) dialogClick(a, hwnd, L"dlg:ok"); else if (a.dlg == App::Duplicate) dialogClick(a, hwnd, L"dlg:keep"); }
                return 0;
            }
            if (a.mouseField >= 0) {
                if (vk == VK_RETURN) applyMouseField(a);
                else if (vk == VK_ESCAPE) { a.mouseField = -1; refreshWin(a); return 0; }
                else if (vk == VK_BACK) { if (!a.mouseEditText.empty()) a.mouseEditText.pop_back(); refreshWin(a); return 0; }
                else if (scrollKey(a, vk)) refreshWin(a);
                return 0;
            }
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0, shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (ctrl && vk == 'Z') { if (shift) a.ed.redo(); else a.ed.undo(); refreshWin(a); return 0; }
            if (ctrl && vk == 'Y') { a.ed.redo(); refreshWin(a); return 0; }
            if (ctrl && vk == 'S') { if (!a.ed.save() && !a.ed.good) showMessage(a, L"Could not save", w(a.ed.message)); refreshWin(a); return 0; }
            if (scrollKey(a, vk)) { refreshWin(a); return 0; }
            if (a.searchFocus) {
                if (vk == VK_BACK) { searchBack(a); return 0; }
                if (vk == VK_ESCAPE) { if (!a.ed.query.empty()) { a.ed.setQuery(""); refreshWin(a); } else { a.searchFocus = false; refreshWin(a); } return 0; }
                if (vk == VK_RETURN && !a.ed.searchResults.empty()) { a.ed.selectSearchHit(a.ed.searchResults.front()); a.scrollActions = 0; a.searchFocus = false; refreshWin(a); return 0; }
                return 0;
            }
            if (a.page == App::KeysPage) {
                if (vk == VK_ESCAPE) { if (a.movingKey) { a.movingKey = false; a.ed.message = "Move cancelled. Nothing changed."; a.ed.good = true; refreshWin(a); } return 0; }
                std::string k = keys::identify(vk, (lp >> 16) & 0xFF, (lp & (1 << 24)) != 0); if (!k.empty()) { chooseKey(a, k); return 0; }
            }
            if (vk == VK_ESCAPE) { a.searchFocus = false; refreshWin(a); return 0; }
            break;
        }
        case WM_CHAR: {
            wchar_t ch = wchar_t(wp);
            if (a.dlg == App::PresetName) { if (ch >= 32 && ch != 127) { a.presetNameText += ch; refreshWin(a); } return 0; }
            if (a.dlg == App::AddAction) { if (ch >= 32 && ch != 127) { a.pickerQuery += u8(wstring(1, ch)); a.scrollPicker = 0; refreshWin(a); } return 0; }
            if (a.mouseField >= 0) { if ((ch >= L'0' && ch <= L'9') || ch == L'.') { if (a.mouseEditText.size() < 8) a.mouseEditText += ch; refreshWin(a); } return 0; }
            if (a.searchFocus && !a.ed.capturing) { if (ch >= 32 && ch != 127 && a.page == App::Actions) searchChar(a, ch); return 0; }
            break;
        }
        case WM_CLOSE: {
            if (a.ed.unsaved()) {
                int r = MessageBoxW(hwnd, L"You have unsaved changes. Save them before closing?", APP, MB_ICONWARNING | MB_YESNOCANCEL | MB_DEFBUTTON1);
                if (r == IDCANCEL) return 0;
                if (r == IDYES) { if (!a.ed.save()) { showMessage(a, L"Could not save", w(a.ed.message)); return 0; } }
            }
            saveWindow(a); DestroyWindow(hwnd); return 0;
        }
        case WM_DESTROY: saveWindow(a); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
