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
    BAD = RGB(255, 160, 140), DARK = RGB(22, 19, 15), REDBACK = RGB(85, 38, 31), WELL = RGB(15, 17, 20), KEYBG = RGB(37, 40, 45);
const wchar_t* APP = L"ViceKeys";
const wchar_t* FILTER = L"ViceKeys key files (*.ini)\0*.ini\0All files (*.*)\0*.*\0";

wstring w(const std::string& s) { if (s.empty()) return L""; int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0); wstring o(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &o[0], n); return o; }
std::string u8(const wstring& s) { if (s.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr); std::string o(n, 0); WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), &o[0], n, nullptr, nullptr); return o; }
wstring wnum(double v, int decimals = 1) { wchar_t b[64]; swprintf(b, 64, L"%.*f", decimals, v); return b; }
void dropLastUtf8(std::string& s) { while (!s.empty()) { unsigned char c = s.back(); s.pop_back(); if ((c & 0xC0) != 0x80) break; } }
void dropLastW(wstring& s) { if (s.empty()) return; wchar_t c = s.back(); s.pop_back(); if ((c & 0xFC00) == 0xDC00 && !s.empty() && (s.back() & 0xFC00) == 0xD800) s.pop_back(); }
bool existsFolder(const fs::path& p) { std::error_code e; return fs::is_directory(p, e); }
bool existsFile(const fs::path& p) { std::error_code e; return fs::is_regular_file(p, e); }
bool sameName(const string& a, const string& b) { return core::upper(a) == core::upper(b); }

struct K { std::string name, cap; float x, y, w, h; };
const std::vector<K>& keyboard() {
    static const std::vector<K> keys = [] {
        std::vector<K> o;
        struct I { const char* n; const char* c = nullptr; float w = 40; };
        auto row = [&](float x, float y, std::initializer_list<I> l) { for (auto& k : l) { if (*k.n == '+') { x += k.w; continue; } o.push_back({k.n, k.c ? k.c : k.n, x, y, k.w, 40}); x += k.w + 4; } };
        row(0, 0, {{"Esc"}, {"+", "", 44}, {"F1"}, {"F2"}, {"F3"}, {"F4"}, {"+", "", 22}, {"F5"}, {"F6"}, {"F7"}, {"F8"}, {"+", "", 22}, {"F9"}, {"F10"}, {"F11"}, {"F12"}});
        row(0, 52, {{"Grave", "`"}, {"1"}, {"2"}, {"3"}, {"4"}, {"5"}, {"6"}, {"7"}, {"8"}, {"9"}, {"0"}, {"Minus", "-"}, {"Equals", "="}, {"Backspace", "Backspace", 84}});
        row(0, 96, {{"Tab", "Tab", 62}, {"Q"}, {"W"}, {"E"}, {"R"}, {"T"}, {"Y"}, {"U"}, {"I"}, {"O"}, {"P"}, {"LBracket", "["}, {"RBracket", "]"}, {"Backslash", "\\", 62}});
        row(0, 140, {{"CapsLock", "Caps", 73}, {"A"}, {"S"}, {"D"}, {"F"}, {"G"}, {"H"}, {"J"}, {"K"}, {"L"}, {"Semicolon", ";"}, {"Quote", "'"}, {"Enter", "Enter", 95}});
        row(0, 184, {{"LShift", "Shift", 95}, {"Z"}, {"X"}, {"C"}, {"V"}, {"B"}, {"N"}, {"M"}, {"Comma", ","}, {"Period", "."}, {"Slash", "/"}, {"RShift", "Shift", 117}});
        row(0, 228, {{"LCtrl", "Ctrl", 62}, {"LWin", "Win"}, {"LAlt", "Alt", 51}, {"Space", "Space", 282}, {"RAlt", "Alt", 51}, {"RWin", "Win"}, {"Menu", "Menu", 44}, {"RCtrl", "Ctrl", 54}});
        row(672, 0, {{"PrintScreen", "PrtSc"}, {"ScrollLock", "ScrLk"}, {"Pause"}}); row(672, 52, {{"Insert", "Ins"}, {"Home"}, {"PageUp", "PgUp"}}); row(672, 96, {{"Delete", "Del"}, {"End"}, {"PageDown", "PgDn"}});
        row(716, 184, {{"Up", "\u2191"}}); row(672, 228, {{"Left", "\u2190"}, {"Down", "\u2193"}, {"Right", "\u2192"}});
        row(816, 52, {{"NumLock", "NumLk"}, {"NumDiv", "/"}, {"NumMul", "*"}, {"NumSub", "-"}});
        row(816, 96, {{"Num7", "7"}, {"Num8", "8"}, {"Num9", "9"}}); row(816, 140, {{"Num4", "4"}, {"Num5", "5"}, {"Num6", "6"}});
        row(816, 184, {{"Num1", "1"}, {"Num2", "2"}, {"Num3", "3"}}); row(816, 228, {{"Num0", "0", 84}, {"NumDecimal", "."}});
        o.push_back({"NumAdd", "+", 948, 96, 40, 84}); o.push_back({"NumEnter", "Enter", 948, 184, 40, 84});
        return o;
    }();
    return keys;
}

struct App {
    ViceEditor ed;
    HWND hwnd = nullptr;
    int W = 1240, H = 840, mx = -1, my = -1;
    float scale = 1.f, lastScale = 1.f;
    HBRUSH bgBrush = nullptr;
    HFONT regular = nullptr, semibold = nullptr, bold = nullptr, small = nullptr, smallBold = nullptr, tiny = nullptr, tinyBold = nullptr, heading = nullptr, mono = nullptr;
    struct Hot { RECT r{}; std::wstring id; int cursor = 0; };   // cursor 0 hand, 1 text
    std::vector<Hot> hots;
    enum Page { Actions, KeysPage, PresetsPage, MousePage } page = Actions;
    RECT listRect{}, scrollRect{};
    int scrollKind = 0, scrollMax = 0;
    int scrollActions = 0, scrollKeys = 0, scrollPresets = 0, scrollPicker = 0, scrollProblem = 0;
    bool searchFocus = false, pickerFocus = false, movingKey = false;
    string movingFrom, pickerQuery;
    enum Dlg { None, Duplicate, ResetAll, ResetAction, ImportDlg, Message, PresetName, DeletePreset, AddAction } dlg = None;
    wstring dlgTitle, dlgBody, presetNameText, presetNameTarget;
    int presetNameMode = 0; // 0 save current, 1 rename, 2 save imported preview
    ImportPreview importPreview;
    int mouseField = -1; // -1 none, 0 mouse sensitivity, 1 aim sensitivity
    wstring mouseEditText;

    int S(float v) const { return std::max(1, int(std::lround(v * scale))); }
    RECT R(float x, float y, float w, float h) const { return RECT{ S(x), S(y), S(x + w), S(y + h) }; }
    bool inside(const RECT& r) const { return mx >= r.left && mx < r.right && my >= r.top && my < r.bottom; }
    void makeFonts() {
        auto mk = [&](int px, int weight, const wchar_t* face) { return CreateFontW(-S(float(px)), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face); };
        auto drop = [](HFONT& f) { if (f) { DeleteObject(f); f = nullptr; } };
        drop(regular); drop(semibold); drop(bold); drop(small); drop(smallBold); drop(tiny); drop(tinyBold); drop(heading); drop(mono);
        regular = mk(14, FW_NORMAL, L"Segoe UI"); semibold = mk(14, FW_SEMIBOLD, L"Segoe UI Semibold");
        bold = mk(25, FW_BOLD, L"Bahnschrift"); heading = mk(19, FW_SEMIBOLD, L"Bahnschrift");
        small = mk(12, FW_NORMAL, L"Segoe UI"); smallBold = mk(12, FW_SEMIBOLD, L"Segoe UI Semibold");
        tiny = mk(10, FW_NORMAL, L"Segoe UI"); tinyBold = mk(10, FW_SEMIBOLD, L"Segoe UI Semibold");
        mono = mk(14, FW_SEMIBOLD, L"Consolas");
        lastScale = scale;
    }
    void dropFonts() { HFONT* all[] = {&regular, &semibold, &bold, &small, &smallBold, &tiny, &tinyBold, &heading, &mono}; for (auto* p : all) if (*p) { DeleteObject(*p); *p = nullptr; } }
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
void addHot(App& a, const RECT& r, const wstring& id, int cursor = 0) { a.hots.push_back({ r, id, cursor }); }
void button(HDC dc, App& a, float x, float y, float w, float h, const wstring& text, const wstring& id, bool primary = false, bool enabled = true, bool danger = false) {
    RECT r = a.R(x, y, w, h); bool hover = enabled && a.inside(r);
    roundBox(dc, r, !enabled ? CARD : primary ? (hover ? RGB(255, 148, 96) : ORANGE) : danger ? (hover ? REDBACK : RAISED) : (hover ? HOVER : RAISED),
             !enabled ? EDGE : primary ? ORANGE : danger ? RGB(120, 65, 55) : (hover ? ORANGE_LIGHT : EDGE), a.S(h * 0.28f));
    label(dc, text, r, !enabled ? DIM : (primary ? DARK : danger ? BAD : INK), a.semibold, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
    if (enabled) addHot(a, r, id, 0);
}
void smallButton(HDC dc, App& a, const RECT& r, const wstring& text, const wstring& id, bool primary = false, bool enabled = true, bool danger = false) {
    bool hover = enabled && a.inside(r);
    roundBox(dc, r, !enabled ? CARD : primary ? (hover ? RGB(255, 148, 96) : ORANGE) : danger ? (hover ? REDBACK : RAISED) : (hover ? HOVER : RAISED),
             !enabled ? EDGE : primary ? ORANGE : danger ? RGB(120, 65, 55) : (hover ? ORANGE_LIGHT : EDGE), a.S(9));
    label(dc, text, r, !enabled ? DIM : (primary ? DARK : danger ? BAD : INK), a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
    if (enabled) addHot(a, r, id, 0);
}
void field(HDC dc, App& a, const RECT& r, const wstring& text, const wstring& hint, bool focused, const wstring& id) {
    roundBox(dc, r, RGB(20, 22, 25), focused ? ORANGE : EDGE, a.S(10));
    RECT inner{r.left + a.S(12), r.top, r.right - a.S(12), r.bottom};
    label(dc, text.empty() && !focused ? hint : text + (focused ? L"|" : L""), inner, text.empty() && !focused ? DIM : INK, a.regular, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    addHot(a, r, id, 1);
}
void hline(HDC dc, const RECT& r, COLORREF c) { int y = (r.top + r.bottom) / 2; fillRect(dc, RECT{r.left, y, r.right, y + 1}, c); }
void scrollBar(HDC dc, App& a, const RECT& lr, int contentH, int scrollPx, int viewH) {
    if (contentH <= viewH) return;
    int trackH = viewH - 8; int thumbH = std::max(a.S(28), trackH * viewH / std::max(1, contentH)); int thumbY = lr.top + 4 + (trackH - thumbH) * scrollPx / std::max(1, contentH - viewH);
    RECT tr{ lr.right - a.S(6), lr.top + 4, lr.right - a.S(2), lr.bottom - 4 }; roundBox(dc, tr, WELL, WELL, a.S(2));
    RECT th2{ tr.left, thumbY, tr.right, thumbY + thumbH }; roundBox(dc, th2, ORANGE, ORANGE, a.S(2));
}
void setScroll(App& a, const RECT& r, int kind, int maxPx) { a.scrollRect = r; a.scrollKind = kind; a.scrollMax = std::max(0, maxPx); }

void dialogCard(HDC dc, App& a, int W, int H);
void draw(HDC dc, App& a, int W, int H);
void paint(HWND hwnd) {
    PAINTSTRUCT ps; HDC dc0 = BeginPaint(hwnd, &ps); RECT rc{}; GetClientRect(hwnd, &rc);
    App& a = *app; a.W = rc.right; a.H = rc.bottom;
    typedef UINT(WINAPI* DpiFn)(HWND); static DpiFn dpiFn = reinterpret_cast<DpiFn>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow")));
    UINT dpi = dpiFn ? dpiFn(hwnd) : 96; a.scale = float(dpi) / 96.f; if (std::fabs(a.scale - a.lastScale) > 0.001f || !a.regular) a.makeFonts();
    HDC mem = CreateCompatibleDC(dc0); HBITMAP bmp = CreateCompatibleBitmap(dc0, std::max(1, a.W), std::max(1, a.H)); auto old = SelectObject(mem, bmp);
    a.hots.clear(); draw(mem, a, a.W, a.H);
    BitBlt(dc0, 0, 0, a.W, a.H, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old); DeleteObject(bmp); DeleteDC(mem); EndPaint(hwnd, &ps);
}

void drawPageStrip(HDC dc, App& a, float x, float y, float w, float h) {
    roundBox(dc, a.R(x, y, w, h), CARD, EDGE, a.S(12));
    label(dc, L"PAGE", a.R(x + 14, y, 46, h), DIM, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    float sw = 202, sx = x + 58, sy = y + 6, sh = h - 12;
    RECT seg = a.R(sx, sy, sw, sh); roundBox(dc, seg, WELL, EDGE, a.S(10));
    auto segBtn = [&](const wchar_t* text, const wchar_t* id, bool on, float bx, float bw) {
        RECT r = a.R(bx, sy + 3, bw, sh - 6); bool hov = a.inside(r);
        roundBox(dc, r, on ? ORANGE : (hov ? RAISED : WELL), on ? ORANGE : (hov ? EDGE : WELL), a.S(8));
        label(dc, text, r, on ? DARK : SOFT, on ? a.semibold : a.regular, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        addHot(a, r, id, 0);
    };
    segBtn(L"Actions", L"nav:actions", a.page == App::Actions, sx + 3, 96);
    segBtn(L"Keys", L"nav:keys", a.page == App::KeysPage, sx + 101, 96);
    float px = sx + sw + 10;
    auto tab = [&](const wchar_t* text, const wchar_t* id, bool on, float bw) {
        RECT r = a.R(px, sy, bw, sh); bool hov = a.inside(r);
        roundBox(dc, r, on ? HOVER : (hov ? RAISED : CARD), on ? ORANGE : (hov ? ORANGE_LIGHT : EDGE), a.S(10));
        label(dc, text, r, on ? ORANGE_LIGHT : INK, on ? a.semibold : a.regular, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        addHot(a, r, id, 0); px += bw + 8;
    };
    tab(L"Presets", L"page:presets", a.page == App::PresetsPage, 92);
    tab(L"Mouse settings", L"page:mouse", a.page == App::MousePage, 138);
}

void drawActionsPage(HDC dc, App& a, float margin, float bodyY, float bodyH, float bodyW) {
    float sideW = std::max(176.f, std::min(216.f, bodyW * 0.18f)), gap = 12.f;
    float rest = bodyW - sideW - gap * 2; float listW = std::max(300.f, std::min(440.f, rest * 0.43f));
    float listX = margin + sideW + gap, detailX = listX + listW + gap, detailW = bodyW - sideW - gap * 2 - listW;
    RECT side = a.R(margin, bodyY, sideW, bodyH); roundBox(dc, side, CARD, EDGE, a.S(12));
    label(dc, L"GROUPS", a.R(margin + 16, bodyY + 12, sideW - 32, 18), DIM, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    float gy = bodyY + 40, gh = std::min(34.f, (bodyH - 52.f) / 11.f - 4.f); if (gh < 24) gh = 24;
    for (auto gid : ViceEditor::groupIds()) {
        const GroupView* g = nullptr; for (auto& v : a.ed.views) if (v.id == gid) g = &v; if (!g) continue;
        RECT r = a.R(margin + 10, gy, sideW - 20, gh); bool hov = a.inside(r), on = a.ed.group == gid;
        if (on) roundBox(dc, r, HOVER, ORANGE, a.S(8)); else if (hov) roundBox(dc, r, RAISED, EDGE, a.S(8));
        if (on) { RECT dot = a.R(margin + 18, gy + gh * 0.5f - 3, 6, 6); roundBox(dc, dot, ORANGE, ORANGE, a.S(3)); }
        label(dc, w(g->title), RECT{ r.left + a.S(30), r.top, r.right - a.S(8), r.bottom }, on ? INK : SOFT, on ? a.semibold : a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        addHot(a, r, L"group:" + w(gid)); gy += gh + 4;
    }

    RECT listCard = a.R(listX, bodyY, listW, bodyH); roundBox(dc, listCard, CARD, EDGE, a.S(12));
    const GroupView* cg = a.ed.currentGroup(); bool searching = !a.ed.query.empty();
    wstring heading = searching ? wstring(L"Search") : (cg ? w(cg->title) : L"Actions");
    label(dc, heading, a.R(listX + 16, bodyY + 12, listW - 100, 28), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    wstring countText = searching ? std::to_wstring(a.ed.searchResults.size()) + L" results" : (cg ? std::to_wstring(cg->actions.size()) + L" actions" : L"");
    label(dc, countText, a.R(listX + listW - 132, bodyY + 16, 116, 20), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    a.listRect = a.R(listX + 8, bodyY + 48, listW - 16, bodyH - 58);

    struct Entry { bool header = false, advanced = false; wstring text; const ActionView* av = nullptr; const SearchHit* hit = nullptr; };
    vector<Entry> entries; bool addedCommon = false, addedAdvanced = false;
    auto addHeader = [&](bool adv) { Entry e; e.header = true; e.advanced = adv; e.text = adv ? L"ADVANCED" : L"COMMON"; entries.push_back(e); };
    if (searching) {
        for (auto& hit : a.ed.searchResults) {
            bool adv = ViceEditor::commonRank(hit.action) < 0;
            if (!adv && !addedCommon) { addHeader(false); addedCommon = true; }
            if (adv && !addedAdvanced) { addHeader(true); addedAdvanced = true; }
            Entry e; e.advanced = adv; e.hit = &hit; entries.push_back(e);
        }
    } else if (cg) {
        for (auto& av : cg->actions) {
            bool adv = ViceEditor::commonRank(av.name) < 0;
            if (!adv && !addedCommon) { addHeader(false); addedCommon = true; }
            if (adv && !addedAdvanced) { addHeader(true); addedAdvanced = true; }
            Entry e; e.advanced = adv; e.av = &av; entries.push_back(e);
        }
    }
    int totalH = 0; for (auto& e : entries) totalH += a.S(e.header ? 27 : 54);
    int viewH = a.listRect.bottom - a.listRect.top; a.scrollMax = std::max(0, totalH - viewH); a.scrollActions = std::max(0, std::min(a.scrollActions, a.scrollMax));
    if (!entries.empty()) setScroll(a, a.listRect, 1, a.scrollMax);
    int y = a.listRect.top - a.scrollActions;
    HRGN clip = CreateRectRgn(a.listRect.left, a.listRect.top, a.listRect.right, a.listRect.bottom); SelectClipRgn(dc, clip);
    for (auto& e : entries) {
        int eh = a.S(e.header ? 27 : 54);
        if (y + eh <= a.listRect.top) { y += eh; continue; } if (y >= a.listRect.bottom) break;
        if (e.header) {
            label(dc, e.text, RECT{ a.listRect.left + a.S(10), y + a.S(4), a.listRect.right - a.S(10), y + eh - a.S(2) }, e.advanced ? ORANGE_LIGHT : ORANGE, a.tinyBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        } else {
            RECT r{ a.listRect.left, y + a.S(2), a.listRect.right, y + eh - a.S(2) }; bool hov = a.inside(r);
            if (e.hit) {
                auto& hit = *e.hit; bool on = a.ed.selected == hit.action && a.ed.group == hit.group;
                roundBox(dc, r, on ? HOVER : (hov ? RAISED : CARD), on ? ORANGE : (hov ? EDGE : CARD), a.S(9));
                RECT a1{r.left + a.S(14), r.top + a.S(5), r.right - a.S(12), r.top + a.S(29)}; label(dc, w(hit.label), a1, INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
                wstring groupTitle; for (auto& g : a.ed.views) if (g.id == hit.group) groupTitle = w(g.title);
                RECT a2{ r.left + a.S(14), r.top + a.S(29), r.right - a.S(12), r.bottom - a.S(3) };
                label(dc, groupTitle + L"  ·  " + (hit.keys.empty() ? wstring(L"No key") : w(hit.keys)), a2, hit.keys.empty() ? DIM : SOFT, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
                addHot(a, r, L"searchhit:" + w(hit.group) + L":" + w(hit.action));
            } else if (e.av) {
                auto& av = *e.av; bool on = a.ed.selected == av.name;
                roundBox(dc, r, on ? HOVER : (hov ? RAISED : CARD), on ? ORANGE : (hov ? EDGE : CARD), a.S(9));
                if (on) { RECT bar2{ r.left, r.top + a.S(7), r.left + a.S(3), r.bottom - a.S(7) }; fillRect(dc, bar2, ORANGE); }
                RECT a1{r.left + a.S(14), r.top + a.S(5), r.right - a.S(12), r.top + a.S(29)}; label(dc, w(av.label), a1, INK, on ? a.semibold : a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
                wstring keysText; for (auto& k : av.keys) keysText += (keysText.empty() ? L"" : L"   ·   ") + w(keys::label(k));
                RECT a2{ r.left + a.S(14), r.top + a.S(29), r.right - a.S(12), r.bottom - a.S(3) };
                label(dc, av.keys.empty() ? wstring(L"No key set") : keysText, a2, av.keys.empty() ? DIM : SOFT, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
                addHot(a, r, L"act:" + w(av.name));
            }
        }
        y += eh;
    }
    SelectClipRgn(dc, nullptr); DeleteObject(clip);
    if (entries.empty()) label(dc, searching ? L"No actions or keys match that search." : L"No actions in this group.", RECT{ a.listRect.left + a.S(14), a.listRect.top + a.S(18), a.listRect.right - a.listRect.left - a.S(28), a.S(26) }, DIM, a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    scrollBar(dc, a, a.listRect, totalH, a.scrollActions, viewH);

    RECT detail = a.R(detailX, bodyY, detailW, bodyH); roundBox(dc, detail, CARD, EDGE, a.S(12));
    const ActionView* av = a.ed.selectedAction();
    if (!av) label(dc, L"Pick an action to change its keys.", a.R(detailX + 22, bodyY + 24, detailW - 44, 30), SOFT, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    else {
        float dx = detailX + 22, dw = detailW - 44, dy = bodyY + 20;
        label(dc, w(av->label), a.R(dx, dy, dw, 34), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        wstring groupTitle; for (auto& g : a.ed.views) if (g.id == av->group) groupTitle = w(g.title);
        RECT badge = a.R(dx, dy + 38, std::min(dw, float(labelW(dc, groupTitle, a.smallBold) / a.scale) + 24), 24); roundBox(dc, badge, RAISED, EDGE, a.S(12)); label(dc, groupTitle, badge, ORANGE_LIGHT, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        RECT desc = a.R(dx, dy + 70, dw, 50); label(dc, w(av->description), desc, SOFT, a.small, DT_WORDBREAK | DT_LEFT | DT_TOP | DT_EDITCONTROL);
        float ky = dy + 126; label(dc, L"KEYS FOR THIS ACTION", a.R(dx, ky, dw, 20), DIM, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        float buttonY = bodyY + bodyH - 96;
        float cy = ky + 30, cx = dx; float rowLimit = dx + dw;
        for (auto& k : av->keys) {
            wstring kl = w(keys::label(k)); int tw = labelW(dc, kl, a.semibold); float cw = float(tw) / a.scale + 48;
            if (cx + cw > rowLimit && cx > dx) { cx = dx; cy += 42; }
            if (cy + 34 > buttonY - 8) break;
            RECT chip = a.R(cx, cy, cw, 34); bool hov = a.inside(chip); roundBox(dc, chip, hov ? HOVER : RAISED, hov ? ORANGE_LIGHT : EDGE, a.S(9));
            RECT kr{chip.left + a.S(10), chip.top, chip.right - a.S(30), chip.bottom}; label(dc, kl, kr, INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            RECT xr{chip.right - a.S(28), chip.top + a.S(2), chip.right - a.S(2), chip.bottom - a.S(2)}; label(dc, L"×", xr, SOFT, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
            addHot(a, xr, L"rm:" + w(av->name) + L"|" + w(k));
            cx += cw + 8;
        }
        if (av->keys.empty()) label(dc, L"No key set. Click Add key and press the key you want.", a.R(dx, cy, dw, 32), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        button(dc, a, dx, buttonY, 132, 38, a.ed.capturing ? L"Press a key…" : L"Add key", L"addkey", true, true);
        button(dc, a, dx + 144, buttonY, 142, 38, L"Reset action", L"resetaction", false, true);
        label(dc, L"Add as many keys as you like. If a key is already used, choose Keep both or move this action.", a.R(dx, buttonY + 45, dw, 44), DIM, a.small, DT_WORDBREAK | DT_LEFT | DT_TOP | DT_EDITCONTROL);
    }
}

void mouseKeyLegend(HDC dc, App& a, const RECT& r, const wchar_t* text, const string& key, bool on) {
    bool hov = a.inside(r);
    roundBox(dc, r, on ? ORANGE : (hov ? HOVER : RAISED), on ? ORANGE : (hov ? ORANGE_LIGHT : EDGE), a.S(8));
    label(dc, text, RECT{ r.left + a.S(10), r.top, r.right - a.S(44), r.bottom }, on ? DARK : INK, on ? a.smallBold : a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    int n = int(a.ed.keyActions(a.ed.group, key, a.ed.doc).size()); wstring ct = std::to_wstring(n);
    label(dc, ct, RECT{ r.right - a.S(42), r.top, r.right - a.S(8), r.bottom }, on ? DARK : DIM, a.tinyBold, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    addHot(a, r, L"vk:" + w(key));
}
void drawKeysPage(HDC dc, App& a, float margin, float bodyY, float bodyH, float bodyW) {
    const GroupView* cg = a.ed.currentGroup();
    // Group strip.
    roundBox(dc, a.R(margin, bodyY, bodyW, 42), CARD, EDGE, a.S(12));
    label(dc, L"GROUP", a.R(margin + 14, bodyY, 48, 42), DIM, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    float gx = margin + 62, gwAvailable = bodyW - 74, gTotal = 0; vector<std::pair<const GroupView*, float>> gws;
    for (auto& gid : ViceEditor::groupIds()) {
        const GroupView* g = nullptr; for (auto& v : a.ed.views) if (v.id == gid) g = &v; if (!g) continue;
        float tw = float(labelW(dc, w(g->title), a.smallBold)) / a.scale + 22; gws.push_back({g, tw}); gTotal += tw + 6;
    }
    if (gTotal > 0 && gTotal - 6 > gwAvailable) { float k = (gwAvailable + 6) / gTotal; for (auto& p : gws) p.second *= k; }
    for (auto& p : gws) {
        RECT r = a.R(gx, bodyY + 7, p.second, 28); bool on = a.ed.group == p.first->id, hov = a.inside(r);
        roundBox(dc, r, on ? ORANGE : (hov ? HOVER : RAISED), on ? ORANGE : (hov ? ORANGE_LIGHT : EDGE), a.S(8));
        label(dc, w(p.first->title), r, on ? DARK : (hov ? INK : SOFT), on ? a.smallBold : a.small, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
        addHot(a, r, L"group:" + w(p.first->id)); gx += p.second + 6;
    }

    float gap = 12, contentY = bodyY + 52, contentH = bodyH - 52;
    float leftW = (bodyW - gap) * 0.56f, rightX = margin + leftW + gap, rightW = bodyW - leftW - gap;
    RECT left = a.R(margin, contentY, leftW, contentH); roundBox(dc, left, CARD, EDGE, a.S(12));
    label(dc, L"KEYBOARD + MOUSE", a.R(margin + 16, contentY + 12, 240, 20), INK, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    wstring keyName = w(keys::label(a.ed.selectedKey));
    float pillW = std::min(leftW - 180, float(labelW(dc, keyName, a.semibold)) / a.scale + 30);
    RECT pill = a.R(margin + leftW - pillW - 14, contentY + 9, pillW, 26); roundBox(dc, pill, ORANGE, ORANGE, a.S(13));
    label(dc, keyName, pill, DARK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
    label(dc, a.movingKey ? L"Now press or click the key to move to. Esc cancels." : L"Click a key or mouse button, or just press the key you want.", a.R(margin + 16, contentY + 38, leftW - 32, 20), a.movingKey ? ORANGE_LIGHT : DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);

    // Keyboard picture.
    float kbX = margin + 10, kbY = contentY + 66, kbW = leftW - 20;
    float scaleK = std::min((kbW - 8) / 1016.f, 0.80f); float kbH = 268 * scaleK + 8;
    RECT kbArea = a.R(kbX, kbY, kbW, kbH); roundBox(dc, kbArea, WELL, EDGE, a.S(10));
    std::set<string> bound; if (cg) for (auto& av : cg->actions) for (auto& k : av.keys) bound.insert(k);
    float kox = kbX + 4 + (kbW - 8 - 1016 * scaleK) / 2, koy = kbY + 4;
    for (auto& k : keyboard()) {
        RECT r = a.R(kox + k.x * scaleK, koy + k.y * scaleK, k.w * scaleK, k.h * scaleK); bool on = a.ed.selectedKey == k.name || (a.movingKey && a.movingFrom == k.name), hov = a.inside(r), has = bound.count(k.name) != 0;
        COLORREF fill = on ? ORANGE : (hov ? HOVER : (has ? KEYBG : RGB(25, 28, 32)));
        COLORREF edge = on ? ORANGE : (hov ? ORANGE_LIGHT : (has ? RGB(112, 91, 74) : RGB(48, 53, 60)));
        roundBox(dc, r, fill, edge, std::max(a.S(3), a.S(5 * scaleK)));
        label(dc, w(k.cap), RECT{ r.left + a.S(2), r.top, r.right - a.S(2), r.bottom }, on ? DARK : (has ? SOFT : DIM), a.tinyBold, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
        addHot(a, r, L"vk:" + w(k.name));
    }

    // Mouse picture and its clickable legend.
    float mouseTop = kbY + kbH + 10, mouseBottom = contentY + contentH - 12, mouseAvail = mouseBottom - mouseTop;
    if (mouseAvail > 70) {
        RECT innerA = a.R(kbX, mouseTop, kbW, mouseAvail); roundBox(dc, innerA, WELL, EDGE, a.S(10));
        float mw = std::max(104.f, std::min(150.f, kbW * 0.25f)), mh = std::min(mouseAvail - 22, 218.f); if (mh < 80) mh = std::max(60.f, mouseAvail - 16);
        float mx0 = kbX + 34, my0 = mouseTop + (mouseAvail - mh) / 2;
        RECT body = a.R(mx0, my0, mw, mh); roundBox(dc, body, RGB(49, 53, 60), EDGE, a.S(mw * 0.42f));
        auto mouseRegion = [&](const RECT& r, const string& key, const wstring& txt, HFONT font) {
            bool on = a.ed.selectedKey == key || (a.movingKey && a.movingFrom == key), hov = a.inside(r);
            roundBox(dc, r, on ? ORANGE : (hov ? HOVER : RAISED), on ? ORANGE : (hov ? ORANGE_LIGHT : EDGE), a.S(std::min((r.right - r.left) / 3, (r.bottom - r.top) / 3)));
            label(dc, txt, r, on ? DARK : SOFT, font, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
            addHot(a, r, L"vk:" + w(key));
        };
        float bTop = my0 + 5, bBot = my0 + mh * 0.39f, cf = mx0 + mw * 0.5f;
        RECT leftBtn = a.R(mx0 + 5, bTop, mw * 0.5f - 7, bBot - bTop);
        RECT rightBtn = a.R(cf + 2, bTop, mw * 0.5f - 7, bBot - bTop);
        mouseRegion(leftBtn, "Mouse1", L"L", a.smallBold); mouseRegion(rightBtn, "Mouse2", L"R", a.smallBold);
        float wheelH = std::max(34.f, mh * 0.24f), wheelW = 16.f, wx = cf - wheelW / 2, wy = my0 + 14;
        RECT wu = a.R(wx, wy, wheelW, wheelH / 2 - 1), wd = a.R(wx, wy + wheelH / 2 + 1, wheelW, wheelH / 2 - 1);
        mouseRegion(wu, "WheelUp", L"▲", a.tinyBold); mouseRegion(wd, "WheelDown", L"▼", a.tinyBold);
        RECT m3 = a.R(cf - 18, wy + wheelH + 5, 36, 20); mouseRegion(m3, "Mouse3", L"M3", a.tinyBold);
        float sideY = my0 + mh * 0.49f;
        RECT s4 = a.R(mx0 - 12, sideY, 24, 26), s5 = a.R(mx0 - 12, sideY + 31, 24, 26);
        mouseRegion(s4, "Mouse4", L"4", a.tinyBold); mouseRegion(s5, "Mouse5", L"5", a.tinyBold);

        struct MKey { const char* key; const wchar_t* label; };
        MKey mk[] = {{"Mouse1", L"Left click"}, {"Mouse2", L"Right click"}, {"Mouse3", L"Middle click"}, {"Mouse4", L"Mouse 4"}, {"Mouse5", L"Mouse 5"}, {"WheelUp", L"Wheel up"}, {"WheelDown", L"Wheel down"}};
        float lx = mx0 + mw + 30, lw = kbX + kbW - 12 - lx;
        if (lw > 120) {
            float rowGap = 5, rh = std::min(27.f, (mouseAvail - 20 - 6 * rowGap) / 7.f); float ly = mouseTop + (mouseAvail - (rh * 7 + rowGap * 6)) / 2;
            for (auto& m : mk) { RECT r = a.R(lx, ly, lw, rh); mouseKeyLegend(dc, a, r, m.label, m.key, a.ed.selectedKey == m.key); ly += rh + rowGap; }
        }
    }

    // Actions on the selected key.
    RECT right = a.R(rightX, contentY, rightW, contentH); roundBox(dc, right, CARD, EDGE, a.S(12));
    label(dc, keyName, a.R(rightX + 18, contentY + 14, rightW - 150, 32), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    vector<const ActionView*> acts = a.ed.currentKeyActions();
    wstring count = std::to_wstring(acts.size()) + (acts.size() == 1 ? L" action" : L" actions") + L" in " + (cg ? w(cg->title) : wstring(L"this group"));
    label(dc, count, a.R(rightX + 18, contentY + 46, rightW - 36, 20), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    float footerTop = contentY + contentH - 100;
    RECT klr = a.R(rightX + 10, contentY + 72, rightW - 20, footerTop - contentY - 80);
    int rowH = a.S(48), listTotal = int(acts.size()) * rowH; int viewH = klr.bottom - klr.top; a.scrollMax = std::max(0, listTotal - viewH); a.scrollKeys = std::max(0, std::min(a.scrollKeys, a.scrollMax));
    if (!acts.empty()) setScroll(a, klr, 2, a.scrollMax);
    HRGN clip2 = CreateRectRgn(klr.left, klr.top, klr.right, klr.bottom); SelectClipRgn(dc, clip2);
    int ky2 = klr.top - a.scrollKeys;
    for (auto* avp : acts) {
        if (ky2 + rowH <= klr.top) { ky2 += rowH; continue; } if (ky2 >= klr.bottom) break;
        RECT r{ klr.left, ky2 + a.S(2), klr.right, ky2 + rowH - a.S(3) }; bool hov = a.inside(r);
        roundBox(dc, r, hov ? RAISED : RGB(35, 38, 43), hov ? EDGE : RGB(48, 52, 58), a.S(9));
        RECT lr{ r.left + a.S(12), r.top, r.right - a.S(88), r.bottom };
        addHot(a, lr, L"keyact:" + w(avp->name));
        label(dc, w(avp->label), RECT{ lr.left, r.top + a.S(5), lr.right, r.top + a.S(27) }, INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        label(dc, ViceEditor::commonRank(avp->name) >= 0 ? L"Common action" : L"Advanced action", RECT{ lr.left, r.top + a.S(26), lr.right, r.bottom - a.S(2) }, ViceEditor::commonRank(avp->name) >= 0 ? ORANGE_LIGHT : DIM, a.tiny, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        RECT rem{ r.right - a.S(82), r.top + a.S(10), r.right - a.S(8), r.bottom - a.S(10) };
        smallButton(dc, a, rem, L"Remove", L"keyrm:" + w(avp->name), false, !a.movingKey, true);
        ky2 += rowH;
    }
    SelectClipRgn(dc, nullptr); DeleteObject(clip2);
    scrollBar(dc, a, klr, listTotal, a.scrollKeys, viewH);
    if (acts.empty()) {
        label(dc, L"No actions on this key.", a.R(rightX + 22, klr.top + 18, rightW - 44, 26), INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        label(dc, L"Click Add action to bind one. You can put as many actions on a key as you like.", a.R(rightX + 22, klr.top + 48, rightW - 44, 44), DIM, a.small, DT_WORDBREAK | DT_LEFT | DT_TOP);
    }
    float bw = (rightW - 36 - 10) / 2, bx1 = rightX + 18, bx2 = bx1 + bw + 10, by1 = footerTop + 4, by2 = by1 + 46;
    button(dc, a, bx1, by1, bw, 38, L"Add action", L"key:addaction", true, !a.movingKey && cg != nullptr);
    button(dc, a, bx2, by1, bw, 38, a.movingKey ? L"Click new key…" : L"Move to another key", L"key:move", false, !acts.empty());
    button(dc, a, bx1, by2, bw, 38, L"Unbind key", L"key:unbind", false, !acts.empty() && !a.movingKey, true);
    button(dc, a, bx2, by2, bw, 38, L"Reset to default", L"key:reset", false, a.ed.keyDiffersFromDefault(a.ed.group, a.ed.selectedKey) && !acts.empty() && !a.movingKey);
}

bool presetExists(const App& a, const string& name) { for (auto& f : a.ed.store.presets()) if (sameName(f.name, name)) return true; return false; }
void drawPresetsPage(HDC dc, App& a, float margin, float bodyY, float bodyH, float bodyW) {
    RECT card = a.R(margin, bodyY, bodyW, bodyH); roundBox(dc, card, CARD, EDGE, a.S(12));
    label(dc, L"Presets", a.R(margin + 22, bodyY + 16, 360, 32), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    label(dc, L"Switch between complete key layouts. Using one saves your current keys and makes a backup first.", a.R(margin + 22, bodyY + 48, std::max(300.f, bodyW - 420), 34), SOFT, a.small, DT_WORDBREAK | DT_LEFT | DT_TOP | DT_EDITCONTROL);
    button(dc, a, margin + bodyW - 22 - 218 - 10 - 92, bodyY + 18, 218, 38, L"Save current keys as preset", L"preset:savecurrent", true, a.ed.loaded);
    button(dc, a, margin + bodyW - 22 - 92, bodyY + 18, 92, 38, L"Import", L"preset:import", false, a.ed.loaded);
    RECT div = a.R(margin + 16, bodyY + 94, bodyW - 32, 2); hline(dc, div, EDGE);
    label(dc, L"YOUR PRESETS", a.R(margin + 22, bodyY + 106, 200, 20), DIM, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    wstring ct = std::to_wstring(a.ed.presetViews.size()) + (a.ed.presetViews.size() == 1 ? L" preset" : L" presets");
    label(dc, ct, a.R(margin + bodyW - 142, bodyY + 106, 120, 20), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    RECT lr = a.R(margin + 14, bodyY + 136, bodyW - 28, bodyH - 150);
    int rowH = a.S(70), total = int(a.ed.presetViews.size()) * rowH, viewH = lr.bottom - lr.top;
    a.scrollMax = std::max(0, total - viewH); a.scrollPresets = std::max(0, std::min(a.scrollPresets, a.scrollMax));
    if (!a.ed.presetViews.empty()) setScroll(a, lr, 3, a.scrollMax);
    HRGN clip = CreateRectRgn(lr.left, lr.top, lr.right, lr.bottom); SelectClipRgn(dc, clip);
    int y = lr.top - a.scrollPresets;
    for (auto& p : a.ed.presetViews) {
        if (y + rowH <= lr.top) { y += rowH; continue; } if (y >= lr.bottom) break;
        RECT r{ lr.left + a.S(4), y + a.S(3), lr.right - a.S(12), y + rowH - a.S(5) }; bool hov = a.inside(r);
        roundBox(dc, r, p.inUse ? RGB(48, 43, 36) : (hov ? RGB(36, 39, 44) : RGB(35, 38, 43)), p.inUse ? ORANGE : (hov ? EDGE : RGB(50, 54, 60)), a.S(10));
        if (p.inUse) { RECT dot = a.R(0, 0, 1, 1); (void)dot; RECT dotAt{ r.left + a.S(14), r.top + a.S(24), r.left + a.S(21), r.top + a.S(31) }; roundBox(dc, dotAt, ORANGE, ORANGE, a.S(4)); }
        int nameX = r.left + a.S(30), nameLimit = r.right - a.S(410);
        label(dc, w(p.name), RECT{ nameX, r.top, std::max(nameX + a.S(80), nameLimit), r.bottom }, p.inUse ? ORANGE_LIGHT : INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        // Badges sit after the name region, before the action buttons.
        int badgeR = r.right - a.S(322);
        if (p.inUse) { wstring b = L"IN USE"; int bw = labelW(dc, b, a.tinyBold) + a.S(18); RECT br{ badgeR - bw - a.S(6), r.top + a.S((70 - 24) / 2), badgeR - a.S(6), r.top + a.S((70 + 24) / 2) }; roundBox(dc, br, ORANGE, ORANGE, a.S(12)); label(dc, b, br, DARK, a.tinyBold, DT_SINGLELINE | DT_VCENTER | DT_CENTER); }
        else if (p.modified) { wstring b = L"MODIFIED"; int bw = labelW(dc, b, a.tinyBold) + a.S(18); RECT br{ badgeR - bw - a.S(6), r.top + a.S((70 - 24) / 2), badgeR - a.S(6), r.top + a.S((70 + 24) / 2) }; roundBox(dc, br, RAISED, ORANGE_LIGHT, a.S(12)); label(dc, b, br, ORANGE_LIGHT, a.tinyBold, DT_SINGLELINE | DT_VCENTER | DT_CENTER); }
        int bx = r.right - a.S(8) - a.S(70) - a.S(8) - a.S(74) - a.S(8) - a.S(78) - a.S(8) - a.S(72);
        int bTop = r.top + a.S((70 - 32) / 2);
        smallButton(dc, a, RECT{ bx, bTop, bx + a.S(72), bTop + a.S(32) }, p.inUse ? L"In use" : L"Use", L"preset:use:" + w(p.name), false, !p.inUse);
        bx += a.S(80); smallButton(dc, a, RECT{ bx, bTop, bx + a.S(78), bTop + a.S(32) }, L"Rename", L"preset:rename:" + w(p.name));
        bx += a.S(86); smallButton(dc, a, RECT{ bx, bTop, bx + a.S(74), bTop + a.S(32) }, L"Export", L"preset:export:" + w(p.name));
        bx += a.S(82); smallButton(dc, a, RECT{ bx, bTop, bx + a.S(70), bTop + a.S(32) }, L"Delete", L"preset:delete:" + w(p.name), false, true, true);
        y += rowH;
    }
    SelectClipRgn(dc, nullptr); DeleteObject(clip);
    scrollBar(dc, a, lr, total, a.scrollPresets, viewH);
    if (a.ed.presetViews.empty()) {
        label(dc, L"No presets yet.", a.R(margin + 40, bodyY + 206, bodyW - 80, 30), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        label(dc, L"Save your current keys as a preset, then use it whenever you want this layout back.", a.R(margin + 40, bodyY + 240, bodyW - 80, 26), SOFT, a.small, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    }
}

void drawMousePage(HDC dc, App& a, float margin, float bodyY, float bodyH, float bodyW) {
    RECT card = a.R(margin, bodyY, bodyW, bodyH); roundBox(dc, card, CARD, EDGE, a.S(12));
    label(dc, L"Mouse settings", a.R(margin + 22, bodyY + 18, 340, 32), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    label(dc, L"Tune how the mouse moves the camera and aim. These values live in [options] of vicekeys.ini.", a.R(margin + 22, bodyY + 50, bodyW - 44, 26), SOFT, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    float ix = margin + 20, iw = bodyW - 40, blockH = 100, gap = 12, by = bodyY + 92;
    auto sensitivity = [&](int which, bool aim, const wchar_t* title, const wchar_t* desc) {
        RECT b = a.R(ix, by, iw, blockH); roundBox(dc, b, RAISED, EDGE, a.S(11));
        double val = a.ed.numberOption(aim ? "mouse_aim_sensitivity" : "mouse_sensitivity", aim ? 5.0 : 8.0);
        float tx = ix + 18;
        label(dc, title, a.R(tx, by + 12, iw - 330, 25), INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        label(dc, desc, a.R(tx, by + 38, iw - 340, 22), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        float plusW = 38, valW = 88, minusX = ix + iw - 18 - plusW - 8 - valW - 8 - plusW;
        RECT minusR = a.R(minusX, by + 15, plusW, 36), valR = a.R(minusX + plusW + 8, by + 15, valW, 36), plusR = a.R(minusX + plusW + 8 + valW + 8, by + 15, plusW, 36);
        smallButton(dc, a, minusR, L"−", L"mouse:dec:" + std::to_wstring(which), false, true);
        bool focused = a.mouseField == which;
        roundBox(dc, valR, RGB(20, 22, 25), focused ? ORANGE : EDGE, a.S(9));
        wstring vt = focused ? a.mouseEditText + L"|" : wnum(val, 1);
        label(dc, vt, valR, focused ? ORANGE_LIGHT : INK, a.mono, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        addHot(a, valR, L"mouse:value:" + std::to_wstring(which), 1);
        smallButton(dc, a, plusR, L"+", L"mouse:inc:" + std::to_wstring(which), false, true);
        RECT sr = a.R(tx, by + 68, iw - 36, 22); float trackL = float(sr.left) + a.S(7), trackR = float(sr.right) - a.S(7), cyTrack = float(sr.top) + a.S(9);
        fillRect(dc, RECT{ int(trackL), int(cyTrack) - a.S(2), int(trackR), int(cyTrack) + a.S(2) }, RGB(24, 27, 31));
        double frac = std::max(0.0, std::min(1.0, val / 20.0)); float kn = trackL + (trackR - trackL) * float(frac);
        fillRect(dc, RECT{ int(trackL), int(cyTrack) - a.S(2), int(kn), int(cyTrack) + a.S(2) }, ORANGE);
        RECT knob{ int(kn - a.S(6)), int(cyTrack - a.S(6)), int(kn + a.S(6)), int(cyTrack + a.S(6)) }; roundBox(dc, knob, a.inside(sr) || focused ? ORANGE_LIGHT : ORANGE, ORANGE, a.S(6));
        addHot(a, sr, L"mouse:slider:" + std::to_wstring(which));
        label(dc, L"0.1", a.R(tx + 2, by + 84, 40, 14), DIM, a.tiny, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        label(dc, L"Slider 0.1–20 · exact value 0.1–100", a.R(tx + 44, by + 83, 320, 16), DIM, a.tiny, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        by += blockH + gap;
    };
    sensitivity(0, false, L"Mouse sensitivity", L"How far the camera turns when you are not aiming.");
    sensitivity(1, true, L"Aim sensitivity", L"How far the camera turns while aiming or looking down sights.");
    RECT b = a.R(ix, by, iw, 86); roundBox(dc, b, RAISED, EDGE, a.S(11));
    label(dc, L"Invert Y", a.R(ix + 18, by + 12, 220, 24), INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    label(dc, L"Flip up and down movement for players who prefer it the other way around.", a.R(ix + 18, by + 39, iw - 260, 24), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    bool inv = core::upper(a.ed.optionValue("invert_y", "off")) == "ON" || core::upper(a.ed.optionValue("invert_y", "off")) == "TRUE" || a.ed.optionValue("invert_y", "off") == "1";
    float offX = ix + iw - 18 - 72 - 8 - 72;
    // Selected toggle gets an orange outline rather than the normal disabled look.
    RECT onR = a.R(offX + 80, by + 25, 72, 36); bool onHov = a.inside(onR);
    roundBox(dc, onR, inv ? ORANGE : (onHov ? HOVER : RAISED), inv ? ORANGE : (onHov ? ORANGE_LIGHT : EDGE), a.S(9));
    label(dc, L"On", onR, inv ? DARK : INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_CENTER); addHot(a, onR, L"mouse:invert:on");
    RECT offR = a.R(offX, by + 25, 72, 36); bool offHov = a.inside(offR);
    roundBox(dc, offR, !inv ? ORANGE : (offHov ? HOVER : RAISED), !inv ? ORANGE : (offHov ? ORANGE_LIGHT : EDGE), a.S(9));
    label(dc, L"Off", offR, !inv ? DARK : INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_CENTER); addHot(a, offR, L"mouse:invert:off");
    label(dc, L"Higher sensitivity is faster. Values are read by ViceKeys.dll while the game runs; use Save to keep them.", a.R(ix + 4, by + 96, iw - 8, 44), DIM, a.small, DT_WORDBREAK | DT_LEFT | DT_TOP | DT_EDITCONTROL);
}

void draw(HDC dc, App& a, int W, int H) {
    fillRect(dc, RECT{0, 0, W, H}, BG);
    a.scrollRect = RECT{}; a.scrollKind = 0; a.scrollMax = 0;
    const float margin = 20, top = 14;
    // Header.
    RECT logo = a.R(margin, top + 2, 36, 36); roundBox(dc, logo, ORANGE, ORANGE, a.S(10)); label(dc, L"VK", logo, DARK, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    RECT title = a.R(margin + 48, top - 5, 360, 34); label(dc, L"ViceKeys", title, INK, a.bold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    RECT sub = a.R(margin + 49, top + 27, 540, 20); label(dc, L"Keybind editor for GTA 6 on PC  ·  changes are written to vicekeys.ini", sub, SOFT, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    RECT pathRect = a.R(std::max(420.f, float(W) / a.scale - 370.f), top + 8, std::min(350.f, float(W) / a.scale - margin * 2 - 420.f), 28);
    if (pathRect.right > pathRect.left) label(dc, w(Store::utf8(a.ed.store.ini)), pathRect, DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_PATH_ELLIPSIS);
    drawPageStrip(dc, a, margin, 60, float(W) / a.scale - margin * 2, 42);

    // Toolbar.
    float ty = 108, th = 44; RECT bar = a.R(margin, ty, float(W) / a.scale - margin * 2, th); roundBox(dc, bar, CARD, EDGE, a.S(12));
    float bx = margin + 10, by = ty + 6, bh = 32, bgap = 6;
    auto tool = [&](const wchar_t* text, const wchar_t* id, float ww, bool primary = false, bool enabled = true, bool danger = false) { button(dc, a, bx, by, ww, bh, text, id, primary, enabled, danger); bx += ww + bgap; };
    tool(L"Save", L"save", 64, true, a.ed.loaded && a.ed.unsaved());
    tool(L"Save as", L"saveas", 78, false, a.ed.loaded);
    tool(L"Import", L"import", 70, false, a.ed.loaded);
    tool(L"Export", L"export", 68, false, a.ed.loaded);
    tool(L"Undo", L"undo", 60, false, a.ed.canUndo());
    tool(L"Redo", L"redo", 60, false, a.ed.canRedo());
    tool(L"Reset all", L"resetall", 82, false, a.ed.loaded, true);
    if (a.page == App::Actions) {
        float searchX = bx + 6, searchW = float(W) / a.scale - margin - 10 - searchX;
        if (searchW > 140) field(dc, a, a.R(searchX, by, searchW, bh), w(a.ed.query), L"Search actions or keys…", a.searchFocus, L"search");
    } else {
        // A small reminder of what Undo covers on the newer pages.
        wstring hint = a.page == App::KeysPage ? L"Click a key or press it. Every action has its own Remove button." : a.page == App::PresetsPage ? L"Use makes a backup first. Undo also restores saved, renamed or deleted presets." : L"Mouse changes are part of the same Undo history as key changes.";
        label(dc, hint, RECT{ int((bx + 12) * a.scale), int(by * a.scale), int((float(W) / a.scale - margin - 10) * a.scale), int((by + bh) * a.scale) }, DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_END_ELLIPSIS);
    }

    float bodyY = 162, bodyH = float(H) / a.scale - bodyY - 34, bodyW = float(W) / a.scale - margin * 2;
    if (a.page == App::Actions) drawActionsPage(dc, a, margin, bodyY, bodyH, bodyW);
    else if (a.page == App::KeysPage) drawKeysPage(dc, a, margin, bodyY, bodyH, bodyW);
    else if (a.page == App::PresetsPage) drawPresetsPage(dc, a, margin, bodyY, bodyH, bodyW);
    else drawMousePage(dc, a, margin, bodyY, bodyH, bodyW);

    // Status.
    RECT statusR = a.R(margin, float(H) / a.scale - 26, bodyW, 20); fillRect(dc, RECT{statusR.left, statusR.top - 6, statusR.right, statusR.top - 5}, EDGE);
    wstring status = a.ed.capturing ? L"Press a key or mouse button. Esc cancels." : a.movingKey ? L"Press or click the new key. Esc cancels the move." : w(a.ed.message);
    bool statusOrange = a.ed.capturing || a.movingKey;
    label(dc, status, statusR, statusOrange ? ORANGE_LIGHT : (a.ed.good ? SOFT : BAD), a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    if (a.ed.unsaved()) label(dc, L"Unsaved changes", statusR, ORANGE_LIGHT, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    if (a.dlg != App::None) dialogCard(dc, a, W, H);
}

// ---------- dialogs ----------
vector<const ActionView*> pickerActions(App& a) {
    vector<const ActionView*> out; const GroupView* g = a.ed.currentGroup(); if (!g) return out;
    vector<string> already = a.ed.keyActions(a.ed.group, a.ed.selectedKey, a.ed.doc);
    vector<string> tokens;
    { string wd; for (unsigned char c : a.pickerQuery) { if (std::isspace(c)) { if (!wd.empty()) tokens.push_back(wd), wd.clear(); } else wd += char(std::tolower(c)); } if (!wd.empty()) tokens.push_back(wd); }
    for (auto& av : g->actions) {
        bool there = false; for (auto& k : already) if (k == av.name) there = true; if (there) continue;
        string hay = av.label + " " + av.name + " " + av.description; for (char& c : hay) c = char(std::tolower((unsigned char)c));
        bool ok = true; for (auto& t : tokens) if (hay.find(t) == string::npos) { ok = false; break; }
        if (ok) out.push_back(&av);
    }
    return out;
}
void dialogText(HDC dc, App& a, float dx, float dy, float dw, const wstring& title, const wstring& body, const wstring& badge = L"") {
    label(dc, title, a.R(dx + 24, dy + 17, dw - 48, 32), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    if (!badge.empty()) { RECT br = a.R(dx + dw - 24 - 86, dy + 20, 86, 24); roundBox(dc, br, RAISED, ORANGE_LIGHT, a.S(12)); label(dc, badge, br, ORANGE_LIGHT, a.tinyBold, DT_SINGLELINE | DT_VCENTER | DT_CENTER); }
    label(dc, body, a.R(dx + 24, dy + 52, dw - 48, 58), SOFT, a.small, DT_WORDBREAK | DT_LEFT | DT_TOP | DT_EDITCONTROL);
}
void drawPicker(HDC dc, App& a, float dx, float dy, float dw, float dh) {
    wstring key = w(keys::label(a.ed.selectedKey)), group = w(a.ed.currentGroupTitle());
    dialogText(dc, a, dx, dy, dw, L"Add action to " + key, group + L"  ·  Pick any action. It will be added to " + key + L"; existing actions stay.");
    RECT sr = a.R(dx + 24, dy + 112, dw - 48, 36);
    field(dc, a, sr, w(a.pickerQuery), L"Search actions…", a.pickerFocus, L"picker:search");
    RECT lr = a.R(dx + 18, dy + 158, dw - 36, dh - 224);
    vector<const ActionView*> list = pickerActions(a);
    int rowH = a.S(44), total = int(list.size()) * rowH, viewH = lr.bottom - lr.top; a.scrollMax = std::max(0, total - viewH); a.scrollPicker = std::max(0, std::min(a.scrollPicker, a.scrollMax));
    if (!list.empty()) setScroll(a, lr, 4, a.scrollMax);
    HRGN clip = CreateRectRgn(lr.left, lr.top, lr.right, lr.bottom); SelectClipRgn(dc, clip);
    int y = lr.top - a.scrollPicker;
    for (auto* av : list) {
        if (y + rowH <= lr.top) { y += rowH; continue; } if (y >= lr.bottom) break;
        RECT r{ lr.left + a.S(4), y + a.S(2), lr.right - a.S(10), y + rowH - a.S(3) }; bool hov = a.inside(r);
        roundBox(dc, r, hov ? HOVER : RGB(35, 38, 43), hov ? ORANGE_LIGHT : RGB(50, 54, 60), a.S(8));
        label(dc, w(av->label), RECT{ r.left + a.S(12), r.top, r.right - a.S(92), r.bottom }, INK, a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        label(dc, ViceEditor::commonRank(av->name) >= 0 ? L"Common" : L"Advanced", RECT{ r.right - a.S(90), r.top, r.right - a.S(10), r.bottom }, ViceEditor::commonRank(av->name) >= 0 ? ORANGE_LIGHT : DIM, a.tinyBold, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
        addHot(a, r, L"pick:" + w(av->name)); y += rowH;
    }
    SelectClipRgn(dc, nullptr); DeleteObject(clip);
    scrollBar(dc, a, lr, total, a.scrollPicker, viewH);
    if (list.empty()) { label(dc, a.pickerQuery.empty() ? L"Every action in this group is already on this key." : L"No other actions match that search.", RECT{ lr.left + a.S(12), lr.top + a.S(18), lr.right - lr.left - a.S(24), a.S(24) }, DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT); }
    button(dc, a, dx + dw - 24 - 100, dy + dh - 54, 100, 38, L"Cancel", L"dlg:cancel");
}
void drawPresetName(HDC dc, App& a, float dx, float dy, float dw, float dh) {
    bool rename = a.presetNameMode == 1, importing = a.presetNameMode == 2;
    wstring title = rename ? L"Rename preset" : importing ? L"Save import as preset" : L"Save current keys as preset";
    wstring body = rename ? L"Type the new name. The keys inside the preset stay the same." : importing ? L"Keep the imported keys under a name. Your current keys stay as they are." : L"Keep a copy of the keys currently on screen under a name.";
    dialogText(dc, a, dx, dy, dw, title, body);
    string n = Store::cleanName(u8(a.presetNameText));
    bool exists = !n.empty() && presetExists(a, n) && !(rename && sameName(n, u8(a.presetNameTarget)));
    bool conflict = rename && exists;
    RECT fr = a.R(dx + 24, dy + 118, dw - 48, 42); field(dc, a, fr, a.presetNameText, L"Preset name", true, L"dlg:namefocus");
    if (rename && exists) label(dc, L"There is already a preset with that name.", a.R(dx + 24, dy + 168, dw - 48, 20), BAD, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    else if (exists && !rename) label(dc, L"This will replace the existing preset with that name.", a.R(dx + 24, dy + 168, dw - 48, 20), ORANGE_LIGHT, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    else if (a.presetNameText.empty()) label(dc, L"Enter a name to continue.", a.R(dx + 24, dy + 168, dw - 48, 20), DIM, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    wstring okText = rename ? L"Rename" : exists ? L"Replace" : importing ? L"Save as preset" : L"Save preset";
    button(dc, a, dx + dw - 24 - 150, dy + dh - 56, 150, 38, okText, L"preset:ok", true, !n.empty() && !conflict);
    button(dc, a, dx + dw - 24 - 150 - 10 - 100, dy + dh - 56, 100, 38, L"Cancel", L"preset:cancel");
}
void dialogCard(HDC dc, App& a, int W, int H) {
    fillRect(dc, RECT{0, 0, W, H}, RGB(11, 13, 15));
    float sw = float(W) / a.scale, sh = float(H) / a.scale;
    auto card = [&](float dw, float dh, float& dx, float& dy) {
        dw = std::min(dw, sw - 32); dh = std::min(dh, sh - 28); dx = (sw - dw) / 2; dy = (sh - dh) / 2;
        RECT c = a.R(dx, dy, dw, dh); roundBox(dc, c, CARD, EDGE, a.S(14));
    };
    float dx = 0, dy = 0, dw = 0, dh = 0;
    if (a.dlg == App::Duplicate) {
        dw = std::min(736.f, sw - 32); int lines = std::min(3, int(a.ed.dupWith.size())); dh = 278 + (lines > 1 ? (lines - 1) * 25 : 0) + (a.ed.dupWith.size() > 3 ? 26 : 0);
        card(dw, dh, dx, dy);
        float x = dx + 26, y = dy + 20, iw = dw - 52;
        label(dc, L"That key is already used", a.R(x, y, iw, 32), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        y += 40;
        wstring kname = w(keys::label(a.ed.dupKey)); wstring gtitle = w(a.ed.currentGroupTitle());
        label(dc, kname + L" already does these actions in " + gtitle + L":", a.R(x, y, iw, 24), SOFT, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS); y += 28;
        int shown = 0; for (auto& other : a.ed.dupWith) {
            if (shown >= 3) break;
            wstring line = L"•  " + w(a.ed.actionLabel(other)); label(dc, line, a.R(x + 6, y, iw - 6, 24), INK, a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS); y += 25; shown++;
        }
        if (a.ed.dupWith.size() > 3) { wstring more = L"and " + std::to_wstring(a.ed.dupWith.size() - 3) + L" more"; label(dc, more, a.R(x + 6, y, iw - 6, 24), ORANGE_LIGHT, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT); y += 26; }
        y += 8; label(dc, L"Keep both to leave the other actions alone. Removing takes this key off every other action listed above; you can undo it.", a.R(x, y, iw, 44), DIM, a.small, DT_WORDBREAK | DT_LEFT | DT_TOP | DT_EDITCONTROL);
        float by = dy + dh - 58;
        int n = int(a.ed.dupWith.size()); wstring removeText = L"Remove from the other " + std::to_wstring(n) + (n == 1 ? L" action" : L" actions");
        float keepW = 132, cancelW = 86; float removeW = std::min(iw - keepW - cancelW - 20, float(labelW(dc, removeText, a.semibold)) / a.scale + 36);
        button(dc, a, x, by, keepW, 38, L"Keep both", L"dlg:keep", true, true);
        button(dc, a, x + keepW + 10, by, removeW, 38, removeText, L"dlg:replace", false, true);
        button(dc, a, x + iw - cancelW, by, cancelW, 38, L"Cancel", L"dlg:cancel");
    } else if (a.dlg == App::ImportDlg) {
        dw = std::min(670.f, sw - 32); dh = std::min(480.f, sh - 28); card(dw, dh, dx, dy);
        float x = dx + 26, y = dy + 20, iw = dw - 52;
        label(dc, L"Import preview", a.R(x, y, iw, 32), INK, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT); y += 44;
        label(dc, a.importPreview.fileName.empty() ? L"(no file)" : w(a.importPreview.fileName), a.R(x, y, iw, 26), INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_PATH_ELLIPSIS); y += 26;
        label(dc, w(Store::utf8(a.importPreview.file)), a.R(x, y, iw, 20), DIM, a.tiny, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_PATH_ELLIPSIS); y += 34;
        RECT stat = a.R(x, y, iw, 64); roundBox(dc, stat, RAISED, a.importPreview.valid ? ORANGE : EDGE, a.S(10));
        wstring big = !a.importPreview.valid ? L"Import blocked" : a.importPreview.changedKeys == 0 ? L"No keys will change" : std::to_wstring(a.importPreview.changedKeys) + (a.importPreview.changedKeys == 1 ? L" key will change" : L" keys will change");
        label(dc, big, RECT{ stat.left + a.S(16), stat.top, stat.right - a.S(16), stat.top + a.S(36) }, a.importPreview.valid ? ORANGE_LIGHT : BAD, a.heading, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        wstring statSub;
        if (!a.importPreview.valid) statSub = L"The file has problems, so nothing can be used until they are fixed.";
        else if (a.importPreview.changedKeyNames.empty()) statSub = L"These keys already match your current layout.";
        else { statSub = L"Changes include "; for (size_t i = 0; i < a.importPreview.changedKeyNames.size() && i < 2; i++) statSub += (i ? L", " : L"") + w(a.importPreview.changedKeyNames[i]); if (a.importPreview.changedKeyNames.size() > 2) statSub += L", and " + std::to_wstring(a.importPreview.changedKeyNames.size() - 2) + L" more"; }
        label(dc, statSub, RECT{ stat.left + a.S(16), stat.top + a.S(34), stat.right - a.S(16), stat.bottom - a.S(2) }, SOFT, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS); y += 76;
        if (!a.importPreview.problems.empty()) {
            label(dc, L"PROBLEMS FOUND (" + std::to_wstring(a.importPreview.problems.size()) + L")", a.R(x, y, iw, 20), BAD, a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT); y += 24;
            RECT pr = a.R(x, y, iw, std::max(56.f, dy + dh - 66 - y));
            roundBox(dc, pr, RGB(36, 27, 25), RGB(96, 52, 45), a.S(8));
            int rowH = a.S(23), total = int(a.importPreview.problems.size()) * rowH, viewH = pr.bottom - pr.top; a.scrollMax = std::max(0, total - viewH); a.scrollProblem = std::max(0, std::min(a.scrollProblem, a.scrollMax));
            setScroll(a, pr, 5, a.scrollMax);
            HRGN clip = CreateRectRgn(pr.left, pr.top, pr.right, pr.bottom); SelectClipRgn(dc, clip);
            int py = pr.top + a.S(5) - a.scrollProblem;
            for (auto& pb : a.importPreview.problems) {
                if (py + a.S(rowH) > pr.top && py < pr.bottom) label(dc, w(pb), RECT{ pr.left + a.S(10), int(py), pr.right - a.S(14), int(py) + a.S(rowH) }, BAD, a.small, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
                py += a.S(rowH);
            }
            SelectClipRgn(dc, nullptr); DeleteObject(clip); scrollBar(dc, a, pr, total, a.scrollProblem, viewH);
        } else {
            label(dc, L"No problems found.", a.R(x, y, iw, 24), RGB(149, 210, 160), a.smallBold, DT_SINGLELINE | DT_VCENTER | DT_LEFT); y += 28;
            label(dc, L"Use now replaces your keys and makes a backup first. Save as preset keeps your current keys and stores the import for later.", a.R(x, y, iw, 42), DIM, a.small, DT_WORDBREAK | DT_LEFT | DT_TOP | DT_EDITCONTROL);
        }
        float by = dy + dh - 58;
        button(dc, a, x, by, 112, 38, L"Use now", L"dlg:usenow", true, a.importPreview.valid);
        button(dc, a, x + 122, by, 148, 38, L"Save as preset", L"dlg:savepreset", false, a.importPreview.valid);
        button(dc, a, x + iw - 96, by, 96, 38, L"Cancel", L"dlg:cancel");
    } else if (a.dlg == App::AddAction) {
        dw = std::min(590.f, sw - 32); dh = std::min(570.f, sh - 28); card(dw, dh, dx, dy); drawPicker(dc, a, dx, dy, dw, dh);
    } else if (a.dlg == App::PresetName) {
        dw = std::min(500.f, sw - 32); dh = 292; card(dw, dh, dx, dy); drawPresetName(dc, a, dx, dy, dw, dh);
    } else if (a.dlg == App::DeletePreset) {
        dw = std::min(510.f, sw - 32); dh = 236; card(dw, dh, dx, dy);
        dialogText(dc, a, dx, dy, dw, L"Delete " + a.presetNameTarget + L"?", L"The preset file is removed. Your keys in the game stay as they are. You can undo this.");
        button(dc, a, dx + dw - 24 - 142, dy + dh - 56, 142, 38, L"Delete preset", L"dlg:deletepreset", true, true, true);
        button(dc, a, dx + dw - 24 - 142 - 10 - 100, dy + dh - 56, 100, 38, L"Cancel", L"dlg:cancel");
    } else if (a.dlg == App::Message) {
        dw = std::min(520.f, sw - 32); dh = 230; card(dw, dh, dx, dy); dialogText(dc, a, dx, dy, dw, a.dlgTitle, a.dlgBody);
        button(dc, a, dx + dw - 24 - 112, dy + dh - 56, 112, 38, L"OK", L"dlg:ok", true, true);
    } else {
        bool all = a.dlg == App::ResetAll; dw = std::min(510.f, sw - 32); dh = 230; card(dw, dh, dx, dy);
        wstring title = all ? L"Reset every action?" : L"Reset this action?";
        const ActionView* av = a.ed.selectedAction();
        wstring body = all ? L"Every key goes back to the default layout. You can undo this." : (av ? w(av->label) : wstring(L"This action")) + L" goes back to its default keys. You can undo this.";
        dialogText(dc, a, dx, dy, dw, title, body);
        button(dc, a, dx + dw - 24 - 150, dy + dh - 56, 150, 38, all ? L"Reset everything" : L"Reset action", all ? L"dlg:resetall" : L"dlg:resetaction", true, true, true);
        button(dc, a, dx + dw - 24 - 150 - 10 - 100, dy + dh - 56, 100, 38, L"Cancel", L"dlg:cancel");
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
    std::error_code e; fs::create_directories(dir, e); int W = 1260, H = 860; a.W = W; a.H = H; a.scale = 1; a.makeFonts();
    ViceEditor seed = a.ed;
    auto hasPreset = [&](const string& n) { for (auto& f : seed.store.presets()) if (sameName(f.name, n)) return true; return false; };
    // Make a useful set of presets for the Presets page picture.
    a.ed = seed; a.dlg = App::None;
    if (!hasPreset("My keys")) a.ed.saveCurrentAsPreset("My keys");
    if (!hasPreset("Roof jump")) { a.ed = seed; a.ed.addActionToKey("foot", "F6", "JUMP"); a.ed.saveCurrentAsPreset("Roof jump"); }
    if (!hasPreset("Sprint on F7")) { a.ed = seed; a.ed.addActionToKey("foot", "F7", "SPRINT"); a.ed.saveCurrentAsPreset("Sprint on F7"); }
    a.ed = seed; a.ed.usePreset("My keys");
    ViceEditor base = a.ed;
    auto resetBase = [&] { a.ed = base; a.dlg = App::None; a.pickerQuery.clear(); a.searchFocus = false; a.mouseField = -1; a.movingKey = false; a.scrollActions = 0; a.scrollKeys = 0; a.scrollPresets = 0; a.scrollProblem = 0; a.pickerFocus = false; };
    resetBase(); a.page = App::Actions; a.ed.selectGroup("foot"); a.ed.selectAction("JUMP"); a.scrollActions = 0;
    shot(a, dir, L"01-actions.bmp", W, H);
    resetBase(); a.page = App::KeysPage; a.ed.selectGroup("foot"); a.ed.selectKey("C"); shot(a, dir, L"02-keys.bmp", W, H);
    resetBase(); a.page = App::PresetsPage; shot(a, dir, L"03-presets.bmp", W, H);
    // A real three-key import preview.
    resetBase(); ViceEditor imp = seed; imp.addActionToKey("foot", "F6", "JUMP"); imp.addActionToKey("foot", "F7", "SPRINT"); imp.addActionToKey("foot", "F8", "AIM");
    fs::path tmp = a.ed.store.dir / "night-run.ini"; imp.exportFile(tmp);
    a.page = App::Actions; a.importPreview = a.ed.previewImport(tmp); a.dlg = App::ImportDlg; a.scrollProblem = 0; shot(a, dir, L"04-import-preview.bmp", W, H);
    // Duplicate-key warning with a real count of every other action on Mouse1.
    resetBase(); a.page = App::Actions; a.ed.selectGroup("foot"); a.ed.selectAction("RELOAD"); if (a.ed.startCapture()) a.ed.pressKey("Mouse1"); a.dlg = a.ed.dupWith.empty() ? App::None : App::Duplicate; shot(a, dir, L"05-key-already-used.bmp", W, H);
    resetBase(); a.page = App::MousePage; shot(a, dir, L"06-mouse-settings.bmp", W, H);
}
}  // namespace

LRESULT CALLBACK windowProc(HWND, UINT, WPARAM, LPARAM);
int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int show) {
    SetProcessDPIAware();
    wstring folder, shots, change;
    wchar_t env[MAX_PATH * 2] = L""; if (GetEnvironmentVariableW(L"VICEKEYS_FOLDER", env, _countof(env)) && existsFolder(env)) folder = env;
    int argc = 0; LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) for (int i = 1; i < argc; ++i) { wstring s = argv[i]; if (s.rfind(L"--folder=", 0) == 0) folder = s.substr(9); else if (s.rfind(L"--shots=", 0) == 0) shots = s.substr(8); else if (s.rfind(L"--change=", 0) == 0) change = s.substr(9); }
    LocalFree(argv);
    if (folder.empty()) {
        wchar_t local[MAX_PATH] = L""; GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAX_PATH); fs::path p = fs::path(local) / L"darner";
        if (existsFolder(p)) { fs::path a = p / L"mods" / L"ViceKeys"; folder = a.wstring(); }
        else if (existsFolder(p / L"mods")) folder = (p / L"mods" / L"ViceKeys").wstring();
    }
    if (folder.empty()) {
        wchar_t exe[MAX_PATH] = L""; GetModuleFileNameW(nullptr, exe, MAX_PATH); fs::path d = fs::path(exe).parent_path();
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
    WNDCLASSEXW wc{}; wc.cbSize = sizeof wc; wc.hInstance = inst; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hbrBackground = a.bgBrush; wc.lpszClassName = L"ViceKeysEditor";
    wc.lpfnWndProc = windowProc;
    if (!RegisterClassExW(&wc)) return 1;
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    RECT minFrame{ 0, 0, 1000, 690 }; AdjustWindowRectEx(&minFrame, WS_OVERLAPPEDWINDOW, FALSE, 0);
    int ww = std::max(int(minFrame.right - minFrame.left), std::min(1260, sw - 60)), wh = std::max(int(minFrame.bottom - minFrame.top), std::min(860, sh - 90));
    a.hwnd = CreateWindowExW(0, L"ViceKeysEditor", L"ViceKeys", WS_OVERLAPPEDWINDOW, std::max(0, (sw - ww) / 2), std::max(0, (sh - wh) / 2), ww, wh, nullptr, nullptr, inst, nullptr);
    if (!a.hwnd) return 1;
    a.makeFonts(); ShowWindow(a.hwnd, show); UpdateWindow(a.hwnd);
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
    if (r == ViceEditor::Duplicate) a.dlg = App::Duplicate; else a.dlg = App::None;
    if (r == ViceEditor::Added || r == ViceEditor::AlreadyThere) a.dlg = App::None;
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
void openAddAction(App& a) { a.dlg = App::AddAction; a.pickerQuery.clear(); a.scrollPicker = 0; a.pickerFocus = true; a.searchFocus = false; a.mouseField = -1; refreshWin(a); }
void openImport(App& a, HWND hwnd) {
    wstring f; if (!pickFile(hwnd, false, f, L"Choose a ViceKeys .ini file", nullptr)) return;
    a.importPreview = a.ed.previewImport(fs::path(f)); a.scrollProblem = 0; a.dlg = App::ImportDlg; a.searchFocus = false; refreshWin(a);
}
void suggestImportName(App& a) {
    string base = Store::cleanName(Store::utf8(a.importPreview.file.stem())); if (base.empty()) base = "Imported keys";
    auto exists = [&](const string& n) { for (auto& f : a.ed.store.presets()) if (sameName(f.name, n)) return true; return false; };
    if (exists(base)) base += " keys";
    string candidate = base;
    for (int i = 2; exists(candidate); i++) candidate = base + " " + std::to_string(i);
    a.presetNameText = w(candidate); a.presetNameMode = 2; a.presetNameTarget.clear();
}
void openPresetName(App& a, int mode, const string& target = "") {
    a.presetNameMode = mode; a.presetNameTarget = w(target);
    if (mode == 1) a.presetNameText = w(target); else if (mode == 0) a.presetNameText = w(a.ed.suggestedPresetName()); else suggestImportName(a);
    a.dlg = App::PresetName; a.searchFocus = false; a.mouseField = -1; refreshWin(a);
}
void submitPresetName(App& a) {
    string n = u8(a.presetNameText);
    bool ok = false;
    if (a.presetNameMode == 1) ok = a.ed.renamePreset(u8(a.presetNameTarget), n);
    else if (a.presetNameMode == 2) ok = a.ed.applyImport(a.importPreview, true, n);
    else ok = a.ed.saveCurrentAsPreset(n);
    if (ok) { a.dlg = App::None; if (a.presetNameMode == 2) { a.page = App::PresetsPage; a.scrollPresets = 0; } refreshWin(a); }
    else { a.dlg = App::Message; a.dlgTitle = a.presetNameMode == 1 ? L"Could not rename the preset" : L"Could not save the preset"; a.dlgBody = w(a.ed.message); refreshWin(a); }
}
void applyMouseField(App& a) {
    if (a.mouseField < 0) return;
    std::wstring t = a.mouseEditText; for (auto& c : t) if (c == L',') c = L'.';
    wchar_t* end = nullptr; double v = wcstod(t.c_str(), &end);
    bool valid = end != t.c_str() && *end == 0 && std::isfinite(v) && v >= 0.1 && v <= 100.0;
    if (!valid) { a.ed.message = "Enter a number from 0.1 to 100, then press Enter."; a.ed.good = false; refreshWin(a); return; }
    bool aim = a.mouseField == 1; a.mouseField = -1; a.ed.setMouseSensitivity(aim, v); refreshWin(a);
}
void mouseStep(App& a, bool aim, double delta) {
    double cur = a.ed.numberOption(aim ? "mouse_aim_sensitivity" : "mouse_sensitivity", aim ? 5.0 : 8.0);
    double next = std::round((std::max(0.1, std::min(100.0, cur + delta))) * 10.0) / 10.0;
    a.ed.setMouseSensitivity(aim, next); refreshWin(a);
}
void mouseSlider(App& a, bool aim, const RECT& r, int mx) {
    int left = r.left + a.S(7), right = r.right - a.S(7);
    double frac = std::max(0.0, std::min(1.0, double(mx - left) / std::max(1, right - left)));
    double v = std::round((0.1 + frac * 19.9) * 10.0) / 10.0; a.ed.setMouseSensitivity(aim, v); refreshWin(a);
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
        case WM_MOUSEMOVE: a.mx = GET_X_LPARAM(lp); a.my = GET_Y_LPARAM(lp); { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, hwnd, 0 }; TrackMouseEvent(&t); } InvalidateRect(hwnd, nullptr, FALSE); return 0;
        case WM_MOUSELEAVE: a.mx = a.my = -1; InvalidateRect(hwnd, nullptr, FALSE); return 0;
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (a.ed.capturing) { captured(a, delta > 0 ? "WheelUp" : "WheelDown"); return 0; }
            POINT p{ GET_X_LPARAM(lp), GET_Y_LPARAM(lp) }; ScreenToClient(hwnd, &p);
            if (a.scrollKind && p.x >= a.scrollRect.left && p.x < a.scrollRect.right && p.y >= a.scrollRect.top && p.y < a.scrollRect.bottom) {
                int* at = a.scrollKind == 1 ? &a.scrollActions : a.scrollKind == 2 ? &a.scrollKeys : a.scrollKind == 3 ? &a.scrollPresets : a.scrollKind == 4 ? &a.scrollPicker : &a.scrollProblem;
                *at = std::max(0, std::min(a.scrollMax, *at - (delta > 0 ? 1 : -1) * a.S(90)));
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_SETCURSOR: if (LOWORD(lp) == HTCLIENT) { POINT p{}; GetCursorPos(&p); ScreenToClient(hwnd, &p); const auto* h = hotAt(a, p.x, p.y); if (h) { SetCursor(LoadCursor(nullptr, h->cursor == 1 ? IDC_IBEAM : IDC_HAND)); return TRUE; } } break;
        case WM_LBUTTONDOWN: {
            a.mx = GET_X_LPARAM(lp); a.my = GET_Y_LPARAM(lp);
            if (a.ed.capturing) { captured(a, "Mouse1"); return 0; }
            if (a.dlg != App::None) {
                const auto* h = hotAt(a, a.mx, a.my); if (!h) return 0;
                dialogClick(a, hwnd, h->id); return 0;
            }
            const auto* hh = hotAt(a, a.mx, a.my);
            if (a.movingKey) {
                if (hh && hh->id.rfind(L"vk:", 0) == 0) { chooseKey(a, u8(hh->id.substr(3)), true); return 0; }
                a.movingKey = false; a.ed.message = "Move cancelled. Nothing changed."; a.ed.good = true;
            }
            if (!hh) { a.searchFocus = false; a.pickerFocus = false; refreshWin(a); return 0; }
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
            if (id == L"addkey") { if (a.ed.startCapture()) { a.searchFocus = false; } refreshWin(a); return 0; }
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
            if (id.rfind(L"preset:export:", 0) == 0) { string name = u8(id.substr(14)); wstring def = w(Store::cleanName(name) + ".ini"); wstring f; if (pickFile(hwnd, true, f, L"Export preset as", def.c_str())) a.ed.exportPreset(name, fs::path(f)); refreshWin(a); return 0; }
            if (id.rfind(L"preset:delete:", 0) == 0) { a.presetNameTarget = w(u8(id.substr(14))); a.dlg = App::DeletePreset; refreshWin(a); return 0; }
            if (id.rfind(L"mouse:dec:", 0) == 0) { mouseStep(a, id.back() == L'1', -0.5); return 0; }
            if (id.rfind(L"mouse:inc:", 0) == 0) { mouseStep(a, id.back() == L'1', 0.5); return 0; }
            if (id.rfind(L"mouse:value:", 0) == 0) { a.mouseField = id.back() == L'1' ? 1 : 0; a.mouseEditText = wnum(a.ed.numberOption(a.mouseField == 1 ? "mouse_aim_sensitivity" : "mouse_sensitivity", a.mouseField == 1 ? 5.0 : 8.0)); a.searchFocus = false; refreshWin(a); return 0; }
            if (id.rfind(L"mouse:slider:", 0) == 0) { mouseSlider(a, id.back() == L'1', hh->r, a.mx); return 0; }
            if (id == L"mouse:invert:off") { a.ed.setInvertY(false); refreshWin(a); return 0; }
            if (id == L"mouse:invert:on") { a.ed.setInvertY(true); refreshWin(a); return 0; }
            if (id == L"picker:search") { a.pickerFocus = true; refreshWin(a); return 0; }
            refreshWin(a); return 0;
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
                if (vk == VK_ESCAPE) { a.dlg = App::None; refreshWin(a); }
                else if (vk == VK_RETURN) { auto list = pickerActions(a); if (!list.empty()) { a.ed.addActionToKey(a.ed.group, a.ed.selectedKey, list.front()->name); a.dlg = App::None; refreshWin(a); } }
                else if (vk == VK_BACK) { dropLastUtf8(a.pickerQuery); a.scrollPicker = 0; refreshWin(a); }
                return 0;
            }
            if (a.dlg != App::None) {
                if (vk == VK_ESCAPE && a.dlg != App::Message) { a.dlg = App::None; refreshWin(a); }
                else if (vk == VK_RETURN) { if (a.dlg == App::Message) dialogClick(a, hwnd, L"dlg:ok"); else if (a.dlg == App::Duplicate) dialogClick(a, hwnd, L"dlg:keep"); }
                return 0;
            }
            if (a.mouseField >= 0) {
                if (vk == VK_RETURN) applyMouseField(a);
                else if (vk == VK_ESCAPE) { a.mouseField = -1; refreshWin(a); return 0; }
                else if (vk == VK_BACK) { if (!a.mouseEditText.empty()) a.mouseEditText.pop_back(); refreshWin(a); return 0; }
                else return 0;
            }
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0, shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (ctrl && vk == 'Z') { if (shift) a.ed.redo(); else a.ed.undo(); refreshWin(a); return 0; }
            if (ctrl && vk == 'Y') { a.ed.redo(); refreshWin(a); return 0; }
            if (ctrl && vk == 'S') { if (!a.ed.save() && !a.ed.good) showMessage(a, L"Could not save", w(a.ed.message)); refreshWin(a); return 0; }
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
        case WM_GETMINMAXINFO: { auto* mm = reinterpret_cast<MINMAXINFO*>(lp); float s = a.scale; mm->ptMinTrackSize.x = int(1000 * s); mm->ptMinTrackSize.y = int(690 * s); return 0; }
        case WM_CLOSE: {
            if (a.ed.unsaved()) {
                int r = MessageBoxW(hwnd, L"You have unsaved changes. Save them before closing?", APP, MB_ICONWARNING | MB_YESNOCANCEL | MB_DEFBUTTON1);
                if (r == IDCANCEL) return 0;
                if (r == IDYES) { if (!a.ed.save()) { showMessage(a, L"Could not save", w(a.ed.message)); return 0; } }
            }
            DestroyWindow(hwnd); return 0;
        }
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
