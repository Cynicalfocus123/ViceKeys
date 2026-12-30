// The key window: a picture of the keyboard and mouse. Drag a key's action to another key, press a new key, set, delete, undo. GPL-3.0.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "keys.hpp"
#include "settings.hpp"

struct Canvas {   // places and sizes are parts of the screen, as ViceHook's drawing functions take them
    std::function<void(float x, float y, float w, float h, uint32_t rgba, float radius, float line)> box;   // line 0: filled
    std::function<void(const char* t, float x, float y, float size, uint32_t rgba, int align, int font)> text;
    std::function<float(const char* t, float size, int font)> width;
};
struct Pointer { float x = 0, y = 0; bool held = false; };   // 0..1 of the screen; held: the left button

struct Window {
    Settings* set = nullptr;
    bool isOpen = false;
    std::string selected, message = "Drag a colored key onto another key to move it.";
    bool good = true;
    std::vector<std::string> done;                             // for the log
    void open(const Pointer& p) { isOpen = true; wasHeld = p.held; pressed.clear(); dragging.clear(); askKey.clear(); }
    void frame(Canvas& c, const Pointer& p, keys::Tracker& t, uint64_t now, float w, float h);
    bool picking() const { return capture.state == keys::Capture::Waiting; }
    // where a key is on the screen (0..1), for the tests; false when the picture doesn't have it
    static bool place(const std::string& key, float w, float h, float& x, float& y);
private:
    keys::Capture capture; std::string moving;                 // the action a key press is for
    std::string dragging, pressed, askKey, askAction; float px = 0, py = 0; bool wasHeld = false, swallow = false;
    Canvas* cv = nullptr; float sw = 1, sh = 1, unit = 1, left = 0, top = 0, mx = 0, my = 0; bool click = false, over = false;
    bool in(float x, float y, float w, float h) const { return mx >= x && my >= y && mx < x + w && my < y + h; }
    void box(float x, float y, float w, float h, uint32_t c, float r = 8, float line = 0);
    void text(const std::string& t, float x, float y, float size, uint32_t c, int align = 0, int font = 0, float most = 0);
    bool button(const std::string& t, float x, float y, float w, bool on = true, bool strong = false);
    void say(const std::string& t, bool ok = true) { message = t; good = ok; done.push_back(t); }
    void put(const std::string& action, const std::string& key, bool asked = false);
    void remove(const std::string& action);
};
