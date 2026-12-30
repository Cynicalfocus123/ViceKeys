// Desktop tests for the standalone ViceKeys editor model. GPL-3.0.
#include "../src/editor.hpp"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
namespace fs = std::filesystem;
static int bad = 0, good = 0;
#define CHECK(x) ((x) ? void(good++) : void((bad++, printf("FAILED line %d: %s\n", __LINE__, #x))))
static std::vector<std::string> keysOf(ViceEditor& e, const std::string& g, const std::string& a) {
    for (auto& v : e.views) if (v.id == g) for (auto& x : v.actions) if (x.name == a) return x.keys;
    return {};
}
static bool has(const std::vector<std::string>& v, const std::string& k) { for (auto& x : v) if (x == k) return true; return false; }
static std::string slurp(const fs::path& p) { std::ifstream f(p, std::ios::binary); std::stringstream s; s << f.rdbuf(); return s.str(); }
static void put(const fs::path& p, const std::string& t) { fs::create_directories(p.parent_path()); std::ofstream f(p, std::ios::binary | std::ios::trunc); f.write(t.data(), t.size()); }

int main(int c, char** v) {
    const fs::path dir = c > 1 ? fs::path(v[1]) : fs::path("editor-test-data");
    std::error_code ec; fs::remove_all(dir, ec); fs::create_directories(dir);
    ViceEditor e;
    CHECK(e.groupIds().size() == 11); CHECK(e.groupIds()[0] == "foot"); CHECK(e.groupIds().back() == "phone");
    CHECK(e.openFolder(dir / "mods" / "ViceKeys")); CHECK(e.loaded); CHECK(fs::exists(e.store.ini));
    const fs::path ini = e.store.ini;
    CHECK(e.currentGroup() != nullptr); CHECK(e.currentGroup()->id == "foot"); CHECK(e.currentGroup()->actions.size() > 20);
    CHECK(e.selectGroup("phone")); CHECK(e.currentGroup() && e.currentGroup()->title == "Phone");
    CHECK(e.selectGroup("car")); CHECK(e.currentGroupTitle() == "Car");
    CHECK(e.selectGroup("foot"));
    // Every group has its catalogue, including the virtual Phone group.
    for (auto& g : e.views) CHECK(!g.actions.empty());

    // Set a key, more than one key, save. This is the same path the window uses.
    CHECK(e.selectAction("JUMP")); auto before = keysOf(e, "foot", "JUMP");
    CHECK(e.startCapture()); CHECK(e.pressKey("Y") == ViceEditor::Added); CHECK(has(keysOf(e, "foot", "JUMP"), "Y"));
    CHECK(e.startCapture()); CHECK(e.pressKey("F6") == ViceEditor::Added); CHECK(has(keysOf(e, "foot", "JUMP"), "F6"));
    CHECK(e.unsaved()); CHECK(e.save()); CHECK(!e.unsaved()); CHECK(slurp(ini).find("Y = JUMP") != std::string::npos);
    CHECK(has(keysOf(e, "foot", "JUMP"), "Y") && has(keysOf(e, "foot", "JUMP"), "F6"));
    // Delete one key, undo, redo.
    CHECK(e.removeKey("JUMP", "Y")); CHECK(!has(keysOf(e, "foot", "JUMP"), "Y")); CHECK(has(keysOf(e, "foot", "JUMP"), "F6"));
    CHECK(e.undo()); CHECK(has(keysOf(e, "foot", "JUMP"), "Y")); CHECK(e.redo()); CHECK(!has(keysOf(e, "foot", "JUMP"), "Y"));
    CHECK(e.undo());
    // Reset one action: remove all of its added keys and return its default keys.
    CHECK(e.resetAction("JUMP")); CHECK(!has(keysOf(e, "foot", "JUMP"), "Y")); CHECK(!has(keysOf(e, "foot", "JUMP"), "F6"));
    for (auto& k : before) CHECK(has(keysOf(e, "foot", "JUMP"), k));
    CHECK(e.undo()); CHECK(has(keysOf(e, "foot", "JUMP"), "Y"));
    // Duplicate-key warning, replace, and keep-both decisions.
    CHECK(e.selectAction("RELOAD")); CHECK(e.startCapture());
    CHECK(e.pressKey("Space") == ViceEditor::Duplicate); CHECK(!e.dupWith.empty()); CHECK(!e.capturing);
    std::vector<std::string> others = e.dupWith; CHECK(e.resolveDuplicate(true)); CHECK(has(keysOf(e, "foot", "RELOAD"), "Space"));
    for (auto& a : others) CHECK(!has(keysOf(e, "foot", a), "Space")); CHECK(e.undo());
    CHECK(e.selectAction("RELOAD")); CHECK(e.startCapture()); CHECK(e.pressKey("Space") == ViceEditor::Duplicate);
    CHECK(e.resolveDuplicate(false)); CHECK(has(keysOf(e, "foot", "RELOAD"), "Space"));
    for (auto& a : others) CHECK(has(keysOf(e, "foot", a), "Space")); CHECK(e.undo());
    // Search by action name and by key name.
    e.setQuery("jump"); CHECK(!e.searchResults.empty()); bool foundJump = false; for (auto& h : e.searchResults) foundJump = foundJump || h.action == "JUMP"; CHECK(foundJump);
    e.setQuery("F6"); { bool found = false; for (auto& h : e.searchResults) found = found || h.action == "JUMP"; CHECK(found); }
    e.setQuery("car"); CHECK(!e.searchResults.empty()); e.setQuery("");
    // Reset everything, undo.
    CHECK(e.selectGroup("foot")); CHECK(e.selectAction("JUMP")); CHECK(e.startCapture()); CHECK(e.pressKey("F7") == ViceEditor::Added);
    CHECK(e.resetAll()); CHECK(e.doc.text() == Store::original().text()); CHECK(e.undo()); CHECK(e.doc.text() != Store::original().text());
    // Export and import a good file; the current keys are backed up first.
    CHECK(e.resetAll()); CHECK(e.selectAction("JUMP")); CHECK(e.startCapture()); CHECK(e.pressKey("Y") == ViceEditor::Added); CHECK(e.save());
    const fs::path exported = dir / "exported.ini"; CHECK(e.exportFile(exported)); CHECK(slurp(exported) == e.doc.text());
    const size_t backupsBefore = e.store.backups().size();
    CHECK(e.selectAction("RELOAD")); CHECK(e.startCapture()); CHECK(e.pressKey("Y") == ViceEditor::Duplicate); CHECK(e.resolveDuplicate(false));
    CHECK(e.importFile(exported)); CHECK(e.store.backups().size() > backupsBefore); CHECK(has(keysOf(e, "foot", "JUMP"), "Y"));
    // Bad file: report what is wrong and change nothing.
    const fs::path badFile = dir / "bad.ini"; put(badFile, "[foot]\nQQ = JUMP\nZ = NO_SUCH_ACTION\n");
    const std::string docBefore = e.doc.text(), fileBefore = slurp(ini);
    CHECK(!e.importFile(badFile)); CHECK(!e.message.empty()); CHECK(e.doc.text() == docBefore); CHECK(slurp(ini) == fileBefore);
    // A valid partial file is checked, backed up and imported.
    const fs::path partial = dir / "partial.ini"; put(partial, "[native]\nX = JUMP\n[car]\nK = VEH_HORN\n");
    CHECK(e.importFile(partial)); CHECK(has(keysOf(e, "car", "VEH_HORN"), "K")); CHECK(e.undo());
    // Save as leaves the current file at the new location.
    const fs::path other = dir / "other" / "copy.ini"; CHECK(e.saveAs(other)); CHECK(fs::exists(other)); CHECK(e.store.ini == other); CHECK(!e.unsaved());

    printf("%d editor checks passed, %d failed\n", good, bad);
    return bad ? 1 : 0;
}
