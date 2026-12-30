// mods\ViceKeys\vicekeys.ini: read, saved with a backup first, read again when it changes on disk. GPL-3.0.
// One action has one key, one key has one action. An action without a key stays in the file as "none = ACTION".
#pragma once
#include <filesystem>
#include <string>
#include <vector>

struct Action { std::string id, label, usual; };   // usual: the key Reset gives it
struct Settings {
    std::vector<Action> actions = {{"LOOK_BEHIND", "Look behind", "Enter"}};
    std::string openKey = "Minus", error;
    std::vector<std::string> notes;                 // what was wrong in the file: nothing is dropped without a word
    void open(const std::filesystem::path& folder);
    void load();
    std::string keyOf(const std::string& action) const;          // "" when it has none
    const Action* on(const std::string& key) const;              // the action on a key, or null
    const Action* find(const std::string& action) const;
    // Each of these saves at once and can be undone. False: nothing changed, error says why.
    bool put(const std::string& action, const std::string& key);  // whatever is on KEY goes to the action's old key: a swap
    bool remove(const std::string& action) { return change(action, ""); }
    bool undo();
    bool canUndo() const { return !past.empty(); }
    const char* refuses(const std::string& key) const;            // why a key can't be used, or null
    bool changedOnDisk();
private:
    std::vector<std::string> keyFor;                // beside actions
    std::vector<std::vector<std::string>> past;
    std::filesystem::path dir, ini; std::filesystem::file_time_type at{};
    bool change(const std::string& action, const std::string& key);
    bool keep(const std::vector<std::string>& next, bool remember);
    bool save();
};
