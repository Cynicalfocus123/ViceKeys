// See window.hpp. GPL-3.0.
#include "window.hpp"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace {
constexpr float W = 1240, H = 640;
constexpr uint32_t PAGE = 0x160E1FF7, CARD = 0x231732FF, KEY = 0x2F2142FF, HOVER = 0x4A3568FF, EDGE = 0x48355FFF, INK = 0xFFF3ECFF, SOFT = 0xC3B0D2FF, DIM = 0x9A86ACFF, LIT = 0xFFC56EFF, LITINK = 0x3A2203FF,
    DROP = 0x45D6CCFF, RED = 0xFF5C8AFF, TAKEN = 0x6B5A80FF;
struct K { std::string name, cap; float x, y, w, h; };
constexpr float KX = 30, KY = 84;
const std::vector<K>& picture() {
    static const std::vector<K> all = [] {
        std::vector<K> o; struct I { const char* n; const char* c = nullptr; float w = 40; };
        auto row = [&](float x, float y, std::initializer_list<I> l) { for (auto& k : l) { if (*k.n == '+') { x += k.w; continue; } o.push_back({k.n, k.c ? k.c : k.n, KX + x, KY + y, k.w, 40}); x += k.w + 4; } };
        row(0, 0, {{"Esc"}, {"+", "", 44}, {"F1"}, {"F2"}, {"F3"}, {"F4"}, {"+", "", 22}, {"F5"}, {"F6"}, {"F7"}, {"F8"}, {"+", "", 22}, {"F9"}, {"F10"}, {"F11"}, {"F12"}});
        row(0, 52, {{"Grave", "`"}, {"1"}, {"2"}, {"3"}, {"4"}, {"5"}, {"6"}, {"7"}, {"8"}, {"9"}, {"0"}, {"Minus", "-"}, {"Equals", "="}, {"Backspace", "Backspace", 84}});
        row(0, 96, {{"Tab", "Tab", 62}, {"Q"}, {"W"}, {"E"}, {"R"}, {"T"}, {"Y"}, {"U"}, {"I"}, {"O"}, {"P"}, {"LBracket", "["}, {"RBracket", "]"}, {"Backslash", "\\", 62}});
        row(0, 140, {{"CapsLock", "Caps", 73}, {"A"}, {"S"}, {"D"}, {"F"}, {"G"}, {"H"}, {"J"}, {"K"}, {"L"}, {"Semicolon", ";"}, {"Quote", "'"}, {"Enter", "Enter", 95}});
        row(0, 184, {{"LShift", "Shift", 95}, {"Z"}, {"X"}, {"C"}, {"V"}, {"B"}, {"N"}, {"M"}, {"Comma", ","}, {"Period", "."}, {"Slash", "/"}, {"RShift", "Shift", 117}});
        row(0, 228, {{"LCtrl", "Ctrl", 62}, {"LWin", "Win"}, {"LAlt", "Alt", 51}, {"Space", "Space", 282}, {"RAlt", "Alt", 51}, {"RWin", "Win"}, {"Menu", "Menu", 44}, {"RCtrl", "Ctrl", 54}});
        row(672, 0, {{"PrintScreen", "PrtSc"}, {"ScrollLock", "ScrLk"}, {"Pause"}});
        row(672, 52, {{"Insert", "Ins"}, {"Home"}, {"PageUp", "PgUp"}}); row(672, 96, {{"Delete", "Del"}, {"End"}, {"PageDown", "PgDn"}});
        row(716, 184, {{"Up", "\u2191"}}); row(672, 228, {{"Left", "\u2190"}, {"Down", "\u2193"}, {"Right", "\u2192"}});
        row(816, 52, {{"NumLock", "NumLk"}, {"NumDiv", "/"}, {"NumMul", "*"}, {"NumSub", "-"}});
        row(816, 96, {{"Num7", "7"}, {"Num8", "8"}, {"Num9", "9"}}); row(816, 140, {{"Num4", "4"}, {"Num5", "5"}, {"Num6", "6"}});
        row(816, 184, {{"Num1", "1"}, {"Num2", "2"}, {"Num3", "3"}}); row(816, 228, {{"Num0", "0", 84}, {"NumDecimal", "."}});
        o.push_back({"NumAdd", "+", KX + 948, KY + 96, 40, 84}); o.push_back({"NumEnter", "Enter", KX + 948, KY + 184, 40, 84});
        const float x = KX + 996;
        o.push_back({"Mouse1", "Left", x + 32, KY, 48, 96}); o.push_back({"Mouse2", "Right", x + 136, KY, 48, 96});
        o.push_back({"WheelUp", "\u2191", x + 84, KY, 48, 30}); o.push_back({"Mouse3", "Click", x + 84, KY + 33, 48, 30}); o.push_back({"WheelDown", "\u2193", x + 84, KY + 66, 48, 30});
        o.push_back({"Mouse5", "5", x, KY + 104, 40, 40}); o.push_back({"Mouse4", "4", x, KY + 150, 40, 40});
        return o;
    }();
    return all;
}
std::string sentence(const std::string& action, const std::string& key) { return action + " is on " + keys::label(key) + " now."; }
}  // namespace

bool Window::place(const std::string& key, float w, float h, float& x, float& y) {
    const float u = std::min(w / W, h / H) * 0.9f, l = (w - W * u) / 2, t = (h - H * u) / 2;
    for (auto& k : picture()) if (k.name == key) { x = (l + (k.x + k.w / 2) * u) / w; y = (t + (k.y + k.h / 2) * u) / h; return true; }
    return false;
}
void Window::box(float x, float y, float w, float h, uint32_t c, float r, float line) { cv->box((left + x * unit) / sw, (top + y * unit) / sh, w * unit / sw, h * unit / sh, c, r * unit / sh, line * unit / sh); }
void Window::text(const std::string& t, float x, float y, float size, uint32_t c, int align, int font, float most) {
    float s = size;
    if (most > 0) while (s > 8 && cv->width(t.c_str(), s * unit / sh, font) * sw / unit > most) s -= 0.5f;
    cv->text(t.c_str(), (left + x * unit) / sw, (top + (y + (size - s) / 2) * unit) / sh, s * unit / sh, c, align, font);
}
bool Window::button(const std::string& t, float x, float y, float w, bool on, bool strong) {
    const bool hot = on && in(x, y, w, 36) && dragging.empty(); if (hot) over = true;
    box(x, y, w, 36, !on ? CARD : strong ? LIT : hot ? HOVER : KEY); if (!strong || !on) box(x, y, w, 36, hot ? SOFT : EDGE, 8, 1.2f);
    text(t, x + w / 2, y + 8, 15, !on ? TAKEN : strong ? LITINK : INK, 1, 0, w - 12);
    return hot && click;
}
void Window::put(const std::string& id, const std::string& key, bool asked) {
    const Action* a = set->find(id); if (!a) return;
    const std::string from = set->keyOf(id); const Action* other = set->on(key);
    if (auto* why = set->refuses(key)) { say(std::string(why) + ".", false); return; }
    if (other && other->id != id && !asked) { askKey = key; askAction = id; return; }
    if (other && other->id == id) { say("It stays on " + keys::label(key) + "."); return; }
    if (!set->put(id, key)) { say("Not saved: " + set->error, false); return; }
    std::string t = sentence(a->label, key);
    if (other) t += " " + other->label + (from.empty() ? std::string(" has no key now.") : " went to " + keys::label(from) + ".");
    if (auto* u = keys::usedBy(key)) t += std::string(" Note: ") + u + " uses this key too.";
    selected = key; say(t);
}
void Window::remove(const std::string& id) {
    const Action* a = set->find(id); if (!a) return;
    if (set->remove(id)) say(a->label + " has no key now. Drag it from \"Without a key\" to set it again."); else say("Not saved: " + set->error, false);
}

void Window::frame(Canvas& c, const Pointer& p, keys::Tracker& t, uint64_t now, float w, float h) {
    cv = &c; sw = w; sh = h; unit = std::min(w / W, h / H) * 0.9f; left = (w - W * unit) / 2; top = (h - H * unit) / 2;
    mx = (p.x * w - left) / unit; my = (p.y * h - top) / unit; over = false;
    const bool down = p.held && !wasHeld, up = !p.held && wasHeld; wasHeld = p.held;
    if (down) px = mx, py = my;
    if (!p.held && !up) swallow = false;
    click = up && !swallow && std::fabs(mx - px) < 8 && std::fabs(my - py) < 8 && !picking();
    const bool asking = !askKey.empty();

    // ---- the keyboard's part
    if (picking()) {
        capture.frame(t, now);
        if (capture.state == keys::Capture::Got) put(moving, capture.key);
        else if (capture.state == keys::Capture::Cancelled) say("Nothing changed.");
        if (!picking()) capture.state = keys::Capture::Off, click = false, pressed.clear(), swallow = true;   // the button that was picked is still down, letting it go is no click
    } else for (auto& k : t.take()) {
        if (keys::isMouse(k)) continue;
        if (asking) { if (k == "Esc") askKey.clear(); else if (k == "Enter") { const auto key = askKey; askKey.clear(); put(askAction, key, true); } }
        else if (k == "Esc" && !dragging.empty()) dragging.clear(), pressed.clear();
        else if (k == "Esc" || k == set->openKey) { isOpen = false; dragging.clear(); return; }
        else if (k == "Delete" && set->on(selected)) remove(set->on(selected)->id);
        else selected = k;   // a pressed key is shown
    }

    box(0, 0, W, H, PAGE, 16); box(0, 0, W, H, EDGE, 16, 1.5f);
    text("ViceKeys", KX, 20, 28, INK, 0, 3); text("On foot", KX + 150, 30, 16, SOFT);
    if (button("Undo", W - 250, 20, 100, set->canUndo() && !asking) && !asking) { if (set->undo()) say("Undone."); else say(set->error, false); }
    if (button("Close", W - 140, 20, 110, !asking)) { isOpen = false; return; }

    // ---- the picture
    box(KX + 1040, KY + 60, 128, 208, CARD, 50); text("Mouse", KX + 1104, KY + 170, 14, DIM, 1);
    std::string under;
    for (auto& k : picture()) {
        const Action* a = set->on(k.name); const bool hot = !asking && !picking() && in(k.x, k.y, k.w, k.h); if (hot) under = k.name;
        const bool lifted = a && a->id == dragging, target = hot && !dragging.empty(), bad = set->refuses(k.name);
        box(k.x, k.y, k.w, k.h, lifted ? CARD : a ? LIT : target && !bad ? DROP : hot ? HOVER : KEY, 7);
        if (k.name == selected || target) box(k.x - 2, k.y - 2, k.w + 4, k.h + 4, target ? (bad ? RED : DROP) : INK, 9, 2);
        const uint32_t ink = lifted ? DIM : a ? LITINK : target && !bad ? LITINK : bad || keys::usedBy(k.name) ? TAKEN : SOFT;
        text(k.cap, k.x + k.w / 2, k.y + (a && !lifted ? 5 : k.h / 2 - 9), 14, ink, 1, 0, k.w - 6);
        if (a && !lifted) text(a->label, k.x + k.w / 2, k.y + k.h - 16, 10, ink, 1, 0, k.w - 4);
    }
    // actions on keys the picture doesn't have, and actions without a key
    float x = KX; const float ty = KY + 290; bool offPicture = false; std::string chip;
    text("Without a key", x, ty + 9, 15, DIM); x += 116;
    for (auto& a : set->actions) {
        const std::string k = set->keyOf(a.id); bool shown = false; for (auto& i : picture()) shown = shown || i.name == k;
        if (shown) continue;
        offPicture = true; const std::string name = a.label + (k.empty() ? "" : ": " + keys::label(k)); const float cw = cv->width(name.c_str(), 15 * unit / sh, 0) * sw / unit + 28;
        if (!asking && !picking() && in(x, ty, cw, 36)) chip = a.id;
        box(x, ty, cw, 36, a.id == dragging ? CARD : LIT); text(name, x + cw / 2, ty + 8, 15, a.id == dragging ? DIM : LITINK, 1); x += cw + 8;
    }
    if (!offPicture) text("Every action has a key.", x, ty + 9, 15, SOFT);

    // ---- drag and drop
    const float bx = W - KX - 250, by = ty - 2; const bool bin = !dragging.empty() && in(bx, by, 250, 40);
    if (!dragging.empty()) { box(bx, by, 250, 40, bin ? RED : CARD); box(bx, by, 250, 40, RED, 8, 1.5f); text("Drop here to delete", bx + 125, by + 11, 15, bin ? LITINK : RED, 1); }
    if (down && !swallow && !asking && !picking()) pressed = !chip.empty() ? chip : set->on(under) ? set->on(under)->id : "";
    if (p.held && !pressed.empty() && dragging.empty() && (std::fabs(mx - px) >= 8 || std::fabs(my - py) >= 8)) dragging = pressed;
    if (up && !swallow) {
        if (!dragging.empty()) {
            const std::string id = dragging; dragging.clear();
            if (bin && !set->keyOf(id).empty()) remove(id); else if (!under.empty()) put(id, under); else say("Nothing changed. Let go over a key to move it there.");
        } else if (click && !under.empty()) selected = under;
        else if (click && !chip.empty()) { moving = chip; capture.start(t, now); t.take(); click = false; }
        pressed.clear();
    }

    // ---- the key that is picked
    const float dy = ty + 56; box(KX, dy, W - 2 * KX, 104, CARD, 12);
    const Action* a = set->on(selected);
    if (picking()) {
        const Action* m = set->find(moving);
        text("Press the new key for " + (m ? m->label : moving), KX + 24, dy + 22, 24, LIT, 0, 3); text("Any key, mouse button or wheel turn. Esc cancels.", KX + 24, dy + 60, 16, SOFT);
    } else if (selected.empty()) {
        text("Click a key, or press it", KX + 24, dy + 22, 24, INK, 0, 3); text("Then set, change or delete what it does. You can also drag a colored key onto another one.", KX + 24, dy + 60, 16, SOFT);
    } else {
        const char* bad = set->refuses(selected); const char* u = keys::usedBy(selected);
        text(keys::label(selected), KX + 24, dy + 18, 24, INK, 0, 3, 330);
        text(a ? a->label : bad ? std::string(bad) : u ? std::string("Used by ") + u : "Does nothing in ViceKeys", KX + 24, dy + 58, 16, a ? LIT : SOFT, 0, 0, 330);
        float b = KX + 390;
        if (a) {
            if (button("Press new key", b, dy + 34, 170, !asking, true)) { moving = a->id; t.take(); capture.start(t, now); click = false; }
            const std::string id = a->id, usual = a->usual;
            if (button("Delete", b + 182, dy + 34, 120, !asking)) remove(id);
            if (button("Reset to " + keys::label(usual), b + 314, dy + 34, 190, !asking && selected != usual)) put(id, usual);
        } else if (!bad) {
            text("Set:", b, dy + 43, 15, DIM); b += 44;
            for (auto& i : set->actions) { const float bw = cv->width(i.label.c_str(), 15 * unit / sh, 0) * sw / unit + 32; if (button(i.label, b, dy + 34, bw, !asking)) { put(i.id, selected); break; } b += bw + 8; }
        }
    }
    if (up) swallow = false;
    text(message, KX, H - 62, 16, good ? DROP : RED, 0, 0, W - 2 * KX);
    text("Changes are saved at once and work right away.   " + keys::label(set->openKey) + " or Esc closes this window.", KX, H - 34, 14, DIM);

    if (!dragging.empty()) if (auto* d = set->find(dragging)) { const float dw = cv->width(d->label.c_str(), 15 * unit / sh, 0) * sw / unit + 28; box(mx + 12, my + 12, dw, 34, LIT); text(d->label, mx + 12 + dw / 2, my + 19, 15, LITINK, 1); }
    if (asking) {
        box(0, 0, W, H, 0x0A0610B0, 16); const float qx = W / 2 - 260, qy = 220; box(qx, qy, 520, 180, CARD, 14); box(qx, qy, 520, 180, LIT, 14, 1.5f);
        const Action *mine = set->find(askAction), *other = set->on(askKey); const std::string from = set->keyOf(askAction);
        text(keys::label(askKey) + " is in use", W / 2, qy + 24, 24, INK, 1, 3);
        text((other ? other->label : "") + (from.empty() ? " would have no key then." : " would go to " + keys::label(from) + "."), W / 2, qy + 66, 16, SOFT, 1, 0, 480);
        const std::string key = askKey;
        if (button(from.empty() ? "Replace" : "Swap them", W / 2 - 170, qy + 112, 160, true, true)) { askKey.clear(); if (mine) put(askAction, key, true); }
        else if (button("Cancel", W / 2 + 10, qy + 112, 160)) askKey.clear(), say("Nothing changed.");
    }
}
