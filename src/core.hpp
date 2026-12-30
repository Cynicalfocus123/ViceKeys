// The key layout (vicekeys.ini): reading, what each key does, and edits that keep every other line as it was.
// Ported to C++ from the truekeys installer's editor (github.com/ClearW0lf / FiveNine truekeys, GPL-3.0). GPL-3.0.
#pragma once
#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace core {
using std::string;
using Words = std::vector<string>;

enum Cat { Move, Act, Combat, Vehicle, Camera, Menu, Other };
struct Action { const char *name, *label; int cat; const char *context, *purpose; int control; };  // control 3: no control in the game
struct ControlDef { const char* id; int cat; std::vector<const char*> words; const char* required; };
struct State { const char *id, *label, *group; std::vector<const char*> sections, classes; const char* note; bool exempt; };
extern const std::vector<Action> ACTIONS;
extern const std::vector<ControlDef> CONTROLS;
extern const std::vector<State> STATES;
const State* state(const string& id);
const Action* findAction(const string& name);

string upper(string s);
string canonKey(const string& name);  // "" when the game wouldn't know it
bool internalKey(const string& k);    // F13 to F24: no keyboard has them, truekeys uses them as slots
string keyLabel(const string& k);

struct Line {
    enum Kind { Blank, Comment, Section, Bind, Bad } kind = Blank;
    string raw, eol;
    string name, parent; bool hasParent = false;          // Section
    string indent, key, padKey, padEq, value, padTail, comment; Words words;  // Bind
};
struct Range { string name, parent; bool hasParent; int header, start, end; };
struct Doc {
    std::vector<Line> lines;
    string eol = "\n";
    static Doc parse(const string& text);
    string text() const;
    std::vector<Range> sections() const;
    void edit(int i, const string* key, const string* value);
    void insert(int at, const Words& raws);
    void remove(std::vector<int> idx);
};
string bindLine(const string& key, const string& value);

struct Bind { int idx; string key; Words words; };
struct Native { int idx; string key; Words words; string ctx; bool generated; };
struct Sec { string name, parent; bool hasParent; int header; std::vector<Bind> binds; };
struct Opt { int idx; string value; };
struct Model {
    std::vector<Sec> sections;
    std::vector<Native> native;
    std::map<string, Opt> options, mouse;
    std::map<string, Words> groups;
    std::vector<string> issues;
    explicit Model(const Doc& d);
    const Sec* section(const string& n) const;
    Words chain(const string& name) const;
    bool parentBinds(const string& section, const string& key) const;
    Words expand(const Words& w, int depth = 0) const;
};

enum Src { SNative, SSection, SOption };
struct Control {
    string id, label; int cat; Src src; Words words; std::vector<int> lines; string section;
    bool inherited = false, blocked = false, generated = false, internalAlias = false, alias = false, curated = false;
};
struct View { const State* st; std::map<string, std::vector<Control>> keys; };
View stateView(const Model& m, const State& s);
const Control* primary(const std::vector<Control>& slot);
int extraCount(const std::vector<Control>& slot);
string otherUse(const Model& m, const string& key);   // what a native key does in any state
string slotSig(const View& v, const string& key);

struct Row { enum Kind { Action, Group, Also, Note, Blocked } kind; string text, action, when; Words words, members; Src src; string section, hidden, option; bool inherited = false; int cat = Other; };
std::vector<Row> keyRows(const Model& m, const std::vector<Control>& slot);

struct Issue { string state, key, text; };
std::vector<Issue> issues(const Model& m, const std::vector<View>& views);

string prettify(const string& word);
int categoryOf(const string& action);

bool countsIn(const string& state, const string& key, const string& action);   // false: a [native] action the key doesn't have in this state

struct Edit { Doc doc; Words notes; string error; };
Edit addAction(const Doc& d, const string& st, const string& key, const string& action);
Edit swapKeys(const Doc& d, const string& st, const string& a, const string& b);
Edit clearKey(const Doc& d, const string& st, const string& key);
Edit resetKey(const Doc& d, const Doc& def, const string& st, const string& key);
Edit removeRow(const Doc& d, const string& st, const string& key, const Row& r);
Edit moveRow(const Doc& d, const string& st, const string& key, const Row& r, const string& to);
Edit setOption(const Doc& d, const string& section, const string& key, const string& value);

Edit complete(const Doc& mine, const Doc& def);           // a key file someone made: only some lines are enough, DEF has the rest. notes: lines that can't be used
string whyNotKeyFile(const string& text);                 // "" when TEXT is a key layout
}  // namespace core
