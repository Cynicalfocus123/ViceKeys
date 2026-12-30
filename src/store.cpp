#include "store.hpp"
#include "keys.hpp"
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cstring>
#include <fstream>
#include <sstream>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
namespace fs = std::filesystem;
using std::string;

string Store::utf8(const path& p) { auto s = p.u8string(); return string(s.begin(), s.end()); }
bool Store::read(const path& p, string& out) {
    std::error_code e; auto n = fs::file_size(p, e);
    if (e || n > 4000000) return false;
    std::ifstream f(p, std::ios::binary); if (!f) return false;
    std::stringstream s; s << f.rdbuf(); out = s.str();
    return out.size() == n;
}
bool Store::write(const path& p, const string& text) {   // whole or not at all: a second file takes the place of the first
    std::error_code e; path t = p; t += ".new";
    { std::ofstream f(t, std::ios::binary | std::ios::trunc); f.write(text.data(), text.size()); f.flush();
      if (!f) {
          error = "Couldn't write " + utf8(p.filename()) + ".";
#ifdef _WIN32
          if (GetFileAttributesW(p.parent_path().c_str()) == INVALID_FILE_ATTRIBUTES) error += " Its folder is gone.";
          else error += " Windows does not let this copy of ViceKeys write there. Close it and open the installed ViceKeys with its desktop shortcut.";
#endif
          return false; } }
#ifdef _WIN32
    for (int i = 0; i < 20; i++) { if (MoveFileExW(t.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true; Sleep(10); }   // the game may be reading it
    if (DWORD a = GetFileAttributesW(p.c_str()); a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_READONLY) { fs::remove(t, e); error = utf8(p.filename()) + " is read-only. Turn that off in its Properties."; return false; }
    fs::remove(t, e); error = "Another program is using " + utf8(p.filename()) + "."; return false;
#else
    fs::rename(t, p, e); return !e;
#endif
}
static bool keep(Store& s, const string& text);
static const char LAYOUT[] =
#include "default_layout.inc"
;
core::Doc Store::original() { return core::Doc::parse(LAYOUT); }
void Store::open(const path& folder) {
    std::error_code e; dir = folder; ini = dir / "vicekeys.ini"; note.clear();
    for (auto* d : {"presets", "backups", "import"}) fs::create_directories(dir / d, e);
    string t; const bool there = read(ini, t);
    if (there && core::whyNotKeyFile(t).empty()) return;
    if (there) if (auto e = core::complete(core::Doc::parse(t), original()); e.error.empty() && e.notes.empty()) { keep(*this, t); write(ini, e.doc.text()); note = "vicekeys.ini had only some lines, the rest is filled in from the default"; return; }
    if (there) { fs::rename(ini, dir / "vicekeys-before.ini", e); note = "vicekeys.ini was not a full key layout, it is kept as vicekeys-before.ini"; }
    write(ini, LAYOUT);
}
static string now() { char b[32]; time_t t = time(nullptr); strftime(b, sizeof b, "%Y-%m-%d %H.%M.%S", localtime(&t)); return b; }
static bool keep(Store& s, const string& text) {
    string at = now(); std::error_code e; auto p = s.dir / "backups" / (at + ".ini");
    for (int i = 2; fs::exists(p, e) && i < 100; i++) p = s.dir / "backups" / (at + " " + std::to_string(i) + ".ini");
    if (!s.write(p, text)) return false;
    auto b = s.backups(); for (size_t i = 60; i < b.size(); i++) fs::remove(b[i].at, e);
    return true;
}
long long Store::stamp() const { std::error_code e; auto t = fs::last_write_time(ini, e); return e ? 0 : (long long)t.time_since_epoch().count(); }
bool Store::load(core::Doc& out) {
    string t; if (!read(ini, t)) { error = "vicekeys.ini can't be read in " + utf8(dir) + "."; return false; }
    auto e = core::complete(core::Doc::parse(t), original()); if (!e.error.empty()) { error = "vicekeys.ini can't be used. " + e.error; return false; }
    out = e.doc; return true;
}
bool Store::save(const core::Doc& d) {
    string cur; const string t = d.text(); if (read(ini, cur)) { if (cur == t) return true; if (!keep(*this, cur)) return false; }   // no backup, no change
    return write(ini, t);
}
static std::vector<Store::File> inis(const fs::path& d, bool newest) {
    std::vector<Store::File> o; std::error_code e;
    for (fs::directory_iterator i(d, fs::directory_options::skip_permission_denied, e), end; !e && i != end; i.increment(e)) {
        std::error_code x; if (!i->is_regular_file(x) || core::upper(Store::utf8(i->path().extension())) != ".INI") continue;
        o.push_back({Store::utf8(i->path().stem()), i->path()});
    }
    std::sort(o.begin(), o.end(), [&](auto& a, auto& b) { return newest ? a.name > b.name : core::upper(a.name) < core::upper(b.name); });
    return o;
}
std::vector<Store::File> Store::presets() const { return inis(dir / "presets", false); }
std::vector<Store::File> Store::backups() const { return inis(dir / "backups", true); }
std::vector<Store::File> Store::importable() const {
    std::vector<path> at{dir / "import"}; std::vector<File> o;
#ifdef _WIN32
    if (auto* u = _wgetenv(L"USERPROFILE")) for (auto* d : {L"Downloads", L"Desktop", L"Documents", L"Documents\\ViceKeys", L"OneDrive\\Desktop", L"OneDrive\\Documents", L"OneDrive\\Documents\\ViceKeys"}) at.push_back(path(u) / d);
#endif
    for (auto& d : at) for (auto& f : inis(d, false)) { string t; if (o.size() < 100 && read(f.at, t) && core::complete(core::Doc::parse(t), original()).error.empty()) o.push_back(f); }
    return o;
}
string Store::exportKeys(const string& name, const string& text) {
#ifdef _WIN32
    auto* u = _wgetenv(L"USERPROFILE"); if (!u) { error = "Your user folder can't be found."; return ""; }
    std::error_code e; path docs = path(u) / "OneDrive" / "Documents"; if (!fs::is_directory(docs, e)) docs = path(u) / "Documents";
    const path to = docs / "ViceKeys"; fs::create_directories(to, e);
#else
    const path to = dir / "export"; std::error_code e; fs::create_directories(to, e);
#endif
    path f = to / fs::u8path(cleanName(name) + ".ini"); for (int i = 2; fs::exists(f, e) && i < 1000; i++) f = to / fs::u8path(cleanName(name) + " " + std::to_string(i) + ".ini");
    string all = "VICEKEYS: EVERY KEY AND ACTION\r\n\r\nHOW A LINE LOOKS\r\n  [foot]\r\n  E = JUMP            E jumps while you are on foot\r\n  E = JUMP SPRINT     E does both\r\n  E =                 E does nothing there\r\n  E = tap:JUMP        once for a moment, also when E is held\r\n  E = hold:JUMP       only when E is held\r\n"
        "\r\nYou can keep only the lines you change. Everything else stays as ViceKeys comes.\r\n[native] lines count in every state. The other sections count in one.\r\n\r\nSECTIONS\r\n  native common";
    for (auto& s : core::STATES) if (string(s.sections[0]) == s.id) all += string(" ") + s.id; all += " vehicle\r\n\r\nKEYS\r\n ";
    int col = 0; for (auto& k : keys::TABLE) if (!core::internalKey(k.name)) all += string(" ") + k.name + (++col % 14 ? "" : "\r\n ");
    all += "\r\n\r\nACTIONS\r\n"; for (auto& a : core::ACTIONS) { string n = a.name; all += "  " + n + string(n.size() < 46 ? 46 - n.size() : 1, ' ') + a.label + (*a.purpose ? string(". ") + a.purpose : "") + "\r\n"; }
    if (!write(f, text) || !write(to / "Keys and actions.txt", all)) return "";
    return utf8(f);
}
string Store::cleanName(string n) {
    string o; for (char c : n) if ((unsigned char)c >= 32 && !strchr("#=\\/:*?\"<>|", c)) o += c;
    while (!o.empty() && (o.back() == ' ' || o.back() == '.')) o.pop_back();
    while (!o.empty() && o[0] == ' ') o.erase(0, 1);
    if (o.size() > 48) { o.resize(48); while (!o.empty() && ((unsigned char)o.back() & 0xC0) == 0x80) o.pop_back(); if (!o.empty() && (unsigned char)o.back() >= 0xC0) o.pop_back(); }
    string u = core::upper(o); if (u == "CON" || u == "NUL" || u == "AUX" || u == "PRN" || (u.size() == 4 && (u.rfind("COM", 0) == 0 || u.rfind("LPT", 0) == 0))) o += " keys";
    return o;
}
Store::path Store::presetPath(const string& n) const { return dir / "presets" / fs::u8path(n + ".ini"); }
bool Store::savePreset(const string& n, const string& t) { return write(presetPath(n), t); }
bool Store::renamePreset(const string& a, const string& b) {
    std::error_code e; if (core::upper(a) != core::upper(b) && fs::exists(presetPath(b), e)) { error = "There is already a preset called " + b + "."; return false; }
    fs::rename(presetPath(a), presetPath(b), e); if (e) error = "Couldn't rename it."; return !e;
}
bool Store::deletePreset(const string& n) { std::error_code e; if (!fs::remove(presetPath(n), e)) { error = "Couldn't delete it."; return false; } return true; }
string Store::setting(const string& k, const string& fb) const {
    string t; if (!read(dir / "settings.ini", t)) return fb;
    for (auto& l : core::Doc::parse(t).lines) if (l.kind == core::Line::Bind && l.key == k) return l.value; return fb;
}
void Store::setSetting(const string& k, const string& v) {
    string t; read(dir / "settings.ini", t); auto d = core::Doc::parse(t); bool done = false;
    for (int i = 0; i < (int)d.lines.size(); i++) if (d.lines[i].kind == core::Line::Bind && d.lines[i].key == k) d.edit(i, nullptr, &v), done = true;
    if (!done) d.insert(d.lines.size(), {core::bindLine(k, v)});
    write(dir / "settings.ini", d.text());
}
