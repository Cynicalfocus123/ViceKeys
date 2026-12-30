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
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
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
    BAD = RGB(255, 160, 140), DARK = RGB(22, 19, 15), REDBACK = RGB(85, 38, 31);
const wchar_t* APP = L"ViceKeys";
const wchar_t* FILTER = L"ViceKeys key files (*.ini)\0*.ini\0All files (*.*)\0*.*\0";

wstring w(const std::string& s) { if (s.empty()) return L""; int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0); wstring o(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &o[0], n); return o; }
std::string u8(const wstring& s) { if (s.empty()) return ""; int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr); std::string o(n, 0); WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), &o[0], n, nullptr, nullptr); return o; }
void dropLastUtf8(std::string& s) { while (!s.empty()) { unsigned char c = s.back(); s.pop_back(); if ((c & 0xC0) != 0x80) break; } }
bool existsFolder(const fs::path& p) { std::error_code e; return fs::is_directory(p, e); }
bool existsFile(const fs::path& p) { std::error_code e; return fs::is_regular_file(p, e); }

struct App {
    ViceEditor ed;
    HWND hwnd = nullptr;
    int W = 1200, H = 800, mx = -1, my = -1;
    float scale = 1.f, lastScale = 1.f;
    HBRUSH bgBrush = nullptr;
    HFONT regular = nullptr, semibold = nullptr, bold = nullptr;
    struct Hot { RECT r{}; std::wstring id; int cursor = 0; };   // cursor 0 hand, 1 text
    std::vector<Hot> hots;
    RECT listRect{}; int rowH = 54, scrollMax = 0, scrollPx = 0;
    bool searchFocus = false;
    enum Dlg { None, Duplicate, ResetAll, ResetAction, Import, Message } dlg = None;
    wstring dlgTitle, dlgBody;

    int S(float v) const { return std::max(1, int(std::lround(v * scale))); }
    RECT R(float x, float y, float w, float h) const { return RECT{ S(x), S(y), S(x + w), S(y + h) }; }
    bool inside(const RECT& r) const { return mx >= r.left && mx < r.right && my >= r.top && my < r.bottom; }
    void makeFonts() {
        auto mk = [&](int px, int weight, const wchar_t* face) { return CreateFontW(-S(float(px)), 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face); };
        if (regular) DeleteObject(regular); if (semibold) DeleteObject(semibold); if (bold) DeleteObject(bold);
        regular = mk(14, FW_NORMAL, L"Segoe UI"); semibold = mk(14, FW_SEMIBOLD, L"Segoe UI Semibold"); bold = mk(24, FW_BOLD, L"Bahnschrift");
        lastScale = scale;
    }
};
App* app = nullptr;

void fillRect(HDC dc, const RECT& r, COLORREF c) { HBRUSH b = CreateSolidBrush(c); FillRect(dc, &r, b); DeleteObject(b); }
void roundBox(HDC dc, const RECT& r, COLORREF fill, COLORREF border, int radius) {
    int rad = radius;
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
int labelW(HDC dc, const wstring& t, HFONT f) { SelectObject(dc, f); SIZE sz{}; GetTextExtentPoint32W(dc, t.c_str(), int(t.size()), &sz); return sz.cx; }
void addHot(App& a, const RECT& r, const wstring& id, int cursor = 0) { a.hots.push_back({ r, id, cursor }); }
void button(HDC dc, App& a, float x, float y, float w, float h, const wstring& text, const wstring& id, bool primary = false, bool enabled = true, bool danger = false) {
    RECT r = a.R(x, y, w, h); bool hover = enabled && a.inside(r);
    roundBox(dc, r, !enabled ? CARD : primary ? (hover ? RGB(255, 148, 96) : ORANGE) : danger ? (hover ? REDBACK : RAISED) : (hover ? HOVER : RAISED),
             !enabled ? EDGE : primary ? ORANGE : danger ? RGB(120, 65, 55) : (hover ? ORANGE_LIGHT : EDGE), a.S(h * 0.28f));
    label(dc, text, r, !enabled ? DIM : (primary ? DARK : danger ? BAD : INK), a.semibold, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
    if (enabled) addHot(a, r, id, 0);
}
void field(HDC dc, App& a, float x, float y, float w, float h, const wstring& text, const wstring& hint, bool focused) {
    RECT r = a.R(x, y, w, h); roundBox(dc, r, RGB(20, 22, 25), focused ? ORANGE : EDGE, a.S(10));
    RECT inner{r.left + a.S(12), r.top, r.right - a.S(12), r.bottom};
    label(dc, text.empty() && !focused ? hint : text + (focused ? L"|" : L""), inner, text.empty() && !focused ? DIM : INK, a.regular, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    addHot(a, r, L"search", 1);
}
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
void draw(HDC dc, App& a, int W, int H) {
    fillRect(dc, RECT{0, 0, W, H}, BG);
    const float margin = 20, top = 16;
    // Header.
    RECT logo = a.R(margin, top + 2, 36, 36); roundBox(dc, logo, ORANGE, ORANGE, a.S(10)); label(dc, L"VK", logo, DARK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
    RECT title = a.R(margin + 48, top - 4, 360, 34); label(dc, L"ViceKeys", title, INK, a.bold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    RECT sub = a.R(margin + 49, top + 28, 520, 20); label(dc, L"Keybind editor for GTA 6 on PC  ·  changes are written to vicekeys.ini", sub, SOFT, a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    RECT pathRect = a.R(std::max(420.f, float(W) / a.scale - 360.f), top + 8, std::min(340.f, float(W) / a.scale - margin * 2 - 420.f), 28);
    if (pathRect.right > pathRect.left) label(dc, w(Store::utf8(a.ed.store.ini)), pathRect, DIM, a.regular, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_PATH_ELLIPSIS);
    // Toolbar.
    float ty = 66, th = 48; RECT bar = a.R(margin, ty, float(W) / a.scale - margin * 2, th); roundBox(dc, bar, CARD, EDGE, a.S(12));
    float bx = margin + 10, by = ty + 8, bh = 32, bgap = 6;
    auto tool = [&](const wchar_t* text, const wchar_t* id, float ww, bool primary = false, bool enabled = true, bool danger = false) { button(dc, a, bx, by, ww, bh, text, id, primary, enabled, danger); bx += ww + bgap; };
    tool(L"Save", L"save", 70, true, a.ed.loaded && a.ed.unsaved());
    tool(L"Save as", L"saveas", 82, false, a.ed.loaded);
    tool(L"Import", L"import", 74, false, a.ed.loaded);
    tool(L"Export", L"export", 74, false, a.ed.loaded);
    tool(L"Undo", L"undo", 64, false, a.ed.canUndo());
    tool(L"Redo", L"redo", 64, false, a.ed.canRedo());
    tool(L"Reset all", L"resetall", 86, false, a.ed.loaded, true);
    float searchX = bx + 6, searchW = float(W) / a.scale - margin - 10 - searchX;
    if (searchW > 180) field(dc, a, searchX, by, searchW, bh, w(a.ed.query), L"Search actions or keys…", a.searchFocus);

    float bodyY = 124, bodyH = float(H) / a.scale - bodyY - 38, bodyW = float(W) / a.scale - margin * 2;
    float sideW = std::max(182.f, std::min(218.f, bodyW * 0.18f)), gap = 12.f;
    float rest = bodyW - sideW - gap * 2; float listW = std::max(315.f, std::min(470.f, rest * 0.43f)); float detailX = margin + sideW + gap + listW + gap; float detailW = bodyW - sideW - gap * 2 - listW;
    // Sidebar.
    RECT side = a.R(margin, bodyY, sideW, bodyH); roundBox(dc, side, CARD, EDGE, a.S(12));
    label(dc, L"GROUPS", a.R(margin + 16, bodyY + 12, sideW - 32, 18), DIM, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    float gy = bodyY + 40, gh = std::min(34.f, (bodyH - 52.f) / 11.f - 4.f); if (gh < 24) gh = 24;
    for (auto gid : ViceEditor::groupIds()) {
        const GroupView* g = nullptr; for (auto& v : a.ed.views) if (v.id == gid) g = &v; if (!g) continue;
        RECT r = a.R(margin + 10, gy, sideW - 20, gh); bool hov = a.inside(r), on = a.ed.group == gid;
        if (on) roundBox(dc, r, HOVER, ORANGE, a.S(8)); else if (hov) roundBox(dc, r, RAISED, EDGE, a.S(8));
        if (on) { RECT dot = a.R(margin + 18, gy + gh * 0.5f - 3, 6, 6); roundBox(dc, dot, ORANGE, ORANGE, a.S(3)); }
        label(dc, w(g->title), RECT{ r.left + a.S(30), r.top, r.right - a.S(8), r.bottom }, on ? INK : SOFT, on ? a.semibold : a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        addHot(a, r, L"group:" + w(gid));
        gy += gh + 4;
    }
    // Action list.
    RECT listCard = a.R(margin + sideW + gap, bodyY, listW, bodyH); roundBox(dc, listCard, CARD, EDGE, a.S(12));
    const GroupView* cg = a.ed.currentGroup(); bool searching = !a.ed.query.empty();
    wstring heading = searching ? wstring(L"Search") : (cg ? w(cg->title) : L"Actions");
    label(dc, heading, a.R(margin + sideW + gap + 16, bodyY + 12, listW - 90, 26), INK, a.bold, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    wstring countText = searching ? std::to_wstring(a.ed.searchResults.size()) + L" results" : (cg ? std::to_wstring(cg->actions.size()) + L" actions" : L"");
    label(dc, countText, a.R(margin + sideW + gap + listW - 130, bodyY + 16, 114, 20), DIM, a.regular, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    a.listRect = a.R(margin + sideW + gap + 8, bodyY + 48, listW - 16, bodyH - 58);
    RECT lr = a.listRect; int rows = searching ? int(a.ed.searchResults.size()) : (cg ? int(cg->actions.size()) : 0);
    int rh = a.S(54); a.rowH = 54; int viewH = lr.bottom - lr.top; a.scrollMax = std::max(0, rows * rh - viewH); a.scrollPx = std::max(0, std::min(a.scrollPx, a.scrollMax));
    int first = a.scrollPx / rh, offset = a.scrollPx % rh;
    HRGN clip = CreateRectRgn(lr.left, lr.top, lr.right, lr.bottom); SelectClipRgn(dc, clip);
    for (int i = first, y = lr.top - offset; i < rows; ++i, y += rh) {
        if (y >= lr.bottom) break; if (y + rh <= lr.top) continue;
        RECT r{ lr.left, y + a.S(2), lr.right, y + rh - a.S(2) }; bool hov = a.inside(r);
        if (searching) {
            auto& hit = a.ed.searchResults[size_t(i)]; bool on = a.ed.selected == hit.action && a.ed.group == hit.group;
            roundBox(dc, r, on ? HOVER : (hov ? RAISED : CARD), on ? ORANGE : (hov ? EDGE : CARD), a.S(9));
            RECT a1{r.left + a.S(14), r.top + a.S(5), r.right - a.S(12), r.top + a.S(29)}; label(dc, w(hit.label), a1, INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            wstring groupTitle; for (auto& g : a.ed.views) if (g.id == hit.group) groupTitle = w(g.title);
            RECT a2{ r.left + a.S(14), r.top + a.S(29), r.right - a.S(12), r.bottom - a.S(3) };
            label(dc, groupTitle + L"  ·  " + (hit.keys.empty() ? wstring(L"No key") : w(hit.keys)), a2, hit.keys.empty() ? DIM : SOFT, a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            addHot(a, r, L"searchhit:" + w(hit.group) + L":" + w(hit.action));
        } else if (cg) {
            auto& av = cg->actions[size_t(i)]; bool on = a.ed.selected == av.name;
            roundBox(dc, r, on ? HOVER : (hov ? RAISED : CARD), on ? ORANGE : (hov ? EDGE : CARD), a.S(9));
            if (on) { RECT bar2{ r.left, r.top + a.S(7), r.left + a.S(3), r.bottom - a.S(7) }; fillRect(dc, bar2, ORANGE); }
            RECT a1{r.left + a.S(14), r.top + a.S(5), r.right - a.S(12), r.top + a.S(30)}; label(dc, w(av.label), a1, INK, on ? a.semibold : a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            wstring keysText; for (auto& k : av.keys) keysText += (keysText.empty() ? L"" : L"   ·   ") + w(keys::label(k));
            RECT a2{ r.left + a.S(14), r.top + a.S(29), r.right - a.S(12), r.bottom - a.S(3) };
            label(dc, av.keys.empty() ? wstring(L"No key set") : keysText, a2, av.keys.empty() ? DIM : SOFT, a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            addHot(a, r, L"act:" + w(av.name));
        }
    }
    SelectClipRgn(dc, nullptr); DeleteObject(clip);
    if (rows == 0) label(dc, searching ? L"No actions or keys match that search." : L"No actions in this group.", RECT{ lr.left + a.S(14), lr.top + a.S(18), lr.right - lr.left - a.S(28), a.S(26) }, DIM, a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    if (a.scrollMax > 0) { int trackH = viewH - 8; int thumbH = std::max(a.S(28), trackH * viewH / std::max(1, rows * rh)); int thumbY = lr.top + 4 + (trackH - thumbH) * a.scrollPx / a.scrollMax; RECT tr{ lr.right - a.S(5), lr.top + 4, lr.right - a.S(1), lr.bottom - 4 }; fillRect(dc, tr, RAISED); RECT th2{ tr.left, thumbY, tr.right, thumbY + thumbH }; fillRect(dc, th2, ORANGE); }

    // Detail card.
    RECT detail = a.R(detailX, bodyY, detailW, bodyH); roundBox(dc, detail, CARD, EDGE, a.S(12));
    const ActionView* av = a.ed.selectedAction();
    if (!av) { label(dc, L"Pick an action to change its keys.", a.R(detailX + 22, bodyY + 24, detailW - 44, 30), SOFT, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT); }
    else {
        float dx = detailX + 22, dw = detailW - 44, dy = bodyY + 20;
        label(dc, w(av->label), a.R(dx, dy, dw, 34), INK, a.bold, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
        wstring groupTitle; for (auto& g : a.ed.views) if (g.id == av->group) groupTitle = w(g.title);
        RECT badge = a.R(dx, dy + 38, std::min(dw, float(labelW(dc, groupTitle, a.semibold) / a.scale) + 24), 24); roundBox(dc, badge, RAISED, EDGE, a.S(12)); label(dc, groupTitle, badge, ORANGE_LIGHT, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
        RECT desc = a.R(dx, dy + 70, dw, 54); label(dc, w(av->description), desc, SOFT, a.regular, DT_WORDBREAK | DT_LEFT | DT_TOP | DT_EDITCONTROL);
        float ky = dy + 134; label(dc, L"KEYS FOR THIS ACTION", a.R(dx, ky, dw, 20), DIM, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        float cy = ky + 30, cx = dx; float rowLimit = dx + dw;
        for (auto& k : av->keys) {
            wstring kl = w(keys::label(k)); int tw = labelW(dc, kl, a.semibold); float cw = float(tw) / a.scale + 48;
            if (cx + cw > rowLimit && cx > dx) { cx = dx; cy += 42; }
            if (cy > bodyY + bodyH - 150) break;
            RECT chip = a.R(cx, cy, cw, 34); bool hov = a.inside(chip); roundBox(dc, chip, hov ? HOVER : RAISED, hov ? ORANGE_LIGHT : EDGE, a.S(9));
            RECT kr{chip.left + a.S(10), chip.top, chip.right - a.S(30), chip.bottom}; label(dc, kl, kr, INK, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
            RECT xr{chip.right - a.S(28), chip.top + a.S(2), chip.right - a.S(2), chip.bottom - a.S(2)}; label(dc, L"×", xr, SOFT, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_CENTER);
            addHot(a, xr, L"rm:" + w(av->name) + L"|" + w(k));
            cx += cw + 8;
        }
        if (av->keys.empty()) label(dc, L"No key set. Click Add key and press the key you want.", a.R(dx, cy, dw, 32), DIM, a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
        float buttonY = std::max(cy + 46, bodyY + bodyH - 116);
        button(dc, a, dx, buttonY, 132, 38, a.ed.capturing ? L"Press a key…" : L"Add key", L"addkey", true, true);
        button(dc, a, dx + 144, buttonY, 142, 38, L"Reset action", L"resetaction", false, true);
        label(dc, L"Add as many keys as you like. The same key can be kept or moved when it is already used.", a.R(dx, buttonY + 52, dw, 22), DIM, a.regular, DT_WORDBREAK | DT_LEFT | DT_TOP | DT_EDITCONTROL);
    }
    // Status.
    RECT statusR = a.R(margin, float(H) / a.scale - 28, bodyW, 20); fillRect(dc, RECT{statusR.left, statusR.top - 6, statusR.right, statusR.top - 5}, EDGE);
    wstring status = a.ed.capturing ? L"Press a key or mouse button. Esc cancels." : w(a.ed.message);
    label(dc, status, statusR, a.ed.capturing ? ORANGE_LIGHT : (a.ed.good ? SOFT : BAD), a.regular, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    if (a.ed.unsaved()) label(dc, L"Unsaved changes", statusR, ORANGE_LIGHT, a.semibold, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    if (a.dlg != App::None) dialogCard(dc, a, W, H);
}
wstring keyList(const vector<string>& v) { wstring o; for (auto& s : v) o += (o.empty() ? L"" : L", ") + w(core::findAction(s) ? core::findAction(s)->label : core::prettify(s)); return o; }
void dialogCard(HDC dc, App& a, int W, int H) {
    fillRect(dc, RECT{0, 0, W, H}, RGB(11, 13, 15));
    float dw = std::min(560.f, float(W) / a.scale - 40.f), dh = a.dlg == App::Duplicate ? 260.f : a.dlg == App::Import ? 258.f : 216.f; float dx = (float(W) / a.scale - dw) / 2, dy = (float(H) / a.scale - dh) / 2;
    RECT card = a.R(dx, dy, dw, dh); roundBox(dc, card, CARD, EDGE, a.S(14));
    wstring title, body;
    if (a.dlg == App::Duplicate) { title = L"That key is already used"; body = w(a.ed.dupKey) + L" already does " + keyList(a.ed.dupWith) + L" in this group.\n\nMove this action to the key, keep both actions, or cancel?"; }
    else if (a.dlg == App::ResetAll) { title = L"Reset every action?"; body = L"Every key goes back to the default layout. You can undo this."; }
    else if (a.dlg == App::ResetAction) { title = L"Reset this action?"; const ActionView* av = a.ed.selectedAction(); body = (av ? w(av->label) : wstring(L"This action")) + L" goes back to its default keys. You can undo this."; }
    else if (a.dlg == App::Import) { title = L"Import keys"; body = L"Choose a .ini key file. ViceKeys checks it first, backs up your current keys, and changes nothing if the file has a mistake. Only key files are accepted."; }
    else { title = a.dlgTitle; body = a.dlgBody; }
    label(dc, title, a.R(dx + 24, dy + 18, dw - 48, 32), INK, a.bold, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    label(dc, body, a.R(dx + 24, dy + 56, dw - 48, 94), SOFT, a.regular, DT_WORDBREAK | DT_LEFT | DT_TOP | DT_EDITCONTROL);
    if (a.dlg == App::Duplicate) {
        float bw = (dw - 48 - 20) / 3.f, by = dy + dh - 58;
        button(dc, a, dx + 24, by, bw, 38, L"Move action here", L"dlg:replace", true, true);
        button(dc, a, dx + 24 + bw + 10, by, bw, 38, L"Keep both actions", L"dlg:keep", false, true);
        button(dc, a, dx + 24 + (bw + 10) * 2, by, bw, 38, L"Cancel", L"dlg:cancel", false, true);
    } else if (a.dlg == App::Import) {
        button(dc, a, dx + dw - 24 - 150, dy + dh - 58, 150, 38, L"Choose file…", L"dlg:choosefile", true, true);
        button(dc, a, dx + dw - 24 - 150 - 10 - 104, dy + dh - 58, 104, 38, L"Cancel", L"dlg:cancel", false, true);
    } else if (a.dlg == App::Message) {
        button(dc, a, dx + dw - 24 - 120, dy + dh - 58, 120, 38, L"OK", L"dlg:ok", true, true);
    } else {
        button(dc, a, dx + dw - 24 - 142, dy + dh - 58, 142, 38, a.dlg == App::ResetAll ? L"Reset everything" : L"Reset action", a.dlg == App::ResetAll ? L"dlg:resetall" : L"dlg:resetaction", true, true);
        button(dc, a, dx + dw - 24 - 142 - 10 - 104, dy + dh - 58, 104, 38, L"Cancel", L"dlg:cancel", false, true);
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
    std::error_code e; fs::create_directories(dir, e); int W = 1240, H = 840; a.W = W; a.H = H; a.scale = 1;
    ViceEditor base = a.ed; a.makeFonts();
    auto selectJump = [&] { a.ed = base; a.dlg = App::None; a.ed.selectGroup("foot"); a.ed.selectAction("JUMP"); auto* g = a.ed.currentGroup(); if (g) for (size_t i = 0; i < g->actions.size(); ++i) if (g->actions[i].name == "JUMP") a.scrollPx = int(i) * 54; };
    selectJump(); shot(a, dir, L"01-main.bmp", W, H);
    a.ed = base; a.dlg = App::None; a.ed.selectGroup("foot"); a.ed.setQuery("jump"); a.ed.selectAction("JUMP"); a.scrollPx = 0; shot(a, dir, L"02-search.bmp", W, H);
    selectJump(); a.ed.startCapture(); shot(a, dir, L"03-setting-key.bmp", W, H);
    a.ed = base; a.dlg = App::None; a.ed.selectGroup("foot"); a.ed.selectAction("RELOAD"); a.ed.startCapture(); ViceEditor::AddResult r = a.ed.pressKey("Space"); a.dlg = r == ViceEditor::Duplicate ? App::Duplicate : App::None; shot(a, dir, L"04-double-key-warning.bmp", W, H);
    a.ed = base; a.dlg = App::Import; shot(a, dir, L"05-import.bmp", W, H);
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
    if (!shots.empty()) { renderShots(a, fs::path(shots)); if (a.regular) DeleteObject(a.regular); if (a.semibold) DeleteObject(a.semibold); if (a.bold) DeleteObject(a.bold); return 0; }
    WNDCLASSEXW wc{}; wc.cbSize = sizeof wc; wc.lpfnWndProc = nullptr; wc.hInstance = inst; wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hbrBackground = a.bgBrush; wc.lpszClassName = L"ViceKeysEditor";
    wc.lpfnWndProc = windowProc;
    if (!RegisterClassExW(&wc)) return 1;
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    RECT minFrame{ 0, 0, 1000, 690 }; AdjustWindowRectEx(&minFrame, WS_OVERLAPPEDWINDOW, FALSE, 0);
    int ww = std::max(int(minFrame.right - minFrame.left), std::min(1240, sw - 60)), wh = std::max(int(minFrame.bottom - minFrame.top), std::min(840, sh - 90));
    a.hwnd = CreateWindowExW(0, L"ViceKeysEditor", L"ViceKeys", WS_OVERLAPPEDWINDOW, std::max(0, (sw - ww) / 2), std::max(0, (sh - wh) / 2), ww, wh, nullptr, nullptr, inst, nullptr);
    if (!a.hwnd) return 1;
    a.makeFonts(); ShowWindow(a.hwnd, show); UpdateWindow(a.hwnd);
    MSG msg{}; while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    if (a.regular) DeleteObject(a.regular); if (a.semibold) DeleteObject(a.semibold); if (a.bold) DeleteObject(a.bold); if (a.bgBrush) DeleteObject(a.bgBrush);
    return 0;
}

// Window and input work are below WinMain's helper for readability.
namespace {
void captured(App& a, const std::string& key) {
    if (!a.ed.capturing) return;
    ViceEditor::AddResult r = a.ed.pressKey(key);
    if (r == ViceEditor::Duplicate) a.dlg = App::Duplicate; else a.dlg = App::None;
    InvalidateRect(a.hwnd, nullptr, FALSE);
}
void searchChar(App& a, wchar_t ch) { a.ed.query += u8(wstring(1, ch)); a.ed.setQuery(a.ed.query); a.scrollPx = 0; InvalidateRect(a.hwnd, nullptr, FALSE); }
void searchBack(App& a) { dropLastUtf8(a.ed.query); a.ed.setQuery(a.ed.query); a.scrollPx = 0; InvalidateRect(a.hwnd, nullptr, FALSE); }
}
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
            if (p.x >= a.listRect.left && p.x < a.listRect.right && p.y >= a.listRect.top && p.y < a.listRect.bottom) { a.scrollPx = std::max(0, std::min(a.scrollMax, a.scrollPx - (delta > 0 ? 1 : -1) * a.S(a.rowH * 3))); InvalidateRect(hwnd, nullptr, FALSE); }
            return 0;
        }
        case WM_SETCURSOR: if (LOWORD(lp) == HTCLIENT) { POINT p{}; GetCursorPos(&p); ScreenToClient(hwnd, &p); const auto* h = hotAt(a, p.x, p.y); if (h) { SetCursor(LoadCursor(nullptr, h->cursor == 1 ? IDC_IBEAM : IDC_HAND)); return TRUE; } } break;
        case WM_LBUTTONDOWN: {
            a.mx = GET_X_LPARAM(lp); a.my = GET_Y_LPARAM(lp);
            if (a.ed.capturing) { captured(a, "Mouse1"); return 0; }
            if (a.dlg != App::None) {
                const auto* h = hotAt(a, a.mx, a.my); if (!h) return 0; wstring id = h->id;
                if (id == L"dlg:cancel" || id == L"dlg:ok") { a.dlg = App::None; if (id == L"dlg:ok") {} InvalidateRect(hwnd, nullptr, FALSE); return 0; }
                if (id == L"dlg:replace" || id == L"dlg:keep") { a.ed.resolveDuplicate(id == L"dlg:replace"); a.dlg = App::None; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
                if (id == L"dlg:resetall") { a.ed.resetAll(); a.dlg = App::None; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
                if (id == L"dlg:resetaction") { if (a.ed.selectedAction()) a.ed.resetAction(a.ed.selected); a.dlg = App::None; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
                if (id == L"dlg:choosefile") { wstring f; if (pickFile(hwnd, false, f, L"Choose a ViceKeys .ini file", nullptr)) { a.dlg = App::None; if (!a.ed.importFile(fs::path(f))) showMessage(a, L"Import refused", w(a.ed.message)); } InvalidateRect(hwnd, nullptr, FALSE); return 0; }
                return 0;
            }
            const auto* h = hotAt(a, a.mx, a.my); if (!h) { a.searchFocus = false; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            wstring id = h->id;
            if (id == L"search") { a.searchFocus = true; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (id == L"save") { a.searchFocus = false; if (!a.ed.save() && !a.ed.good) showMessage(a, L"Could not save", w(a.ed.message)); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (id == L"saveas") { wstring f; if (pickFile(hwnd, true, f, L"Save ViceKeys keys as")) { if (!a.ed.saveAs(fs::path(f)) && !a.ed.good) showMessage(a, L"Could not save", w(a.ed.message)); } InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (id == L"import") { a.dlg = App::Import; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (id == L"export") { wstring f; if (pickFile(hwnd, true, f, L"Export ViceKeys keys", L"ViceKeys-export.ini")) { if (!a.ed.exportFile(fs::path(f)) && !a.ed.good) showMessage(a, L"Could not export", w(a.ed.message)); } InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (id == L"undo") { a.ed.undo(); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (id == L"redo") { a.ed.redo(); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (id == L"resetall") { a.dlg = App::ResetAll; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (id == L"resetaction") { if (a.ed.selectedAction()) { a.dlg = App::ResetAction; InvalidateRect(hwnd, nullptr, FALSE); } return 0; }
            if (id.rfind(L"group:", 0) == 0) { a.ed.selectGroup(u8(id.substr(6))); a.scrollPx = 0; a.searchFocus = false; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (id.rfind(L"act:", 0) == 0) { a.ed.selectAction(u8(id.substr(4))); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (id.rfind(L"searchhit:", 0) == 0) { wstring rest = id.substr(10); size_t c = rest.find(L':'); if (c != wstring::npos) { SearchHit hit; hit.group = u8(rest.substr(0, c)); hit.action = u8(rest.substr(c + 1)); a.ed.selectSearchHit(hit); a.scrollPx = 0; a.searchFocus = false; } InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (id.rfind(L"rm:", 0) == 0) { wstring rest = id.substr(3); size_t c = rest.find(L'|'); if (c != wstring::npos) a.ed.removeKey(u8(rest.substr(0, c)), u8(rest.substr(c + 1))); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (id == L"addkey") { if (a.ed.startCapture()) { a.searchFocus = false; } InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            InvalidateRect(hwnd, nullptr, FALSE); return 0;
        }
        case WM_RBUTTONDOWN: if (a.ed.capturing) { captured(a, "Mouse2"); return 0; } break;
        case WM_MBUTTONDOWN: if (a.ed.capturing) { captured(a, "Mouse3"); return 0; } break;
        case WM_XBUTTONDOWN: if (a.ed.capturing) { captured(a, (GET_XBUTTON_WPARAM(wp) == XBUTTON1) ? "Mouse4" : "Mouse5"); return 0; } break;
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN: {
            if (lp & (1 << 30)) return 0;
            int vk = int(wp);
            if (a.ed.capturing) { if (vk == VK_ESCAPE) { a.ed.cancelCapture(); InvalidateRect(hwnd, nullptr, FALSE); return 0; } std::string k = keys::identify(vk, (lp >> 16) & 0xFF, (lp & (1 << 24)) != 0); if (!k.empty()) captured(a, k); return 0; }
            if (a.searchFocus) { if (vk == VK_BACK) { searchBack(a); return 0; } if (vk == VK_ESCAPE) { if (!a.ed.query.empty()) { a.ed.setQuery(""); InvalidateRect(hwnd, nullptr, FALSE); } else a.searchFocus = false; InvalidateRect(hwnd, nullptr, FALSE); return 0; } if (vk == VK_RETURN && !a.ed.searchResults.empty()) { a.ed.selectSearchHit(a.ed.searchResults.front()); a.scrollPx = 0; a.searchFocus = false; InvalidateRect(hwnd, nullptr, FALSE); return 0; } }
            bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0, shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            if (ctrl && vk == 'Z') { if (shift) a.ed.redo(); else a.ed.undo(); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (ctrl && vk == 'Y') { a.ed.redo(); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (ctrl && vk == 'S') { if (!a.ed.save() && !a.ed.good) showMessage(a, L"Could not save", w(a.ed.message)); InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            if (vk == VK_ESCAPE) { a.ed.query.clear(); a.ed.setQuery(""); a.searchFocus = false; InvalidateRect(hwnd, nullptr, FALSE); return 0; }
            break;
        }
        case WM_CHAR: if (a.searchFocus && !a.ed.capturing) { wchar_t ch = wchar_t(wp); if (ch >= 32 && ch != 127) searchChar(a, ch); return 0; } break;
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
