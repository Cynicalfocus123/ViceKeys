// The window: a map of the keyboard and mouse, what every key does, and presets. GPL-3.0.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include "store.hpp"

struct Canvas {   // places and sizes are parts of the screen, as ViceHook's drawing functions take them
    std::function<void(float x, float y, float w, float h, uint32_t rgba, float radius)> box;
    std::function<void(const char* t, float x, float y, float size, uint32_t rgba, int align, int font)> text;   // font 0 regular, 1 semibold, 2 headings
    std::function<float(const char* t, float size, int font)> width;
    std::function<void(float x, float y, float w, float h)> clip;
    std::function<void()> unclip;
    std::function<std::string()> clipboard;
};
struct KeyPress { std::string key, text; bool ctrl = false; };   // key: as vicekeys.ini names it
struct Input { float x = 0, y = 0; bool click = false, held = false; int wheel = 0; std::vector<KeyPress> keys; };

struct UI {
    Store store;
    std::string openKey = "Minus";
    bool play = true; std::string status;                       // ViceKeys plays the keys; what it says about that
    std::vector<std::string> done;                              // for the log
    bool wantsClose = false, dirty = true;
    void start(const std::filesystem::path& folder);
    void show(const std::string& state);                        // "" keeps the state shown last
    void poll();                                                // vicekeys.ini changed by something else
    void frame(Canvas& c, const Input& in, float sw, float sh);  // draws once and acts on IN

    // for the tests
    core::Doc doc;
    std::string stateId = "foot", sel = "R", message;
    enum Mode { Look, Moving, MovingRow, Placing } mode = Look;
    enum Dialog { None, AddDlg, SaveDlg, RenameDlg, ImportDlg, DeleteDlg, RestoreDlg, IssuesDlg, OpenKeyDlg, SwapDlg, TakeDlg, ResetDlg, WrongDlg } dialog = None;
    int colours = 0;
    bool settings = false, loaded = false;
    bool unsaved() const { return loaded && doc.text() != savedText; }

private:
    core::Doc original;
    std::string savedText, preset, field, query, about, target;
    std::vector<std::string> undo, redo;
    std::vector<core::View> views, before;
    std::vector<core::Issue> found;
    std::vector<core::Row> rows, moving;
    std::unique_ptr<core::Model> model;
    std::vector<Store::File> files, shelf;
    size_t backupCount = 0;
    std::map<std::string, float> scroll;
    long long seen = 0;
    bool good = true, live = true;
    // this frame
    Canvas* cv = nullptr; const Input* in = nullptr; float sw = 1, sh = 1, unit = 1, left = 0, top = 0, mx = 0, my = 0;
    std::map<std::string, float> widths; float widthsFor = 0;
    float cx = 0, cy = 0, cw = 1e9f, ch = 1e9f;                 // the clip, for the mouse too

    void refresh();
    void say(const std::string& t, bool ok = true);
    void change(const core::Edit& e, const std::string& done);
    bool saveNow();
    void take(const std::string& text, const std::string& name);
    bool bring(const std::filesystem::path& at); std::vector<std::string> wrong;
    void press(const std::string& key);
    void moveTo(const std::string& from, const std::string& to, bool asked = false);
    void grab(); void drop();                                   // drag and drop
    std::string keyWith(const std::string& action, core::Row& row) const;   // the key that has an action in this state
    core::Words placing; std::string placingName, swapFrom, swapTo, takeAction, takeFrom; core::Row takeRow{};
    std::string dragFrom, under; core::Row dragRow{}; bool dragOne = false, dragging = false, overBin = false, odd = false; float downX = 0, downY = 0;
    void step(bool back);
    const core::View& view() const;
    void box(float x, float y, float w, float h, uint32_t c, float r = 0);
    void frameBox(float x, float y, float w, float h, uint32_t line, uint32_t fill, float r, float t = 1);
    float width(const std::string& t, float size, int f);
    void write(const std::string& t, float x, float base, float size, uint32_t c, int f = 0, int align = 0);
    std::string fit(const std::string& t, float room, float size, int f);
    std::vector<std::string> wrap(const std::string& t, float room, float size, int f, bool& whole);
    bool over(float x, float y, float w, float h) const;
    bool hit(float x, float y, float w, float h) const;
    bool button(const std::string& t, float x, float y, float w, float h = 34, int look = 0, bool on = true);
    void clip(float x, float y, float w, float h);
    void unclip();
    float scroller(const std::string& id, float x, float y, float w, float h, float content);
    void textField(const std::string& hint, float x, float y, float w, std::string& v, bool active, bool english = false);
    void keycap(const std::string& name, const std::string& cap, float x, float y, float w, float h);
    struct Hit { std::string label, key, state; int cat, rank; core::Words words; }; std::vector<Hit> hits; std::set<std::string> matched;   // the search
    void search();
    void header(); void board(); void keyPanel(); void actionPanel(); void shelfPanel(); void settingsPage(); void dialogs();
};
