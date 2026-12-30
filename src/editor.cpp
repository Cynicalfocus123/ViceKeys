// See editor.hpp. GPL-3.0.
#include "editor.hpp"
#include "keys.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace fs = std::filesystem;
using std::string;
using std::vector;

namespace {
struct GroupDef { const char* id, *title, *section, *stateId, *note; };
const GroupDef GROUPS[] = {
    {"foot", "On foot", "foot", "foot", "Walking, running and on-foot actions."},
    {"aim", "Aiming", "aim", "aim", "While the aim key is held."},
    {"melee", "No gun in hand", "melee", "melee", "Punching and grabbing, while no gun is in your hand."},
    {"wheel", "Weapon wheel", "wheel", "wheel", "While the weapon wheel is open."},
    {"parachute", "Parachute", "foot", "parachute", "Falling with a parachute."},
    {"car", "Car", "car", "car", "Driving a car."},
    {"motorbike", "Motorbike", "motorbike", "motorbike", "Riding a motorbike."},
    {"bicycle", "Bicycle", "bicycle", "bicycle", "Riding a bicycle."},
    {"boat", "Boat", "boat", "boat", "Boats and oar-driven boats."},
    {"plane", "Plane", "plane", "plane", "Flying a plane."},
    {"heli", "Helicopter", "heli", "heli", "Flying a helicopter."},
    {"menu", "Menu", "menu", "menu", "Pause menu, shops, cutscenes and prompts."},
    {"map", "Map", "map", "map", "The world map."},
    {"phone", "Phone", "native", "", "Phone calls and phone-screen actions."},
    {"lockpick", "Minigames", "foot", "lockpick", "Fishing, arcade, barbecue, lockpicking and other minigames."},
    {"other", "More actions", "native", "", "Every action that is in no other list."}
};
// One row for one thing the player does. The game has several actions for some of them (three brakes), and one action with two
// ends for others (steer left / right). Those raw actions are not listed; the row stands for them, with a key of its own.
struct Control { const char *name, *label, *what, *groups; vector<string> words; const char* primary; int rank; bool sweep; };
// words: what the row puts on a key (@: a group of vicekeys.ini). primary: the word that tells a direction is on a key; none for buttons.
// sweep: the key is all for this direction, so its other stick words go with it.
const char *const WALK = " foot aim melee parachute lockpick ", *const DRIVE = " car motorbike bicycle boat ", *const FLY = " plane heli ", *const RIDE = " motorbike bicycle boat ", *const ANY = " car motorbike bicycle boat plane heli ";
const vector<Control> CONTROLS = {
    {"=MOVE_FORWARD", "Move forward", "Walk or run forward.", WALK, {"@LS_UP"}, "MOVE_UD*-1", 0, true},
    {"=MOVE_BACKWARD", "Move backward", "Walk or run backward.", WALK, {"@LS_DOWN"}, "MOVE_UD", 0, true},
    {"=MOVE_LEFT", "Move left", "Walk or run to the left.", WALK, {"@LS_LEFT"}, "MOVE_LR*-1", 0, true},
    {"=MOVE_RIGHT", "Move right", "Walk or run to the right.", WALK, {"@LS_RIGHT"}, "MOVE_LR", 0, true},
    {"=ACCELERATE", "Accelerate", "Drive forward.", DRIVE, {"VEH_ACCELERATE*level", "VEH_CAR_ACCELERATE*level", "VEH_BOAT_ACCELERATE", "VEH_OAR_DRIVEN_BOAT_ACCELERATE"}, nullptr, 0, false},
    {"=REVERSE", "Reverse", "Brakes while you drive, and reverses once you stand still.", DRIVE, {"VEH_BRAKE", "VEH_CAR_BRAKE", "VEH_BOAT_BRAKE", "VEH_PUSHBIKE_FRONT_BRAKE"}, nullptr, 0, false},
    {"=STEER_LEFT", "Steer left", "Steer to the left.", DRIVE, {"@STEER_LEFT"}, "VEH_MOVE_LR*-1", 0, true},
    {"=STEER_RIGHT", "Steer right", "Steer to the right.", DRIVE, {"@STEER_RIGHT"}, "VEH_MOVE_LR", 0, true},
    {"=HANDBRAKE", "Handbrake", "Pulls the handbrake.", DRIVE, {"VEH_HANDBRAKE", "VEH_HANDBRAKE_ALT"}, nullptr, 0, false},
    {"=LEAN_FORWARD", "Lean forward", "Lean forward on the bike.", RIDE, {"@LEAN_FORWARD"}, "VEH_MOVE_UD*-1", 0, true},
    {"=LEAN_BACK", "Lean back", "Lean back on the bike, for a wheelie.", RIDE, {"@LEAN_BACK"}, "VEH_MOVE_UD", 0, true},
    {"=ARM_UP", "Crane arm up", "The arm of a crane, digger or tow truck.", " car ", {"VEH_ARTICULATED_ARM_MOVE_UD*-1", "VEH_MOVE_UD*-1"}, "VEH_ARTICULATED_ARM_MOVE_UD*-1", -1, true},
    {"=ARM_DOWN", "Crane arm down", "The arm of a crane, digger or tow truck.", " car ", {"VEH_ARTICULATED_ARM_MOVE_UD", "VEH_MOVE_UD"}, "VEH_ARTICULATED_ARM_MOVE_UD", -1, true},
    {"=LOCK_UP", "Lock tool up", "Stealing a car: moves the left lock tool. The mouse moves the right one.", DRIVE, {"LOCKPICK_LEFT_UD*-1"}, "LOCKPICK_LEFT_UD*-1", -1, false},
    {"=LOCK_DOWN", "Lock tool down", "Stealing a car: moves the left lock tool. The mouse moves the right one.", DRIVE, {"LOCKPICK_LEFT_UD"}, "LOCKPICK_LEFT_UD", -1, false},
    {"=PITCH_DOWN", "Nose down", "Points the aircraft down.", FLY, {"@PITCH_DOWN"}, "VEH_FLY_PITCH_UD*-1", 0, true},
    {"=PITCH_UP", "Nose up", "Points the aircraft up.", FLY, {"@PITCH_UP"}, "VEH_FLY_PITCH_UD", 0, true},
    {"=ROLL_LEFT", "Roll left", "Roll to the left.", FLY, {"@ROLL_LEFT"}, "VEH_FLY_ROLL_LR*-1", 0, true},
    {"=ROLL_RIGHT", "Roll right", "Roll to the right.", FLY, {"@ROLL_RIGHT"}, "VEH_FLY_ROLL_LR", 0, true},
    {"=YAW_LEFT", "Turn left", "Turns the nose to the left (rudder).", FLY, {"VEH_FLY_YAW_LEFT", "VEH_PLANE_YAW_LEFT"}, nullptr, 0, false},
    {"=YAW_RIGHT", "Turn right", "Turns the nose to the right (rudder).", FLY, {"VEH_FLY_YAW_RIGHT", "VEH_PLANE_YAW_RIGHT"}, nullptr, 0, false},
    {"=THROTTLE_UP", "Throttle up", "Climb in a helicopter, faster in a plane.", FLY, {"VEH_FLY_THROTTLE_UP", "VEH_PLANE_THROTTLE_UP"}, nullptr, 0, false},
    {"=THROTTLE_DOWN", "Throttle down", "Sink in a helicopter, slower in a plane.", FLY, {"VEH_FLY_THROTTLE_DOWN", "VEH_PLANE_THROTTLE_DOWN"}, nullptr, 0, false},
    {"=VEHICLE_AIM", "Aim", "Aim from the vehicle.", ANY, {"VEH_AIM", "VEH_CAR_AIM", "VEH_PASSENGER_AIM", "VEH_BOAT_AIM"}, nullptr, 4, false},
    {"=VEHICLE_ATTACK", "Shoot", "Shoot from the vehicle.", ANY, {"VEH_ATTACK", "VEH_CAR_ATTACK", "VEH_PASSENGER_ATTACK", "VEH_BOAT_ATTACK"}, nullptr, 5, false}};
// (the search finds "brake" too: the text says it)
const Control* control(const string& name) { if (!name.empty() && name[0] == '=') for (auto& c : CONTROLS) if (name == c.name) return &c; return nullptr; }
bool inGroup(const Control& c, const string& g) { return string(c.groups).find(" " + g + " ") != string::npos; }
bool nativeGroup(const string& g) { return g == "phone" || g == "other"; }   // edits go straight to the [native] rows
const GroupDef* def(const string& id) { for (auto& g : GROUPS) if (id == g.id) return &g; return nullptr; }
string low(string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
string join(const vector<string>& v, const char* sep = " ") { string o; for (auto& s : v) o += (o.empty() ? "" : sep) + s; return o; }
bool startsWith(const string& s, const char* p) { return s.rfind(p, 0) == 0; }
bool hasWord(const vector<string>& v, const string& x) { return std::find(v.begin(), v.end(), x) != v.end(); }
string directAction(string w) {
    w = core::upper(w);
    for (;;) {
        if (w.rfind("TAP(", 0) == 0) { auto p = w.find("):"); if (p == string::npos) break; w = w.substr(p + 2); continue; }
        bool changed = false;
        for (auto* p : {"TAP:", "HOLD:", "SHORT:", "TOGGLE:"}) if (w.rfind(p, 0) == 0) { w = w.substr(strlen(p)); changed = true; break; }
        if (!changed) break;
    }
    if (w.rfind("KEY:", 0) == 0 || w.rfind("LAYER:", 0) == 0 || w.rfind("WEAPON:", 0) == 0 || (!w.empty() && w[0] == '@')) return "";
    if (w.rfind("PAD:", 0) == 0) w = w.substr(4);
    if (w.rfind("INPUT_", 0) == 0) w = w.substr(6);
    auto star = w.find('*'); if (star != string::npos) w.resize(star);
    return w;
}
string keyText(const string& k) { string l = keys::label(k); return l.empty() ? k : l; }
vector<string> splitWords(const string& q) {
    vector<string> v; string w;
    for (unsigned char c : q) { if (std::isspace(c) || c == ',') { if (!w.empty()) v.push_back(w), w.clear(); } else w += char(std::tolower(c)); }
    if (!w.empty()) v.push_back(w); return v;
}
// 0..10 puts the everyday actions first. Everything else, including unnamed actions, is Advanced.
int commonBucket(const string& raw) {
    const string a = core::upper(raw);
    if (auto* c = control(a)) return c->rank;
    if (!core::findAction(a)) return -1;
    auto has = [&](const char* p) { return a.find(p) != string::npos; };
    if (startsWith(a, "MOVE_") || startsWith(a, "VEH_MOVE_")) return 0;
    if (a == "SPRINT" || (startsWith(a, "VEH_") && has("SPRINT"))) return 1;
    if (a == "JUMP" || a == "VEH_JUMP" || a == "VEH_PUSHBIKE_JUMP") return 2;
    if (a == "DUCK" || a == "VEH_DUCK" || has("CROUCH")) return 3;
    if (has("AIM") || startsWith(a, "SNIPER_ZOOM_IN_S") || startsWith(a, "SNIPER_ZOOM_OUT_S")) return 4;
    if (has("ATTACK") || has("SHOOT")) return 5;
    if (has("RELOAD")) return 6;
    if (a == "ENTER" || a == "VEH_ENTER" || has("ENTER_VEHICLE")) return 7;
    if (a == "OPEN_WHEEL_MENU" || a == "LOOK_BEHIND") return 8;
    if (startsWith(a, "PHONE") || startsWith(a, "CELLPHONE")) return 9;
    if (a == "MAP" || a == "OPEN_MAP") return 10;
    return -1;
}
bool hasActionInRow(const core::Row& r, const string& a) {
    if (r.kind == core::Row::Action) return r.action == a;
    return (r.kind == core::Row::Also || r.kind == core::Row::Group) && hasWord(r.members, a);
}
string cleanPresetName(const string& n) { return Store::cleanName(n); }
bool stick(const string& a) { for (auto* e : {"_LR", "_UD", "_ONLY", "AXIS_X", "AXIS_Y", "STICK_X", "STICK_Y", "CURSOR_X", "CURSOR_Y", "CROSSHAIR_X", "CROSSHAIR_Y", "DOCUMENT_SCROLL"}) { const string x = e; if (a.size() >= x.size() && !a.compare(a.size() - x.size(), string::npos, x)) return true; } return false; }
bool phoneAction(const string& n) { auto* a = core::findAction(n); return startsWith(n, "PHONE") || startsWith(n, "CELLPHONE") || (a && a->context && string(a->context) == "phone"); }
bool sameName(const string& a, const string& b) { return core::upper(a) == core::upper(b); }
bool dead(const string& n) { auto* a = core::findAction(n); return a && a->control != 1; }   // the game has the name, but no button for it: a key there does nothing
const std::set<string>& partsIn(const string& g) {   // the raw actions a row like "Reverse" stands for in a group
    static const auto all = [] { std::map<string, std::set<string>> o; for (auto& d : GROUPS) for (auto& c : CONTROLS) if (inGroup(c, d.id)) for (auto& w : c.words) o[d.id].insert(directAction(w)); return o; }();
    static const std::set<string> none; auto i = all.find(g); return i == all.end() ? none : i->second;
}
vector<string> sectionsOf(const core::Model& m, const core::State& st) {   // the sections a group's keys come from, the first one wins
    vector<string> o; for (auto* s : st.sections) for (auto& c : m.chain(s)) if (!hasWord(o, c)) o.push_back(c); return o;
}
}

std::vector<std::string> ViceEditor::groupIds() { vector<string> v; for (auto& g : GROUPS) v.push_back(g.id); return v; }
const GroupView* ViceEditor::currentGroup() const { for (auto& v : views) if (v.id == group) return &v; return nullptr; }
std::string ViceEditor::currentGroupTitle() const { auto* g = currentGroup(); return g ? g->title : "Actions"; }
static const std::map<string, const char*> NAMES = {
#include "names.inc"
};
// What the lists of vehicles show: driving, and the few other things one does there. The rest is in the other lists.
static bool forVehicle(const string& a, const string& g) {
    static const std::set<string> also = {"CONTEXT", "NEXT_CAMERA", "SPECIAL_ABILITY", "LOOK_BEHIND", "HUD_QUICK_SELECT_AUDIO_SELECTION_NEXT", "HUD_QUICK_SELECT_AUDIO_SELECTION_PREV"};
    if (a[0] == '=' || also.count(a)) return true;
    if (!startsWith(a, "VEH")) return false;
    auto has = [&](const char* p) { return a.find(p) != string::npos; };
    const bool fly = g == "plane" || g == "heli";
    if (has("WHEELCHAIR") || has("TRAIN_") || has("PUBLIC_TRANSPORT") || has("UNDOCK_FROM") || has("TRANSITION") || has("ABILITY_HOLD")) return false;
    if ((has("BOAT") || has("DOCK")) && g != "boat") return false;
    if (has("PUSHBIKE") && g != "bicycle") return false;
    if ((has("_FLY_") || has("_PLANE_") || has("HELI") || has("RAPPEL") || has("PROJECTILE")) && !fly) return false;
    if (fly && (has("BRAKE") || has("AUTODRIVE") || has("ASSIST") || a == "VEH_JUMP")) return false;
    if ((has("_CAR_") || has("ROOF") || has("INDICATOR") || has("SLIM_JIM") || has("ARTICULATED") || has("HOOK") || has("DETACH") || has("SMASH")) && g != "car") return false;
    return true;
}
std::string ViceEditor::actionLabel(const string& action) const { if (auto* c = control(core::upper(action))) return c->label; if (auto n = NAMES.find(core::upper(action)); n != NAMES.end()) return n->second;
    if (startsWith(core::upper(action), "VEH")) { string l = core::prettify(action); if (startsWith(l, "Vehicle ")) l = core::upper(l.substr(8, 1)) + l.substr(9); return l; }
    auto* a = core::findAction(core::upper(action)); return a ? string(a->label) : core::prettify(action); }
std::string ViceEditor::actionDescription(const string& action) const {
    if (auto* c = control(core::upper(action))) return c->what;
    auto* a = core::findAction(core::upper(action));
    if (a && a->purpose && *a->purpose) return a->purpose;
    if (a && a->context && *a->context && string(a->context) != "any") return string("Used in: ") + a->context + ".";
    return "A game action from vicekeys.ini.";
}
const char* ViceEditor::groupState(const string& g) const { (void)g; return nullptr; }
int ViceEditor::commonRank(const string& action) { return commonBucket(action); }
bool ViceEditor::partOfControl(const string& action) { for (auto& c : CONTROLS) for (auto& w : c.words) if (directAction(w) == core::upper(action)) return true; return false; }

// The rows of a group with their keys: the controls first, then every raw action no control stands for.
std::map<std::string, std::set<std::string>> ViceEditor::keysForGroup(const core::Doc& d, const string& g) const {
    auto out = rawKeysForGroup(d, g); const GroupDef* gd = def(g); if (nativeGroup(g) || !gd) return out;
    auto* st = core::state(gd->stateId); if (!st) return out;
    core::Model m(d); std::map<string, std::set<string>> words;   // key -> the words on it, groups taken apart
    for (auto& slot : core::stateView(m, *st).keys) if (!core::internalKey(slot.first))
        for (auto& r : core::keyRows(m, slot.second)) for (auto& w : m.expand(r.words)) words[slot.first].insert(w);
    { std::set<string> seen; for (auto& name : sectionsOf(m, *st)) if (auto* sec = m.section(name)) {   // also what the key alone does there, like only the lock tool
          std::set<string> here; for (auto& b : sec->binds) if (!seen.count(b.key) && !core::internalKey(b.key)) { here.insert(b.key); for (auto& w : m.expand(b.words)) if (startsWith(w, "LOCKPICK_LEFT_UD")) words[b.key].insert(w); }
          seen.insert(here.begin(), here.end());
      } }
    const auto& usual = usualKeys(g);
    std::map<string, std::set<string>> rows; std::set<string> stickKeys, gone;
    for (auto& c : CONTROLS) if (inGroup(c, g)) {
        if (c.primary) {
            for (auto& [k, on] : words) if (on.count(c.primary)) rows[c.name].insert(k), stickKeys.insert(k);
            for (auto& w : m.expand(c.words)) if (!stick(directAction(w))) gone.insert(directAction(w));
            continue;
        }
        vector<string> parts; for (auto& w : c.words) if (const string a = directAction(w); usual.count(a)) parts.push_back(a), out[a];
        if (parts.empty()) continue;
        for (auto& k : out[parts[0]]) { bool all = true; for (auto& a : parts) all = all && out[a].count(k); if (all) rows[c.name].insert(k); }
        rows[c.name];   // also listed when no key has all of it
        for (auto& a : parts) out.erase(a);
    }
    for (auto i = out.begin(); i != out.end();) {
        const bool covered = std::all_of(i->second.begin(), i->second.end(), [&](const string& k) { return stickKeys.count(k) != 0; });
        i = covered && (stick(i->first) || gone.count(i->first)) ? out.erase(i) : std::next(i);
    }
    for (auto& r : rows) out[r.first] = r.second;
    if (string(ANY).find(" " + g + " ") != string::npos) for (auto i = out.begin(); i != out.end();) i = forVehicle(i->first, g) ? std::next(i) : out.erase(i);
    for (auto& b : borrowedKeys(d, g)) out[b.first].insert(b.second.begin(), b.second.end());
    for (auto i = out.begin(); i != out.end();) i = dead(i->first) ? out.erase(i) : std::next(i);
    return out;
}
// Any action can be put on a key in any group. What the usual layout has there is left out: those are the game's own doubles.
std::map<std::string, std::set<std::string>> ViceEditor::borrowedKeys(const core::Doc& d, const string& g) const {
    std::map<string, std::set<string>> out; const GroupDef* gd = def(g); if (nativeGroup(g) || !gd) return out;
    auto* st = core::state(gd->stateId); if (!st) return out;
    auto on = [&](const core::Doc& x) {
        std::set<std::pair<string, string>> o; std::set<string> seen; core::Model m(x);
        for (auto& name : sectionsOf(m, *st)) if (auto* sec = m.section(name)) {
            std::set<string> here;
            for (auto& b : sec->binds) if (!seen.count(b.key) && !core::internalKey(b.key)) { here.insert(b.key); for (auto& w : m.expand(b.words)) if (const string a = directAction(w); !a.empty()) o.insert({a, b.key}); }
            seen.insert(here.begin(), here.end());
        }
        return o;
    };
    static std::map<string, std::set<std::pair<string, string>>> usualOn; auto at = usualOn.find(g);
    const auto& usual = at != usualOn.end() ? at->second : usualOn.emplace(g, on(Store::original())).first->second;
    for (auto& p : on(d)) if (!usual.count(p) && everyAction().count(p.first)) {
        if (!partsIn(g).count(p.first)) out[p.first].insert(p.second);
    }
    return out;
}
const std::map<std::string, std::string>& ViceEditor::everyAction() const {
    static const std::map<string, string> all = [&] {
        std::map<string, string> o; const core::Doc usual = Store::original();
        for (auto& g : GROUPS) if (string(g.id) != "other") for (auto& a : rawKeysForGroup(usual, g.id)) if (string(ANY).find(string(" ") + g.id + " ") == string::npos || forVehicle(a.first, g.id)) o.emplace(a.first, g.title);
        for (auto& a : core::ACTIONS) if (phoneAction(a.name)) o.emplace(a.name, "Phone");
        for (auto& a : core::ACTIONS) o.emplace(a.name, "More actions");
        for (auto& a : core::ACTIONS) if (a.control != 1 || stick(a.name)) o.erase(a.name);   // no control in the game, or a stick and no button
        for (auto i = o.begin(); i != o.end();) i = core::findAction(i->first) ? std::next(i) : o.erase(i);
        return o;
    }();
    return all;
}
// The usual layout never changes, so its keys are worked out once.
const std::map<std::string, std::set<std::string>>& ViceEditor::usualKeys(const string& g) const {
    static std::map<string, std::map<string, std::set<string>>> all; auto i = all.find(g);
    return i != all.end() ? i->second : all.emplace(g, rawKeysForGroup(Store::original(), g)).first->second;
}
std::map<std::string, std::set<std::string>> ViceEditor::rawKeysForGroup(const core::Doc& d, const string& g) const {
    std::map<string, std::set<string>> out;
    core::Model m(d);
    if (nativeGroup(g)) {
        const std::set<string> rest = g == "other" ? otherActions() : std::set<string>{};
        for (auto& n : m.native) for (auto& w : n.words) { string a = directAction(w); if (g == "other" ? rest.count(a) && !core::internalKey(n.key) : startsWith(a, "PHONE") || startsWith(a, "CELLPHONE")) out[a].insert(n.key); }
        return out;
    }
    const GroupDef* gd = def(g); if (!gd || !*gd->stateId) return out;
    auto* st = core::state(gd->stateId); if (!st) return out;
    core::View v = core::stateView(m, *st);
    for (auto& slot : v.keys) {
        const string& k = slot.first; if (core::internalKey(k)) continue;
        for (auto& r : core::keyRows(m, slot.second)) {
            if (r.kind == core::Row::Action) out[r.action].insert(k);
            else if (r.kind == core::Row::Also || r.kind == core::Row::Group) for (auto& x : r.members) out[x].insert(k);
        }
    }
    return out;
}
std::set<std::string> ViceEditor::actionsForGroup(const core::Doc& d, const string& g) const { return g == "other" ? otherActions() : actionsForGroup(keysForGroup(d, g), g); }
std::set<std::string> ViceEditor::actionsForGroup(const std::map<string, std::set<string>>& ks, const string& g) const {
    if (g == "other") return otherActions();
    std::set<string> out;
    for (auto& e : ks) out.insert(e.first);
    if (g == "phone") for (auto& a : core::ACTIONS) if (phoneAction(a.name)) out.insert(a.name);
    for (auto i = out.begin(); i != out.end();) i = dead(*i) ? out.erase(i) : std::next(i);
    // Offered in these lists also when no key has them yet, so that they can be picked.
    if (g == "foot" || g == "aim") for (auto* a : {"SNIPER_ZOOM_IN_SECONDARY", "SNIPER_ZOOM_OUT_SECONDARY", "ACCURATE_AIM", "SWITCH_SHOULDER", "SPECIAL_ABILITY"}) out.insert(a);
    return out;
}
// Everything a key can do in the game that no other list shows.
const std::set<std::string>& ViceEditor::otherActions() const {
    static const std::set<string> rest = [&] {
        std::set<string> shown, o; const core::Doc usual = Store::original();
        for (auto& g : GROUPS) if (string(g.id) != "other") for (auto& a : actionsForGroup(usual, g.id)) shown.insert(a);
        for (auto& c : CONTROLS) for (auto& w : c.words) shown.insert(directAction(w));
        core::Model m(usual); for (auto& s : m.sections) for (auto& b : s.binds) for (auto& w : b.words) shown.insert(directAction(w));   // the radio menu and the like have sections of their own
        for (auto& a : core::ACTIONS) if (a.control == 1 && !stick(a.name) && !shown.count(a.name)) o.insert(a.name);
        return o;
    }();
    return rest;
}
std::set<std::string> ViceEditor::defaultActions(const string& g) const { return actionsForGroup(original, g); }

void ViceEditor::refresh() {
    views.clear();
    for (auto& g : GROUPS) {
        GroupView v; v.id = g.id; v.title = g.title; v.section = g.section; v.stateId = g.stateId; v.note = g.note;
        static std::map<string, std::set<string>> usualOf;   // the usual layout never changes
        auto was = usualOf.find(g.id); if (was == usualOf.end()) was = usualOf.emplace(g.id, actionsForGroup(Store::original(), g.id)).first;
        const std::set<string>& usual = was->second; std::set<string> all = usual;
        const auto keys = keysForGroup(doc, g.id);
        auto cur = actionsForGroup(keys, g.id); all.insert(cur.begin(), cur.end());
        std::set<string> own = all;
        if (!nativeGroup(g.id)) {   // the rest of the game's buttons can be put on a key here too
            for (auto& b : borrowedKeys(doc, g.id)) if (!usual.count(b.first)) own.erase(b.first);
            for (auto& e : everyAction()) if (!partsIn(g.id).count(e.first)) all.insert(e.first);
        }
        for (auto& a : all) {
            ActionView x; x.group = g.id; x.name = a; x.label = actionLabel(a); x.description = actionDescription(a);
            if (!own.count(a)) if (auto e = everyAction().find(a); e != everyAction().end()) x.from = e->second;
            auto i = keys.find(a); if (i != keys.end()) for (auto& k : i->second) x.keys.push_back(k);
            std::sort(x.keys.begin(), x.keys.end(), [](const string& a, const string& b) { return keyText(a) < keyText(b); });
            v.actions.push_back(std::move(x));
        }
        const bool aiming = v.id == "aim";
        std::sort(v.actions.begin(), v.actions.end(), [&](const ActionView& a, const ActionView& b) {
            const bool la = !a.from.empty() && a.keys.empty(), lb = !b.from.empty() && b.keys.empty(); if (la != lb) return lb;   // borrowed ones without a key stand last
            int ra = commonBucket(a.name), rb = commonBucket(b.name);
            bool ca = ra >= 0, cb = rb >= 0;
            if (aiming) { if (ra >= 4 && ra <= 6) ra -= 10; if (rb >= 4 && rb <= 6) rb -= 10; }   // aim, zoom, shoot and reload come first there
            if (ca != cb) return ca;                    // common actions first, Advanced (and unnamed) last
            if (ca && cb && ra != rb) return ra < rb;
            string x = low(a.label), y = low(b.label);
            return x == y ? a.name < b.name : x < y;
        });
        views.push_back(std::move(v));
    }
    const GroupView* g = currentGroup();
    if (!g || group.empty()) { group = "foot"; g = currentGroup(); }
    if (g) {
        bool there = false; for (auto& a : g->actions) if (a.name == selected) there = true;
        if (!there) selected = g->actions.empty() ? "" : g->actions.front().name;
    }
    searchResults = query.empty() ? vector<SearchHit>{} : search(query);
    rebuildPresetViews();
}
const ActionView* ViceEditor::selectedAction() const {
    for (auto& g : views) if (g.id == group) for (auto& a : g.actions) if (a.name == selected) return &a;
    return nullptr;
}
const ActionView* ViceEditor::findAction(const string& g, const string& action) const {
    for (auto& v : views) if (v.id == g) for (auto& a : v.actions) if (a.name == action) return &a;
    return nullptr;
}
void ViceEditor::say(const string& t, bool ok) { message = t; good = ok; }

ViceEditor::Snapshot ViceEditor::snapshot() const {
    Snapshot s; s.text = doc.text(); s.activePreset = activePreset;
    for (auto& f : store.presets()) { string text; if (Store::read(f.at, text)) s.presets.push_back({f.name, text}); }
    return s;
}
bool ViceEditor::pushSnapshot() { undoStack.push_back(snapshot()); if (undoStack.size() > 100) undoStack.erase(undoStack.begin()); redoStack.clear(); return true; }
void ViceEditor::remember(const Snapshot& before) { undoStack.push_back(before); if (undoStack.size() > 100) undoStack.erase(undoStack.begin()); redoStack.clear(); }
bool ViceEditor::restorePresets(const Snapshot& before) {
    std::error_code ec;
    for (auto& p : before.presets) if (!store.write(store.presetPath(p.first), p.second)) { say("Could not restore preset " + p.first + ". " + store.error, false); return false; }
    for (auto& f : store.presets()) {
        bool keep = false; for (auto& p : before.presets) if (sameName(p.first, f.name)) keep = true;
        if (!keep) fs::remove(f.at, ec);
    }
    return true;
}
bool ViceEditor::restore(const Snapshot& before) {
    if (!restorePresets(before)) return false;
    doc = core::Doc::parse(before.text); activePreset = before.activePreset;
    store.setSetting("preset", activePreset); refresh(); return true;
}
void ViceEditor::rebuildPresetViews() {
    presetViews.clear();
    string matchedActive, firstMatch;
    for (auto& f : store.presets()) {
        PresetView p; p.name = f.name; string text; bool read = Store::read(f.at, text);
        if (read && text == doc.text()) { if (firstMatch.empty()) firstMatch = f.name; if (sameName(f.name, activePreset)) matchedActive = f.name; }
        presetViews.push_back(std::move(p));
    }
    bool activeExists = false; for (auto& f : store.presets()) if (sameName(f.name, activePreset)) activeExists = true;
    if (!activeExists) activePreset.clear();
    if (matchedActive.empty() && activePreset.empty() && !firstMatch.empty()) { activePreset = firstMatch; matchedActive = firstMatch; }
    for (auto& p : presetViews) {
        if (!activePreset.empty() && sameName(p.name, activePreset)) {
            p.inUse = sameName(p.name, matchedActive);
            p.modified = !p.inUse;
        }
    }
}
bool ViceEditor::applyDoc(const core::Doc& next, const string& done, bool snapshot) {
    if (next.text() == doc.text()) { say("Nothing changed there."); return false; }
    if (snapshot) pushSnapshot();
    doc = next; refresh(); say(done); return true;
}
bool ViceEditor::openFolder(const fs::path& at) {
    folder = at; store.open(at); activePreset = store.setting("preset", ""); if (!reload()) return false;
    original = Store::original(); savedText = doc.text(); loaded = true; undoStack.clear(); redoStack.clear(); group = "foot"; selected.clear(); query.clear(); selectedKey = "Space";
    refresh(); if (selected.empty()) say("Open a group to see its actions.", true); else say("Ready. Change your keys, then click Save.", true);
    return true;
}
bool ViceEditor::reload() {
    if (!store.load(doc)) { loaded = false; say("Cannot use vicekeys.ini: " + store.error, false); return false; }
    original = Store::original(); loaded = true; savedText = doc.text(); refresh(); return true;
}
bool ViceEditor::chooseFolder(const fs::path& at) { return openFolder(at); }

bool ViceEditor::selectGroup(const string& id) {
    if (!def(id)) return false;
    group = id; query.clear(); selected.clear(); const GroupView* g = currentGroup();
    if (g && !g->actions.empty()) selected = g->actions.front().name;
    refresh(); searchResults.clear(); return true;
}
bool ViceEditor::selectAction(const string& action) {
    for (auto& v : views) if (v.id == group) for (auto& a : v.actions) if (a.name == action) { selected = action; return true; }
    return false;
}
void ViceEditor::setQuery(const string& q) { query = q; searchResults = q.empty() ? vector<SearchHit>{} : search(q); }
std::vector<SearchHit> ViceEditor::search(const string& q) const {
    vector<SearchHit> out; auto tokens = splitWords(q); if (tokens.empty()) return out;
    for (auto& g : views) for (auto& a : g.actions) {
        if (!a.from.empty() && a.keys.empty() && g.id != group) continue;   // once is enough: in its own list and in the open one
        string keysText; for (auto& k : a.keys) keysText += " " + k + " " + keyText(k);
        string hay = low(a.label + " " + a.name + " " + a.description + " " + keysText + " " + g.title);
        bool all = true; for (auto& t : tokens) if (hay.find(t) == string::npos) { all = false; break; }
        if (all) { SearchHit h; h.group = g.id; h.action = a.name; h.label = a.label; for (auto& k : a.keys) h.keys += (h.keys.empty() ? "" : "  ·  ") + keyText(k); out.push_back(h); }
    }
    std::stable_sort(out.begin(), out.end(), [](const SearchHit& a, const SearchHit& b) {
        bool ca = commonBucket(a.action) >= 0, cb = commonBucket(b.action) >= 0; return ca != cb ? ca : false;
    });
    return out;
}
void ViceEditor::selectSearchHit(const SearchHit& hit) {
    group = hit.group; selected = hit.action; query.clear(); searchResults.clear(); refresh();
    if (!selectedAction()) selectAction(hit.action);
}

bool ViceEditor::startCapture() { if (!selectedAction()) { say("Pick an action first.", false); return false; } capturing = true; say("Press a key or mouse button. Esc cancels.", true); return true; }
void ViceEditor::cancelCapture() { capturing = false; say("Nothing changed.", true); }
ViceEditor::AddResult ViceEditor::pressKey(const string& key) {
    if (!capturing) return AddFailed;
    if (key.empty()) { say("That key cannot be used.", false); return InvalidKey; }
    string k = core::canonKey(key); if (k.empty()) { say("That key cannot be used.", false); return InvalidKey; }
    auto* a = selectedAction(); if (!a) { capturing = false; say("Pick an action first.", false); return AddFailed; }
    for (auto& have : a->keys) if (have == k) { capturing = false; say(keyText(k) + " already does this action.", false); return AlreadyThere; }
    auto keys = keysForGroup(doc, group);
    dupWith.clear(); dupKey = k; dupAction = selected; dupGroup = group;
    for (auto& e : keys) if (e.first != selected && e.second.count(k)) dupWith.push_back(e.first);
    std::sort(dupWith.begin(), dupWith.end(), [&](const string& x, const string& y) {
        int rx = commonBucket(x), ry = commonBucket(y); bool cx = rx >= 0, cy = ry >= 0;
        if (cx != cy) return cx; if (cx && rx != ry) return rx < ry;
        string lx = low(actionLabel(x)), ly = low(actionLabel(y)); return lx == ly ? x < y : lx < ly;
    });
    capturing = false;
    if (!dupWith.empty()) { say(keyText(k) + " is already used in this group.", false); return Duplicate; }
    return addKey(selected, k);
}

bool ViceEditor::addActionRaw(const string& g, const string& key, const string& action, core::Doc& d, string& error) const {
    string k = core::canonKey(key), a = core::upper(action); error.clear();
    if (k.empty()) { error = "The game doesn't know that key."; return false; }
    if (g.empty()) { error = "Pick a group first."; return false; }
    if (auto* c = control(a)) {
        const string old = d.text(); const GroupDef* gd = def(g); auto raw = rawKeysForGroup(d, g); const auto& usual = usualKeys(g);
        if (!gd || !core::state(gd->stateId)) { error = "This file has no section for this group."; return false; }
        for (auto& w : c->words) {
            if (!c->primary) { const string one = directAction(w); if (!usual.count(one) || raw[one].count(k)) continue; }
            core::Edit e = core::addAction(d, gd->stateId, k, w); if (!e.error.empty()) { error = e.error; return false; }
            d = e.doc;
        }
        if (d.text() == old) { error = keyText(k) + " already does " + actionLabel(a) + " here."; return false; }
        return true;
    }
    auto ks = rawKeysForGroup(d, g); auto it = ks.find(a);
    if (it != ks.end() && it->second.count(k)) { error = keyText(k) + " already does " + actionLabel(a) + " here."; return false; }
    core::Doc old = d;
    if (nativeGroup(g)) {
        const core::Range* native = nullptr; for (auto& r : d.sections()) if (r.name == "native") native = &r;
        if (!native) { error = "This file has no [native] section."; return false; }
        int at = native->header + 1; for (int i = native->start; i < native->end; i++) if (d.lines[i].kind == core::Line::Bind) at = i + 1;
        d.insert(at, {core::bindLine(k, a)});
    } else {
        const GroupDef* gd = def(g);
        if (!gd || !*gd->stateId || !core::state(gd->stateId)) { error = "This file has no section for this group."; return false; }
        core::Edit e = core::addAction(d, gd->stateId, k, a);
        if (!e.error.empty()) { error = e.error; return false; }
        d = e.doc;
    }
    if (d.text() == old.text()) { if (error.empty()) error = "That action is already on this key."; return false; }
    return true;
}
ViceEditor::AddResult ViceEditor::addKey(const string& action, const string& key) {
    // Used by Actions view: adding a key to the selected action means adding that action to the key.
    string a = core::upper(action);
    auto* av = findAction(group, a); if (!av) { say("Pick an action first.", false); return InvalidKey; }
    core::Doc d = doc; string err;
    if (!addActionRaw(group, key, a, d, err)) { say(err, false); return err.find("already") != string::npos ? AlreadyThere : AddFailed; }
    pushSnapshot(); doc = d; refresh(); say(keyText(key) + " added to " + actionLabel(a) + "."); return Added;
}
bool ViceEditor::resolveDuplicate(bool replace) {
    if (dupAction.empty() || dupKey.empty()) return false;
    core::Doc d = doc; string err;
    if (replace) {
        vector<string> others = dupWith;       // all other actions on this key in this group, not just the first three
        for (auto& other : others) removeActionRaw(dupGroup, dupKey, other, d);
    }
    if (!addActionRaw(dupGroup, dupKey, dupAction, d, err)) { say(err.empty() ? "Could not add that key." : err, false); return false; }
    if (d.text() != doc.text()) {
        pushSnapshot(); doc = d; refresh();
        say(replace ? "Moved " + actionLabel(dupAction) + " to " + keyText(dupKey) + " and removed the key from the other actions."
                    : keyText(dupKey) + " now does " + actionLabel(dupAction) + " too.");
    }
    dupWith.clear(); dupKey.clear(); dupAction.clear(); dupGroup.clear(); return true;
}

// Return the action list on one key in a group, ordered the same way as the Actions view.
std::vector<std::string> ViceEditor::keyActions(const string& g, const string& key, const core::Doc& d) const {
    vector<string> out; string k = core::canonKey(key); if (k.empty() || !def(g)) return out;
    auto ks = keysForGroup(d, g);
    for (auto& e : ks) if (e.second.count(k)) out.push_back(e.first);
    std::sort(out.begin(), out.end(), [&](const string& a, const string& b) {
        int ra = commonBucket(a), rb = commonBucket(b); bool ca = ra >= 0, cb = rb >= 0;
        if (ca != cb) return ca; if (ca && ra != rb) return ra < rb;
        string x = low(actionLabel(a)), y = low(actionLabel(b)); return x == y ? a < b : x < y;
    });
    return out;
}
std::vector<const ActionView*> ViceEditor::currentKeyActions() const {
    vector<const ActionView*> out;
    for (auto& a : keyActions(group, selectedKey, doc)) if (auto* p = findAction(group, a)) out.push_back(p);
    return out;
}
bool ViceEditor::selectKey(const string& key) { string k = core::canonKey(key); if (k.empty()) return false; selectedKey = k; return true; }
bool ViceEditor::keyDiffersFromDefault(const string& g, const string& key) const { return keyActions(g, key, doc) != keyActions(g, key, original); }

bool ViceEditor::removeActionRaw(const string& g, const string& key, const string& action, core::Doc& d) const {
    string k = core::canonKey(key), a = core::upper(action);
    if (k.empty() || a.empty() || !def(g)) return false;
    string old = d.text();
    if (auto* c = control(a)) {
        if (!c->primary) { for (auto& w : c->words) removeActionRaw(g, k, directAction(w), d); return d.text() != old; }
        for (int pass = 0; pass < 8; pass++) {
            core::Model m(d); const core::Words parts = m.expand(c->words); bool changed = false;
            auto* at = core::state(def(g)->stateId); if (!at) break;
            for (auto& name : sectionsOf(m, *at)) if (auto* sec = m.section(name)) {
                bool own = false;
                for (auto& b : sec->binds) if (b.key == k) {
                    own = true; vector<string> keep;
                    for (auto& w : b.words) {
                        core::Words ex = m.expand({w}); bool has = false; for (auto& x : ex) has = has || x == c->primary;
                        const bool same = std::find(parts.begin(), parts.end(), w) != parts.end();
                        if (!has && !same && !(c->sweep && stick(directAction(w)))) keep.push_back(w);
                    }
                    if (keep.size() != b.words.size()) { string v = join(keep); d.edit(b.idx, nullptr, &v); changed = true; break; }
                }
                if (changed || own) break;   // the first section that names the key is the one that counts
            }
            if (!changed) break;
        }
        return d.text() != old;
    }
    auto removeFromNative = [&](const string& nativeKey) -> bool {
        core::Model m(d); vector<int> gone; bool hit = false;
        for (auto& n : m.native) if (n.key == nativeKey) {
            vector<string> keep; bool changed = false;
            for (auto& w : n.words) { if (directAction(w) == a) { hit = true; changed = true; } else keep.push_back(w); }
            if (!changed) continue;
            if (keep.empty()) gone.push_back(n.idx); else { string v = join(keep); d.edit(n.idx, nullptr, &v); }
        }
        d.remove(gone); return hit;
    };
    if (nativeGroup(g)) { removeFromNative(k); return d.text() != old; }
    const GroupDef* gd = def(g); if (!gd || !*gd->stateId) return false;
    auto* st = core::state(gd->stateId); if (!st) return false;
    auto rows = core::keyRows(core::Model(d), core::stateView(core::Model(d), *st).keys[k]);
    for (auto& r : rows) {
        if (!hasActionInRow(r, a)) continue;
        if (r.src == core::SOption || r.kind == core::Row::Action) {
            core::Edit e = core::removeRow(d, gd->stateId, k, r); if (e.error.empty()) d = e.doc;
            if (a == "LOOK_BEHIND" && r.src == core::SNative && r.hidden.empty())   // one row of the file for on foot and vehicles: the others keep the key
                for (auto* id : {"foot", "car", "motorbike", "bicycle", "boat", "plane", "heli", "passenger"})
                    if (auto* other = core::state(id); other && string(other->sections[0]) != st->sections[0]) if (core::Edit x = core::addAction(d, id, k, a); x.error.empty()) d = x.doc;
        } else if (r.kind == core::Row::Also) {
            removeFromNative(r.hidden.empty() ? k : r.hidden);
        }
    }
    // A group alias (for example W = @LS_UP) has many actions. Expand just that alias, leaving its
    // other actions on the key, then remove the one action the user picked.
    for (int pass = 0; pass < 8; pass++) {
        core::Model m(d); bool changed = false;
        for (auto& name : sectionsOf(m, *st)) {
            auto* sec = m.section(name); if (!sec) continue;
            for (auto& b : sec->binds) if (b.key == k) {
                vector<string> keep; bool hit = false;
                for (auto& w : b.words) {
                    if (directAction(w) == a) { hit = true; continue; }
                    core::Words ex = m.expand({w}); bool has = false;
                    for (auto& x : ex) if (directAction(x) == a) has = true;
                    if (has) {
                        hit = true;
                        for (auto& x : ex) if (directAction(x) != a) keep.push_back(x);
                    } else keep.push_back(w);
                }
                if (hit) { string v = join(keep); d.edit(b.idx, nullptr, &v); changed = true; break; }
            }
            if (changed) break;
        }
        if (!changed) break;
    }
    return d.text() != old;
}
bool ViceEditor::removeKeyRaw(const string& g, const string& action, const string& key, core::Doc& d) { return removeActionRaw(g, key, action, d); }
bool ViceEditor::removeActionFromKey(const string& g, const string& key, const string& action) {
    core::Doc d = doc; if (!removeActionRaw(g, key, action, d)) { say("That action was not found on this key.", false); return false; }
    if (d.text() == doc.text()) { say("Nothing changed there.", false); return false; }
    pushSnapshot(); doc = d; refresh(); say(actionLabel(action) + " removed from " + keyText(key) + " in " + (def(g) ? def(g)->title : "this group") + "."); return true;
}
bool ViceEditor::removeKey(const string& action, const string& key) { return removeActionFromKey(group, key, action); }
bool ViceEditor::addActionToKey(const string& g, const string& key, const string& action) {
    core::Doc d = doc; string err;
    if (!addActionRaw(g, key, action, d, err)) { say(err, false); return false; }
    pushSnapshot(); doc = d; refresh(); say(actionLabel(action) + " added to " + keyText(key) + " in " + (def(g) ? def(g)->title : "this group") + "."); return true;
}
bool ViceEditor::unbindKey(const string& g, const string& key) {
    string k = core::canonKey(key); if (k.empty() || !def(g)) return false;
    core::Doc d = doc;
    if (nativeGroup(g)) {
        for (auto& a : keyActions(g, k, d)) removeActionRaw(g, k, a, d);
    } else {
        const GroupDef* gd = def(g); if (!gd || !*gd->stateId) return false;
        core::Edit e = core::clearKey(d, gd->stateId, k); if (!e.error.empty()) { say(e.error, false); return false; } d = e.doc;
    }
    if (d.text() == doc.text()) { say("That key has no actions in this group.", false); return false; }
    pushSnapshot(); doc = d; refresh(); say(keyText(k) + " unbound in " + def(g)->title + "."); return true;
}
bool ViceEditor::resetKey(const string& g, const string& key) {
    string k = core::canonKey(key); if (k.empty() || !def(g)) return false;
    core::Doc d = doc;
    if (nativeGroup(g)) {
        for (auto& a : keyActions(g, k, d)) removeActionRaw(g, k, a, d);
        string err; for (auto& a : keyActions(g, k, original)) addActionRaw(g, k, a, d, err);
    } else {
        const GroupDef* gd = def(g); if (!gd || !*gd->stateId) return false;
        core::Edit e = core::resetKey(d, original, gd->stateId, k); if (!e.error.empty()) { say(e.error, false); return false; } d = e.doc;
    }
    if (d.text() == doc.text()) { say("That key already matches its default.", true); return false; }
    pushSnapshot(); doc = d; refresh(); say(keyText(k) + " reset to default in " + def(g)->title + "."); return true;
}
bool ViceEditor::moveKeyTo(const string& g, const string& from, const string& to) {
    string a = core::canonKey(from), b = core::canonKey(to); if (a.empty() || b.empty()) { say("The game doesn't know that key.", false); return false; }
    if (a == b) { say("That is the same key.", false); return false; }
    vector<string> acts = keyActions(g, a, doc);
    if (acts.empty()) { say("That key has no actions in this group to move.", false); return false; }
    core::Doc d = doc; string err;
    for (auto& action : acts) {
        auto already = keyActions(g, b, d);
        if (!hasWord(already, action)) addActionRaw(g, b, action, d, err);
        removeActionRaw(g, a, action, d);
    }
    if (d.text() == doc.text()) { say("Could not move that key.", false); return false; }
    pushSnapshot(); doc = d; if (g == group) selectedKey = b; refresh(); say("Moved " + keyText(a) + " to " + keyText(b) + " in " + def(g)->title + ". Existing actions on " + keyText(b) + " were kept."); return true;
}

bool ViceEditor::resetAction(const string& action) {
    core::Doc d = doc; bool changed = false;
    auto cur = keysForGroup(doc, group); auto i = cur.find(core::upper(action));
    if (i != cur.end()) for (auto& k : i->second) changed = removeActionRaw(group, k, action, d) || changed;
    auto defs = keysForGroup(original, group); auto j = defs.find(core::upper(action));
    if (j != defs.end()) for (auto& k : j->second) { string err; changed = addActionRaw(group, k, action, d, err) || changed; }
    if (!changed) { say("That action already matches its default.", true); return false; }
    pushSnapshot(); doc = d; refresh(); say(actionLabel(action) + " reset to its default keys."); return true;
}
bool ViceEditor::resetAll() {
    if (doc.text() == original.text()) { say("The keys already are the defaults.", true); return false; }
    return applyDoc(original, "Everything is back to the default keys. Use Save to keep it.");
}
bool ViceEditor::undo() {
    if (undoStack.empty()) { say("Nothing to undo.", false); return false; }
    Snapshot now = snapshot(), before = undoStack.back();
    if (!restore(before)) return false;
    undoStack.pop_back(); redoStack.push_back(now); say("Undone."); return true;
}
bool ViceEditor::redo() {
    if (redoStack.empty()) { say("Nothing to redo.", false); return false; }
    Snapshot now = snapshot(), next = redoStack.back();
    if (!restore(next)) return false;
    redoStack.pop_back(); undoStack.push_back(now); say("Done again."); return true;
}
bool ViceEditor::save() {
    if (!loaded) return false;
    if (!store.save(doc)) { say("Not saved. " + store.error, false); return false; }
    savedText = doc.text(); say("Saved. If the game is running, your new keys work now. No restart needed.", true); return true;
}
bool ViceEditor::saveAs(const fs::path& file) {
    if (file.empty()) return false;
    std::error_code e; if (file.has_parent_path()) fs::create_directories(file.parent_path(), e);
    if (!store.write(file, doc.text())) { say("Could not save there. " + store.error, false); return false; }
    store.ini = file; savedText = doc.text(); say("Saved as " + Store::utf8(file.filename()) + ".", true); return true;
}
bool ViceEditor::exportFile(const fs::path& file) {
    if (file.empty()) return false;
    std::error_code e; if (file.has_parent_path()) fs::create_directories(file.parent_path(), e);
    if (!store.write(file, doc.text())) { say("Could not export. " + store.error, false); return false; }
    say("Exported to " + Store::utf8(file.filename()) + ".", true); return true;
}

std::string ViceEditor::suggestedPresetName() const {
    auto used = [&](const string& n) { for (auto& f : store.presets()) if (sameName(f.name, n)) return true; return false; };
    if (!used("My keys")) return "My keys";
    for (int i = 2; i < 1000; i++) { string n = "My keys " + std::to_string(i); if (!used(n)) return n; }
    return "My keys";
}
bool ViceEditor::storePreset(const string& rawName, const string& text, bool markActive) {
    string n = cleanPresetName(rawName); if (n.empty()) { say("Enter a name for the preset.", false); return false; }
    Snapshot before = snapshot();
    if (!store.savePreset(n, text)) { say("Could not save the preset. " + store.error, false); return false; }
    remember(before);
    if (markActive || text == doc.text()) { activePreset = n; store.setSetting("preset", n); }
    rebuildPresetViews(); say("Saved preset " + n + ".", true); return true;
}
bool ViceEditor::saveCurrentAsPreset(const string& name) {
    if (!storePreset(name, doc.text(), true)) return false;
    activePreset = cleanPresetName(name); store.setSetting("preset", activePreset); refresh(); say("Saved your keys as " + activePreset + ". It is the preset in use.", true); return true;
}
bool ViceEditor::usePreset(const string& name) {
    string text; if (!Store::read(store.presetPath(name), text)) { say("Could not read preset " + name + ".", false); return false; }
    core::Edit e = core::complete(core::Doc::parse(text), original);
    if (!e.error.empty() || !e.notes.empty()) { say("That preset cannot be used. " + (e.error.empty() ? e.notes.front() : e.error), false); return false; }
    if (e.doc.text() == doc.text()) { activePreset = name; store.setSetting("preset", activePreset); rebuildPresetViews(); say("Already using " + name + ".", true); return true; }
    Snapshot before = snapshot();
    // Save what is on screen first, then save the preset's keys: store.save makes a backup before overwriting.
    if (!store.save(doc)) { say("Could not back up your current keys. " + store.error, false); return false; }
    if (!store.save(e.doc)) { say("Could not use that preset. " + store.error, false); return false; }
    remember(before); doc = e.doc; savedText = doc.text(); activePreset = name; store.setSetting("preset", activePreset);
    refresh(); say("Using " + name + ". Your previous keys were backed up.", true); return true;
}
bool ViceEditor::renamePreset(const string& from, const string& rawTo) {
    string to = cleanPresetName(rawTo); if (to.empty()) { say("Enter a name for the preset.", false); return false; }
    if (core::upper(from) == core::upper(to)) { say("The preset already has that name.", true); return false; }
    for (auto& f : store.presets()) if (f.name != from && sameName(f.name, to)) { say("There is already a preset called " + to + ".", false); return false; }
    std::error_code ec; if (!fs::exists(store.presetPath(from), ec)) { say("That preset no longer exists.", false); return false; }
    Snapshot before = snapshot();
    if (!store.renamePreset(from, to)) { say("Could not rename the preset. " + store.error, false); return false; }
    remember(before);
    if (sameName(activePreset, from)) { activePreset = to; store.setSetting("preset", activePreset); }
    refresh(); say("Renamed " + from + " to " + to + ".", true); return true;
}
bool ViceEditor::deletePreset(const string& name) {
    std::error_code ec; if (!fs::exists(store.presetPath(name), ec)) { say("That preset no longer exists.", false); return false; }
    Snapshot before = snapshot();
    if (!store.deletePreset(name)) { say("Could not delete the preset. " + store.error, false); return false; }
    remember(before);
    if (sameName(activePreset, name)) { activePreset.clear(); store.setSetting("preset", ""); }
    refresh(); say("Deleted preset " + name + ". Your keys in the game did not change.", true); return true;
}
bool ViceEditor::exportPreset(const string& name, const fs::path& file) {
    if (file.empty()) return false;
    string text; if (!Store::read(store.presetPath(name), text)) { say("Could not read preset " + name + ".", false); return false; }
    std::error_code ec; if (file.has_parent_path()) fs::create_directories(file.parent_path(), ec);
    if (!store.write(file, text)) { say("Could not export the preset. " + store.error, false); return false; }
    say("Exported preset " + name + " to " + Store::utf8(file.filename()) + ".", true); return true;
}

int ViceEditor::countChangedKeys(const core::Doc& before, const core::Doc& after, std::vector<std::string>* names) const {
    // A key such as F6 also counts in Aiming because Aiming inherits On foot. The preview talks
    // about keys, so count each physical key once, no matter how many contexts it changes in.
    std::set<string> changed; std::map<string, string> labels;
    for (auto& g : GROUPS) {
        auto a = keysForGroup(before, g.id), b = keysForGroup(after, g.id);
        std::map<string, std::set<string>> ak, bk;
        for (auto& e : a) for (auto& k : e.second) ak[k].insert(e.first);
        for (auto& e : b) for (auto& k : e.second) bk[k].insert(e.first);
        std::set<string> keys; for (auto& e : ak) keys.insert(e.first); for (auto& e : bk) keys.insert(e.first);
        for (auto& k : keys) if (ak[k] != bk[k]) { changed.insert(k); labels[k] = keyText(k); }
    }
    vector<string> order(changed.begin(), changed.end());
    std::sort(order.begin(), order.end(), [&](const string& a, const string& b) { return labels[a] == labels[b] ? a < b : labels[a] < labels[b]; });
    if (names) for (auto& k : order) names->push_back(labels[k]);
    return int(order.size());
}
ImportPreview ViceEditor::previewImport(const fs::path& file) const {
    ImportPreview p; p.file = file; p.fileName = Store::utf8(file.filename());
    string text;
    if (!Store::read(file, text)) { p.problems.push_back("The file cannot be read, is empty, or is larger than 4 MB."); return p; }
    core::Edit e = core::complete(core::Doc::parse(text), original);
    if (!e.error.empty()) p.problems.push_back(e.error);
    for (auto& note : e.notes) p.problems.push_back(note);
    p.valid = e.error.empty() && e.notes.empty();
    if (p.valid) {
        p.doc = e.doc;
        p.changedKeys = countChangedKeys(doc, p.doc, &p.changedKeyNames);
    }
    if (!p.valid && p.problems.empty()) p.problems.push_back("The file does not contain a usable ViceKeys layout.");
    return p;
}
bool ViceEditor::checkImport(const fs::path& file, core::Doc& out, string& error) const {
    ImportPreview p = previewImport(file);
    if (!p.valid) { error = p.problems.empty() ? "The file cannot be used." : p.problems.front(); return false; }
    out = p.doc; return true;
}
bool ViceEditor::applyImport(const ImportPreview& preview, bool asPreset, const string& presetName) {
    if (!preview.valid) { say("Import refused. " + (preview.problems.empty() ? string("The file cannot be used.") : preview.problems.front()), false); return false; }
    if (asPreset) {
        string base = cleanPresetName(presetName.empty() ? Store::utf8(preview.file.stem()) : presetName);
        if (base.empty()) base = "Imported keys";
        string n = base;
        if (presetName.empty()) {
            for (int i = 2; i < 1000; i++) { std::error_code ec; if (!fs::exists(store.presetPath(n), ec)) break; n = base + " " + std::to_string(i); }
        }
        if (!storePreset(n, preview.doc.text(), false)) return false;
        refresh(); say("Saved " + preview.fileName + " as preset " + n + ". Your current keys did not change.", true); return true;
    }
    Snapshot before = snapshot();
    if (!store.save(doc)) { say("Import refused: the current keys could not be backed up. " + store.error, false); return false; }
    if (preview.doc.text() != doc.text() && !store.save(preview.doc)) { say("Import failed. " + store.error, false); return false; }
    remember(before); doc = preview.doc; savedText = doc.text(); activePreset.clear(); store.setSetting("preset", ""); refresh();
    say("Imported " + preview.fileName + ". Your keys follow it now.", true); return true;
}
bool ViceEditor::importFile(const fs::path& file) {
    ImportPreview p = previewImport(file);
    if (!p.valid) { say("Import refused. " + (p.problems.empty() ? string("The file cannot be used.") : p.problems.front()), false); return false; }
    return applyImport(p, false);
}

std::string ViceEditor::optionValue(const string& key, const string& fallback) const {
    core::Model m(doc); auto it = m.options.find(key); return it == m.options.end() ? fallback : it->second.value;
}
double ViceEditor::numberOption(const string& key, double fallback) const {
    string v = optionValue(key, ""); if (v.empty()) return fallback;
    char* end = nullptr; double n = std::strtod(v.c_str(), &end);
    if (end == v.c_str() || !std::isfinite(n)) return fallback;
    return std::max(0.1, std::min(100.0, n));
}
const ViceEditor::MouseNumber& ViceEditor::mouseNumber(int which) {
    static const MouseNumber all[] = {{"mouse_sensitivity", "Mouse sensitivity", 8.0, 20, 0.5}, {"mouse_aim_sensitivity", "Aim sensitivity", 5.0, 20, 0.5}, {"mouse_vertical", "Up / down speed", 1.0, 4, 0.1}};
    return all[which < 0 || which > 2 ? 0 : which];
}
bool ViceEditor::setMouseSensitivity(int which, double value) {
    if (!std::isfinite(value)) { say("Enter a number from 0.1 to 100.", false); return false; }
    value = std::max(0.1, std::min(100.0, value));
    std::ostringstream os; os << std::fixed << std::setprecision(1) << value;
    core::Edit e = core::setOption(doc, "options", mouseNumber(which).option, os.str());
    if (!e.error.empty()) { say(e.error, false); return false; }
    return applyDoc(e.doc, string(mouseNumber(which).name) + " set to " + os.str() + ".");
}
bool ViceEditor::setInvertY(bool on) {
    core::Edit e = core::setOption(doc, "options", "invert_y", on ? "on" : "off");
    if (!e.error.empty()) { say(e.error, false); return false; }
    return applyDoc(e.doc, string("Invert Y ") + (on ? "turned on." : "turned off."));
}
