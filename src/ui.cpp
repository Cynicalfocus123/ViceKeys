#include "ui.hpp"
#include "engine.hpp"
#include "keys.hpp"
#include <cmath>
#include <cstdlib>
#include <cstring>
using namespace core;
namespace {
constexpr float W = 1440, H = 870;
constexpr uint32_t PAGE = 0x15171AFA, CARD = 0x1F2226FF, RAISED = 0x2C3036FF, HOVER = 0x3B4149FF, EDGE = 0x3F454DFF, INK = 0xF5F2ECFF, SOFT = 0xB6BAC0FF, DIM = 0x8A9098FF,
    MAIN = 0xFF7F45FF, SUN = 0xFFC45AFF, SEA = 0x4CCBB6FF, NIGHT = 0x16130FFF, WELL = 0x111315FF, BAD = 0xFFA08CFF, REDBACK = 0x55261FFF, REDINK = 0xFFC4B8FF;
constexpr uint32_t LIGHT[7] = {0x8DBBEFFF, 0xF2BC62FF, 0xF28F7BFF, 0x8FD093FF, 0x70CBC6FF, 0xE0D5BCFF, 0xB9BEC5FF};
struct Look3 { const char* name; uint32_t key[7], cap[7], ink, off, offLine, offInk, offCap, dot; };   // the keyboard's colours, by what a key is for
constexpr Look3 LOOKS[] = {
    {"Sunset", {0x8DBBEFFF, 0xF2BC62FF, 0xF28F7BFF, 0x8FD093FF, 0x70CBC6FF, 0xE0D5BCFF, 0xB9BEC5FF}, {0x173F6EFF, 0x6A4108FF, 0x7A2416FF, 0x1C5226FF, 0x0D4F4CFF, 0x5B4B22FF, 0x3A4048FF}, NIGHT, 0x23272BFF, 0x383E45FF, 0x8E949CFF, 0xA4AAB1FF, 0x16130FFF},
    {"Paper", {0xF3EEE4FF, 0xF3EEE4FF, 0xF3EEE4FF, 0xF3EEE4FF, 0xF3EEE4FF, 0xF3EEE4FF, 0xD9D6D0FF}, {0x1F5FBAFF, 0xA35A00FF, 0xC03A22FF, 0x1E7332FF, 0x08706CFF, 0x7A6226FF, 0x4B525AFF}, NIGHT, 0x23272BFF, 0x383E45FF, 0x8E949CFF, 0xA4AAB1FF, 0xE2551BFF},
    {"Dark", {0x234A78FF, 0x7F5213FF, 0x86331FFF, 0x265F30FF, 0x175F5CFF, 0x5E5434FF, 0x454B53FF}, {0xA9CEFAFF, 0xFFD693FF, 0xFFB5A4FF, 0xA9E6ADFF, 0x8FE6E1FF, 0xF0E6CEFF, 0xD3D7DCFF}, INK, 0x1B1E21FF, 0x30353BFF, 0x7E848CFF, 0x949AA2FF, SUN}};
const char* CATNAME[7] = {"Movement", "Actions", "Combat", "Vehicle", "Camera", "Menus", "Other"};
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
const char* taken(const std::string& k) { return keys::usedBy(k); }   // other programs answer to these
std::string lower(std::string t) { for (char& c : t) if (c >= 'A' && c <= 'Z') c += 32; return t; }
std::string norm(const std::string& t) {   // small letters and digits, one space between words: "1st / 3rd person" is "1st 3rd person"
    std::string o; for (unsigned char c : lower(t)) if (isalnum(c) || c >= 0x80) o += c; else if (!o.empty() && o.back() != ' ' && c != '\'') o += ' ';
    if (!o.empty() && o.back() == ' ') o.pop_back();
    return o.empty() && !t.empty() && t.find_first_not_of(' ') != std::string::npos ? t : o;   // a key such as ; or [
}
std::string also(const std::string& n) {   // other words people look for
    static const char* const words[][2] = {{"1st", "first person fps"}, {"3rd", "third person"}, {"sprint", "run"}, {"attack", "shoot fire punch hit"}, {"fire", "shoot"}, {"crouch", "duck sneak stealth"}, {"look behind", "back camera rear view"},
        {"enter vehicle", "exit get in out car"}, {"weapon wheel", "guns"}, {"cover", "hide"}, {"pickup", "take grab use"}, {"focus", "slow motion"}, {"handbrake", "brake drift"}, {"horn", "honk"}, {"lights", "headlights"}, {"accelerate", "gas throttle drive forward"}, {"fly up", "climb ascend"}, {"fly down", "descend"}, {"turn nose", "yaw"}, {"1st 3rd", "camera view"}};
    std::string o; for (auto& w : words) if (n.find(w[0]) != std::string::npos) o += " " + std::string(w[1]); return o;
}
bool foundIn(const std::string& q, const std::string& t) {   // every word of the search is in the text
    const std::string n = " " + norm(t) + also(norm(t)); std::string w; for (char c : norm(q) + " ") if (c != ' ') w += c; else if (!w.empty()) { if (n.find(w) == std::string::npos) return false; w.clear(); } return true;
}
std::string capOf(const std::string& k) { for (auto& e : keyboard()) if (e.name == k) return e.cap; return k == "Mouse1" ? "Left mouse" : k == "Mouse2" ? "Right mouse" : k == "Mouse3" ? "Middle mouse" : k == "Mouse4" ? "Side back mouse" : k == "Mouse5" ? "Side front mouse" : k == "WheelUp" ? "Mouse wheel up scroll" : k == "WheelDown" ? "Mouse wheel down scroll" : ""; }
std::string trimmed(std::string s) { while (!s.empty() && s[0] == ' ') s.erase(0, 1); while (!s.empty() && s.back() == ' ') s.pop_back(); return s; }
std::string count(size_t n, const char* one) { return std::to_string(n) + " " + one + (n == 1 ? "" : "s"); }
void dropLetter(std::string& v) { while (!v.empty()) { unsigned char c = v.back(); v.pop_back(); if ((c & 0xC0) != 0x80) break; } }
}  // namespace

// ---- state -------------------------------------------------------------------------------------------------------------
const View& UI::view() const { for (auto& v : views) if (stateId == v.st->id) return v; return views[0]; }
void UI::say(const std::string& t, bool ok) { message = t; good = ok; dirty = true; }
void UI::refresh() {
    model = std::make_unique<Model>(doc); views.clear();
    for (auto& s : STATES) views.push_back(stateView(*model, s));
    found = issues(*model, views); dirty = true;
}
void UI::start(const std::filesystem::path& folder) {
    store.open(folder); openKey = canonKey(store.setting("open_key", "Minus")); if (openKey.empty()) openKey = "Minus"; play = store.setting("play", "on") != "off"; preset = store.setting("preset", "");
    for (int i = 0; i < 3; i++) if (store.setting("keyboard_colours", "") == LOOKS[i].name) colours = i;
    loaded = store.load(doc);
    if (!loaded) return;
    savedText = doc.text(); original = store.original(); seen = store.stamp();
    if (store.presets().empty() && store.setting("first_run", "") != "done") { store.savePreset("My keys", savedText); preset = "My keys"; store.setSetting("preset", preset); store.setSetting("first_run", "done"); }
    shelf = store.presets(); backupCount = store.backups().size();
    Model m(original); before.clear(); for (auto& s : STATES) before.push_back(stateView(m, s));
    refresh();
}
void UI::show(const std::string& s) {
    if (!loaded) start(store.dir);
    poll(); wantsClose = false; query.clear(); mode = Look; dialog = None; settings = false; dirty = true;
    if (state(s)) stateId = s;
    if (loaded && !unsaved()) say("Drag a key onto another one to move it, or click it for more.");
}
void UI::poll() {
    long long t = store.stamp(); if (!loaded || t == seen) return;
    seen = t; if (unsaved()) return;
    Doc d; if (store.load(d) && d.text() != savedText) { doc = d; savedText = d.text(); undo.clear(); redo.clear(); refresh(); }
}
void UI::change(const Edit& e, const std::string& done) {
    mode = Look; dialog = None;
    if (!e.error.empty()) return say(e.error, false);
    std::string was = doc.text();
    if (e.doc.text() == was) return say(e.notes.empty() ? "Nothing to change there." : e.notes[0]);
    undo.push_back(was); if (undo.size() > 100) undo.erase(undo.begin()); redo.clear();
    doc = e.doc; refresh(); say(done + (e.notes.empty() ? "" : " " + e.notes[0]));
}
void UI::step(bool back) {
    auto &from = back ? undo : redo, &to = back ? redo : undo; if (from.empty()) return;
    to.push_back(doc.text()); doc = Doc::parse(from.back()); from.pop_back(); mode = Look; refresh(); say(back ? "Undone." : "Done again.");
}
bool UI::saveNow() {
    if (!store.save(doc)) { say("Not saved. " + store.error, false); return false; }
    savedText = doc.text(); seen = store.stamp(); backupCount = store.backups().size(); done.push_back("saved");
    say("Saved. It works in the game right away."); return true;
}
// A key file someone made: whole, or only the lines that differ from the default. It is used at once, and what is wrong in it is shown.
bool UI::bring(const std::filesystem::path& at) {
    std::string t; if (!Store::read(at, t)) { say("Couldn't open that file.", false); return false; }
    const Edit e = complete(Doc::parse(t), Store::original()); if (!e.error.empty()) { say(e.error, false); return false; }
    std::string b = Store::cleanName(Store::utf8(at.stem())), n = b; if (b.empty()) b = n = "Imported keys";
    std::error_code x; std::string same; for (int i = 2; std::filesystem::exists(store.presetPath(n), x) && !(Store::read(store.presetPath(n), same) && same == e.doc.text()); i++) n = b + " " + std::to_string(i);
    if (!store.savePreset(n, e.doc.text())) { say(store.error, false); return false; }
    shelf = store.presets(); take(e.doc.text(), n); wrong = e.notes; for (auto& i : model->issues) if (e.notes.empty()) wrong.push_back(i);
    done.push_back("imported " + n + ", " + std::to_string(wrong.size()) + " problems"); for (auto& i : wrong) done.push_back(i);
    if (wrong.empty()) say("Imported " + n + ". Your keys follow it now."); else { say("Imported " + n + ", but " + count(wrong.size(), "line") + " can't be used.", false); dialog = WrongDlg; scroll["dlg"] = 0; }
    return true;
}
void UI::take(const std::string& text, const std::string& name) {   // a whole file: a preset or a backup
    if (auto w = whyNotKeyFile(text); !w.empty()) return say(w, false);
    if (doc.text() != text) { undo.push_back(doc.text()); redo.clear(); }
    doc = Doc::parse(text); mode = Look; dialog = None; refresh();
    if (saveNow()) { std::string m = message; preset = name; store.setSetting("preset", name); if (!name.empty()) say("Using " + name + ". " + m); }
}
std::string UI::keyWith(const std::string& action, Row& row) const {
    for (auto& [k, slot] : view().keys) if (!internalKey(k)) for (auto& r : keyRows(*model, slot)) if (r.kind == Row::Action && r.action == upper(action)) { row = r; return k; }
    return "";
}
void UI::moveTo(const std::string& from, const std::string& to, bool asked) {
    if (from == to) { mode = Look; return say("Left where it was."); }
    if (to == "Esc" || from == "Esc") { mode = Look; return say("Esc stays the pause and back key.", false); }
    if (to == openKey) { mode = Look; return say(keyLabel(to) + " opens this window. Another key for that is in Settings.", false); }
    if (internalKey(to)) { mode = Look; return say("ViceKeys uses " + to + " itself. Pick another key.", false); }
    auto it = view().keys.find(to); auto* p = it == view().keys.end() ? nullptr : primary(it->second);
    if (p && !asked) { mode = Look; swapFrom = from; swapTo = to; dialog = SwapDlg; dirty = true; return; }
    const std::string other = p ? p->label : ""; std::string note; if (auto* t = taken(to)) note = std::string(" Note: ") + t + " uses this key too.";
    change(swapKeys(doc, stateId, from, to), (other.empty() ? "Moved from " + keyLabel(from) + " to " + keyLabel(to) + "." : "Swapped. " + other + " is on " + keyLabel(from) + " now.") + note);
    if (good) sel = to;
}
void UI::press(const std::string& k) {
    if (mode == Look) { sel = k; scroll["key"] = 0; say(""); return; }
    if (mode == Moving) return moveTo(sel, k);
    if (k == "Esc" || k == openKey || internalKey(k)) { mode = Look; return say(keyLabel(k) + " can't be used for that.", false); }
    if (mode == Placing) {
        Edit e{doc}; for (auto& w : placing) if (e.error.empty()) { auto n = addAction(e.doc, stateId, k, w); n.notes.clear(); e = n; }
        change(e, placingName + " is on " + keyLabel(k) + " now."); if (good) sel = k; return;
    }
    if (k == sel) { mode = Look; return say("Left where it was."); }
    auto r = moving[0]; change(moveRow(doc, stateId, sel, r, k), r.text + " is on " + keyLabel(k) + " now."); if (good) sel = k;
}
void UI::drop() {
    const std::string from = dragFrom, to = under; dragging = false;
    if (overBin) return dragOne ? change(removeRow(doc, stateId, from, dragRow), dragRow.text + " is off " + keyLabel(from) + ". It is in the list as No key.") : change(clearKey(doc, stateId, from), keyLabel(from) + " does nothing here now. What it did is in the list as No key.");
    if (to.empty() || to == from) return say("Nothing changed. Let go over a key to move it there.");
    if (!dragOne) return moveTo(from, to);
    sel = from; mode = MovingRow; moving = {dragRow}; press(to);
}

// ---- drawing ------------------------------------------------------------------------------------------------------------
void UI::box(float x, float y, float w, float h, uint32_t c, float r) { cv->box((left + x * unit) / sw, (top + y * unit) / sh, w * unit / sw, h * unit / sh, c, r * unit / sh); }
void UI::frameBox(float x, float y, float w, float h, uint32_t line, uint32_t fill, float r, float t) { box(x, y, w, h, line, r); box(x + t, y + t, w - 2 * t, h - 2 * t, fill, std::max(0.f, r - t)); }
float UI::width(const std::string& t, float size, int f) {
    if (widthsFor != unit || widths.size() > 6000) widths.clear(), widthsFor = unit;
    char k[24]; snprintf(k, sizeof k, "%d|%.2f|", f, size);
    auto [it, fresh] = widths.emplace(k + t, 0.f);
    if (fresh) it->second = cv->width(t.c_str(), size * unit / sh, f) * sw / unit;
    float w = it->second; if (w <= 0 && !t.empty()) widths.erase(it);   // not measured before the window is known
    return w;
}
void UI::write(const std::string& t, float x, float base, float size, uint32_t c, int f, int align) {
    static const float ascent[3] = {1.079f, 1.079f, 1.0f};
    if (!t.empty()) cv->text(t.c_str(), (left + x * unit) / sw, (top + (base - ascent[f] * size) * unit) / sh, size * unit / sh, c, align, f);
}
std::string UI::fit(const std::string& t, float room, float size, int f) {
    if (width(t, size, f) <= room) return t;
    size_t lo = 0, hi = t.size();   // the most letters that fit with "..." after them
    while (lo < hi) { size_t m = (lo + hi + 1) / 2; if (width(t.substr(0, m) + "...", size, f) <= room) lo = m; else hi = m - 1; }
    while (lo && ((unsigned char)t[lo] & 0xC0) == 0x80) lo--;
    return trimmed(t.substr(0, lo)) + "...";
}
std::vector<std::string> UI::wrap(const std::string& t, float room, float size, int f, bool& whole) {
    std::vector<std::string> o; std::string line, word; whole = true;
    for (size_t i = 0; i <= t.size(); i++) {
        if (i < t.size() && t[i] != ' ') { word += t[i]; continue; }
        if (word.empty()) continue;
        std::string j = line.empty() ? word : line + " " + word;
        if (width(j, size, f) <= room) line = j;
        else { if (width(word, size, f) > room) whole = false; if (!line.empty()) o.push_back(line); line = word; }
        word.clear();
    }
    if (!line.empty()) o.push_back(line);
    return o;
}
bool UI::over(float x, float y, float w, float h) const { return live && mx >= x && my >= y && mx < x + w && my < y + h && mx >= cx && my >= cy && mx < cx + cw && my < cy + ch; }
bool UI::hit(float x, float y, float w, float h) const { return in->click && over(x, y, w, h); }
void UI::clip(float x, float y, float w, float h) { cx = x; cy = y; cw = w; ch = h; cv->clip((left + x * unit) / sw, (top + y * unit) / sh, w * unit / sw, h * unit / sh); }
void UI::unclip() { cx = cy = 0; cw = ch = 1e9f; cv->unclip(); }
bool UI::button(const std::string& t, float x, float y, float w, float h, int look, bool on) {   // 0 plain, 1 main, 2 danger, 3 chosen
    bool o = on && over(x, y, w, h);
    uint32_t fill = !on ? 0x23272BFF : look == 1 ? (o ? 0xFF9666FF : MAIN) : look == 2 ? (o ? 0x7A3427FF : REDBACK) : look == 3 ? SUN : o ? HOVER : RAISED;
    box(x, y, w, h, fill, h / 2);
    write(fit(t, w - 14, 13, 1), x + w / 2, y + h / 2 + 4.7f, 13, !on ? DIM : look == 1 || look == 3 ? NIGHT : look == 2 ? REDINK : INK, 1, 1);
    return on && hit(x, y, w, h);
}
float UI::scroller(const std::string& id, float x, float y, float w, float h, float content) {
    float& s = scroll[id]; float most = std::max(0.f, content - h);
    if (over(x, y, w, h) && in->wheel) s -= in->wheel * 48.f;
    s = std::max(0.f, std::min(most, s));
    if (most > 0) { float b = std::max(24.f, h * h / content); box(x + w - 4, y + (h - b) * (s / most), 4, b, EDGE, 2); }
    return s;
}
void UI::textField(const std::string& hint, float x, float y, float w, std::string& v, bool active, bool english) {
    frameBox(x, y, w, 34, active ? SEA : EDGE, WELL, 17, active ? 1.5f : 1);
    std::string t = v; while (!t.empty() && width(t, 13, 0) > w - 34) { size_t n = 1; while (n < t.size() && ((unsigned char)t[n] & 0xC0) == 0x80) n++; t.erase(0, n); }
    write(v.empty() ? fit(hint, w - 30, 13, 0) : t, x + 15, y + 21.7f, 13, v.empty() ? DIM : INK);
    if (active) box(x + 16 + (v.empty() ? 0 : width(t, 13, 0)), y + 9, 1.5f, 16, SEA);
    if (!active) return;
    for (auto& k : in->keys) {
        if (k.ctrl && k.key == "V") { for (char c : cv->clipboard()) if ((unsigned char)c >= 32 && v.size() < 400) v += c; dirty = true; }
        else if (k.key == "Backspace") dropLetter(v), dirty = true;
        else if (!k.ctrl && k.key.size() == 1 && (k.text.empty() || (english && (unsigned char)k.text[0] >= 0x80))) v += lower(k.key), dirty = true;   // names of actions are English, whatever the keyboard types
        else if (!k.ctrl && !k.text.empty() && (unsigned char)k.text[0] >= 32 && v.size() < 200) v += k.text, dirty = true;
    }
}

// ---- the parts ------------------------------------------------------------------------------------------------------------
void UI::header() {
    write("ViceKeys", 28, 45, 29, INK, 2);
    float x = 190;
    std::string group = view().st->group;
    for (auto* g : {"On foot", "Vehicles", "Menus"}) {
        if (button(g, x, 18, 96, 36, group == g ? 3 : 0) && group != g) { for (auto& s : STATES) if (std::string(g) == s.group) { stateId = s.id; break; } mode = Look; settings = false; dirty = true; }
        x += 104;
    }
    x = 28; group = view().st->group;
    if (!settings) for (auto& s : STATES) if (group == s.group) {
        int warn = 0; for (auto& f : found) warn += f.state == s.id;
        float w = width(s.label, 13, 1) + 22 + (warn ? 18 : 0); bool on = stateId == s.id;
        if (on) box(x, 92, w, 3, SUN, 1.5f);
        write(s.label, x + 11, 84, 13, on ? INK : over(x, 64, w, 30) ? SUN : SOFT, 1);
        if (warn) box(x + w - 24, 71, 17, 17, 0x574016FF, 8.5f), write(std::to_string(warn), x + w - 15.5f, 83.4f, 11, SUN, 1, 1);
        if (hit(x, 64, w, 30)) stateId = s.id, mode = Look, scroll["key"] = scroll["acts"] = 0, say("");
        x += w + 4;
    }
    x = W - 28 - 34;
    if (button("X", x, 19, 34)) wantsClose = true;
    if (button(settings ? "Back to keys" : "Settings", x -= 124, 19, 116, 34, settings ? 3 : 0)) settings = !settings, mode = Look, dirty = true;
    bool u = unsaved();
    if (button(u ? "Save changes" : "Saved", x -= 134, 19, 126, 34, 1, u)) saveNow();
    if (button("Redo", x -= 76, 19, 68, 34, 0, !redo.empty())) step(false);
    if (button("Undo", x -= 76, 19, 68, 34, 0, !undo.empty())) step(true);
    if (!found.empty()) { std::string t = count(found.size(), "warning"); if (button(t, x -= 118, 19, 110)) dialog = IssuesDlg, dirty = true; }
}
void UI::keycap(const std::string& name, const std::string& cap, float x, float y, float w, float h) {
    auto it = view().keys.find(name); const Control* p = it == view().keys.end() ? nullptr : primary(it->second);
    std::string label; int cat = 6;
    if (p) { label = p->label.substr(0, p->label.rfind("As ", 0) == 0 ? p->label.find(" (") : std::string::npos); cat = p->cat; if (int n = extraCount(it->second)) label += " +" + std::to_string(n); }
    else if (name == openKey) label = "This window";
    else if (auto* t = taken(name)) label = t;
    else if (it == view().keys.end() || it->second.empty()) label = otherUse(*model, name);
    bool chosen = sel == name, o = over(x, y, w, h), changed = false; if (o) under = name;
    const bool lifted = dragging && !dragOne && dragFrom == name, target = dragging && o && dragFrom != name;
    for (auto& v : before) if (stateId == v.st->id) changed = slotSig(v, name) != slotSig(view(), name);
    const Look3& c = LOOKS[colours]; bool dim = !norm(query).empty() && !matched.count(name);   // a search leaves only what it found lit
    auto k = [&](uint32_t v) { return dim ? (v & ~0xFFu) | (v & 0xFF) / 4 : v; };
    uint32_t fill = lifted ? WELL : target ? SEA : k(p ? c.key[cat] : c.off);
    if (chosen) box(x - 4, y - 4, w + 8, h + 8, mode == Look ? INK : SUN, 12), box(x - 2, y - 2, w + 4, h + 4, PAGE | 0xFF, 10);
    frameBox(x, y, w, h, o ? (mode == Look ? INK : SUN) : p && !dim ? fill : k(c.offLine), dim ? WELL : fill, 8);
    if (dim) box(x, y, w, h, fill, 8);
    write(cap, x + 7, y + 14.5f, 11, k(p ? c.cap[cat] : c.offCap), 1);
    if (changed) box(x + w - 12, y + 6, 6, 6, c.dot, 3);
    if (!label.empty()) {
        std::vector<std::string> l; float size = 0; bool whole = false; size_t most = 1;
        for (auto [s, n] : {std::pair<float, size_t>{11, 2}, {10, 3}, {9, 3}, {8, 3}, {7.3f, 4}}) { size = s; most = n; l = wrap(label, w - 10, s, 1, whole); if (whole && l.size() <= n) break; }
        if (l.size() > most) l.resize(most), l.back() += "...";
        for (size_t i = 0; i < l.size(); i++) write(fit(l[i], w - 8, size, 1), x + 7, y + 28 + i * size * 1.16f, size, k(p ? c.ink : c.offInk), 1);
    }
    if (hit(x, y, w, h)) { if (mode == Look && p) dragFrom = name, dragOne = false, downX = mx, downY = my; press(name); }
}
void UI::board() {
    const float S = 1.16f, VS = 1.42f, x0 = 28, y0 = 112;
    for (auto& k : keyboard()) keycap(k.name, k.cap, x0 + k.x * S, y0 + k.y * VS, k.w * S, k.h * VS);
    // the mouse, as one
    const float x = 1200, w = W - 28 - x;
    box(x, y0, w, 382, CARD, 60);
    const float m = 12, half = (w - 3 * m - 44) / 2;
    keycap("Mouse1", "Left", x + m, y0 + 22, half, 104);
    keycap("Mouse2", "Right", x + w - m - half, y0 + 22, half, 104);
    keycap("WheelUp", "Up", x + m + half + 4, y0 + 14, w - 2 * m - 2 * half - 8, 52);
    keycap("WheelDown", "Down", x + m + half + 4, y0 + 74, w - 2 * m - 2 * half - 8, 52);
    keycap("Mouse3", "Middle", x + m, y0 + 138, w - 2 * m, 48);
    keycap("Mouse5", "Side, front", x + m, y0 + 198, w - 2 * m, 48);
    keycap("Mouse4", "Side, back", x + m, y0 + 258, w - 2 * m, 48);
    write("Mouse", x + w / 2, y0 + 346, 13, DIM, 1, 1);
}
void UI::keyPanel() {
    const float x = 28, y = 530, w = 480, h = 282;
    box(x, y, w, h, CARD, 18);
    auto it = view().keys.find(sel); rows.clear(); if (it != view().keys.end()) rows = keyRows(*model, it->second);
    std::string cap = keyLabel(sel); float kw = std::max(38.f, width(cap, 17, 1) + 24);
    box(x + 18, y + 16, kw, 38, SUN, 9); write(cap, x + 18 + kw / 2, y + 41, 17, NIGHT, 1, 1);
    write(mode == Look ? std::string("in ") + view().st->label : mode == Placing ? "Press or click a key for " + placingName : "Press or click the new key", x + 30 + kw, y + 40, 14, mode == Look ? SOFT : SUN, mode == Look ? 0 : 1);
    const float ly = y + 66, lh = 164, rh = 34; bool gone = false;
    if (rows.empty()) {
        std::string o = otherUse(*model, sel);
        write("Nothing here. Use Set action to give it something to do.", x + 18, ly + 22, 13, SOFT);
        if (!o.empty()) write(fit("Elsewhere it does: " + o + ".", w - 36, 13, 0), x + 18, ly + 44, 13, DIM);
    }
    float s = scroller("key", x + 10, ly, w - 20, lh, rows.size() * rh);
    clip(x + 10, ly, w - 26, lh);
    for (size_t i = 0; i < rows.size() && !gone; i++) {
        auto r = rows[i]; float ry = ly + i * rh - s; if (ry < ly - rh || ry > ly + lh) continue;
        bool o = over(x + 10, ry, w - 26, rh);
        if (o) box(x + 10, ry, w - 26, rh - 2, RAISED, 9);
        box(x + 20, ry + 12, 8, 8, LIGHT[r.cat], 4);
        std::string note = r.when; for (auto& q : r.words) if (!Engine::can(q)) note = "not working yet";
        if (r.src == SOption && r.option == "pressure_key") note = "not working yet";
        bool act = o && mode == Look && r.kind != Row::Blocked; float room = w - 70 - (act ? 146 : note.empty() ? 0 : std::min(170.f, width(note, 11, 0)) + 10);
        write(fit(r.text, room, 13, 1), x + 38, ry + 20.5f, 13, r.kind == Row::Also || r.kind == Row::Blocked ? DIM : INK, 1);
        if (act && hit(x + 10, ry, w - 26 - 146, rh)) dragFrom = sel, dragOne = true, dragRow = r, downX = mx, downY = my;
        if (!act) write(fit(note, 170, 11, 0), x + w - 28, ry + 20, 11, DIM, 0, 2);
        else {
            if (button("Move", x + w - 166, ry + 3, 62, 26)) { mode = MovingRow; moving = {r}; say("Press or click the key for " + r.text + ". Esc cancels."); }
            if (button("Remove", x + w - 100, ry + 3, 72, 26, 2)) { change(removeRow(doc, stateId, sel, r), r.text + " is off " + keyLabel(sel) + "."); gone = true; }
        }
    }
    unclip();
    const float by = y + h - 46; bool any = false; for (auto& r : rows) any = any || r.kind != Row::Blocked;
    if (mode != Look) { if (button("Cancel", x + 18, by, 100)) mode = Look, say("Cancelled."); return; }
    if (button("Press new key", x + 18, by, 126, 34, 1, any)) { mode = Moving; say("Press any key or mouse button, or turn the wheel. You can also click a key on the picture. Esc cancels."); }
    if (button("Set action", x + 152, by, 98)) dialog = AddDlg, field.clear(), scroll["dlg"] = 0, dirty = true;
    if (button("Delete", x + 258, by, 78, 34, 2, any)) change(clearKey(doc, stateId, sel), keyLabel(sel) + " does nothing here now. What it did is in the list as No key.");
    bool changed = false; for (auto& v : before) if (stateId == v.st->id) changed = slotSig(v, sel) != slotSig(view(), sel);
    if (button("Reset key", x + 344, by, 118, 34, 0, changed)) change(resetKey(doc, original, stateId, sel), keyLabel(sel) + " is as ViceKeys comes.");
}
// What the list shows: everything on the keys here, or what was searched for, here first and then everywhere else
void UI::search() {
    hits.clear(); matched.clear();
    const std::string q = norm(query); std::vector<std::string> words; std::string w;
    for (char c : q + " ") if (c != ' ') w += c; else if (!w.empty()) words.push_back(w), w.clear();
    std::set<std::string> have;
    auto add = [&](const std::string& label, const std::string& key, const std::string& st, int cat, const std::string& more) {
        int rank = 3; const std::string name = " " + norm(keyLabel(key) + " " + capOf(key) + " " + key) + " ", text = " " + norm(label + " " + more) + also(norm(label)) + " ";
        if (!words.empty()) {
            if (norm(keyLabel(key)) == q || norm(capOf(key)) == q || norm(key) == q) rank = 0;
            else for (auto& x : words) if (text.find((x.size() < 2 ? " " : "") + x) == std::string::npos && (x.size() < 2 || name.find(x) == std::string::npos)) return;
            if (rank && norm(label).rfind(q, 0) == 0) rank = 1; else if (rank && text.find(" " + q) != std::string::npos) rank = 2;
        }
        if (st == stateId) matched.insert(key); else rank += 10;
        if (!have.insert(label + "\n" + key).second) return;
        hits.push_back({label, key, st, cat, words.empty() ? cat : rank, {}});
    };
    for (int pass = 0; pass < (words.empty() ? 1 : 2); pass++) for (auto& v : views) {
        if ((stateId == v.st->id) != (pass == 0)) continue;
        for (auto& [k, slot] : v.keys) { if (internalKey(k)) continue; auto* p = primary(slot);
            for (auto& c : slot) if (!c.blocked && ((!c.generated && !c.internalAlias) || &c == p)) { std::string raw; for (auto& x : c.words) raw += x + " "; add(c.label, k, v.st->id, c.cat, raw); } }
    }
    for (auto& v : before) if (stateId == v.st->id) for (auto& [k, slot] : v.keys) for (auto& c : slot) {   // had a key at first, has none now
        if (c.blocked || c.src == SOption || (c.generated && !c.curated) || c.words.empty() || (c.internalAlias && slot.size() > 1 && !c.curated && c.src == SNative)) continue;
        bool there = false; for (auto& [k2, s2] : view().keys) for (auto& d : s2) for (auto& w : d.words) there = there || w == c.words[0];
        if (!there && (words.empty() || foundIn(query, c.label)) && have.insert(c.label + "\n").second) { Words w; for (auto& x : c.words) w.push_back(x); hits.push_back({c.label, "", stateId, c.cat, -1, w}); }
    }
    if (!words.empty()) { for (auto& k : keyboard()) if (auto* t = taken(k.name)) add(t, k.name, stateId, 6, ""); add("This window", openKey, stateId, 6, "vicekeys open menu"); }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.rank != b.rank ? a.rank < b.rank : a.label < b.label; });
}
void UI::actionPanel() {
    const float x = 524, y = 530, w = 480, h = 282;
    box(x, y, w, h, CARD, 18);
    write("Every action", x + 20, y + 38, 18, INK, 2);
    textField("Type to find an action or a key", x + 178, y + 16, w - 196, query, dialog == None && mode == Look, true);
    auto& l = hits;
    const float ly = y + 62, lh = h - 74, rh = 30; float s = scroller("acts", x + 10, ly, w - 20, lh, l.size() * rh);
    if (l.empty()) write("No key does this. Set action on the left has every action in the game.", x + 20, ly + 22, 13, SOFT);
    clip(x + 10, ly, w - 26, lh); int pick = -1;
    for (size_t i = 0; i < l.size(); i++) {
        float ry = ly + i * rh - s; if (ry < ly - rh || ry > ly + lh) continue;
        bool on = !l[i].key.empty() && l[i].key == sel && l[i].state == stateId;
        if (on || over(x + 10, ry, w - 26, rh)) box(x + 10, ry, w - 26, rh - 2, on ? RAISED : 0x272B30FF, 9);
        box(x + 20, ry + 10, 8, 8, LIGHT[l[i].cat], 4);
        const bool none = l[i].key.empty(); std::string k = none ? "No key" : keyLabel(l[i].key); float kw = std::max(26.f, width(k, 12, 1) + 16);
        std::string in; if (l[i].state != stateId) for (auto& s : STATES) if (l[i].state == s.id) in = s.label;
        float iw = in.empty() ? 0 : width(in, 11, 0) + 12; std::string t = fit(l[i].label, w - 80 - kw - iw, 13, 0);
        write(t, x + 38, ry + 18.7f, 13, INK); if (iw) write(in, x + 50 + width(t, 13, 0), ry + 18.7f, 11, DIM);
        box(x + w - 26 - kw, ry + 4, kw, 21, none ? REDBACK : LOOKS[colours].key[l[i].cat], 6); write(k, x + w - 26 - kw / 2, ry + 18.6f, 12, none ? REDINK : LOOKS[colours].cap[l[i].cat], 1, 1);
        if (hit(x + 10, ry, w - 26, rh)) pick = (int)i;
    }
    unclip();
    if (pick < 0) return;
    auto p = l[pick]; if (p.key.empty()) { mode = Placing; placing = p.words; placingName = p.label; say("Press or click the key for " + p.label + ". Esc cancels."); return; }
    if (p.state != stateId && mode == Look) stateId = p.state, scroll["acts"] = 0;
    press(p.key);
}
void UI::shelfPanel() {
    const float x = 1020, y = 530, w = W - 28 - x, h = 282;
    box(x, y, w, h, CARD, 18);
    write("Presets", x + 20, y + 38, 18, INK, 2);
    if (button("Save as preset", x + 18, y + 54, 206, 36, 1)) dialog = SaveDlg, field = preset.empty() ? "My keys" : preset + " 2", dirty = true;
    if (button("Import", x + 232, y + 54, w - 250, 36, 3)) dialog = ImportDlg, files = store.importable(), field.clear(), scroll["dlg"] = 0, dirty = true;
    const float ly = y + 102, lh = h - 114, rh = 42; float s = scroller("shelf", x + 10, ly, w - 20, lh, (shelf.size() + 1) * rh);
    clip(x + 10, ly, w - 26, lh); std::string use, del; bool plain = false;
    { const float ry = ly + shelf.size() * rh - s; const bool on = preset.empty() && !unsaved() && doc.text() == Store::original().text(); box(x + 10, ry, w - 30, rh - 6, on ? 0x43341FFF : 0x272B30FF, 12); write("ViceKeys default", x + 24, ry + 22.7f, 13, on ? SUN : INK, 1);
      if (button(on ? "In use" : "Use", x + w - 166, ry + 5, 62, 26, 0, !on)) plain = true; write("built in", x + w - 63, ry + 22.5f, 11, DIM, 0, 1); }
    for (size_t i = 0; i < shelf.size(); i++) {
        float ry = ly + i * rh - s; if (ry < ly - rh || ry > ly + lh) continue; auto& n = shelf[i].name; bool on = n == preset;
        box(x + 10, ry, w - 30, rh - 6, on ? 0x43341FFF : 0x272B30FF, 12);
        write(fit(n, w - 196, 13, 1), x + 24, ry + 22.7f, 13, on ? SUN : INK, 1);
        if (button(on ? "In use" : "Use", x + w - 166, ry + 5, 62, 26, 0, !on || unsaved())) use = n;
        if (button("Delete", x + w - 98, ry + 5, 70, 26, 2)) del = n;
    }
    unclip();
    if (plain) take(Store::original().text(), "");
    if (!del.empty()) dialog = DeleteDlg, target = del, dirty = true;
    if (!use.empty()) { std::string t; if (Store::read(store.presetPath(use), t)) take(t, use); else say("Couldn't read " + use + ".", false); }
}
void UI::settingsPage() {
    write("Settings", 28, 118, 24, INK, 2);
    const float x = 28, y = 140, w = 820, h = 526;
    box(x, y, w, h, CARD, 18);
    write("Your presets", x + 24, y + 42, 18, INK, 2); write("Sets of keys you can switch between, also while you play.", x + 24, y + 64, 13, SOFT);
    if (button("Save as preset", x + w - 306, y + 24, 160, 36, 1)) dialog = SaveDlg, field = preset.empty() ? "My keys" : preset + " 2", dirty = true;
    if (button("Import", x + w - 138, y + 24, 114, 36, 3)) dialog = ImportDlg, files = store.importable(), field.clear(), scroll["dlg"] = 0, dirty = true;
    const float ly = y + 86, lh = h - 104, rh = 56; float s = scroller("set", x + 16, ly, w - 32, lh, shelf.size() * rh);
    if (shelf.empty()) write("No presets yet.", x + 24, ly + 24, 13, SOFT);
    clip(x + 16, ly, w - 44, lh); std::string use, del, ren;
    for (size_t i = 0; i < shelf.size(); i++) {
        float ry = ly + i * rh - s; if (ry < ly - rh || ry > ly + lh) continue; auto& n = shelf[i].name; bool on = n == preset;
        box(x + 16, ry, w - 48, rh - 8, on ? 0x43341FFF : 0x272B30FF, 14);
        write(fit(n, w - 370, 15, 1), x + 36, ry + 30, 15, on ? SUN : INK, 1);
        if (button(on ? "In use" : "Use", x + w - 304, ry + 8, 78, 32, 0, !on || unsaved())) use = n;
        if (button("Rename", x + w - 218, ry + 8, 84, 32)) ren = n;
        if (button("Delete", x + w - 126, ry + 8, 80, 32, 2)) del = n;
    }
    unclip();
    box(x, y + 542, w, 98, CARD, 18);
    write("Keyboard colours", x + 24, y + 582, 18, INK, 2); write("How the keys on the map look.", x + 24, y + 606, 13, SOFT);
    for (int i = 0; i < 3; i++) { float bx = x + w - 24 - (3 - i) * 172 + 8; if (button(LOOKS[i].name, bx, y + 560, 164, 34, colours == i ? 3 : 0) && colours != i) { colours = i; store.setSetting("keyboard_colours", LOOKS[i].name); dirty = true; }
        for (int c = 0; c < 6; c++) box(bx + 12 + c * 24, y + 604, 20, 16, LOOKS[i].key[c], 4), box(bx + 17 + c * 24, y + 609, 10, 6, LOOKS[i].cap[c], 2); }
    const float rx = 868, rw = W - 28 - rx;
    box(rx, y, rw, 150, CARD, 18);
    write("Backups", rx + 24, y + 42, 18, INK, 2); write(count(backupCount, "backup") + ". One is made before every save, the newest 60 stay.", rx + 24, y + 66, 13, SOFT);
    if (button("Restore a backup", rx + 24, y + 92, 170, 36, 0, backupCount > 0)) dialog = RestoreDlg, files = store.backups(), scroll["dlg"] = 0, dirty = true;
    if (button("Back to the default keys", rx + 204, y + 92, 200, 36)) dialog = ResetDlg, dirty = true;
    box(rx, y + 166, rw, 236, CARD, 18);
    write("Playing", rx + 24, y + 208, 18, INK, 2); write("On: ViceKeys plays every key on the map.", rx + 24, y + 232, 13, SOFT); write("Off: the emulator's own keys play, and the map is only a picture.", rx + 24, y + 252, 13, SOFT);
    if (button("On", rx + 24, y + 270, 90, 36, play ? 3 : 0) && !play) play = true, store.setSetting("play", "on"), done.push_back("playing on"), dirty = true;
    if (button("Off", rx + 122, y + 270, 90, 36, play ? 0 : 3) && play) play = false, store.setSetting("play", "off"), done.push_back("playing off"), dirty = true;
    write(fit(status, rw - 48, 13, 1), rx + 24, y + 336, 13, SUN, 1); write("Camera speed is in the emulator's own settings.", rx + 24, y + 362, 13, DIM);
    box(rx, y + 418, rw, 222, CARD, 18);
    write("Opening this window", rx + 24, y + 460, 18, INK, 2); write("The key that opens and closes it in the game.", rx + 24, y + 484, 13, SOFT);
    if (button(keyLabel(openKey), rx + 24, y + 504, 130, 36)) dialog = OpenKeyDlg, dirty = true;
    write("Your files are in the mods folder, in ViceKeys.", rx + 24, y + 580, 13, SOFT); write("Import takes your own .ini files. An old truekeys.ini works too.", rx + 24, y + 602, 13, SOFT);
    if (!ren.empty()) dialog = RenameDlg, target = field = ren, dirty = true;
    if (!del.empty()) dialog = DeleteDlg, target = del, dirty = true;
    if (!use.empty()) { std::string t; if (Store::read(store.presetPath(use), t)) take(t, use); else say("Couldn't read " + use + ".", false); }
}
void UI::dialogs() {
    box(-left / unit, -top / unit, sw / unit, sh / unit, 0x08090AC8);
    const bool list = dialog == AddDlg || dialog == ImportDlg || dialog == RestoreDlg || dialog == IssuesDlg || dialog == WrongDlg;
    const float w = list ? 720 : 480, h = list ? 600 : 218, x = (W - w) / 2, y = (H - h) / 2; bool enter = false, shut = false;
    for (auto& k : in->keys) enter = enter || k.key == "Enter";
    frameBox(x, y, w, h, EDGE, CARD, 22);
    auto title = [&](const std::string& t, const std::string& s) { write(fit(t, w - 56, 21, 2), x + 28, y + 46, 21, INK, 2); write(fit(s, w - 56, 13, 0), x + 28, y + 70, 13, SOFT); };
    auto ok = [&](const char* t, int look, bool on) { bool r = button(t, x + w - 28 - 150, y + h - 54, 150, 36, look, on) || (enter && on); shut = button("Cancel", x + w - 28 - 258, y + h - 54, 100, 36); return r; };
    // a list of lines; returns the one that was clicked
    auto pickList = [&](float ly, size_t n, float rh, const std::function<void(size_t, float, bool)>& row) {
        int pick = -1; float lh = y + h - 66 - ly, s = scroller("dlg", x + 20, ly, w - 40, lh, n * rh); clip(x + 20, ly, w - 50, lh);
        for (size_t i = std::max(0.f, std::floor(s / rh)); i < n && i * rh - s < lh; i++) { float ry = ly + i * rh - s; bool o = over(x + 20, ry, w - 50, rh); if (o) box(x + 20, ry, w - 50, rh - 2, RAISED, 10); row(i, ry, o); if (hit(x + 20, ry, w - 50, rh)) pick = (int)i; }
        unclip(); return pick;
    };
    if (dialog == SwapDlg) {
        auto name = [&](const std::string& k) { auto it = view().keys.find(k); auto* p = it == view().keys.end() ? nullptr : primary(it->second); return p ? p->label : std::string("nothing"); };
        title(keyLabel(swapTo) + " is in use", "It does " + name(swapTo) + " in " + view().st->label + ".");
        write(name(swapFrom) + " goes to " + keyLabel(swapTo) + ", " + name(swapTo) + " goes to " + keyLabel(swapFrom) + ".", x + 28, y + 118, 14, INK);
        if (ok("Swap them", 1, true)) { dialog = None; moveTo(swapFrom, swapTo, true); }
    } else if (dialog == TakeDlg) {
        title(prettify(takeAction) + " has a key already", "It is on " + keyLabel(takeFrom) + ". One action has one key.");
        write("Move it from " + keyLabel(takeFrom) + " to " + keyLabel(sel) + "?", x + 28, y + 118, 14, INK);
        if (ok("Move it here", 1, true)) change(moveRow(doc, stateId, takeFrom, takeRow, sel), prettify(takeAction) + " is on " + keyLabel(sel) + " now, not on " + keyLabel(takeFrom) + ".");
    } else if (dialog == ResetDlg) {
        title("Back to the default keys?", "Your keys now are kept as a backup.");
        write("Every key in every tab goes back to how ViceKeys comes.", x + 28, y + 118, 14, INK);
        if (ok("Use default keys", 2, true)) take(Store::original().text(), "");
    } else if (dialog == SaveDlg || dialog == RenameDlg) {
        const bool save = dialog == SaveDlg;
        title(save ? "Save as preset" : "Rename preset", save ? "Keeps the keys on this map under a name." : "Type the new name.");
        textField("Name", x + 28, y + 90, w - 56, field, true);
        std::string n = Store::cleanName(field); std::error_code e; bool there = save && !n.empty() && std::filesystem::exists(store.presetPath(n), e);
        if (there) write("This replaces the preset with that name.", x + 28, y + 146, 12, SUN);
        if (ok(save ? there ? "Replace" : "Save preset" : "Rename", 1, !n.empty())) {
            bool done = save ? store.savePreset(n, doc.text()) : store.renamePreset(target, n); dialog = None;
            if (done) { if (save || preset == target) preset = n, store.setSetting("preset", n); say(save ? "Saved your keys as " + n + "." : "Renamed to " + n + "."); } else say(store.error, false);
            shelf = store.presets();
        }
    } else if (dialog == DeleteDlg) {
        title("Delete " + target + "?", "The keys in the game stay as they are.");
        if (ok("Delete preset", 2, true)) { bool d = store.deletePreset(target); if (d && preset == target) preset.clear(), store.setSetting("preset", ""); shelf = store.presets(); dialog = None; d ? say("Deleted " + target + ".") : say(store.error, false); }
    } else if (dialog == OpenKeyDlg) {
        title("Press the new key", "It opens and closes this window. Esc cancels.");
        write("A key that already does something in the game can't be used.", x + 28, y + 118, 13, DIM);
        for (auto& k : in->keys) if (!k.key.empty() && k.key != "Esc") {
            bool used = taken(k.key) || k.key.rfind("Mouse", 0) == 0 || k.key.rfind("Wheel", 0) == 0; for (auto& v : views) if (auto i = v.keys.find(k.key); i != v.keys.end() && primary(i->second)) used = true;
            if (used) { dialog = None; say(keyLabel(k.key) + " is already in use. Pick a key that does nothing.", false); }
            else { openKey = k.key; store.setSetting("open_key", openKey); dialog = None; say(keyLabel(openKey) + " opens this window now."); }
            break;
        }
        shut = button("Cancel", x + w - 128, y + h - 54, 100, 36);
    } else if (dialog == IssuesDlg) {
        title(count(found.size(), "warning"), "These may be fine, and nothing is changed for you. Click one to see its key.");
        int p = pickList(y + 88, found.size(), 40, [&](size_t i, float ry, bool) { auto* s = state(found[i].state); std::string l = s ? s->label : "Key file";
            box(x + 30, ry + 7, 116, 24, 0x4A3818FF, 12); write(fit(l, 104, 12, 1), x + 88, ry + 23, 12, SUN, 1, 1); write(fit(found[i].text, w - 220, 13, 0), x + 160, ry + 24, 13, INK); });
        if (p >= 0) { if (state(found[p].state)) stateId = found[p].state; if (!found[p].key.empty()) sel = found[p].key; dialog = None; settings = false; dirty = true; }
        shut = shut || button("Close", x + w - 128, y + h - 54, 100, 36);
    } else if (dialog == WrongDlg) {
        title(count(wrong.size(), "line") + " can't be used", "Everything else in the file works. Fix these lines and import it again.");
        pickList(y + 88, wrong.size(), 34, [&](size_t i, float ry, bool) { write(fit(wrong[i], w - 90, 13, 0), x + 36, ry + 21, 13, INK); });
        shut = shut || button("Close", x + w - 128, y + h - 54, 100, 36);
    } else if (dialog == RestoreDlg) {
        title("Restore a backup", "Puts your keys back as they were just before that save.");
        int p = pickList(y + 88, files.size(), 38, [&](size_t i, float ry, bool) { std::string n = files[i].name; for (size_t c = 11; c < n.size(); c++) if (n[c] == '.') n[c] = ':'; write(n, x + 36, ry + 23.5f, 14, INK, 1); });
        if (p >= 0) { std::string t; if (Store::read(files[p].at, t)) take(t, ""); else say("Couldn't read that backup.", false); }
        shut = shut || button("Cancel", x + w - 128, y + h - 54, 100, 36);
    } else if (dialog == ImportDlg) {
        title("Import your own keys", files.empty() ? "No key files in Downloads, Desktop or Documents yet. Export yours to get one to edit." : "Pick an .ini file. Your keys follow it right away, and it is kept as a preset.");
        textField("Or paste the full path of a file here (Ctrl+V)", x + 28, y + 86, w - 56 - 110, field, true);
        bool typed = button("Import", x + w - 128, y + 85, 100, 36, 1, !field.empty()) || (enter && !field.empty());
        int p = pickList(y + 134, files.size(), 50, [&](size_t i, float ry, bool) { write(fit(files[i].name, w - 100, 14, 1), x + 36, ry + 21, 14, INK, 1); write(fit(Store::utf8(files[i].at.parent_path()), w - 100, 12, 0), x + 36, ry + 38, 12, DIM); });
        if (button("Export my keys to edit", x + 28, y + h - 54, 190, 36, 0)) { const std::string f = store.exportKeys(preset.empty() ? "My keys" : preset, doc.text()); if (f.empty()) say(store.error, false); else dialog = None, say("Your keys are in " + f + ". Change them in Notepad, save, then Import."), done.push_back("exported to " + f); return; }
        std::filesystem::path at; if (p >= 0) at = files[p].at; else if (typed) { std::string f = trimmed(field); if (f.size() > 1 && f[0] == '"') f = f.substr(1, f.find('"', 1) - 1); at = std::filesystem::u8path(f); }
        if (!at.empty()) { dialog = None; if (!bring(at)) dialog = ImportDlg; return; }
        if (dialog && !good) write(fit(message, w - 380, 12, 0), x + 230, y + h - 31, 12, BAD);
        shut = shut || button("Cancel", x + w - 128, y + h - 54, 100, 36);
    } else if (dialog == AddDlg) {
        title("Set an action on " + keyLabel(sel) + ", " + view().st->label, "The key keeps what it already does. An action that is on another key can move here.");
        if (button(odd ? "All actions" : "Named only", x + w - 140, y + 24, 112, 30, odd ? 3 : 0)) odd = !odd, dirty = true;
        std::string was = field; textField("Type to find an action", x + 28, y + 86, w - 56, field, true, true); if (was != field) scroll["dlg"] = 0;
        std::vector<std::pair<int, const Action*>> l; std::string g = view().st->group;
        for (auto& a : ACTIONS) { if (!odd && (a.control == 3 || !strncmp(a.label, "Unnamed", 7))) continue; if (!foundIn(field, prettify(a.name) + " " + a.label + " " + a.name + " " + a.purpose)) continue;
            std::string c = a.context; bool foot = c == "foot" || c == "parachute" || c == "wheel", veh = c == "vehicle" || c == "car" || c == "air" || c == "boat" || c == "bicycle" || c == "submarine", menu = c == "menu" || c == "map";
            int rank = c == "any" || c == "parachute" || c == "wheel" ? 1 : (g == "On foot" ? foot : g == "Vehicles" ? veh : menu) ? 0 : 2; l.push_back({rank, &a}); }
        std::stable_sort(l.begin(), l.end(), [](auto& a, auto& b) { return a.first != b.first ? a.first < b.first : a.second->cat < b.second->cat; });
        int p = pickList(y + 134, l.size(), 36, [&](size_t i, float ry, bool) { auto& a = *l[i].second; box(x + 34, ry + 13, 8, 8, LIGHT[a.cat], 4); std::string n = fit(prettify(a.name), 300, 14, 1); write(n, x + 54, ry + 22, 14, INK, 1);
            const float iw = std::min(210.f, width(a.name, 10, 0)); write(fit(a.name, 210, 10, 0), x + w - 44, ry + 21, 10, DIM, 0, 2); float nx = x + 66 + width(n, 14, 1), room = x + w - 58 - iw - nx; write(fit(*a.purpose ? a.purpose : CATNAME[a.cat], room, 12, 0), nx, ry + 22, 12, DIM); });
        if (l.empty()) write("No action with that name.", x + 36, y + 158, 13, SOFT);
        if (p >= 0) {
            const std::string name = l[p].second->name; Row r{}; const std::string k = keyWith(name, r);
            if (!k.empty() && k != sel) dialog = TakeDlg, takeAction = name, takeFrom = k, takeRow = r, dirty = true;
            else change(addAction(doc, stateId, sel, name), prettify(name) + " is on " + keyLabel(sel) + " now.");
        }
        shut = shut || button("Cancel", x + w - 128, y + h - 54, 100, 36);
    }
    if (shut) dialog = None, say("");
}

void UI::grab() {
    if (dialog != None || settings) { dragFrom.clear(); dragging = false; return; }
    if (in->held && !dragFrom.empty() && !dragging && mode == Look && (std::fabs(mx - downX) > 8 || std::fabs(my - downY) > 8)) dragging = true, say("Let go over the new key.");
    if (dragging) {
        const float x = 28, y = 497, w = 1160, h = 30; overBin = over(x, y, w, h);
        frameBox(x, y, w, h, MAIN, overBin ? MAIN : 0x3A1F16FF, 15, 1.5f); write("Drop here to delete", x + w / 2, y + 20, 13, overBin ? NIGHT : REDINK, 1, 1);
        std::string t = dragOne ? dragRow.text : keyLabel(dragFrom); if (!dragOne) { auto i = view().keys.find(dragFrom); if (i != view().keys.end()) if (auto* p = primary(i->second)) t = p->label; }
        const float tw = width(t, 14, 1) + 28; box(mx + 13, my + 15, tw, 34, 0x000000A0, 10); box(mx + 10, my + 11, tw, 34, SUN, 10); write(t, mx + 10 + tw / 2, my + 33, 14, NIGHT, 1, 1); dirty = true;
    }
    if (!in->held) { if (dragging) drop(); dragFrom.clear(); dragging = false; }
}
void UI::frame(Canvas& c, const Input& input, float w, float h) {
    cv = &c; in = &input; sw = w; sh = h; dirty = false;
    unit = std::min(sw * 0.97f / W, sh * 0.97f / H); left = (sw - W * unit) / 2; top = (sh - H * unit) / 2;
    mx = (input.x * sw - left) / unit; my = (input.y * sh - top) / unit; cx = cy = 0; cw = ch = 1e9f; live = true;
    box(0, 0, W, H, PAGE, 24);
    if (!loaded) {
        write("ViceKeys", 28, 45, 29, INK, 2); write(store.error, 28, 120, 16, INK, 1); write("The keys can't be shown or changed until that file is there.", 28, 148, 14, SOFT);
        if (button("X", W - 62, 19, 34)) wantsClose = true;
        for (auto& k : input.keys) if (k.key == "Esc") wantsClose = true;
        return;
    }
    under.clear(); overBin = false;
    const Dialog was = dialog; Input none; none.x = input.x; none.y = input.y; none.held = input.held;
    if (was) in = &none, live = false;   // a dialog has the mouse and the keys
    else {
        for (auto& k : input.keys) {
            if (k.key == "Esc") { if (mode != Look) mode = Look, say("Cancelled."); else if (!query.empty()) query.clear(), dirty = true; else if (settings) settings = false, dirty = true; else wantsClose = true; }
            else if (mode != Look && !k.key.empty()) { press(k.key); in = &none; break; }   // that key isn't typing
            else if (k.key == "Delete" && query.empty() && !settings) { auto i = view().keys.find(sel); if (i != view().keys.end() && primary(i->second)) change(clearKey(doc, stateId, sel), keyLabel(sel) + " does nothing here now. What it did is in the list as No key."); }
            else if (k.ctrl && k.key == "Z") step(true); else if (k.ctrl && k.key == "Y") step(false); else if (k.ctrl && k.key == "S" && unsaved()) saveNow();
        }
    }
    header();
    if (settings) settingsPage(); else { search(); board(); keyPanel(); actionPanel(); shelfPanel(); }
    grab();
    write(fit(message, 900, 13, 0), 28, 845, 13, good ? SOFT : BAD);
    if (!settings) { float x = W - 28; for (int i = 5; i >= 0; i--) { float tw = width(CATNAME[i], 12, 0); write(CATNAME[i], x, 845, 12, SOFT, 0, 2); x -= tw + 15; box(x, 836, 10, 10, colours == 1 ? LOOKS[1].cap[i] : LIGHT[i], 3); x -= 14; } }
    if (was) {
        in = &input; live = true; bool esc = false; for (auto& k : input.keys) esc = esc || k.key == "Esc";
        dialogs(); if (esc && dialog == was) dialog = None, say("");
    }
}
