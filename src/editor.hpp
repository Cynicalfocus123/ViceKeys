// ViceKeys.exe editor state: grouped actions, multi-key editing, undo/redo, validation and files. GPL-3.0.
#pragma once
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "store.hpp"

struct ActionView {
    std::string group, name, label, description;
    std::vector<std::string> keys;
};
struct GroupView {
    std::string id, title, section, stateId, note;
    std::vector<ActionView> actions;
};
struct SearchHit { std::string group, action, label, keys; };

class ViceEditor {
public:
    Store store;
    core::Doc doc;
    std::string message, group = "foot", selected, query;
    bool good = true, loaded = false, capturing = false;
    std::string dupKey, dupAction, dupGroup;
    std::vector<std::string> dupWith;
    std::map<std::string, int> scroll;
    std::vector<GroupView> views;
    std::vector<SearchHit> searchResults;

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
    bool chooseFolder(const std::filesystem::path& folder);

private:
    core::Doc original;
    std::string savedText, savedQuery;
    std::vector<std::string> undoStack, redoStack;
    std::filesystem::path folder;
    std::vector<std::string> undoSnapshot, redoSnapshot;   // unused; kept simple below

    void say(const std::string& text, bool ok = true);
    bool applyDoc(const core::Doc& next, const std::string& done, bool snapshot = true);
    bool pushSnapshot();
    bool removeKeyRaw(const std::string& g, const std::string& action, const std::string& key, core::Doc& d);
    std::map<std::string, std::set<std::string>> keysForGroup(const core::Doc& d, const std::string& g) const;
    std::set<std::string> actionsForGroup(const core::Doc& d, const std::string& g) const;
    std::set<std::string> defaultActions(const std::string& g) const;
    std::string groupSection(const std::string& g) const;
    const char* groupState(const std::string& g) const;
};
