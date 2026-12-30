// Desktop tests: every key, the layout, what the engine sends, and the window used with mouse and keyboard. GPL-3.0.
#include "hand.hpp"
#include "../src/engine.hpp"
namespace fs = std::filesystem;
static int bad, good;
#define CHECK(x) ((x) ? void(good++) : void((bad++, printf("FAILED line %d: %s\n", __LINE__, #x))))
static std::string slurp(const fs::path& p) { std::string s; Store::read(p, s); return s; }
static void put(const fs::path& p, const std::string& t) { std::ofstream(p, std::ios::binary) << t; }

static void everyKey() {
    std::set<std::string> names; std::set<int> vks;
    for (auto& k : keys::TABLE) { CHECK(names.insert(k.name).second); CHECK(core::canonKey(k.name) == k.name); CHECK(!core::keyLabel(k.name).empty()); if (k.vk && std::string(k.name) != "NumEnter") CHECK(vks.insert(k.vk).second), CHECK(keys::identify(k.vk, 0, false) == k.name); }
    HKL list[32]; const int n = GetKeyboardLayoutList(32, list);
    for (int l = 0; l < n; l++) { int count = 0; for (int ext = 0; ext < 2; ext++) for (int sc = 1; sc < 0x80; sc++) { const int vk = int(MapVirtualKeyExW(UINT(sc | (ext ? 0xE000 : 0)), MAPVK_VSC_TO_VK_EX, list[l])); if (!vk || vk == 0xFF || (ext && (sc == 0x2A || sc == 0x36))) continue; count++; CHECK(!core::canonKey(keys::identify(vk, sc, ext)).empty()); } printf("language %04zX: %d places on the keyboard\n", size_t(list[l]) & 0xFFFF, count); }
    CHECK(keys::identify(VK_HOME, 0x47, false) == "Num7"); CHECK(keys::identify(VK_HOME, 0x47, true) == "Home"); CHECK(keys::identify(VK_RETURN, 0x1C, true) == "NumEnter");
}
struct Play { Engine e; std::set<std::string> down; Engine::Now at; uint64_t now = 1000;
    Play(const core::Doc& d = Store::original()) { e.load(core::Model(d)); }
    Engine::Out go(int ms = 16) { Engine::Out o; for (int i = 0; i < ms; i += 16) o = e.step(down, at, now += 16); return o; }
    float has(const char* a) { auto o = go(); auto i = o.actions.find(a); return i == o.actions.end() ? 0 : i->second; }
    float with(const char* state, std::set<std::string> k, const char* a, bool gun = true) { down.clear(); go(8000); at = {state, gun}; go(); down = k; go(); go(); const float v = has(a); down.clear(); go(8000); return v; } };
static void theEngine() {
    Play p; const auto& w = [&](const char* s, std::set<std::string> k, const char* a, bool gun = true) { return p.with(s, k, a, gun); };
    CHECK(w("foot", {"W"}, "MOVE_UD") == -1); CHECK(w("foot", {"S"}, "MOVE_UD") == 1); CHECK(w("foot", {"W", "S"}, "MOVE_UD") == 0); CHECK(w("foot", {"A"}, "MOVE_LR") == -1); CHECK(w("foot", {"W", "LShift"}, "SPRINT") == 1);
    CHECK(w("foot", {"Space"}, "JUMP") == 1); CHECK(w("foot", {"C"}, "DUCK") == 1); CHECK(w("foot", {"F"}, "ENTER") == 1); CHECK(w("foot", {"Mouse1"}, "ATTACK") == 1); CHECK(w("foot", {"Mouse2"}, "AIM") == 1); CHECK(w("foot", {"M"}, "MAP") == 1); CHECK(w("foot", {"N"}, "PHONE") == 1);
    // look behind: Enter, and nothing else
    for (auto* s : {"foot", "car", "motorbike", "bicycle", "boat", "heli", "plane", "passenger"}) { CHECK(w(s, {"Enter"}, "LOOK_BEHIND") == 1); CHECK(w(s, {"LCtrl"}, "LOOK_BEHIND") == 0); CHECK(w(s, {"Mouse3"}, "LOOK_BEHIND") == 0); }
    // helicopter: left up, right down; jet: left faster, right slower; both: A D yaw, W S pitch, Num4 Num6 roll, Mouse 4 fires and the left button doesn't
    CHECK(w("heli", {"Mouse1"}, "VEH_FLY_THROTTLE_UP") == 1); CHECK(w("heli", {"Mouse2"}, "VEH_FLY_THROTTLE_DOWN") == 1); CHECK(w("plane", {"Mouse1"}, "VEH_PLANE_THROTTLE_UP") == 1); CHECK(w("plane", {"Mouse2"}, "VEH_PLANE_THROTTLE_DOWN") == 1);
    for (auto* s : {"heli", "plane"}) { const std::string v = std::string("VEH_") + (*s == 'h' ? "FLY" : "PLANE"); auto a = [&](const char* k, const char* n) { return w(s, {k}, (v + n).c_str()); };
        CHECK(a("A", "_YAW_LEFT") == 1); CHECK(a("D", "_YAW_RIGHT") == 1); CHECK(a("W", "_PITCH_UD") == -1); CHECK(a("S", "_PITCH_UD") == 1); CHECK(a("Num4", "_ROLL_LR") == -1); CHECK(a("Num6", "_ROLL_LR") == 1); CHECK(a("A", "_ROLL_LR") == 0); CHECK(a("Mouse4", "_ATTACK") == 1); CHECK(a("Mouse5", "_ATTACK") == 0);
        for (auto* f : {"VEH_ATTACK", "VEH_CAR_ATTACK", "ATTACK", "VEH_FLY_ATTACK"}) CHECK(w(s, {"Mouse1"}, f) == 0); CHECK(w(s, {"Mouse2"}, "VEH_AIM") == 0); }
    CHECK(w("car", {"W"}, "VEH_ACCELERATE") == 1); CHECK(w("car", {"S"}, "VEH_BRAKE") == 1); CHECK(w("car", {"A"}, "VEH_MOVE_LR") == -1); CHECK(w("car", {"Space"}, "VEH_HANDBRAKE") == 1); CHECK(w("car", {"H"}, "VEH_HORN") == 1); CHECK(w("car", {"F"}, "VEH_EXIT") == 1); CHECK(w("car", {"Mouse1"}, "VEH_CAR_ATTACK") == 1);
    CHECK(w("bicycle", {"W"}, "VEH_PUSHBIKE_PEDAL") == 1); CHECK(w("boat", {"W"}, "VEH_BOAT_ACCELERATE") == 1); CHECK(w("boat", {"A"}, "VEH_BOAT_TURN_LR") == -1); CHECK(w("passenger", {"A"}, "VEH_MOVE_LR") == 0);
    CHECK(w("foot", {"Mouse1"}, "MELEE_ATTACK", false) == 1);
    // aiming: V aims down the sight, on foot it changes the camera. The weapon wheel: left click picks and doesn't shoot
    CHECK(w("foot", {"V"}, "NEXT_CAMERA") == 1); p.at = {"foot", true}; p.down = {"Mouse2"}; p.go(100); p.down = {"Mouse2", "V"}; p.go(); CHECK(p.has("ACCURATE_AIM") == 1); CHECK(p.has("NEXT_CAMERA") == 0); p.down.clear(); p.go(8000);
    p.down = {"Tab"}; p.go(100); CHECK(p.has("OPEN_WHEEL_MENU") == 1); p.down = {"Tab", "Mouse1"}; p.go(); CHECK(p.has("ATTACK") == 0); CHECK(p.has("HUD_QUICK_SELECT_QUICK_USE_RDOWN") == 1); p.down.clear(); p.go(8000);
    // short and long: E picks up on a short press, holding it carries
    p.down = {"E"}; p.go(64); p.down.clear(); CHECK(p.has("PICKUP") == 1); p.go(120); CHECK(p.has("CONTEXT") == 1); p.go(8000); p.down = {"E"}; p.go(60); CHECK(p.has("CONTEXT") == 0); p.go(300); CHECK(p.has("CONTEXT") == 1); CHECK(p.has("PICKUP") == 0); p.down.clear(); p.go(8000);
    p.down = {"3"}; auto o = p.go(); CHECK(o.weapons.size() == 1 && o.weapons[0] == "3"); CHECK(p.go().weapons.empty()); p.down.clear(); p.go(8000);
    // a key let go stops at once
    p.down = {"W"}; p.go(100); p.down.clear(); CHECK(p.has("MOVE_UD") == 0); CHECK(p.e.uses("W")); CHECK(!p.e.uses("Z"));
    // no action without a name the game knows, and none lost: every word of the layout is one the engine or the list knows
    core::Model m(Store::original()); CHECK(m.issues.empty()); for (auto& i : m.issues) printf("  %s\n", i.c_str());
    std::vector<core::View> v; for (auto& s : core::STATES) v.push_back(core::stateView(m, s)); auto found = core::issues(m, v); for (auto& i : found) printf("  warning %s: %s\n", i.state.c_str(), i.text.c_str()); CHECK(found.empty());
}
static std::string keyOf(Hand& h, const char* state, const char* action) { core::Model m(h.ui.doc); auto v = core::stateView(m, *core::state(state)); std::string o; for (auto& [k, s] : v.keys) if (!core::internalKey(k)) for (auto& r : core::keyRows(m, s)) if (r.action == action) o += (o.empty() ? "" : " ") + k; return o; }
static void theWindow(const fs::path& dir) {
    Hand h; h.ui.start(dir / "w"); CHECK(h.ui.loaded); h.ui.show("foot"); h.frame();
    const fs::path ini = dir / "w" / "vicekeys.ini";
    // move: drag to a free key, save, and it is in the file
    CHECK(h.drag("Jump", ";")); CHECK(keyOf(h, "foot", "JUMP") == "Semicolon"); CHECK(h.ui.unsaved()); CHECK(h.press("Save changes")); CHECK(!h.ui.unsaved()); CHECK(slurp(ini).find("Semicolon = JUMP") != std::string::npos); CHECK(h.ui.store.backups().size() == 1);
    // to a used key: asks first. Cancel keeps both, Swap swaps
    CHECK(h.drag("Jump", "Reload")); CHECK(h.ui.dialog == UI::SwapDlg); CHECK(h.press("Cancel")); CHECK(keyOf(h, "foot", "JUMP") == "Semicolon"); CHECK(h.drag("Jump", "Reload")); CHECK(h.press("Swap them")); CHECK(keyOf(h, "foot", "JUMP") == "R"); CHECK(keyOf(h, "foot", "RELOAD") == "Semicolon");
    CHECK(h.press("Undo")); CHECK(keyOf(h, "foot", "JUMP") == "Semicolon"); CHECK(h.press("Redo")); CHECK(keyOf(h, "foot", "JUMP") == "R"); CHECK(h.press("Undo"));
    CHECK(h.drag("Jump", "Esc")); CHECK(keyOf(h, "foot", "JUMP") == "Semicolon"); CHECK(h.drag("Jump", "This")); CHECK(keyOf(h, "foot", "JUMP") == "Semicolon");   // Esc and the window's key stay
    // delete: button, the bar, the Delete key. The action is listed as No key and can be put back
    h.ui.sel = "Semicolon"; CHECK(h.press("Delete")); CHECK(keyOf(h, "foot", "JUMP").empty()); CHECK(h.press("Jump")); CHECK(h.ui.mode == UI::Placing); h.key("Space"); CHECK(keyOf(h, "foot", "JUMP") == "Space");
    h.ui.sel = "Q"; h.key("Delete"); CHECK(keyOf(h, "foot", "COVER").empty()); CHECK(h.press("Undo")); CHECK(keyOf(h, "foot", "COVER") == "Q");
    { h.frame(); float x, y; CHECK(h.find("Cover", x, y)); h.in.x = x; h.in.y = y; h.frame(); h.down(); h.in.x += 0.02f; h.frame(); h.at(600, 512); h.frame(); h.up(); CHECK(keyOf(h, "foot", "COVER").empty()); CHECK(h.press("Undo")); }
    // push: press a key, a mouse button, the wheel
    h.ui.sel = "T"; CHECK(h.press("Press new key")); h.key("Mouse5"); CHECK(keyOf(h, "foot", "DETONATE") == "Mouse5"); h.ui.sel = "Mouse5"; CHECK(h.press("Press new key")); h.key("Esc"); CHECK(keyOf(h, "foot", "DETONATE") == "Mouse5");
    int moved = 0; std::string now = "Mouse5"; for (auto& k : keys::TABLE) { const std::string n = k.name; auto& s = h.ui; core::Model m(s.doc); auto v = core::stateView(m, *core::state("foot")); auto i = v.keys.find(n); if (core::internalKey(n) || n == "Esc" || n == s.openKey || (i != v.keys.end() && core::primary(i->second))) continue;
        s.sel = now; if (!h.press("Press new key")) { bad++; break; } h.key(n.c_str()); if (keyOf(h, "foot", "DETONATE") != n) bad++, printf("FAILED: not on %s but on %s (%s)\n", n.c_str(), keyOf(h, "foot", "DETONATE").c_str(), s.message.c_str()); else moved++, now = n; }
    printf("one action went over %d free keys and buttons by pressing them\n", moved); CHECK(moved > 70);
    // set: an action that has a key moves here, a new one is added
    h.ui.sel = "Z"; CHECK(h.press("Set action")); h.type("crouch"); CHECK(h.press("Crouch", -1)); CHECK(h.ui.dialog == UI::TakeDlg); CHECK(h.press("Move it here")); CHECK(keyOf(h, "foot", "DUCK") == "Z");
    // search, also with Windows typing Thai: the letters come from the keys
    for (auto& k : {"H", "O", "R", "N"}) h.in.keys.push_back({k, "\xE0\xB8\x81", false}); h.frame(); h.frame(); float x, y; CHECK(h.find("Horn", x, y)); CHECK(h.press("Horn")); CHECK(h.ui.stateId != "foot"); CHECK(h.ui.sel == "H"); h.key("Esc");
    // presets
    h.ui.show("foot"); CHECK(h.press("Save as preset")); for (int i = 0; i < 20; i++) h.key("Backspace"); h.type("racing"); CHECK(h.press("Save preset")); CHECK(h.ui.store.presets().size() == 2); const std::string racing = slurp(h.ui.store.presetPath("racing")); CHECK(racing == h.ui.doc.text());
    CHECK(h.press("Use")); CHECK(h.ui.doc.text() != racing || !h.ui.unsaved()); CHECK(h.press("Settings")); CHECK(h.press("Rename", 1)); h.type("2"); CHECK(h.press("Rename", 2)); CHECK(fs::exists(h.ui.store.presetPath("racing2"))); CHECK(h.press("Delete", 1)); CHECK(h.press("Delete preset")); CHECK(h.ui.store.presets().size() == 1);
    CHECK(h.press("Off")); CHECK(!h.ui.play); CHECK(h.press("On")); CHECK(h.press("Dark")); CHECK(h.ui.colours == 2);
    CHECK(h.press("Back to the default keys")); CHECK(h.press("Use default keys")); CHECK(h.ui.doc.text() == Store::original().text()); CHECK(h.press("Restore a backup")); h.key("Esc");
    // the window's own key: not J
    h.ui.settings = true; CHECK(h.press("-")); h.key("J"); CHECK(h.ui.openKey == "Minus"); CHECK(h.press("-")); h.key("End"); CHECK(h.ui.openKey == "End"); h.ui.settings = false;
    // your own file: export, change a line, import, and the keys follow
    CHECK(h.press("Import")); CHECK(h.press("Export my keys to edit")); const fs::path docs = dir / "user" / "Documents" / "ViceKeys"; fs::path mine; for (auto& f : fs::directory_iterator(docs)) if (f.path().extension() == ".ini") mine = f.path(); CHECK(!mine.empty()); CHECK(slurp(docs / "Keys and actions.txt").find("LOOK_BEHIND") != std::string::npos);
    std::string t = slurp(mine); const size_t at = t.find("Space = JUMP"); CHECK(at != std::string::npos); t.replace(at, 12, "Y = JUMP"); put(docs / "edited.ini", t);
    CHECK(h.press("Import")); h.pasted = Store::utf8(docs / "edited.ini"); h.key("V", "", true); CHECK(h.press("Import", 1)); CHECK(h.ui.dialog == UI::None); CHECK(keyOf(h, "foot", "JUMP") == "Y"); CHECK(!h.ui.unsaved()); CHECK(slurp(ini) == h.ui.doc.text());
    { Play p(core::Doc::parse(slurp(ini))); CHECK(p.with("foot", {"Y"}, "JUMP") == 1); CHECK(p.with("foot", {"Space"}, "JUMP") == 0); }
    // only a few lines, and two mistakes in them
    put(docs / "small.ini", "[native]\nX = JUMP\n[car]\nK = VEH_HORN\n[foot]\nQQ = JUMP\nZ = NO_SUCH_ACTION\n"); CHECK(h.press("Import")); CHECK(h.press("small")); CHECK(h.ui.dialog == UI::WrongDlg); h.picture((dir / "wrong.svg").string()); CHECK(h.press("Close"));
    CHECK(keyOf(h, "foot", "JUMP") == "X"); { Play p(core::Doc::parse(slurp(ini))); CHECK(p.with("car", {"K"}, "VEH_HORN") == 1); CHECK(p.with("foot", {"X"}, "JUMP") == 1); CHECK(p.with("foot", {"W"}, "MOVE_UD") == -1); }
    put(docs / "nothing.ini", "[video]\nwidth = 5\n"); CHECK(h.press("Import")); h.pasted = Store::utf8(docs / "nothing.ini"); h.key("V", "", true); CHECK(h.press("Import", 1)); CHECK(h.ui.dialog == UI::ImportDlg); CHECK(keyOf(h, "foot", "JUMP") == "X"); h.key("Esc");
    // a file changed in Notepad while the game runs
    t = slurp(ini); t.replace(t.find("X = JUMP"), 8, "L = JUMP"); Sleep(20); put(ini, t); h.ui.poll(); CHECK(keyOf(h, "foot", "JUMP") == "L");
    // the small file of the first version is kept, not lost
    fs::create_directories(dir / "old"); put(dir / "part.txt", ""); { fs::create_directories(dir / "part"); put(dir / "part" / "vicekeys.ini", "[car]\nK = VEH_HORN\n"); Store q; q.open(dir / "part"); core::Doc x; CHECK(q.load(x)); Play p(x); CHECK(p.with("car", {"K"}, "VEH_HORN") == 1); CHECK(p.with("foot", {"W"}, "MOVE_UD") == -1); }
    put(dir / "old" / "vicekeys.ini", "[foot]\nnone = LOOK_BEHIND\n"); Store s; s.open(dir / "old"); CHECK(!s.note.empty()); CHECK(fs::exists(dir / "old" / "vicekeys-before.ini")); core::Doc d; CHECK(s.load(d));
}
static void yourFile(const char* truekeys) { const auto e = core::complete(core::Doc::parse(slurp(truekeys)), Store::original()); CHECK(e.error.empty()); CHECK(core::Model(e.doc).issues.empty()); Play p(e.doc); CHECK(p.with("foot", {"W"}, "MOVE_UD") == -1); CHECK(p.with("foot", {"LCtrl"}, "LOOK_BEHIND") == 1); }
int main(int c, char** v) {
    const fs::path dir = v[1]; fs::create_directories(dir / "user" / "Documents"); fs::create_directories(dir / "user" / "Downloads"); _wputenv((L"USERPROFILE=" + (dir / "user").wstring()).c_str());
    everyKey(); theEngine(); theWindow(dir); if (c > 2) yourFile(v[2]);
    printf("%d checks passed, %d failed\n", good, bad); return bad ? 1 : 0;
}
