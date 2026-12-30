// See core.hpp. GPL-3.0, ported from the reference key-layout editor (GPL-3.0).
#include "core.hpp"
#include "keys.hpp"
#include <cstdlib>
#include <cstring>

namespace core {
const std::vector<Action> ACTIONS = {
#include "actions.inc"
};
const std::vector<ControlDef> CONTROLS = {
#include "controls.inc"
};
const std::vector<State> STATES = {
#include "states.inc"
};
static const char* KEYOPTS[2][2] = {{"aim_key", "Aim layer"}, {"pressure_key", "Pressure meter"}};

// ---- small helpers --------------------------------------------------------------------------------------------------
static bool starts(const string& s, const char* p) { return s.rfind(p, 0) == 0; }
static bool space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f'; }
string upper(string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c -= 32; return s; }
static string lower(string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
static string trim(const string& s) {
    size_t a = 0, b = s.size();
    while (a < b && space(s[a])) a++;
    while (b > a && space(s[b - 1])) b--;
    return s.substr(a, b - a);
}
static string join(const Words& w, const char* by = " ") { string o; for (auto& x : w) o += (o.empty() ? "" : by) + x; return o; }
template <class C, class T> static bool has(const C& c, const T& v) { return std::find(c.begin(), c.end(), v) != c.end(); }
static bool hasClass(const State& s, const string& c) { for (auto* x : s.classes) if (c == x) return true; return false; }
static void uniq(Words& w) { Words o; for (auto& x : w) if (!has(o, x)) o.push_back(x); w = o; }

const State* state(const string& id) { for (auto& s : STATES) if (id == s.id) return &s; return nullptr; }
const Action* findAction(const string& name) {
    static const auto map = [] { std::unordered_map<string, const Action*> m; for (auto& a : ACTIONS) m.emplace(upper(a.name), &a); return m; }();
    string n = upper(name);
    if (starts(n, "INPUT_")) n = n.substr(6);
    auto it = map.find(n);
    return it == map.end() ? nullptr : it->second;
}
static const ControlDef* controlOf(const string& word) {
    static const auto map = [] { std::unordered_map<string, const ControlDef*> m; for (auto& c : CONTROLS) for (auto* w : c.words) m.emplace(w, &c); return m; }();
    auto it = map.find(upper(word));
    return it == map.end() ? nullptr : it->second;
}

// ---- keys -----------------------------------------------------------------------------------------------------------
static const char* NAMED[] = {"Mouse1", "Mouse2", "Mouse3", "Mouse4", "Mouse5", "WheelUp", "WheelDown", "Backspace", "Tab", "Enter", "Pause",
    "CapsLock", "Esc", "Space", "PageUp", "PageDown", "End", "Home", "Left", "Up", "Right", "Down", "Insert", "Delete", "Num0", "Num1", "Num2",
    "Num3", "Num4", "Num5", "Num6", "Num7", "Num8", "Num9", "NumMul", "NumAdd", "NumSub", "NumDecimal", "NumDiv", "LShift", "RShift", "LCtrl",
    "RCtrl", "LAlt", "RAlt", "Semicolon", "Equals", "Comma", "Minus", "Period", "Slash", "Grave", "LBracket", "Backslash", "RBracket", "Quote"};
static int fkey(const string& n) {
    if (n.size() < 2 || n.size() > 3 || (n[0] != 'F' && n[0] != 'f')) return 0;
    for (size_t i = 1; i < n.size(); i++) if (n[i] < '0' || n[i] > '9') return 0;
    int v = atoi(n.c_str() + 1);
    return v >= 1 && v <= 24 ? v : 0;
}
string canonKey(const string& name) {
    string n = trim(name), u = upper(n);
    if (u.size() == 1 && ((u[0] >= 'A' && u[0] <= 'Z') || (u[0] >= '0' && u[0] <= '9'))) return u;
    if (int f = fkey(n)) return "F" + std::to_string(f);
    if (u == "ESCAPE") return "Esc";
    return keys::canonical(n);
}
bool internalKey(const string& k) { return fkey(k) >= 13; }
string keyLabel(const string& k) {
    static const std::map<string, string> m = {{"Grave", "`"}, {"Minus", "-"}, {"Equals", "="}, {"LBracket", "["}, {"RBracket", "]"},
        {"Backslash", "\\"}, {"Semicolon", ";"}, {"Quote", "'"}, {"Comma", ","}, {"Period", "."}, {"Slash", "/"}, {"LShift", "Shift"},
        {"RShift", "Right Shift"}, {"LCtrl", "Ctrl"}, {"RCtrl", "Right Ctrl"}, {"LAlt", "Alt"}, {"RAlt", "Right Alt"}, {"CapsLock", "Caps Lock"},
        {"PageUp", "Page Up"}, {"PageDown", "Page Down"}, {"NumMul", "Num *"}, {"NumAdd", "Num +"}, {"NumSub", "Num -"}, {"NumDiv", "Num /"},
        {"NumDecimal", "Num ."}, {"Mouse1", "Left click"}, {"Mouse2", "Right click"}, {"Mouse3", "Middle click"}, {"Mouse4", "Mouse 4"},
        {"Mouse5", "Mouse 5"}, {"WheelUp", "Wheel up"}, {"WheelDown", "Wheel down"}};
    auto it = m.find(k);
    if (it != m.end()) return it->second;
    if (k.size() == 4 && starts(k, "Num")) return "Num " + k.substr(3);
    return keys::label(k);
}

// ---- the document ---------------------------------------------------------------------------------------------------
static Words splitWords(const string& v) {
    Words o; string w;
    for (char c : v) { if (space(c) || c == ',') { if (!w.empty()) o.push_back(w), w.clear(); } else w += c; }
    if (!w.empty()) o.push_back(w);
    return o;
}
static Line classify(const string& raw, const string& eol) {
    Line l; l.raw = raw; l.eol = eol;
    string t = starts(raw, "\xEF\xBB\xBF") ? raw.substr(3) : raw, s = trim(t);
    if (s.empty()) return l;
    if (s[0] == '#') { l.kind = Line::Comment; return l; }
    if (s[0] == '[') {
        size_t c = s.find(']');
        if (c != string::npos) {
            string after = trim(s.substr(c + 1));
            if (after.empty() || after[0] == '#') {
                string in = s.substr(1, c - 1); size_t p = in.find(':');
                l.kind = Line::Section; l.hasParent = p != string::npos;
                l.name = trim(in.substr(0, p));
                if (l.hasParent) l.parent = trim(in.substr(p + 1));
                return l;
            }
        }
    }
    l.kind = Line::Bad;
    size_t a = 0; while (a < t.size() && space(t[a])) a++;
    size_t e = t.find_first_of("=#", a);
    if (e == string::npos || e == a || t[e] != '=') return l;
    l.kind = Line::Bind; l.indent = t.substr(0, a);
    string k = t.substr(a, e - a); l.key = trim(k); l.padKey = k.substr(l.key.size());
    string r = t.substr(e + 1); size_t b = 0; while (b < r.size() && space(r[b])) b++;
    l.padEq = r.substr(0, b); r = r.substr(b);
    size_t h = r.find('#'); string v = r.substr(0, h);
    if (h != string::npos) l.comment = r.substr(h);
    size_t n = v.size(); while (n && space(v[n - 1])) n--;
    l.value = v.substr(0, n); l.padTail = v.substr(n); l.words = splitWords(l.value);
    return l;
}
string bindLine(const string& key, const string& value) { return value.empty() ? key + " =" : key + " = " + value; }
Doc Doc::parse(const string& t) {
    Doc d; size_t i = 0, crlf = 0, lf = 0;
    while (i < t.size()) {
        size_t j = t.find_first_of("\r\n", i); string e;
        if (j == string::npos) j = t.size();
        else if (t[j] == '\r' && j + 1 < t.size() && t[j + 1] == '\n') e = "\r\n", crlf++;
        else e = string(1, t[j]), lf++;
        d.lines.push_back(classify(t.substr(i, j - i), e));
        i = j + e.size();
    }
    if (crlf > lf) d.eol = "\r\n";
    return d;
}
string Doc::text() const { string o; for (auto& l : lines) o += l.raw + l.eol; return o; }
std::vector<Range> Doc::sections() const {
    std::vector<Range> o;
    for (int i = 0; i < (int)lines.size(); i++) if (lines[i].kind == Line::Section) {
        if (!o.empty()) o.back().end = i;
        o.push_back({lines[i].name, lines[i].parent, lines[i].hasParent, i, i + 1, (int)lines.size()});
    }
    return o;
}
void Doc::edit(int i, const string* nk, const string* nv) {   // the line keeps its spacing and its comment
    const Line b = lines[i];
    const string &key = nk ? *nk : b.key, &value = nv ? *nv : b.value;
    string eq = b.padEq.empty() ? " " : b.padEq, tail;
    if (!b.comment.empty()) tail = (value.empty() ? "" : b.value.empty() ? "   " : b.padTail.empty() ? "  " : b.padTail) + b.comment;
    else if (!value.empty() && !b.value.empty()) tail = b.padTail;
    if (value.empty() && b.comment.empty()) eq = "";
    lines[i] = classify(b.indent + key + b.padKey + "=" + eq + value + tail, b.eol);
}
void Doc::insert(int at, const Words& raws) {
    if (raws.empty()) return;
    std::vector<Line> add; for (auto& r : raws) add.push_back(classify(r, eol));
    at = std::min(at, (int)lines.size());
    if (at == (int)lines.size() && !lines.empty() && lines.back().eol.empty()) lines.back().eol = eol, add.back().eol = "";
    lines.insert(lines.begin() + at, add.begin(), add.end());
}
void Doc::remove(std::vector<int> idx) {
    if (idx.empty()) return;
    bool none = !lines.empty() && lines.back().eol.empty(), last = has(idx, (int)lines.size() - 1);
    std::vector<Line> o; for (int i = 0; i < (int)lines.size(); i++) if (!has(idx, i)) o.push_back(lines[i]);
    lines = o;
    if (none && last && !lines.empty()) lines.back().eol = "";
}

// ---- words ----------------------------------------------------------------------------------------------------------
static string bare(string w) {   // without toggle: tap: short: hold: and tap(a-b): short(a-b):
    for (;;) {
        size_t n = starts(w, "toggle:") ? 7 : starts(w, "tap:") ? 4 : starts(w, "short:") ? 6 : starts(w, "hold:") ? 5 : 0;
        if (!n && (starts(w, "tap(") || starts(w, "short("))) { size_t p = w.find("):"); if (p != string::npos) n = p + 2; }
        if (!n) return w;
        w = w.substr(n);
    }
}
static string actionOf(const string& word) {
    string w = bare(word);
    for (auto* p : {"key:", "pad:", "layer:", "weapon:", "level:", "@"}) if (starts(w, p)) return "";
    w = w.substr(0, w.find('*'));
    if (starts(w, "INPUT_")) w = w.substr(6);
    return upper(w);
}
static string aliasOf(const string& word) { string w = bare(word); return starts(w, "key:") ? canonKey(w.substr(4)) : ""; }
static bool byIndex(const string& n) { return starts(upper(n), "ID_") && n.size() > 3 && n.find_first_not_of("0123456789abcdefABCDEF", 3) == string::npos; }
string prettify(const string& word) {
    string w = starts(word, "INPUT_") ? word.substr(6) : word; w = w.substr(0, w.find('*'));
    static const std::map<string, const char*> plain = {{"CONTEXT", "Interact"}, {"CONTEXT_Y", "Interact, second"}, {"DYNAMIC_REST_SCENARIO", "Rest"},
        {"SPECIAL_ABILITY", "Focus mode"}, {"ENTER", "Enter vehicle"}, {"VEH_EXIT", "Get out"}, {"OPEN_WHEEL_MENU", "Weapon wheel"}, {"SELECT_RADAR_MODE", "Camera menu"},
        {"DUCK", "Crouch"}, {"VEH_HEADLIGHT_NEXT", "Lights"}, {"ID_2A7", "Car trunk"}, {"ACCURATE_AIM", "Aim down sight"}, {"INTERACT_LOCKON_POS", "Greet, yes"},
        {"INTERACT_LOCKON_NEG", "Taunt, no"}, {"VEH_FLY_THROTTLE_UP", "Fly up"}, {"VEH_FLY_THROTTLE_DOWN", "Fly down"}, {"VEH_PLANE_THROTTLE_UP", "Plane faster"},
        {"VEH_PLANE_THROTTLE_DOWN", "Plane slower"}, {"VEH_FLY_YAW_LEFT", "Turn nose left"}, {"VEH_FLY_YAW_RIGHT", "Turn nose right"}, {"VEH_FLY_ATTACK", "Fire"},
        {"VEH_PLANE_ATTACK", "Fire, plane"}, {"VEH_CAR_BOOST", "Nitro"}, {"VEH_HANDBRAKE", "Handbrake"}, {"VEH_HORN", "Horn"}, {"VEHICLE_MELEE", "Kick from vehicle"},
        {"NEXT_CAMERA", "Camera view"}, {"QUICK_THROW", "Quick throw"}, {"FRONTEND_ACCEPT", "Accept"}, {"FRONTEND_CANCEL", "Back"}, {"FRONTEND_PAUSE", "Pause menu"},
        {"VEH_ACCELERATE", "Accelerate"}, {"VEH_BRAKE", "Reverse"}, {"VEH_DUCK", "Duck in vehicle"}};
    if (auto it = plain.find(upper(w)); it != plain.end()) return it->second;
    if (auto* a = findAction(w)) return a->label;
    if (byIndex(w)) return "Unnamed " + upper(w.substr(3));
    string s = lower(w); for (char& c : s) if (c == '_') c = ' ';
    if (!s.empty()) s[0] = upper(s.substr(0, 1))[0];
    return s;
}
static string classOf(const string& word) {
    string w = upper(word);
    if (starts(w, "SNIPER_ZOOM") || w == "ACCURATE_AIM" || w == "SWITCH_SHOULDER") return "foot";   // gun actions, wherever their row stands
    auto any = [&](std::initializer_list<const char*> ps) { for (auto* p : ps) if (starts(w, p)) return true; return false; };
    if (any({"VEH_BOAT_", "VEH_OAR_"})) return "boat";
    if (any({"VEH_FLY_", "VEH_PLANE_"})) return "air";
    if (any({"VEH_PUSHBIKE_"})) return "bicycle";
    if (any({"VEH_", "VEHICLE_", "INTERACT_LOCKON_VEH"})) return "vehicle";
    if (any({"PARACHUTE_"})) return "parachute";
    if (any({"LOCKPICK_", "MINIGAME_", "SCRIPT_", "ROBBERY_", "RACE_"})) return "lockpick";
    if (any({"RADIAL_MENU", "HUD_QUICK_SELECT"})) return "wheel";
    if (any({"FRONTEND_", "GAME_MENU_", "MAP_MENU_", "SHOP_", "FEED_", "PHONE_NOTIFICATION", "HUD_CARD", "HUD_STATS", "POI_", "DOCUMENT_", "PROMPT_"})) return "menu";
    return "";
}
static int catByName(const string& a) {
    string c = classOf(a);
    if (c == "menu" || c == "wheel") return Menu;
    if (!c.empty()) return Vehicle;
    auto in = [&](std::initializer_list<const char*> ps) { for (auto* p : ps) if (a.find(p) != string::npos) return true; return false; };
    for (auto* p : {"MOVE", "SPRINT", "JUMP", "DUCK", "DIVE", "CLIMB", "COVER"}) if (starts(a, p)) return Move;
    if (in({"ATTACK", "AIM", "WEAPON", "RELOAD", "THROW", "MELEE", "FIRE"})) return Combat;
    if (in({"CAMERA", "LOOK", "RADAR", "HUD", "PING", "ZOOM"})) return Camera;
    return Act;
}
int categoryOf(const string& a) { auto* f = findAction(a); return f ? f->cat : catByName(upper(a)); }
static bool groupLabel(const string& w, string& label, int& cat) {
    static const std::map<string, std::pair<const char*, int>> g = {{"@LS_UP", {"Move forward", Move}}, {"@LS_DOWN", {"Move backward", Move}},
        {"@LS_LEFT", {"Move left", Move}}, {"@LS_RIGHT", {"Move right", Move}}, {"@STEER_LEFT", {"Steer left", Vehicle}},
        {"@STEER_RIGHT", {"Steer right", Vehicle}}, {"@PITCH_DOWN", {"Pitch down", Vehicle}}, {"@PITCH_UP", {"Pitch up", Vehicle}},
        {"@ROLL_LEFT", {"Roll left", Vehicle}}, {"@ROLL_RIGHT", {"Roll right", Vehicle}}, {"@LEAN_FORWARD", {"Lean forward", Vehicle}},
        {"@LEAN_BACK", {"Lean back", Vehicle}}, {"@ACCEPT", {"Accept", Menu}}, {"@BACK", {"Back", Menu}}};
    auto it = g.find(upper(w));
    if (it == g.end()) return false;
    label = it->second.first; cat = it->second.second;
    return true;
}
static bool number(const string& s, double& v) { char* e; v = strtod(s.c_str(), &e); return !s.empty() && !*e; }
// Why the game skips WORD, "" when it is fine
static string badWord(const string& word, const std::map<string, Words>& groups) {
    string w = word; double v;
    for (auto* p : {"tap(", "short("}) if (starts(w, p)) {
        size_t c = w.find("):"), n = strlen(p); double a, b; size_t m = w.find('-');
        if (c == string::npos || m == string::npos || m > c || !number(w.substr(n, m - n), a) || !number(w.substr(m + 1, c - m - 1), b) || a >= b) return "bad times in " + word;
    }
    w = bare(w);
    if (starts(w, "level:")) return number(w.substr(6), v) && v != 0 && v >= -1 && v <= 1 ? "" : "bad level step in " + word;
    if (starts(w, "weapon:")) { string t = lower(w.substr(7)); return t == "next" || t == "prev" || (t.size() == 1 && t[0] >= '1' && t[0] <= '9') ? "" : "bad weapon in " + word; }
    if (starts(w, "layer:")) return w.size() > 6 ? "" : "bad layer name in " + word;
    if (starts(w, "@")) return groups.count(upper(w.substr(1))) ? "" : "unknown group " + w;
    if (starts(w, "key:")) return canonKey(w.substr(4)).empty() ? "unknown key " + w.substr(4) : "";
    if (starts(w, "pad:")) return "";
    size_t s = w.find('*');
    if (s != string::npos && w.substr(s + 1) != "level" && !number(w.substr(s + 1), v)) return "bad value in " + word;
    w = w.substr(0, s);
    return byIndex(w) || findAction(w) ? "" : "unknown action " + w;
}

// ---- the model ------------------------------------------------------------------------------------------------------
Model::Model(const Doc& d) {
    auto secs = d.sections();
    for (auto& s : secs) if (s.name == "groups") for (int i = s.start; i < s.end; i++) if (d.lines[i].kind == Line::Bind) {
        string k = d.lines[i].key; if (starts(k, "@")) k = k.substr(1);
        groups[upper(k)] = d.lines[i].words;
    }
    auto say = [&](int i, const string& t) { issues.push_back("Line " + std::to_string(i + 1) + ": " + t); };
    bool generated = false;
    for (auto& s : secs) {
        const bool nat = s.name == "native", opt = s.name == "options" || s.name == "mouse", grp = s.name == "groups";
        Sec* sec = nullptr;
        if (!nat && !opt && !grp) {
            for (auto& x : sections) if (x.name == s.name) sec = &x;
            if (!sec) sections.push_back({s.name, s.parent, s.hasParent, s.header, {}}), sec = &sections.back();
            sec->parent = s.parent; sec->hasParent = s.hasParent;
        }
        string ctx = "foot"; bool wasComment = false;
        for (int i = s.start; i < s.end; i++) {
            const Line& l = d.lines[i];
            if (l.kind == Line::Comment) {
                if (nat) {
                    string t = lower(trim(l.raw)); while (!t.empty() && (t[0] == '#' || space(t[0]))) t = t.substr(1);
                    if (t.find(">>>") != string::npos && t.find("generated") != string::npos) generated = true;
                    else if (t.find("<<<") != string::npos && t.find("generated") != string::npos) generated = false;
                    else if (t == "on foot" || t == "foot") ctx = "foot";
                    else if (t == "in vehicles" || t == "vehicle") ctx = "vehicle";
                    else if (t == "wheel") ctx = "wheel";
                    else if (t == "menu" || starts(t, "menus,") || starts(t, "menus and") || starts(t, "menu,") || starts(t, "menu and")) ctx = "menu";
                    else if (!wasComment) ctx = "foot";
                }
                wasComment = true; continue;
            }
            wasComment = false;
            if (l.kind == Line::Bad) { say(i, "expected \"key = actions\" (the game skips this line)"); continue; }
            if (l.kind != Line::Bind) continue;
            if (opt) { (s.name == "mouse" ? mouse : options)[l.key] = {i, l.value}; continue; }
            if (grp) { for (auto& w : l.words) if (auto e = badWord(w, groups); !e.empty()) say(i, e); continue; }
            string key = canonKey(l.key);
            if (key.empty()) { say(i, "unknown key \"" + l.key + "\" (the game skips this line)"); continue; }
            if (nat) {
                for (auto& w : l.words) if (!byIndex(w) && !findAction(w)) say(i, "unknown action " + w);
                native.push_back({i, key, l.words, ctx, generated});
            } else {
                for (auto& w : l.words) if (auto e = badWord(w, groups); !e.empty()) say(i, e);
                sec->binds.push_back({i, key, l.words});
            }
        }
    }
    for (auto& s : sections) if (s.hasParent && !s.parent.empty() && s.parent != "-" && !section(s.parent)) say(s.header, "[" + s.name + "]: no section [" + s.parent + "]");
}
const Sec* Model::section(const string& n) const { for (auto& s : sections) if (s.name == n) return &s; return nullptr; }
Words Model::chain(const string& name) const {
    Words o; string c = name;
    while (!c.empty() && !has(o, c) && o.size() < 12) {
        o.push_back(c);
        auto* s = section(c); if (!s) break;
        c = !s->hasParent ? (c == "common" ? "" : "common") : s->parent == "-" ? "" : s->parent;
    }
    return o;
}
static const core::Bind* lastBind(const Sec* s, const string& key) { const core::Bind* r = nullptr; if (s) for (auto& b : s->binds) if (b.key == key) r = &b; return r; }
bool Model::parentBinds(const string& sec, const string& key) const {
    auto c = chain(sec);
    for (size_t i = 1; i < c.size(); i++) if (lastBind(section(c[i]), key)) return true;
    return false;
}
Words Model::expand(const Words& ws, int depth) const {
    Words o;
    for (auto& w : ws) {
        string b = bare(w);
        if (starts(b, "@") && depth < 4) { auto it = groups.find(upper(b.substr(1))); if (it != groups.end()) for (auto& x : expand(it->second, depth + 1)) o.push_back(x); }
        else o.push_back(w);
    }
    return o;
}

struct Part { string id; const ControlDef* def; Words words; };
static std::vector<Part> nativeParts(const Native& n, const std::function<bool(const string&)>& in) {
    std::vector<Part> o;
    for (auto& w : n.words) {
        string a = actionOf(w); if (a.empty()) continue;
        string c = classOf(a); if (!in(c.empty() ? n.ctx : c)) continue;
        auto* def = controlOf(a); string id = def ? string("n:") + def->id : "n:line:" + std::to_string(n.idx);
        auto it = std::find_if(o.begin(), o.end(), [&](Part& p) { return p.id == id; });
        if (it != o.end()) it->words.push_back(w); else o.push_back({id, def, {w}});
    }
    return o;
}
// In the air the mouse buttons fly: what they do in cars (shoot, aim) doesn't count there.
bool countsIn(const string& state, const string& key, const string& action) {
    if (state == "menu" || state == "map") {
        const string a = upper(action);
        if (starts(a, "FRONTEND_") || starts(a, "GAME_MENU_") || starts(a, "SHOP_MENU_") || starts(a, "MAP_MENU_") || starts(a, "CELLPHONE_") || starts(a, "PHONE_") || starts(a, "RADIAL_MENU_")) return true;
        for (auto* p : {"SHOP_", "FEED_", "POI_", "MAP_POI", "DOCUMENT_", "PROMPT_", "HUD_CARD", "HUD_STATS"}) if (starts(a, p)) return true;
        static const std::set<string> also = {"SELECT_RADAR_MODE", "MAINTAIN_RADAR_MODE", "REVEAL_HUD", "SKIP_CUTSCENE", "FEED_MESSAGE_START", "FEED_MESSAGE_ACCEPT", "FEED_MESSAGE_BACK", "FEED_MESSAGE_REJECT", "CONTEXT_A", "CONTEXT_B"};
        return also.count(a) != 0;
    }
    if ((state != "heli" && state != "plane") || !starts(key, "Mouse")) return true;
    static const std::set<string> car = {"ATTACK", "DRAW_WEAPON", "AIM", "VEH_ATTACK", "VEH_CAR_ATTACK", "VEH_PASSENGER_ATTACK", "VEH_BOAT_ATTACK", "VEH_AIM", "VEH_CAR_AIM", "VEH_PASSENGER_AIM", "VEH_BOAT_AIM", "VEH_ARTICULATED_ARM_ATTACHMENT"};
    return !car.count(upper(action));
}
static const ControlDef* nativeOn(const Model& m, const string& key, const std::function<bool(const string&)>& in) {
    for (auto& n : m.native) if (n.key == key && !n.generated) for (auto& p : nativeParts(n, in)) if (p.def) return p.def;
    return nullptr;
}
static string weaponLabel(const string& t) { return t == "next" ? "Next weapon" : t == "prev" ? "Previous weapon" : "Weapon slot " + t; }
static string layerLabel(const string& l) {
    return l == "radio" ? "Radio menu" : l == "talk" ? "Talk (hold)" : l == "radio_tabs" ? "Radio rail (hold)" : l == "radio_episodes" ? "Radio episodes" : prettify(l) + " layer";
}
static void describe(const Model& m, const Words& words, const State& st, string& label, int& cat) {
    cat = Other;
    if (words.empty()) { label = "Nothing here"; return; }
    string first = bare(words[0]);
    if (groupLabel(first, label, cat)) return;
    for (auto& w : words) if (string b = bare(w); starts(b, "layer:")) { label = layerLabel(lower(b.substr(6))); cat = Vehicle; return; }
    if (starts(first, "key:")) {
        Words labels;
        for (auto& w : words) {
            string t = aliasOf(w); if (t.empty()) continue;
            auto* def = nativeOn(m, t, [&](const string& c) { return hasClass(st, c); });
            const bool in = internalKey(t); if (!def && !in && words.size() > 1) continue;
            if (!def && in) def = nativeOn(m, t, [](const string&) { return true; });
            string l;
            const ControlDef* any = def ? def : nativeOn(m, t, [](const string&) { return true; });
            if (starts(w, "tap:key:Tab")) l = "Holster"; else if (any && !in) l = prettify(any->words[0]);
            else if (def) l = prettify(def->words[0]);
            else {
                l = "As " + keyLabel(t);
                if (in) {
                    string a;
                    for (auto& n : m.native) if (n.key == t && a.empty()) for (auto& x : n.words) if (a = actionOf(x); !a.empty()) break;
                    if (a.empty()) for (auto& x : words) if (a = actionOf(x); !a.empty()) break;
                    if (!a.empty()) l = prettify(a);
                }
            }
            if (def && cat == Other) cat = def->cat;
            if (!has(labels, l)) labels.push_back(l);
        }
        if (!labels.empty()) { label = join(labels, " / "); return; }
    }
    if (starts(first, "pad:")) {
        string p = upper(first.substr(4));
        label = p == "LS_UP" ? "Lean forward" : p == "LS_DOWN" ? "Lean back" : p == "LS_LEFT" ? "Stick left" : p == "LS_RIGHT" ? "Stick right" : p == "Y" ? "1st / 3rd person" : "Pad " + p;
        cat = Vehicle; return;
    }
    if (starts(first, "weapon:")) { label = weaponLabel(first.substr(7)); cat = Combat; return; }
    string act;
    for (auto& w : words) if (string a = actionOf(w); !a.empty() && !starts(a, "LOCKPICK_") && !starts(a, "MINIGAME_") && !starts(a, "SCRIPT_") && !starts(a, "ID_")) { act = a; break; }
    if (act.empty()) for (auto& w : words) if (act = actionOf(w); !act.empty()) break;
    if (act.empty()) { label = "Binding"; return; }
    auto* def = controlOf(act); cat = def ? def->cat : catByName(act); label = prettify(act);
}
static bool optionIn(int i, const State& s) { return i == 0 ? hasClass(s, "foot") : !hasClass(s, "menu"); }
static Words orderOf(const Model& m, const State& s) { Words o; for (auto* n : s.sections) for (auto& c : m.chain(n)) if (!has(o, c)) o.push_back(c); return o; }

View stateView(const Model& m, const State& st) {
    View v{&st, {}};
    auto in = [&](const string& c) { return hasClass(st, c); };
    for (auto& n0 : m.native) { Native n = n0; n.words.clear(); for (auto& w : n0.words) if (countsIn(st.id, n0.key, actionOf(w))) n.words.push_back(w);
      if (in("vehicle") && !in("foot") && n.ctx == "foot") {   // the game looks behind on this key in vehicles too, wherever its row stands
          Words both; for (auto& w : n.words) if (actionOf(w) == "LOOK_BEHIND") both.push_back(w);
          if (!both.empty()) { n.words = both; n.ctx = "vehicle"; }
      }
      for (auto& p : nativeParts(n, in)) {
        auto& slot = v.keys[n.key];
        auto it = std::find_if(slot.begin(), slot.end(), [&](Control& c) { return c.id == p.id; });
        if (it != slot.end()) { for (auto& w : p.words) it->words.push_back(w); it->lines.push_back(n.idx); it->generated = it->generated && n.generated; continue; }
        string a = actionOf(p.words[0]);
        Control c{p.id, prettify(p.def ? p.def->words[0] : a), p.def ? p.def->cat : catByName(a), SNative, p.words, {n.idx}, ""};
        c.generated = n.generated; c.curated = p.def; slot.push_back(c);
    } }
    for (int i = 0; i < 2; i++) if (optionIn(i, st)) {
        auto o = m.options.find(KEYOPTS[i][0]); if (o == m.options.end()) continue;
        string k = canonKey(o->second.value); if (k.empty()) continue;
        Control c{string("o:") + KEYOPTS[i][0], KEYOPTS[i][1], i ? Act : Combat, SOption, {KEYOPTS[i][0]}, {o->second.idx}, "options"};
        c.curated = true; v.keys[k].push_back(c);
    }
    std::set<string> seen;
    for (auto& name : orderOf(m, st)) {
        auto* sec = m.section(name); if (!sec) continue;
        auto chain = m.chain(name);
        const string def = name == "common" ? "*" : has(chain, string("vehicle")) ? "vehicle" : name == "menu" || name == "map" ? "menu"
            : name == "wheel" || name == "radio" || name == "radio_episodes" || name == "radio_tabs" || name == "talk" ? "wheel" : "foot";
        for (auto& b : sec->binds) {
            if (lastBind(sec, b.key) != &b || seen.count(b.key)) continue;
            std::set<string> cl; bool plain = false;
            for (auto& w : m.expand(b.words)) { string a = actionOf(w), c = a.empty() ? "" : classOf(a); if (c.empty()) plain = true; else cl.insert(c); }
            if (plain || cl.empty()) cl.insert(def);
            bool ok = cl.count("*"); for (auto& c : cl) ok = ok || in(c);
            if (!ok) continue;
            seen.insert(b.key);
            Control c; c.src = SSection; c.id = "s:" + name + ":" + join(b.words); c.words = b.words; c.lines = {b.idx}; c.section = name;
            describe(m, b.words, st, c.label, c.cat);
            c.inherited = name != st.sections[0]; c.blocked = b.words.empty();
            c.alias = c.internalAlias = !b.words.empty();
            for (auto& w : b.words) { string k = aliasOf(w); c.alias = c.alias && !k.empty(); c.internalAlias = c.internalAlias && !k.empty() && internalKey(k); }
            auto& slot = v.keys[b.key]; slot.insert(slot.begin(), c);
        }
    }
    return v;
}
const Control* primary(const std::vector<Control>& s) {
    // An alias of a hidden key is what the key does here (E = key:F22, interact), so it counts, after the plain ones
    for (auto& c : s) if (!c.generated && !c.internalAlias && !c.blocked) return &c;
    for (auto& c : s) if (!c.blocked && c.internalAlias) return &c;
    for (auto& c : s) if (!c.blocked) return &c;
    return nullptr;
}
int extraCount(const std::vector<Control>& s) { int n = 0; for (auto& c : s) n += !c.generated && !c.internalAlias && !c.blocked; return std::max(0, n - 1); }
string otherUse(const Model& m, const string& key) {
    if (auto* d = nativeOn(m, key, [](const string&) { return true; })) return prettify(d->words[0]);
    return "";
}
string slotSig(const View& v, const string& key) {
    auto it = v.keys.find(key); string o;
    if (it != v.keys.end()) for (auto& c : it->second) o += c.section + "|" + c.label + "|" + join(c.words) + "\n";
    return o;
}

static string timing(string w) {
    Words p;
    for (;;) {
        string n; size_t c = 0;
        if (starts(w, "toggle:")) n = "toggle", c = 7; else if (starts(w, "tap:")) n = "tap", c = 4;
        else if (starts(w, "short:")) n = "short press", c = 6; else if (starts(w, "hold:")) n = "hold", c = 5;
        else if (starts(w, "tap(") || starts(w, "short(")) {
            size_t e = w.find("):"), b = w.find('('); if (e == string::npos) break;
            n = string(w[0] == 't' ? "tap" : "short press") + " (" + w.substr(b + 1, e - b - 1) + " ms)"; c = e + 2;
        } else break;
        p.push_back(n); w = w.substr(c);
    }
    return join(p, ", ");
}
std::vector<Row> keyRows(const Model& m, const std::vector<Control>& slot) {
    std::vector<Row> o;
    auto push = [&](Row r) {
        for (auto& x : o) if (x.kind == r.kind && x.text == r.text && x.action == r.action && x.src == r.src && x.section == r.section && x.hidden == r.hidden) {
            if (!r.when.empty() && x.when.find(r.when) == string::npos) x.when = x.when.empty() ? r.when : x.when + " or " + r.when;
            for (auto& w : r.words) x.words.push_back(w);
            return;
        }
        o.push_back(r);
    };
    for (auto& c : slot) {
        if (c.src == SOption) { Row r{Row::Note, c.label}; r.src = SOption; r.option = c.words[0]; r.cat = c.cat; o.push_back(r); continue; }
        if (c.blocked) { Row r{Row::Blocked, "Does nothing here"}; r.src = SSection; r.section = c.section; r.inherited = c.inherited; o.push_back(r); continue; }
        if (c.src == SNative) {
            for (auto& w : c.words) {
                string a = actionOf(w);
                if (c.generated) {
                    auto it = std::find_if(o.begin(), o.end(), [](Row& r) { return r.kind == Row::Also && r.src == SNative; });
                    if (it == o.end()) { Row r{Row::Also, ""}; r.src = SNative; r.cat = categoryOf(a); r.members = {a}; o.push_back(r); } else it->members.push_back(a);
                } else { Row r{Row::Action, prettify(a), a}; r.src = SNative; r.cat = categoryOf(a); push(r); }
            }
            continue;
        }
        for (auto& w : c.words) {
            Row r{Row::Note, "", "", timing(w), {w}}; r.src = SSection; r.section = c.section; r.inherited = c.inherited;
            string b = bare(w), k = aliasOf(w), a = actionOf(w);
            if (!k.empty() && internalKey(k)) {
                bool any = false; Words also;
                for (auto& n : m.native) if (n.key == k) for (auto& x : n.words) {
                    string y = actionOf(x); any = true;
                    if (n.generated) { also.push_back(y); continue; }
                    Row q{Row::Action, prettify(y), y, r.when}; q.src = SNative; q.hidden = k; q.cat = categoryOf(y); push(q);
                }
                if (!also.empty()) { Row q{Row::Also, "", "", r.when}; q.src = SNative; q.hidden = k; q.members = also; q.cat = categoryOf(also[0]); push(q); }
                if (!any) { r.text = k == "F15" ? "Opens the radio menu" : "Presses " + k; r.cat = Vehicle; push(r); }
            } else if (!k.empty()) { r.text = "Acts as " + keyLabel(k); push(r); }
            else if (starts(b, "@")) { r.kind = Row::Group; r.text = b; groupLabel(b, r.text, r.cat); for (auto& x : m.expand({b})) if (auto y = actionOf(x); !y.empty()) r.members.push_back(y); push(r); }
            else if (!a.empty()) { r.kind = Row::Action; r.text = prettify(a); r.action = a; r.cat = categoryOf(a); push(r); }
            else {
                r.text = starts(b, "layer:") ? layerLabel(lower(b.substr(6))) : starts(b, "weapon:") ? weaponLabel(b.substr(7)) : starts(b, "pad:") ? "Controller " + b.substr(4)
                    : starts(b, "level:") ? "Pressure level " + b.substr(6) : b;
                push(r);
            }
        }
    }
    for (auto& r : o) if (r.kind == Row::Also) { uniq(r.members); r.text = "Also: "; Words n; for (auto& a : r.members) n.push_back(prettify(a)); uniq(n); r.text += join(n, ", "); }
    return o;
}

std::vector<Issue> issues(const Model& m, const std::vector<View>& views) {
    std::vector<Issue> o;
    for (auto& t : m.issues) o.push_back({"", "", t});
    auto find = [&](const char* id) -> const View& { for (auto& v : views) if (string(id) == v.st->id) return v; return views[0]; };
    for (auto& v : views) {
        if (v.st->exempt) continue;
        std::vector<std::pair<const Control*, Words>> by;
        for (auto& [key, slot] : v.keys) {
            std::vector<std::vector<const Control*>> groups;
            for (auto& c : slot) if (c.src == SNative && c.curated && !c.generated) {
                std::vector<const Control*> g{&c};
                for (size_t i = 0; i < groups.size();) {
                    bool same = false;
                    for (auto* x : groups[i]) for (int l : x->lines) same = same || has(c.lines, l);
                    if (same) { g.insert(g.end(), groups[i].begin(), groups[i].end()); groups.erase(groups.begin() + i); } else i++;
                }
                groups.push_back(g);
                if (internalKey(key)) continue;
                auto it = std::find_if(by.begin(), by.end(), [&](auto& p) { return p.first->id == c.id; });
                if (it == by.end()) by.push_back({&c, {key}}); else it->second.push_back(key);
            }
            if (groups.size() > 1) { Words l; for (auto& g : groups) l.push_back(g[0]->label); o.push_back({v.st->id, key, keyLabel(key) + " does " + join(l, " and ")}); }
        }
        for (auto& [c, keys] : by) if (keys.size() > 1) { Words l; for (auto& k : keys) l.push_back(keyLabel(k)); o.push_back({v.st->id, keys[0], c->label + " is on " + join(l, " and ")}); }
    }
    auto any = [&](const View& v, const std::function<bool(const Control&)>& f) { for (auto& [k, s] : v.keys) for (auto& c : s) if (f(c)) return true; return false; };
    auto miss = [&](const char* st, const string& l) { o.push_back({st, "", "No key does " + l}); };
    for (auto& c : CONTROLS) if (*c.required) if (string id = string("n:") + c.id; !any(find(c.required), [&](const Control& x) { if (x.id == id) return true; for (auto& w : x.words) if (auto k = aliasOf(w); !k.empty()) for (auto& n : m.native) if (n.key == k) for (auto& y : n.words) if (controlOf(actionOf(y)) == &c) return true; return false; })) miss(c.required, prettify(c.words[0]));
    for (auto* g : {"@LS_UP", "@LS_DOWN", "@LS_LEFT", "@LS_RIGHT", "@STEER_LEFT", "@STEER_RIGHT"}) {
        const char* st = g[1] == 'L' ? "foot" : "car"; string l; int c; groupLabel(g, l, c);
        if (!any(find(st), [&](const Control& x) { for (auto& w : x.words) if (upper(w).find(g) != string::npos) return x.src == SSection; return false; })) miss(st, l);
    }
    auto acts = [&](const char* what, std::initializer_list<const char*> ps) {
        if (!any(find("car"), [&](const Control& x) { for (auto& w : x.words) for (auto* p : ps) if (starts(actionOf(w), p)) return true; return false; })) miss("car", what);
    };
    acts("Accelerate", {"VEH_ACCELERATE"}); acts("Reverse", {"VEH_BRAKE", "VEH_CAR_BRAKE"});
    return o;
}

// ---- edits ----------------------------------------------------------------------------------------------------------
static int endOf(const Doc& d, const string& name) {
    int at = -1;
    for (auto& s : d.sections()) if (s.name == name) { at = s.header; for (int i = s.start; i < s.end; i++) if (d.lines[i].kind == Line::Bind) at = i; }
    return at + 1;   // 0: no such section
}
static bool setBind(Doc& d, const string& sec, const string& key, const string& value) {
    Model m(d);
    if (auto* b = lastBind(m.section(sec), key)) { d.edit(b->idx, nullptr, &value); return true; }
    int at = endOf(d, sec); if (!at) return false;
    d.insert(at, {bindLine(key, value)});
    return true;
}
static bool elsewhere(const Model& m, const State& st, const string& key) {   // another section of this state would answer for the key
    for (auto& n : orderOf(m, st)) if (n != st.sections[0] && lastBind(m.section(n), key)) return true;
    return false;
}
static void unbind(Doc& d, const State& st, const string& key) {   // off this state; "Key =" where another section would answer
    const string sec = st.sections[0];
    Model m(d); std::vector<int> mine;
    if (auto* s = m.section(sec)) for (auto& b : s->binds) if (b.key == key) mine.push_back(b.idx);
    if (elsewhere(m, st, key)) setBind(d, sec, key, ""); else d.remove(mine);
}
Edit setOption(const Doc& d0, const string& sec, const string& key, const string& value) {
    Edit e{d0}; Model m(d0); auto& map = sec == "mouse" ? m.mouse : m.options; auto it = map.find(key);
    if (it != map.end()) { e.doc.edit(it->second.idx, nullptr, &value); return e; }
    int at = endOf(e.doc, sec); if (!at) { e.error = "This key file has no [" + sec + "] section."; return e; }
    e.doc.insert(at, {bindLine(key, value)});
    return e;
}
static Words wordsHere(const Model& m, const State& st, const string& key) {   // what the state's sections give the key
    if (auto* b = lastBind(m.section(st.sections[0]), key)) return b->words;
    auto v = stateView(m, st); auto it = v.keys.find(key);
    if (it != v.keys.end()) for (auto& c : it->second) if (c.src == SSection && !c.blocked) return c.words;
    return {};
}
static string append(Doc& d, const State& st, const string& key, const Words& add, Words& notes) {
    Model m(d); if (!m.section(st.sections[0])) return string("This key file has no [") + st.sections[0] + "] section.";
    Words w = wordsHere(m, st, key); size_t before = w.size();
    for (auto& a : add) { bool dup = false; for (auto& x : w) dup = dup || upper(x) == upper(a); if (!dup) w.push_back(a); }
    if (w.size() == before) notes.push_back(keyLabel(key) + " already does that here."); else setBind(d, st.sections[0], key, join(w));
    return "";
}
Edit addAction(const Doc& d0, const string& s, const string& key, const string& action) {
    Edit e{d0}; auto* st = state(s); string k = canonKey(key);
    if (!st || k.empty()) { e.error = "The game doesn't know that key."; return e; }
    Model m(d0); auto v = stateView(m, *st); auto it = v.keys.find(k);
    if (it != v.keys.end()) for (auto& c : it->second) for (auto& w : c.words) if (actionOf(w) == upper(action)) { e.notes.push_back(keyLabel(k) + " already does that here."); return e; }
    e.error = append(e.doc, *st, k, {action}, e.notes);
    return e;
}
static void retarget(Doc& d, const string& from, const string& to) {   // key:FROM words follow their key
    Model m(d);
    for (auto& s : m.sections) for (auto& b : s.binds) {
        Words w = b.words; bool ch = false;
        for (auto& x : w) if (aliasOf(x) == from) { x = x.substr(0, x.size() - (bare(x).size() - 4)) + to; ch = true; }
        if (ch) { string v = join(w); d.edit(b.idx, nullptr, &v); }
    }
}
static void moveNative(Doc& d, const string& from, const string& to, const Words& acts) {
    Model m(d); auto in = [&](const string& w) { return has(acts, actionOf(w)); }; bool moved = false;
    for (size_t i = m.native.size(); i--;) {
        auto& n = m.native[i]; if (n.key != from) continue;
        Words take, keep; for (auto& w : n.words) (in(w) ? take : keep).push_back(w);
        if (take.empty()) continue;
        moved = true;
        if (keep.empty()) d.edit(n.idx, &to, nullptr);
        else { string v = join(keep); d.edit(n.idx, nullptr, &v); d.insert(n.idx + 1, {bindLine(to, join(take))}); }
    }
    if (!moved) return;
    Model a(d); for (auto& n : a.native) if (n.key == from && !n.generated) return;
    retarget(d, from, to);
}
static void clearNative(Doc& d, const string& key, const Words& acts) {
    Model m(d); std::vector<int> gone;
    for (auto& n : m.native) if (n.key == key) {
        Words keep; for (auto& w : n.words) if (!has(acts, actionOf(w))) keep.push_back(w);
        if (keep.size() == n.words.size()) continue;
        if (keep.empty()) gone.push_back(n.idx); else { string v = join(keep); d.edit(n.idx, nullptr, &v); }
    }
    d.remove(gone);
}
static Words wordsOf(const Control& c) {
    Words o;
    if (starts(c.id, "n:") && !starts(c.id, "n:line:")) for (auto& d : CONTROLS) if (c.id == string("n:") + d.id) { for (auto* w : d.words) o.push_back(w); return o; }
    for (auto& w : c.words) o.push_back(actionOf(w));
    return o;
}
static std::vector<Control> controlsOn(const Doc& d, const State& st, const string& key) {
    auto v = stateView(Model(d), st); std::vector<Control> o;
    for (auto& c : v.keys[key]) if (!c.blocked) o.push_back(c);
    return o;
}
static void moveControl(Doc& d, const State& st, const Control& c0, const string& from, const string& to) {
    Control c = c0; for (auto& x : controlsOn(d, st, from)) if (x.id == c0.id) c = x;   // its lines may have moved
    if (c.src == SNative) return moveNative(d, from, to, wordsOf(c));
    if (c.src == SOption) { d = setOption(d, "options", c.words[0], to).doc; return; }
    const string own = st.sections[0]; Model m(d);
    if (c.section == own) {
        std::vector<int> clash; for (auto& b : m.section(own)->binds) if (b.key == to && b.idx != c.lines[0]) clash.push_back(b.idx);
        d.edit(c.lines[0], &to, nullptr); d.remove(clash);
        if (elsewhere(Model(d), st, from)) setBind(d, own, from, "");   // the parent's binding must not show up on the old key
        return;
    }
    if (!m.section(own)) return;
    setBind(d, own, from, ""); setBind(d, own, to, join(c.words));
}
Edit swapKeys(const Doc& d0, const string& s, const string& a0, const string& b0) {
    Edit e{d0}; auto* st = state(s); string a = canonKey(a0), b = canonKey(b0), tmp;
    if (!st || a.empty() || b.empty()) { e.error = "The game doesn't know that key."; return e; }
    if (a == b) return e;
    { Model m(d0); std::set<string> used; for (auto& n : m.native) used.insert(n.key); for (auto& x : m.sections) for (auto& y : x.binds) { used.insert(y.key); for (auto& w : y.words) used.insert(aliasOf(w)); }
      for (int i = 24; i > 12 && tmp.empty(); i--) if (!used.count("F" + std::to_string(i))) tmp = "F" + std::to_string(i);
      if (tmp.empty()) for (auto* k : NAMED) if (!used.count(k)) { tmp = k; break; } }   // a parking place nothing uses
    auto ca = controlsOn(d0, *st, a), cb = controlsOn(d0, *st, b);
    for (auto& c : ca) moveControl(e.doc, *st, c, a, tmp);
    for (auto& c : cb) moveControl(e.doc, *st, c, b, a);
    for (auto& c : ca) moveControl(e.doc, *st, c, tmp, b);
    // nothing may stay on the parking place ("F15 =" lines the moves left)
    Model m(e.doc); std::vector<int> left; for (auto& x : m.sections) for (auto& y : x.binds) if (y.key == tmp) left.push_back(y.idx);
    e.doc.remove(left);
    return e;
}
Edit clearKey(const Doc& d0, const string& s, const string& key) {
    Edit e{d0}; auto* st = state(s); string k = canonKey(key); if (!st || k.empty()) { e.error = "The game doesn't know that key."; return e; }
    for (auto& c : controlsOn(d0, *st, k)) {
        if (c.src == SNative) clearNative(e.doc, k, wordsOf(c));
        else if (c.src == SOption) e.doc = setOption(e.doc, "options", c.words[0], "").doc;
        else if (!Model(e.doc).section(st->sections[0])) e.error = string("This key file has no [") + st->sections[0] + "] section.";
        else unbind(e.doc, *st, k);
    }
    return e;
}
Edit removeRow(const Doc& d0, const string& s, const string& key, const Row& r) {
    Edit e{d0}; auto* st = state(s); string k = canonKey(key); if (!st || k.empty()) return e;
    if (r.src == SOption) return setOption(d0, "options", r.option, "");
    if (r.src == SNative) {
        clearNative(e.doc, r.hidden.empty() ? k : r.hidden, r.kind == Row::Also ? r.members : Words{r.action});
        if (!r.hidden.empty()) {
            Model m(d0); int users = 0; for (auto& x : m.sections) for (auto& b : x.binds) for (auto& w : b.words) if (aliasOf(w) == r.hidden) { users++; break; }
            if (users > 1) e.notes.push_back(r.text + " is shared, so it also left the other places that use it.");
        }
        return e;
    }
    const string own = st->sections[0]; Model m(d0); if (!m.section(own)) { e.error = "This key file has no [" + own + "] section."; return e; }
    if (r.kind == Row::Blocked) { if (r.section == own) { std::vector<int> i; for (auto& b : m.section(own)->binds) if (b.key == k) i.push_back(b.idx); e.doc.remove(i); } return e; }
    Words keep; for (auto& w : wordsHere(m, *st, k)) if (!has(r.words, w)) keep.push_back(w);
    if (keep.empty()) unbind(e.doc, *st, k); else setBind(e.doc, own, k, join(keep));
    return e;
}
Edit moveRow(const Doc& d0, const string& s, const string& key, const Row& r, const string& to0) {
    auto* st = state(s); string k = canonKey(key), to = canonKey(to0); Edit e{d0};
    if (!st || k.empty() || to.empty()) { e.error = "The game doesn't know that key."; return e; }
    if (k == to || r.kind == Row::Blocked) return e;
    if (r.src == SOption) return setOption(d0, "options", r.option, to);
    if (r.src == SNative && r.hidden.empty()) { moveNative(e.doc, k, to, r.kind == Row::Also ? r.members : Words{r.action}); return e; }
    e = removeRow(d0, s, k, r);
    if (e.error.empty()) e.error = append(e.doc, *st, to, r.src == SNative ? (r.kind == Row::Also ? r.members : Words{r.action}) : r.words, e.notes);
    return e;
}
Edit resetKey(const Doc& d0, const Doc& def, const string& s, const string& key) {
    Edit e{d0}; Doc& d = e.doc; auto* st = state(s); string k = canonKey(key); if (!st || k.empty()) return e;
    Model dm(def);
    auto linesOf = [&](const Model& m, const string& sec) { std::vector<core::Bind> o; if (auto* x = m.section(sec)) for (auto& b : x->binds) if (b.key == k) o.push_back(b); return o; };
    for (auto& name : orderOf(Model(d), *st)) {
        Model m(d); if (!m.section(name)) continue;
        auto cur = linesOf(m, name), was = linesOf(dm, name); string a, b;
        for (auto& x : cur) a += join(x.words) + "\n"; for (auto& x : was) b += join(x.words) + "\n";
        if (a == b && cur.size() == was.size()) continue;
        std::vector<int> idx; for (auto& x : cur) idx.push_back(x.idx);
        d.remove(idx);
        Words raws; for (auto& x : was) raws.push_back(def.lines[x.idx].raw);
        d.insert(endOf(d, name), raws);
        // a moved copy of what came back goes: the same words on another key, where the default hasn't got them
        Model n(d); std::vector<int> dup;
        for (auto& x : n.section(name)->binds) if (x.key != k && !x.words.empty()) for (auto& w : was) if (join(w.words) == join(x.words)) {
            bool there = false; if (auto* q = dm.section(name)) for (auto& y : q->binds) there = there || (y.key == x.key && join(y.words) == join(x.words));
            if (!there && !has(dup, x.idx)) dup.push_back(x.idx);
        }
        d.remove(dup);
    }
    auto ok = [&](const string& w, const string& ctx) { string c = classOf(actionOf(w)); return hasClass(*st, c.empty() ? ctx : c); };
    { Model m(d); std::vector<int> drop;
      for (auto& n : m.native) if (n.key == k) { Words keep; for (auto& w : n.words) if (!ok(w, n.ctx)) keep.push_back(w);
          if (keep.size() == n.words.size()) continue;
          if (keep.empty()) drop.push_back(n.idx); else { string v = join(keep); d.edit(n.idx, nullptr, &v); } }
      d.remove(drop); }
    std::map<int, string> put; Words back;
    for (size_t j = 0; j < dm.native.size(); j++) {
        auto& n = dm.native[j]; if (n.key != k) continue;
        Words w; for (auto& x : n.words) if (ok(x, n.ctx)) w.push_back(x), back.push_back(actionOf(x));
        if (w.empty()) continue;
        string raw = w.size() == n.words.size() ? def.lines[n.idx].raw : bindLine(k, join(w));
        Model m(d); int at = -1;
        for (size_t p = j; p-- && at < 0;) {   // beside its neighbour of the default, so it counts for the same states
            string want = put.count(dm.native[p].idx) ? put[dm.native[p].idx] : def.lines[dm.native[p].idx].raw;
            for (auto& c : m.native) if (d.lines[c.idx].raw == want) { at = c.idx + 1; break; }
        }
        if (at < 0) for (auto& c : m.native) if (c.ctx == n.ctx && c.generated == n.generated) at = c.idx + 1;
        if (at < 0) at = endOf(d, "native");
        d.insert(at, {raw}); put[n.idx] = raw;
    }
    Words only;   // the default has it on this key alone: then it goes from the key it was moved to
    for (auto& a : back) { bool other = false; for (auto& n : dm.native) if (n.key != k) for (auto& w : n.words) other = other || actionOf(w) == a; if (!other) only.push_back(a); }
    std::set<string> keys; for (auto& n : Model(d).native) if (n.key != k) keys.insert(n.key);
    for (auto& x : keys) clearNative(d, x, only);
    for (int i = 0; i < 2; i++) if (optionIn(i, *st)) {
        Model m(d); auto g = [&](Model& q) { auto it = q.options.find(KEYOPTS[i][0]); return it == q.options.end() ? string() : canonKey(it->second.value); };
        string cur = g(m), want = g(dm); if (cur != want && (cur == k || want == k)) d = setOption(d, "options", KEYOPTS[i][0], want).doc;
    }
    return e;
}

Edit complete(const Doc& mine, const Doc& def) {
    const string t = mine.text(); Edit e{mine, {}, ""};
    if (t.size() > 2000000) { e.error = "It is too big to be a key file."; return e; }
    if (t.find('\0') != string::npos) { e.error = "It isn't a text file."; return e; }
    if (whyNotKeyFile(t).empty()) return e;
    Model m(mine), dm(def); int used = 0; e.doc = def; e.notes = m.issues;
    std::map<string, Words> native; for (auto& n : m.native) for (auto& w : n.words) native[n.key].push_back(actionOf(w));
    Words all; for (auto& n : native) for (auto& w : n.second) all.push_back(w);
    std::set<string> on; for (auto& n : dm.native) on.insert(n.key);
    for (auto& k : on) clearNative(e.doc, k, all);   // a [native] action goes from its old key
    for (auto& n : native) { int at = -1; for (auto& s : e.doc.sections()) if (s.name == "native" && at < 0) at = s.start; if (at >= 0) e.doc.insert(at, {bindLine(n.first, join(n.second))}), used++; }
    for (auto& s : m.sections) for (auto& b : s.binds) { if (setBind(e.doc, s.name, b.key, join(b.words))) used++; else e.notes.push_back("Line " + std::to_string(b.idx + 1) + ": there is no section [" + s.name + "]"); }
    for (auto& o : m.options) if (dm.options.count(o.first)) e.doc = setOption(e.doc, "options", o.first, o.second.value).doc, used++;
    if (!used) e.error = "There are no key lines in it that ViceKeys knows, such as E = JUMP under [foot].";
    return e;
}
string whyNotKeyFile(const string& t) {
    if (t.size() > 2000000) return "It is too big to be a key file.";
    if (t.find('\0') != string::npos) return "It isn't a text file.";
    Doc d = Doc::parse(t); std::set<string> have; for (auto& s : d.sections()) have.insert(s.name);
    for (auto* n : {"native", "groups", "common", "foot", "vehicle"}) if (!have.count(n)) return string("It isn't a whole key layout (it has no [") + n + "] section).";
    return "";
}
}  // namespace core
