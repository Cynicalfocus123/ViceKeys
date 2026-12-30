// See editor.hpp. GPL-3.0.
#include "editor.hpp"
#include "keys.hpp"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
using std::string;
using std::vector;

namespace {
struct GroupDef { const char* id, *title, *section, *stateId, *note; };
const GroupDef GROUPS[] = {
    {"foot", "On foot", "foot", "foot", "Walking, running and on-foot actions."},
    {"aim", "Aiming", "aim", "aim", "While the aim key is held."},
    {"car", "Car", "car", "car", "Driving a car."},
    {"motorbike", "Motorbike", "motorbike", "motorbike", "Riding a motorbike."},
    {"bicycle", "Bicycle", "bicycle", "bicycle", "Riding a bicycle."},
    {"boat", "Boat", "boat", "boat", "Boats and oar-driven boats."},
    {"plane", "Plane", "plane", "plane", "Flying a plane."},
    {"heli", "Helicopter", "heli", "heli", "Flying a helicopter."},
    {"menu", "Menu", "menu", "menu", "Pause menu, shops, cutscenes and prompts."},
    {"map", "Map", "map", "map", "The world map."},
    {"phone", "Phone", "native", "", "Phone calls and phone-screen actions."}
};
const GroupDef* def(const string& id) { for (auto& g : GROUPS) if (id == g.id) return &g; return nullptr; }
string low(string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
string join(const vector<string>& v, const char* sep = " ") { string o; for (auto& s : v) o += (o.empty() ? "" : sep) + s; return o; }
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
bool startsWith(const string& s, const char* p) { return s.rfind(p, 0) == 0; }
string keyText(const string& k) { string l = keys::label(k); return l.empty() ? k : l; }
vector<string> splitWords(const string& q) {
    vector<string> v; string w;
    for (unsigned char c : q) { if (std::isspace(c) || c == ',') { if (!w.empty()) v.push_back(w), w.clear(); } else w += char(std::tolower(c)); }
    if (!w.empty()) v.push_back(w); return v;
}
}

std::vector<std::string> ViceEditor::groupIds() { vector<string> v; for (auto& g : GROUPS) v.push_back(g.id); return v; }
const GroupView* ViceEditor::currentGroup() const { for (auto& v : views) if (v.id == group) return &v; return nullptr; }
std::string ViceEditor::currentGroupTitle() const { auto* g = currentGroup(); return g ? g->title : "Actions"; }
std::string ViceEditor::actionLabel(const string& action) const { auto* a = core::findAction(core::upper(action)); return a ? string(a->label) : core::prettify(action); }
std::string ViceEditor::actionDescription(const string& action) const {
    auto* a = core::findAction(core::upper(action));
    if (a && a->purpose && *a->purpose) return a->purpose;
    if (a && a->context && *a->context && string(a->context) != "any") return string("Used in: ") + a->context + ".";
    return "A game action from vicekeys.ini.";
}
const char* ViceEditor::groupState(const string& g) const { (void)g; return nullptr; }

std::map<std::string, std::set<std::string>> ViceEditor::keysForGroup(const core::Doc& d, const string& g) const {
    std::map<string, std::set<string>> out;
    core::Model m(d);
    if (g == "phone") {
        for (auto& n : m.native) for (auto& w : n.words) { string a = directAction(w); if (startsWith(a, "PHONE") || startsWith(a, "CELLPHONE")) out[a].insert(n.key); }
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
std::set<std::string> ViceEditor::actionsForGroup(const core::Doc& d, const string& g) const {
    std::set<string> out; auto ks = keysForGroup(d, g);
    for (auto& e : ks) out.insert(e.first);
    if (g == "phone") for (auto& a : core::ACTIONS) { string n = a.name; if (startsWith(n, "PHONE") || startsWith(n, "CELLPHONE") || (a.context && string(a.context) == "phone")) out.insert(n); }
    return out;
}
std::set<std::string> ViceEditor::defaultActions(const string& g) const { return actionsForGroup(original, g); }

void ViceEditor::refresh() {
    views.clear();
    for (auto& g : GROUPS) {
        GroupView v; v.id = g.id; v.title = g.title; v.section = g.section; v.stateId = g.stateId; v.note = g.note;
        std::set<string> all = actionsForGroup(original, g.id);
        auto cur = actionsForGroup(doc, g.id); all.insert(cur.begin(), cur.end());
        auto keys = keysForGroup(doc, g.id);
        for (auto& a : all) {
            ActionView x; x.group = g.id; x.name = a; x.label = actionLabel(a); x.description = actionDescription(a);
            auto i = keys.find(a); if (i != keys.end()) for (auto& k : i->second) x.keys.push_back(k);
            std::sort(x.keys.begin(), x.keys.end(), [](const string& a, const string& b) { return keyText(a) < keyText(b); });
            v.actions.push_back(std::move(x));
        }
        std::sort(v.actions.begin(), v.actions.end(), [](const ActionView& a, const ActionView& b) { string x = low(a.label), y = low(b.label); return x == y ? a.name < b.name : x < y; });
        views.push_back(std::move(v));
    }
    const GroupView* g = currentGroup();
    if (!g || group.empty()) { group = "foot"; g = currentGroup(); }
    if (g) {
        bool there = false; for (auto& a : g->actions) if (a.name == selected) there = true;
        if (!there) selected = g->actions.empty() ? "" : g->actions.front().name;
    }
    searchResults = query.empty() ? vector<SearchHit>{} : search(query);
}
const ActionView* ViceEditor::selectedAction() const {
    for (auto& g : views) if (g.id == group) for (auto& a : g.actions) if (a.name == selected) return &a;
    return nullptr;
}
void ViceEditor::say(const string& t, bool ok) { message = t; good = ok; }

bool ViceEditor::pushSnapshot() { undoStack.push_back(doc.text()); if (undoStack.size() > 100) undoStack.erase(undoStack.begin()); redoStack.clear(); return true; }
bool ViceEditor::applyDoc(const core::Doc& next, const string& done, bool snapshot) {
    if (next.text() == doc.text()) { say("Nothing changed there."); return false; }
    if (snapshot) pushSnapshot();
    doc = next; refresh(); say(done); return true;
}
bool ViceEditor::openFolder(const fs::path& at) {
    folder = at; store.open(at); if (!reload()) return false;
    original = Store::original(); savedText = doc.text(); loaded = true; undoStack.clear(); redoStack.clear(); group = "foot"; selected.clear(); query.clear();
    refresh(); if (selected.empty()) say("Open a group to see its actions.", true); else say("Ready. Changes are written with Save.", true);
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
        string keysText; for (auto& k : a.keys) keysText += " " + k + " " + keyText(k);
        string hay = low(a.label + " " + a.name + " " + keysText + " " + g.title);
        bool all = true; for (auto& t : tokens) if (hay.find(t) == string::npos) { all = false; break; }
        if (all) { SearchHit h; h.group = g.id; h.action = a.name; h.label = a.label; for (auto& k : a.keys) h.keys += (h.keys.empty() ? "" : "  ·  ") + keyText(k); out.push_back(h); }
    }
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
    capturing = false;
    if (!dupWith.empty()) { say(keyText(k) + " is already used in this group.", false); return Duplicate; }
    return addKey(selected, k);
}
ViceEditor::AddResult ViceEditor::addKey(const string& action, const string& key) {
    if (group.empty()) return AddFailed;
    string k = core::canonKey(key); if (k.empty()) { say("That key cannot be used.", false); return InvalidKey; }
    auto keys = keysForGroup(doc, group); auto it = keys.find(core::upper(action));
    if (it != keys.end() && it->second.count(k)) { say(keyText(k) + " already does that action here.", false); return AlreadyThere; }
    core::Doc d = doc; core::Edit e; string err;
    const GroupDef* g = def(group);
    if (group == "phone") {
        // Phone actions live in [native]. Make sure a [native] section exists and add one bind.
        core::Model m(d); auto* sec = m.section("native");
        if (!sec) { e.error = "This file has no [native] section."; }
        else {
            e.doc = d; int at = sec->header + 1; for (auto& b : sec->binds) at = std::max(at, b.idx + 1);
            e.doc.insert(at, {core::bindLine(k, core::upper(action))});
        }
    } else if (g) {
        if (!core::state(g->stateId)) e.error = "This file has no section for " + string(g->title) + ".";
        else e = core::addAction(d, g->stateId, k, action);
    } else e.error = "Unknown action group.";
    if (!e.error.empty()) { say(e.error, false); return AddFailed; }
    if (e.doc.text() == doc.text()) { say("Nothing changed there.", false); return AlreadyThere; }
    pushSnapshot(); doc = e.doc; refresh(); say(keyText(k) + " added to " + actionLabel(action) + "."); return Added;
}
bool ViceEditor::resolveDuplicate(bool replace) {
    if (dupAction.empty() || dupKey.empty()) return false;
    string old = doc.text(); core::Doc d = doc; core::Edit e; string err;
    if (replace) for (auto& other : dupWith) removeKeyRaw(dupGroup, other, dupKey, d);
    const GroupDef* g = def(dupGroup); bool ok = true;
    if (dupGroup == "phone") {
        core::Model m(d); auto* sec = m.section("native");
        if (!sec) ok = false; else { int at = sec->header + 1; for (auto& b : sec->binds) at = std::max(at, b.idx + 1); d.insert(at, {core::bindLine(dupKey, dupAction)}); }
    } else if (g && core::state(g->stateId)) {
        e = core::addAction(d, g->stateId, dupKey, dupAction); if (!e.error.empty()) { say(e.error, false); return false; } d = e.doc;
    } else ok = false;
    if (!ok) { say("Could not add that key.", false); return false; }
    if (d.text() != old) { pushSnapshot(); doc = d; refresh(); say(replace ? "Moved " + actionLabel(dupAction) + " to " + keyText(dupKey) + "." : keyText(dupKey) + " now does " + actionLabel(dupAction) + " too."); }
    dupWith.clear(); dupKey.clear(); dupAction.clear(); dupGroup.clear(); return true;
}

bool ViceEditor::removeKeyRaw(const string& g, const string& action, const string& key, core::Doc& d) {
    string k = core::canonKey(key), a = core::upper(action); if (k.empty()) return false;
    core::Model m(d);
    if (g == "phone") {
        for (size_t i = m.native.size(); i--;) {
            auto& n = m.native[i]; if (n.key != k) continue;
            vector<string> keep; bool hit = false; for (auto& w : n.words) { if (directAction(w) == a) hit = true; else keep.push_back(w); }
            if (!hit) continue;
            string v = join(keep); d.edit(n.idx, nullptr, &v); return true;
        }
        return false;
    }
    const GroupDef* gd = def(g); if (!gd || !*gd->stateId) return false;
    auto* st = core::state(gd->stateId); if (!st) return false;
    core::View v = core::stateView(m, *st); auto it = v.keys.find(k); if (it == v.keys.end()) return false;
    string old = d.text();
    for (auto& r : core::keyRows(m, it->second)) {
        bool has = r.action == a; for (auto& x : r.members) has = has || x == a;
        if (!has) continue;
        core::Edit e = core::removeRow(d, gd->stateId, k, r);
        if (e.error.empty() && e.doc.text() != d.text()) { d = e.doc; return true; }
    }
    // Fallback for a key bound through a group alias: expand that key's words and remove only this action.
    for (auto& secName : m.chain(g)) {
        auto* sec = m.section(secName); if (!sec) continue;
        for (size_t i = sec->binds.size(); i--;) {
            auto& b = sec->binds[i]; if (b.key != k) continue;
            bool hit = false; for (auto& w : b.words) if (directAction(w) == a) { hit = true; break; }
            if (!hit) {
                core::Words ex = m.expand(b.words); for (auto& w : ex) if (directAction(w) == a) { hit = true; break; }
                if (hit) {
                    vector<string> keep; for (auto& w : b.words) if (directAction(w) != a) keep.push_back(w);
                    // A group alias cannot be split in place: expand it, then keep the other direct actions.
                    vector<string> expanded; for (auto& w : m.expand(b.words)) if (directAction(w) != a) expanded.push_back(w);
                    string v = expanded.empty() ? "" : join(expanded);
                    if (expanded.empty()) { vector<int> idx{b.idx}; d.remove(idx); }
                    else d.edit(b.idx, nullptr, &v);
                    return true;
                }
            } else {
                vector<string> keep; for (auto& w : b.words) if (directAction(w) != a) keep.push_back(w);
                string v = join(keep); if (v.empty()) { vector<int> idx{b.idx}; d.remove(idx); } else d.edit(b.idx, nullptr, &v);
                return true;
            }
        }
    }
    return d.text() != old;
}
bool ViceEditor::removeKey(const string& action, const string& key) {
    core::Doc d = doc; if (!removeKeyRaw(group, action, key, d)) { say("That key was not found.", false); return false; }
    if (d.text() == doc.text()) { say("Nothing changed there.", false); return false; }
    pushSnapshot(); doc = d; refresh(); say(keyText(key) + " removed from " + actionLabel(action) + "."); return true;
}
bool ViceEditor::resetAction(const string& action) {
    core::Doc d = doc; bool changed = false;
    auto cur = keysForGroup(doc, group); auto i = cur.find(core::upper(action));
    if (i != cur.end()) for (auto& k : i->second) changed = removeKeyRaw(group, action, k, d) || changed;
    auto defs = keysForGroup(original, group); auto j = defs.find(core::upper(action));
    if (j != defs.end()) for (auto& k : j->second) {
        core::Doc test = d; string err; const GroupDef* g = def(group);
        if (group == "phone") {
            core::Model m(test); auto* sec = m.section("native");
            if (sec) { int at = sec->header + 1; for (auto& b : sec->binds) at = std::max(at, b.idx + 1); test.insert(at, {core::bindLine(k, core::upper(action))}); if (test.text() != d.text()) { d = test; changed = true; } }
        } else if (g && core::state(g->stateId)) {
            core::Edit e = core::addAction(test, g->stateId, k, action);
            if (e.error.empty() && !e.notes.empty()) { /* already has it */ }
            else if (e.error.empty() && e.doc.text() != d.text()) { d = e.doc; changed = true; }
        }
    }
    if (!changed) { say("That action already matches its default.", true); return false; }
    pushSnapshot(); doc = d; refresh(); say(actionLabel(action) + " reset to its default keys."); return true;
}
bool ViceEditor::resetAll() {
    if (doc.text() == original.text()) { say("The keys already are the defaults.", true); return false; }
    pushSnapshot(); doc = original; refresh(); say("Everything is back to the default keys. Use Save to keep it."); return true;
}
bool ViceEditor::undo() {
    if (undoStack.empty()) { say("Nothing to undo.", false); return false; }
    redoStack.push_back(doc.text()); doc = core::Doc::parse(undoStack.back()); undoStack.pop_back(); refresh(); say("Undone."); return true;
}
bool ViceEditor::redo() {
    if (redoStack.empty()) { say("Nothing to redo.", false); return false; }
    undoStack.push_back(doc.text()); doc = core::Doc::parse(redoStack.back()); redoStack.pop_back(); refresh(); say("Done again."); return true;
}
bool ViceEditor::save() {
    if (!loaded) return false;
    if (!store.save(doc)) { say("Not saved. " + store.error, false); return false; }
    savedText = doc.text(); say("Saved. The game picks this up without a restart.", true); return true;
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
bool ViceEditor::checkImport(const fs::path& file, core::Doc& out, string& error) const {
    string text; if (!Store::read(file, text)) { error = "The file cannot be read."; return false; }
    core::Edit e = core::complete(core::Doc::parse(text), original);
    if (!e.error.empty()) { error = e.error; return false; }
    if (!e.notes.empty()) { error = "Line with a mistake: " + e.notes.front(); if (e.notes.size() > 1) error += " (and " + std::to_string(e.notes.size() - 1) + " more)"; return false; }
    out = e.doc; return true;
}
bool ViceEditor::importFile(const fs::path& file) {
    core::Doc next; string error; if (!checkImport(file, next, error)) { say("Import refused. " + error, false); return false; }
    if (!store.save(doc)) { say("Import refused: the current keys could not be backed up. " + store.error, false); return false; }
    if (!store.write(store.ini, next.text())) { say("Import failed. " + store.error, false); return false; }
    pushSnapshot(); doc = next; savedText = doc.text(); refresh(); capturing = false; say("Imported " + Store::utf8(file.filename()) + ". Your keys follow it now.", true); return true;
}
