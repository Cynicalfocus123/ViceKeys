// See engine.hpp. GPL-3.0. What the words mean follows the reference key-layout format.
#include "engine.hpp"
#include <algorithm>
#include <cstdlib>
using core::Words;
using std::string;
static bool starts(const string& s, const char* p) { return s.rfind(p, 0) == 0; }

void Engine::load(const core::Model& m) {
    sections.clear(); native.clear(); groups = m.groups; letGo();
    for (auto& s : m.sections) { auto& x = sections[s.name]; for (auto& b : s.binds) x.keys[b.key] = b.words; x.chain = m.chain(s.name); }
    for (auto& n : m.native) for (auto& w : n.words) native[n.key].push_back(w);
    auto opt = [&](const char* k, const char* d) { auto i = m.options.find(k); return i == m.options.end() ? string(d) : i->second.value; };
    aimKey = core::canonKey(opt("aim_key", "Mouse2")); tapMs = std::max(20, atoi(opt("tap_ms", "120").c_str())); holdMs = std::max(50, atoi(opt("hold_ms", "220").c_str()));
}
bool Engine::can(const string& word) {
    string w = word; for (size_t c; (c = w.find(':')) != string::npos && !starts(w, "key:") && !starts(w, "pad:") && !starts(w, "layer:") && !starts(w, "weapon:") && !starts(w, "level:");) w = w.substr(c + 1);
    return !(starts(w, "layer:radio") || w == "key:F15" || starts(w, "level:"));   // the radio menu opens only on a key the game reads itself
}
void Engine::arrange(const std::set<string>& down) {
    order.clear(); auto add = [&](const string& n) { if (sections.count(n) && std::find(order.begin(), order.end(), n) == order.end()) order.push_back(n); };
    for (auto& l : layers) add(l);
    if (last.state == "foot") { if (down.count(aimKey)) add("aim"); if (!last.gun) add("melee"); }
    auto s = sections.find(last.state);
    if (last.state == "map") { add("map"); add("menu"); }
    else if (s != sections.end()) for (auto& n : s->second.chain) add(n);
    else add("vehicle"), add("common");
}
const Words* Engine::find(const string& key, string* section) const {
    for (auto& n : order) { auto& k = sections.at(n).keys; auto i = k.find(key); if (i != k.end()) { if (section) *section = n; return &i->second; } }
    return nullptr;
}
bool Engine::uses(const string& key) const { auto* w = find(key); return (w && !w->empty()) || native.count(key) || (key == aimKey && last.state == "foot"); }

bool Engine::active(string& w, const Press& p, const string& key, uint64_t now, bool fresh) {
    const uint64_t since = now - p.at, after = p.up ? now - p.up : 0; const bool held = !p.up, brief = p.up && p.up - p.at < uint64_t(holdMs);
    auto times = [&](size_t n, uint64_t& a, uint64_t& b) { size_t m = w.find('-', n), c = w.find("):"); if (m == string::npos || c == string::npos) return false; a = strtoull(w.c_str() + n, nullptr, 10); b = strtoull(w.c_str() + m + 1, nullptr, 10); w = w.substr(c + 2); return true; };
    uint64_t a = 0, b = 0;
    if (starts(w, "toggle:")) { const string id = key + "|" + w; if (fresh) { if (!toggles.erase(id)) toggles.insert(id); } w = w.substr(7); return toggles.count(id) != 0; }
    if (starts(w, "tap(")) return times(4, a, b) && since >= a && since < b;
    if (starts(w, "short(")) return times(6, a, b) && brief && after >= a && after < b;
    if (starts(w, "tap:")) { w = w.substr(4); return since < uint64_t(tapMs); }
    if (starts(w, "short:")) { w = w.substr(6); return brief && after < uint64_t(tapMs); }
    if (starts(w, "hold:")) { w = w.substr(5); return held && since >= uint64_t(holdMs); }
    return held;
}
void Engine::run(const string& word, float value, Out& o, std::map<string, float>& mine, std::vector<string>& next, int depth) {
    if (depth > 4) return;
    if (starts(word, "key:")) { const string k = core::canonKey(word.substr(4)); auto i = native.find(k); if (i != native.end()) { o.nativeKeys.insert(k); for (auto& w : i->second) run(w, value, o, mine, next, depth + 1); } return; }
    if (starts(word, "pad:")) { run("@" + word.substr(4), value, o, mine, next, depth + 1); return; }
    if (starts(word, "@")) { auto i = groups.find(core::upper(word.substr(1))); if (i != groups.end()) for (auto& w : i->second) run(w, value, o, mine, next, depth + 1); return; }
    if (starts(word, "layer:")) { if (can(word)) next.push_back(word.substr(6)); return; }
    if (starts(word, "level:")) return;
    size_t s = word.find('*'); string a = core::upper(word.substr(0, s)); if (starts(a, "INPUT_")) a = a.substr(6);
    if (s != string::npos && word.compare(s + 1, string::npos, "level")) value *= float(atof(word.c_str() + s + 1));
    float& v = mine[a]; if (value > v || (value < 0 && v <= 0 && value < v)) v = value;
}
Engine::Out Engine::step(const std::set<string>& down, const Now& at, uint64_t now) {
    if (at.state != last.state) toggles.clear(), layers.clear();
    last = at; arrange(down); Out o; std::vector<string> next; std::set<string> fresh;
    for (auto& k : down) if (auto i = keys.find(k); i == keys.end() || i->second.up) {
        string sec; Press p; p.at = now; if (auto* w = find(k, &sec)) p.own = *w;
        // the mouse buttons a menu layer names don't shoot or aim as well
        const bool only = k.rfind("Mouse", 0) == 0 && (sec == "wheel" || sec == "talk"); auto n = native.find(k); if (n != native.end() && !only) for (auto& w : n->second) if (core::countsIn(last.state, k, w)) p.native.push_back(w);
        keys[k] = p; fresh.insert(k);
        for (auto& w : p.own) if (starts(w, "weapon:")) o.weapons.push_back(w.substr(7));
    }
    for (auto i = keys.begin(); i != keys.end();) {
        auto& p = i->second; if (!p.up && !down.count(i->first)) p.up = now;
        std::map<string, float> mine;   // one key counts once for an action, different keys add up
        if (!p.up) for (auto& w : p.native) run(w, 1, o, mine, next, 0);
        if (!p.up && !p.native.empty()) o.nativeKeys.insert(i->first);
        for (auto w : p.own) if (!starts(w, "weapon:") && active(w, p, i->first, now, fresh.count(i->first))) run(w, 1, o, mine, next, 0);
        for (auto& m : mine) o.actions[m.first] += m.second;
        i = p.up && now - p.up > 7000 ? keys.erase(i) : std::next(i);
    }
    if (last.state == "foot" && o.actions.count("OPEN_WHEEL_MENU")) next.insert(next.begin(), "wheel");
    layers = next;
    for (auto& a : o.actions) a.second = std::max(-1.f, std::min(1.f, a.second));
    return o;
}
