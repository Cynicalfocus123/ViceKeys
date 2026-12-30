// Turns the keys that are down into the game's own actions, as the key layout says. No game calls in here. GPL-3.0.
#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "core.hpp"

class Engine {
public:
    struct Now { std::string state = "foot"; bool gun = true; };
    struct Out { std::map<std::string, float> actions; std::vector<std::string> weapons; std::set<std::string> nativeKeys; };   // weapons: "3", "next", "prev"; nativeKeys are [native] keys to press in the game
    void load(const core::Model& m);
    Out step(const std::set<std::string>& down, const Now& at, uint64_t now);
    void letGo() { keys.clear(); toggles.clear(); layers.clear(); }
    bool uses(const std::string& key) const;       // the key does something in the state of the last step
    static bool can(const std::string& word);      // false for what ViceKeys can't do yet
private:
    using Words = core::Words;
    struct Section { std::map<std::string, Words> keys; std::vector<std::string> chain; };
    struct Press { Words own, native; uint64_t at = 0, up = 0; };
    std::map<std::string, Section> sections; std::map<std::string, Words> native, groups; std::string aimKey; int tapMs = 120, holdMs = 220;
    std::map<std::string, Press> keys; std::set<std::string> toggles; std::vector<std::string> layers, order; Now last;
    const Words* find(const std::string& key, std::string* section = nullptr) const;
    void arrange(const std::set<std::string>& down);
    void run(const std::string& word, float value, Out& o, std::map<std::string, float>& mine, std::vector<std::string>& next, int depth);
    bool active(std::string& word, const Press& p, const std::string& key, uint64_t now, bool fresh);
};
