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
static bool hasPreset(ViceEditor& e, const std::string& name) { for (auto& f : e.store.presets()) if (core::upper(f.name) == core::upper(name)) return true; return false; }
static bool presetInUse(ViceEditor& e, const std::string& name) { for (auto& p : e.presetViews) if (core::upper(p.name) == core::upper(name)) return p.inUse; return false; }
static bool backupContains(ViceEditor& e, const std::string& text) { for (auto& f : e.store.backups()) { std::string t; if (Store::read(f.at, t) && t == text) return true; } return false; }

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

    // --- Common actions first, Advanced and unnamed actions last ---
    {
        ViceEditor f; CHECK(f.openFolder(dir / "order" / "mods" / "ViceKeys"));
        const GroupView* foot = nullptr; for (auto& g : f.views) if (g.id == "foot") foot = &g; CHECK(foot != nullptr);
        auto indexOf = [&](const std::string& name) { for (size_t i = 0; i < foot->actions.size(); i++) if (foot->actions[i].name == name) return int(i); return -1; };
        CHECK(indexOf("MOVE_UD") >= 0 && indexOf("SPRINT") > indexOf("MOVE_UD") && indexOf("JUMP") > indexOf("SPRINT") && indexOf("DUCK") > indexOf("JUMP"));
        CHECK(indexOf("AIM") > indexOf("DUCK") && indexOf("ATTACK") > indexOf("AIM") && indexOf("RELOAD") > indexOf("ATTACK")); CHECK(indexOf("ENTER") > indexOf("RELOAD") && indexOf("OPEN_WHEEL_MENU") > indexOf("ENTER"));
        CHECK(indexOf("PHONE") > indexOf("OPEN_WHEEL_MENU") && indexOf("MAP") > indexOf("PHONE"));
        CHECK(indexOf("ID_34B") > indexOf("MAP")); CHECK(ViceEditor::commonRank("ID_34B") < 0 && ViceEditor::commonRank("DANCE_MOVE_A") < 0);
        bool advancedSeen = false; int lastRank = -1;
        for (auto& av : foot->actions) { int r = ViceEditor::commonRank(av.name); if (r < 0) advancedSeen = true; else { CHECK(!advancedSeen); CHECK(r >= lastRank); lastRank = r; } }
        CHECK(lastRank == 10);
    }

    // --- Keys view: many actions on one key, per-action remove, move, unbind, reset, undo ---
    {
        ViceEditor f; CHECK(f.openFolder(dir / "keys" / "mods" / "ViceKeys")); f.selectGroup("foot");
        CHECK(f.addActionToKey("foot", "F6", "JUMP")); CHECK(f.addActionToKey("foot", "F6", "RELOAD")); CHECK(f.addActionToKey("foot", "F6", "AIM"));
        CHECK(f.selectKey("F6")); CHECK(f.currentKeyActions().size() == 3);
        CHECK(f.addActionToKey("foot", "F7", "SPRINT"));
        CHECK(f.moveKeyTo("foot", "F6", "F7")); CHECK(f.keyActions("foot", "F6", f.doc).empty());
        CHECK(has(f.keyActions("foot", "F7", f.doc), "SPRINT") && has(f.keyActions("foot", "F7", f.doc), "JUMP") && has(f.keyActions("foot", "F7", f.doc), "RELOAD") && has(f.keyActions("foot", "F7", f.doc), "AIM"));
        CHECK(f.undo()); CHECK(f.keyActions("foot", "F7", f.doc).size() == 1 && f.keyActions("foot", "F6", f.doc).size() == 3);
        CHECK(f.removeActionFromKey("foot", "F6", "JUMP")); CHECK(!has(f.keyActions("foot", "F6", f.doc), "JUMP") && has(f.keyActions("foot", "F6", f.doc), "RELOAD") && has(f.keyActions("foot", "F6", f.doc), "AIM"));
        CHECK(f.undo()); CHECK(has(f.keyActions("foot", "F6", f.doc), "JUMP"));
        CHECK(f.unbindKey("foot", "F6")); CHECK(f.keyActions("foot", "F6", f.doc).empty()); CHECK(f.undo()); CHECK(f.keyActions("foot", "F6", f.doc).size() == 3);
        CHECK(f.resetKey("foot", "F6")); CHECK(f.keyActions("foot", "F6", f.doc).empty()); CHECK(f.undo()); CHECK(f.keyActions("foot", "F6", f.doc).size() == 3);
        // A key bound through a group alias: removing one action leaves its siblings on the key.
        std::vector<std::string> wBefore = f.keyActions("foot", "W", f.doc); CHECK(wBefore.size() > 2);
        CHECK(f.removeActionFromKey("foot", "W", "MOVE_UP_ONLY")); CHECK(!has(f.keyActions("foot", "W", f.doc), "MOVE_UP_ONLY")); CHECK(has(f.keyActions("foot", "W", f.doc), "MOVE_UD"));
        CHECK(f.resetKey("foot", "W")); CHECK(f.keyActions("foot", "W", f.doc) == f.keyActions("foot", "W", Store::original()));
        // The virtual Phone group also works.
        CHECK(f.addActionToKey("phone", "F9", "PHONE")); CHECK(has(f.keyActions("phone", "F9", f.doc), "PHONE")); CHECK(f.removeActionFromKey("phone", "F9", "PHONE")); CHECK(f.keyActions("phone", "F9", f.doc).empty());
        CHECK(f.undo()); CHECK(has(f.keyActions("phone", "F9", f.doc), "PHONE"));
    }

    // --- "Already used": remove from every other action, or keep both; both undo ---
    {
        ViceEditor f; CHECK(f.openFolder(dir / "duplicate" / "mods" / "ViceKeys")); f.selectGroup("foot");
        std::vector<std::string> mouseBefore = f.keyActions("foot", "Mouse1", f.doc); CHECK(mouseBefore.size() > 4);
        CHECK(f.selectAction("RELOAD")); CHECK(f.startCapture()); CHECK(f.pressKey("Mouse1") == ViceEditor::Duplicate);
        std::vector<std::string> others = f.dupWith; CHECK(others.size() == mouseBefore.size()); CHECK(!f.capturing);
        CHECK(f.resolveDuplicate(true)); std::vector<std::string> mouseAfter = f.keyActions("foot", "Mouse1", f.doc);
        CHECK(mouseAfter.size() == 1 && has(mouseAfter, "RELOAD")); for (auto& a : others) CHECK(!has(mouseAfter, a));
        CHECK(f.undo()); CHECK(f.keyActions("foot", "Mouse1", f.doc) == mouseBefore);
        CHECK(f.selectAction("RELOAD")); CHECK(f.startCapture()); CHECK(f.pressKey("Mouse1") == ViceEditor::Duplicate); others = f.dupWith;
        CHECK(f.resolveDuplicate(false)); mouseAfter = f.keyActions("foot", "Mouse1", f.doc);
        CHECK(has(mouseAfter, "RELOAD")); for (auto& a : others) CHECK(has(mouseAfter, a));
        CHECK(f.undo()); CHECK(f.keyActions("foot", "Mouse1", f.doc) == mouseBefore);
    }

    // --- Presets: save, mark in use, rename, delete, export, backup before use, undo everything ---
    {
        ViceEditor p; CHECK(p.openFolder(dir / "presets" / "mods" / "ViceKeys"));
        CHECK(p.addActionToKey("foot", "F6", "JUMP"));
        CHECK(p.saveCurrentAsPreset("My keys")); CHECK(hasPreset(p, "My keys")); CHECK(presetInUse(p, "My keys")); CHECK(p.activePreset == "My keys");
        CHECK(p.addActionToKey("foot", "F7", "SPRINT")); CHECK(p.unsaved()); CHECK(!presetInUse(p, "My keys"));
        for (auto& v : p.presetViews) if (v.name == "My keys") CHECK(v.modified);
        std::string current = p.doc.text(); size_t backupsBefore = p.store.backups().size();
        CHECK(p.usePreset("My keys")); CHECK(p.keyActions("foot", "F7", p.doc).empty()); CHECK(presetInUse(p, "My keys")); CHECK(!p.unsaved());
        CHECK(p.store.backups().size() > backupsBefore); CHECK(backupContains(p, current));
        CHECK(p.undo()); CHECK(has(p.keyActions("foot", "F7", p.doc), "SPRINT")); CHECK(p.unsaved());
        CHECK(p.redo()); CHECK(p.keyActions("foot", "F7", p.doc).empty());
        CHECK(p.renamePreset("My keys", "Daily")); CHECK(hasPreset(p, "Daily") && !hasPreset(p, "My keys")); CHECK(p.activePreset == "Daily");
        CHECK(p.undo()); CHECK(hasPreset(p, "My keys") && !hasPreset(p, "Daily")); CHECK(p.activePreset == "My keys");
        CHECK(p.redo()); CHECK(hasPreset(p, "Daily") && p.activePreset == "Daily");
        // Saving the current keys as a preset is also undoable.
        CHECK(p.addActionToKey("foot", "F8", "AIM")); CHECK(p.saveCurrentAsPreset("Aim key")); CHECK(hasPreset(p, "Aim key"));
        CHECK(p.undo()); CHECK(!hasPreset(p, "Aim key")); CHECK(has(p.keyActions("foot", "F8", p.doc), "AIM")); CHECK(p.undo()); CHECK(!has(p.keyActions("foot", "F8", p.doc), "AIM"));
        CHECK(p.redo()); CHECK(p.redo()); CHECK(hasPreset(p, "Aim key") && has(p.keyActions("foot", "F8", p.doc), "AIM"));
        // Delete, undo and redo; and again so Daily is kept.
        CHECK(p.deletePreset("Daily")); CHECK(!hasPreset(p, "Daily")); CHECK(p.undo()); CHECK(hasPreset(p, "Daily")); CHECK(p.redo()); CHECK(!hasPreset(p, "Daily")); CHECK(p.undo()); CHECK(hasPreset(p, "Daily"));
        // Using a preset after unsaved edits backs up those on-screen keys first.
        CHECK(p.addActionToKey("foot", "F9", "SPRINT")); std::string beforeUse = p.doc.text(); size_t countBefore = p.store.backups().size();
        CHECK(p.usePreset("Daily")); CHECK(p.keyActions("foot", "F9", p.doc).empty()); CHECK(p.store.backups().size() > countBefore); CHECK(backupContains(p, beforeUse));
        CHECK(p.undo()); CHECK(has(p.keyActions("foot", "F9", p.doc), "SPRINT"));
        const fs::path presetFile = p.store.presetPath("Daily"), exportedPreset = dir / "preset-export.ini";
        CHECK(p.exportPreset("Daily", exportedPreset)); CHECK(slurp(exportedPreset) == slurp(presetFile));
    }

    // --- Import preview: filename, real key count, problems, Use now, Save as preset, Cancel/no change ---
    {
        const fs::path folder = dir / "imports" / "mods" / "ViceKeys";
        ViceEditor i; CHECK(i.openFolder(folder)); CHECK(i.doc.text() == Store::original().text());
        ViceEditor q; CHECK(q.openFolder(folder)); CHECK(q.addActionToKey("foot", "F6", "JUMP")); CHECK(q.addActionToKey("foot", "F7", "SPRINT")); CHECK(q.addActionToKey("foot", "F8", "AIM"));
        const fs::path importFile = dir / "night-run.ini"; CHECK(q.exportFile(importFile));
        ImportPreview pv = i.previewImport(importFile); CHECK(pv.valid); CHECK(pv.fileName == "night-run.ini"); CHECK(pv.changedKeys == 3); CHECK(pv.changedKeyNames.size() == 3); CHECK(pv.problems.empty());
        const std::string before = i.doc.text(); size_t backupsBefore = i.store.backups().size();
        CHECK(i.applyImport(pv, true, "Night Run")); CHECK(i.doc.text() == before); CHECK(hasPreset(i, "Night Run")); CHECK(!presetInUse(i, "Night Run"));
        CHECK(i.undo()); CHECK(!hasPreset(i, "Night Run")); CHECK(i.doc.text() == before);
        CHECK(i.applyImport(pv, true, "Night Run"));
        CHECK(i.applyImport(pv, false)); CHECK(has(i.keyActions("foot", "F6", i.doc), "JUMP") && has(i.keyActions("foot", "F7", i.doc), "SPRINT") && has(i.keyActions("foot", "F8", i.doc), "AIM"));
        CHECK(i.store.backups().size() > backupsBefore);
        CHECK(i.undo()); CHECK(i.doc.text() == before);
        CHECK(i.redo()); CHECK(has(i.keyActions("foot", "F6", i.doc), "JUMP"));
        // A broken file cannot be used, and preview lists every problem it found.
        const fs::path badFile = dir / "broken-import.ini"; put(badFile, "[foot]\nQQ = JUMP\nZ = NO_SUCH_ACTION\n");
        ImportPreview badPreview = i.previewImport(badFile); CHECK(!badPreview.valid); CHECK(badPreview.fileName == "broken-import.ini"); CHECK(badPreview.changedKeys == 0); CHECK(badPreview.problems.size() >= 2);
        std::string beforeBad = i.doc.text(); CHECK(!i.applyImport(badPreview, false)); CHECK(i.doc.text() == beforeBad); CHECK(!i.applyImport(badPreview, true, "Should not exist")); CHECK(!hasPreset(i, "Should not exist"));
        // A valid file that already matches the current keys says zero keys will change.
        const fs::path sameFile = dir / "same.ini"; CHECK(i.exportFile(sameFile)); ImportPreview samePreview = i.previewImport(sameFile); CHECK(samePreview.valid && samePreview.changedKeys == 0);
        CHECK(i.applyImport(samePreview, true, "Same keys")); CHECK(presetInUse(i, "Same keys")); CHECK(i.undo()); CHECK(!hasPreset(i, "Same keys"));
    }

    // --- Mouse settings: values, clamping, save, and undo/redo ---
    {
        ViceEditor m; CHECK(m.openFolder(dir / "mouse" / "mods" / "ViceKeys"));
        CHECK(m.numberOption("mouse_sensitivity", 0) == 8.0); CHECK(m.numberOption("mouse_aim_sensitivity", 0) == 5.0); CHECK(m.optionValue("invert_y", "off") == "off");
        CHECK(m.setMouseSensitivity(false, 12.5)); CHECK(m.optionValue("mouse_sensitivity", "") == "12.5"); CHECK(m.undo()); CHECK(m.optionValue("mouse_sensitivity", "") == "8.0");
        CHECK(m.redo()); CHECK(m.optionValue("mouse_sensitivity", "") == "12.5");
        CHECK(m.setMouseSensitivity(true, 3.5)); CHECK(m.optionValue("mouse_aim_sensitivity", "") == "3.5");
        CHECK(m.setInvertY(true)); CHECK(m.optionValue("invert_y", "") == "on");
        CHECK(m.setMouseSensitivity(false, 0.01)); CHECK(m.optionValue("mouse_sensitivity", "") == "0.1");
        CHECK(m.setMouseSensitivity(false, 500)); CHECK(m.optionValue("mouse_sensitivity", "") == "100.0");
        CHECK(m.unsaved()); CHECK(m.save()); CHECK(slurp(m.store.ini).find("mouse_sensitivity = 100.0") != std::string::npos); CHECK(slurp(m.store.ini).find("mouse_aim_sensitivity = 3.5") != std::string::npos); CHECK(slurp(m.store.ini).find("invert_y = on") != std::string::npos);
        CHECK(m.doc.text().find("mouse_sensitivity = 100.0") != std::string::npos);
        CHECK(m.undo()); CHECK(m.optionValue("mouse_sensitivity", "") == "0.1"); CHECK(m.undo()); CHECK(m.optionValue("mouse_sensitivity", "") == "12.5");
        CHECK(m.undo()); CHECK(m.optionValue("invert_y", "") == "off"); CHECK(m.undo()); CHECK(m.optionValue("mouse_aim_sensitivity", "") == "5.0");
        CHECK(m.undo()); CHECK(m.optionValue("mouse_sensitivity", "") == "8.0"); CHECK(!m.undo());
        CHECK(m.redo()); CHECK(m.optionValue("mouse_sensitivity", "") == "12.5");
        CHECK(!m.setMouseSensitivity(false, m.numberOption("mouse_sensitivity", 8.0))); // nothing changed, no extra undo entry
    }

    printf("%d editor checks passed, %d failed\n", good, bad);
    return bad ? 1 : 0;
}
