// See settings.hpp. GPL-3.0.
#include "settings.hpp"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <algorithm>
#include <fstream>
#include <sstream>
#include "keys.hpp"
namespace fs = std::filesystem;

static std::string trim(const std::string& s) { size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n"); return a == std::string::npos ? "" : s.substr(a, b - a + 1); }

void Settings::open(const fs::path& folder) {
    dir = folder; ini = dir / "vicekeys.ini"; std::error_code e; fs::create_directories(dir, e);
    keyFor.clear(); for (auto& a : actions) keyFor.push_back(a.usual);
    if (fs::exists(ini, e)) load(); else save();
}
const Action* Settings::find(const std::string& id) const { for (auto& a : actions) if (a.id == id) return &a; return nullptr; }
std::string Settings::keyOf(const std::string& id) const { for (size_t i = 0; i < actions.size() && i < keyFor.size(); i++) if (actions[i].id == id) return keyFor[i]; return ""; }
const Action* Settings::on(const std::string& key) const { for (size_t i = 0; i < actions.size() && i < keyFor.size(); i++) if (!key.empty() && keyFor[i] == key) return &actions[i]; return nullptr; }
const char* Settings::refuses(const std::string& key) const {
    const std::string c = keys::canonical(key);
    return c.empty() ? "There is no such key" : c == "Esc" ? "Esc stays free, it cancels and opens the pause menu" : c == openKey ? "This key opens the ViceKeys window" : nullptr;
}
void Settings::load() {
    notes.clear(); std::error_code e; at = fs::last_write_time(ini, e);
    std::ifstream f(ini, std::ios::binary); if (!f) { notes.push_back("vicekeys.ini can't be read, the keys stay as they were"); return; }
    std::vector<std::string> now(actions.size()); std::vector<bool> named(actions.size());
    std::string line, section, window = "Minus"; int n = 0;
    while (std::getline(f, line)) {
        n++; if (n == 1 && line.rfind("\xEF\xBB\xBF", 0) == 0) line.erase(0, 3);
        line = trim(line.substr(0, line.find('#'))); if (line.empty()) continue;
        const std::string where = "vicekeys.ini line " + std::to_string(n) + ": ";
        if (line[0] == '[') { section = trim(line.substr(1, line.find(']') - 1)); continue; }
        const size_t q = line.find('='); if (q == std::string::npos) { notes.push_back(where + "not understood"); continue; }
        const std::string k = trim(line.substr(0, q)), v = trim(line.substr(q + 1)), c = keys::canonical(k);
        if (section == "options" && k == "open_key") {
            const std::string w = keys::canonical(v);
            if (w.empty() || w == "J" || w == "Esc" || keys::isMouse(w)) notes.push_back(where + v + " can't open the window, it is - now"); else window = w;
            continue;
        }
        size_t i = 0; while (i < actions.size() && actions[i].id != v) i++;
        if (section != "foot" || i == actions.size()) { notes.push_back(where + "not known: " + line); continue; }
        if (k == "none") { if (now[i].empty()) named[i] = true; continue; }
        if (c.empty() || c == "Esc") { notes.push_back(where + "no key " + k + " for " + v); continue; }
        if (!now[i].empty()) { if (now[i] != c) notes.push_back(where + v + " is on " + now[i] + " already, " + c + " is left out: one key for one action"); continue; }
        const auto other = std::find(now.begin(), now.end(), c);
        if (other != now.end()) { notes.push_back(where + c + " has " + actions[size_t(other - now.begin())].id + " already, " + v + " has no key now"); named[i] = true; continue; }
        now[i] = c; named[i] = true;
    }
    for (size_t i = 0; i < actions.size(); i++) if (!named[i]) {
        const bool freeKey = std::find(now.begin(), now.end(), actions[i].usual) == now.end();
        now[i] = freeKey ? actions[i].usual : ""; notes.push_back(actions[i].id + " is not in vicekeys.ini, it is on " + (freeKey ? actions[i].usual : std::string("no key")));
    }
    if (std::find(now.begin(), now.end(), window) != now.end()) {
        for (auto* w : {"Minus", "Equals", "Backslash", "Quote"}) if (std::find(now.begin(), now.end(), w) == now.end()) { window = w; break; }
        notes.push_back("the key for the window had an action, the window is on " + window + " now");
    }
    keyFor = now; openKey = window; past.clear();
}
bool Settings::changedOnDisk() { std::error_code e; auto t = fs::last_write_time(ini, e); return !e && t != at; }
bool Settings::keep(const std::vector<std::string>& next, bool remember) {
    const auto was = keyFor; keyFor = next;
    if (!save()) { keyFor = was; return false; }
    if (remember) past.push_back(was);
    return true;
}
bool Settings::change(const std::string& id, const std::string& key) {
    auto next = keyFor; size_t i = 0; while (i < actions.size() && actions[i].id != id) i++;
    if (i == actions.size()) { error = "There is no such action"; return false; }
    if (next[i] == key) { error = "It is there already"; return false; }
    if (!key.empty()) for (size_t o = 0; o < next.size(); o++) if (next[o] == key) next[o] = next[i];
    next[i] = key; return keep(next, true);
}
bool Settings::put(const std::string& id, const std::string& key) {
    if (auto* why = refuses(key)) { error = why; return false; }
    return change(id, keys::canonical(key));
}
bool Settings::undo() {
    if (past.empty()) { error = "Nothing to undo"; return false; }
    const auto to = past.back(); if (!keep(to, false)) return false;
    past.pop_back(); return true;
}
bool Settings::save() {
    std::error_code e;
    if (fs::exists(ini, e)) {   // a copy first, the newest 60 are kept by name
        const fs::path b = dir / "backups"; fs::create_directories(b, e); SYSTEMTIME s; GetLocalTime(&s); char t[48];
        snprintf(t, sizeof t, "%04d-%02d-%02d %02d.%02d.%02d.%03d.ini", s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, s.wSecond, s.wMilliseconds);
        if (!fs::copy_file(ini, b / t, fs::copy_options::overwrite_existing, e) || e) { error = "the backup can't be written"; return false; }
        std::vector<fs::path> all; for (auto& f : fs::directory_iterator(b, e)) all.push_back(f.path());
        std::sort(all.begin(), all.end()); for (size_t i = 0; i + 60 < all.size(); i++) fs::remove(all[i], e);
    }
    std::ostringstream o;
    o << "# ViceKeys. A saved change counts within a second, also while the game runs.\r\n[options]\r\n# opens the window (not J, not Esc, not a mouse button)\r\nopen_key = " << openKey
      << "\r\n\r\n# KEY = ACTION, or none = ACTION for an action without a key\r\n[foot]\r\n";
    for (size_t i = 0; i < actions.size(); i++) o << (keyFor[i].empty() ? "none" : keyFor[i]) << " = " << actions[i].id << "\r\n";
    const fs::path tmp = dir / "vicekeys.ini.new";
    { std::ofstream f(tmp, std::ios::binary | std::ios::trunc); f << o.str(); f.flush(); if (!f) { error = "vicekeys.ini can't be written"; return false; } }
    if (!MoveFileExW(tmp.c_str(), ini.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) { error = "vicekeys.ini can't be replaced"; return false; }
    at = fs::last_write_time(ini, e); error.clear(); return true;
}
