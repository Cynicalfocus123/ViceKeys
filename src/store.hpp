// The files in mods\ViceKeys: the key layout, presets, backups, settings. GPL-3.0.
#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "core.hpp"

struct Store {
    using path = std::filesystem::path;
    path ini, dir;                              // vicekeys.ini, and its folder
    std::string error, note;                    // why the last call failed; what open() had to do
    struct File { std::string name; path at; };

    void open(const path& folder);              // makes vicekeys.ini when it isn't there
    bool load(core::Doc& out);
    bool save(const core::Doc& d);              // a backup first
    long long stamp() const;                    // changes when vicekeys.ini does
    static core::Doc original();                // the layout ViceKeys comes with

    std::vector<File> presets() const, backups() const, importable() const;
    std::string exportKeys(const std::string& name, const std::string& text);   // to Documents\ViceKeys, with a list of every action; the path, or ""
    bool savePreset(const std::string& name, const std::string& text);
    bool renamePreset(const std::string& from, const std::string& to);
    bool deletePreset(const std::string& name);
    path presetPath(const std::string& name) const;
    std::string setting(const std::string& key, const std::string& fallback) const;
    void setSetting(const std::string& key, const std::string& value);

    static bool read(const path& p, std::string& out);
    bool write(const path& p, const std::string& text);
    static std::string cleanName(std::string name);
    static std::string utf8(const path& p);
};
