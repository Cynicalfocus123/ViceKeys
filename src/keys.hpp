// Every key and mouse button: its name in vicekeys.ini, its label, and how Windows reports it. GPL-3.0.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace keys {
struct Key { const char *name, *label; int vk; };
extern const std::vector<Key> TABLE;
// The name of the key behind a key message; "" for what isn't a key (pad buttons, a bare Shift with no side).
// It doesn't depend on NumLock or on the language Windows types in. A key the table lacks is "SC.." after its scan code.
std::string identify(int vk, int scan, bool extended);
std::string canonical(const std::string& name);   // as the table writes it; "" when there is no such key
std::string label(const std::string& name);
int vkOf(const std::string& name);                 // 0 for the wheel and for SC.. keys
bool isMouse(const std::string& name);
enum class Host { Darner, Larp, Other };              // Larp: larp and its family, VODKA too
extern Host host;
const char* usedBy(const std::string& name);       // another program that answers to the key, or null

// Which keys are down. The key messages come in through message(), the rest is asked for once a frame.
class Tracker {
public:
    std::function<bool(int)> polled;               // ViceHook's keyIsDown
    void message(int vk, int scan, bool extended, bool up, uint64_t now);
    void frame(uint64_t now, int wheelTotal, bool inFront);
    bool down(const std::string& name) const { return held.count(name) || pulses.count(name); }
    std::set<std::string> all() const;
    std::vector<std::string> pressed;              // new presses since the last take()
    std::vector<std::string> take() { auto p = pressed; pressed.clear(); return p; }
    int arrivedAs(const std::string& name) const { auto i = held.find(name); return i == held.end() ? 0 : i->second.vk; }
private:
    struct Hold { int vk = 0, missed = 0; bool asked = false; };
    std::map<std::string, Hold> held;
    std::map<std::string, uint64_t> pulses;        // wheel notches and keys Windows only reports as let go
    int wheel = 0; bool wheelKnown = false;
    void press(const std::string& name, Hold h);
};

// "Press the new key": the first fresh press wins. Keys already held don't count.
class Capture {
public:
    enum State { Off, Waiting, Got, Cancelled } state = Off;
    std::string key;
    void start(const Tracker& t, uint64_t now);
    void frame(Tracker& t, uint64_t now);
private:
    uint64_t since = 0, at = 0;
};
}  // namespace keys
