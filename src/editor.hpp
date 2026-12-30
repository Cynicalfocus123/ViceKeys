// ViceKeys.exe editor state: grouped actions, multi-key editing, undo/redo, validation and files. GPL-3.0.
#pragma once
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "store.hpp"

struct ActionView {
    std::string group, name, label, description, from;   // from: the list an action is borrowed from, "" for the list's own
    std::vector<std::string> keys;
};
struct GroupView {
    std::string id, title, section, stateId, note;
    std::vector<ActionView> actions;
};
struct SearchHit { std::string group, action, label, keys; };
struct PresetView {
    std::string name;
    bool inUse = false, modified = false;
};
struct ImportPreview {
    std::filesystem::path file;
    std::string fileName;
    bool valid = false;
    int changedKeys = 0;
    std::vector<std::string> changedKeyNames, problems;
    core::Doc doc;
};

class ViceEditor {
public:
    Store store;
    core::Doc doc;
    std::string message, group = "foot", selected, query;
    std::string selectedKey = "Space", activePreset;
    bool good = true, loaded = false, capturing = false;
    std::string dupKey, dupAction, dupGroup;
    std::vector<std::string> dupWith;
    std::map<std::string, int> scroll;
    std::vector<GroupView> views;
    std::vector<SearchHit> searchResults;
    std::vector<PresetView> presetViews;

    bool openFolder(const std::filesystem::path& folder);
    bool reload();                         // reread vicekeys.ini from disk
    void refresh();                        // rebuild groups, labels and keys from doc
    bool unsaved() const { return loaded && doc.text() != savedText; }
    bool canUndo() const { return !undoStack.empty(); }
    bool canRedo() const { return !redoStack.empty(); }
    const GroupView* currentGroup() const;
    const ActionView* selectedAction() const;
    std::string currentGroupTitle() const;
    static std::vector<std::string> groupIds();
    std::string actionLabel(const std::string& action) const;
    std::string actionDescription(const std::string& action) const;

    bool selectGroup(const std::string& id);
    bool selectAction(const std::string& action);
    void setQuery(const std::string& q);
    std::vector<SearchHit> search(const std::string& q) const;
    void selectSearchHit(const SearchHit& hit);

    bool startCapture();
    void cancelCapture();
    enum AddResult { Added, Duplicate, AlreadyThere, InvalidKey, AddFailed };
    AddResult pressKey(const std::string& key);
    AddResult addKey(const std::string& action, const std::string& key);   // from tests
    bool resolveDuplicate(bool replace);
    bool removeKey(const std::string& action, const std::string& key);
    bool resetAction(const std::string& action);
    bool resetAll();
    bool undo();
    bool redo();
    bool save();
    bool saveAs(const std::filesystem::path& file);
    bool exportFile(const std::filesystem::path& file);
    bool checkImport(const std::filesystem::path& file, core::Doc& out, std::string& error) const;
    bool importFile(const std::filesystem::path& file);
    ImportPreview previewImport(const std::filesystem::path& file) const;
    bool applyImport(const ImportPreview& preview, bool asPreset, const std::string& presetName = "");
    bool chooseFolder(const std::filesystem::path& folder);

    // Keys view: every action on one key in one group.
    static bool partOfControl(const std::string& action);       // a raw action that a row like "Reverse" stands for
    static int commonRank(const std::string& action);          // 0..10 common, -1 Advanced (also unnamed)
    const ActionView* findAction(const std::string& group, const std::string& action) const;
    std::vector<std::string> keyActions(const std::string& g, const std::string& key, const core::Doc& d) const;
    std::vector<const ActionView*> currentKeyActions() const;
    bool selectKey(const std::string& key);
    bool addActionToKey(const std::string& g, const std::string& key, const std::string& action);
    bool removeActionFromKey(const std::string& g, const std::string& key, const std::string& action);
    bool moveKeyTo(const std::string& g, const std::string& from, const std::string& to);
    bool unbindKey(const std::string& g, const std::string& key);
    bool resetKey(const std::string& g, const std::string& key);
    bool keyDiffersFromDefault(const std::string& g, const std::string& key) const;

    // Presets. Use backs up the current keys first. All of these can be undone.
    bool usePreset(const std::string& name);
    bool saveCurrentAsPreset(const std::string& name);
    bool renamePreset(const std::string& from, const std::string& to);
    bool deletePreset(const std::string& name);
    bool exportPreset(const std::string& name, const std::filesystem::path& file);
    std::string suggestedPresetName() const;

    // Mouse settings, stored in [options] of vicekeys.ini and covered by undo.
    std::string optionValue(const std::string& key, const std::string& fallback) const;
    double numberOption(const std::string& key, double fallback) const;
    struct MouseNumber { const char *option, *name; double usual, slider, step; };   // what the Mouse settings page changes
    static const MouseNumber& mouseNumber(int which);   // 0 looking, 1 aiming, 2 up / down next to left / right
    bool setMouseSensitivity(int which, double value);
    bool setInvertY(bool on);

private:
    struct Snapshot {
        std::string text, activePreset;
        std::vector<std::pair<std::string, std::string>> presets;
    };
    core::Doc original;
    std::string savedText, savedQuery;
    std::vector<Snapshot> undoStack, redoStack;
    std::filesystem::path folder;

    void say(const std::string& text, bool ok = true);
    bool applyDoc(const core::Doc& next, const std::string& done, bool snapshot = true);
    bool pushSnapshot();
    Snapshot snapshot() const;
    void remember(const Snapshot& before);
    bool restore(const Snapshot& before);
    bool restorePresets(const Snapshot& before);
    void rebuildPresetViews();
    bool addActionRaw(const std::string& g, const std::string& key, const std::string& action, core::Doc& d, std::string& error) const;
    bool removeActionRaw(const std::string& g, const std::string& key, const std::string& action, core::Doc& d) const;
    int countChangedKeys(const core::Doc& before, const core::Doc& after, std::vector<std::string>* names) const;
    bool storePreset(const std::string& name, const std::string& text, bool markActive);
    bool removeKeyRaw(const std::string& g, const std::string& action, const std::string& key, core::Doc& d);
    std::map<std::string, std::set<std::string>> keysForGroup(const core::Doc& d, const std::string& g) const;       // the rows of the window
    std::map<std::string, std::set<std::string>> rawKeysForGroup(const core::Doc& d, const std::string& g) const;    // the game's own actions
    std::map<std::string, std::set<std::string>> borrowedKeys(const core::Doc& d, const std::string& g) const;      // keys the player gave to actions of other lists
    const std::map<std::string, std::string>& everyAction() const;   // every button of the game, with the list it belongs to
    std::set<std::string> actionsForGroup(const core::Doc& d, const std::string& g) const;
    std::set<std::string> actionsForGroup(const std::map<std::string, std::set<std::string>>& keys, const std::string& g) const;
    const std::map<std::string, std::set<std::string>>& usualKeys(const std::string& g) const;
    const std::set<std::string>& otherActions() const;
    std::set<std::string> defaultActions(const std::string& g) const;
    std::string groupSection(const std::string& g) const;
    const char* groupState(const std::string& g) const;
};
