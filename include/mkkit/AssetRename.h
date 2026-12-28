#pragma once

// "Used in" and "Rename or move" of an asset, the same window in every app (mkcontract/References.h): where the project names it, and a new
// path that is written in all these places at once. Needs mkcontract 0.19.0; without it a host's kit has no AssetRename.
#include <mkcontract/References.h>

#include <string>

namespace mkkit {

class AssetRename {
public:
    // asset: its path under assets ("models/tree.glb"), or a folder
    void openUses(const std::string& project, const std::string& asset);
    void openRename(const std::string& project, const std::string& asset);
    bool isOpen() const { return m_open; }

    struct Result {
        enum class Kind {
            None,
            Renamed, // done says what moved and which files were written: read the open ones again
            Open,    // a use was double-clicked: use says which
        } kind = Kind::None;
        mkcontract::AssetRename done;
        mkcontract::AssetUse use;
    };
    // Every frame. unsaved: the app has unsaved work, which a rename on disk would go past, so it has to be saved first
    Result draw(bool unsaved, bool iconFont);

    // Takes the newest rename of the project back. "" or why not, for a notice. done as in Result
    static std::string undo(const std::string& project, mkcontract::AssetRename& done);
    // "Renamed a -> b in 5 places", for a notice
    static std::string sentence(const mkcontract::AssetRename& done);

private:
    void open(const std::string& project, const std::string& asset, bool rename);
    void look(); // reads the project
    bool m_open = false, m_rename = false, m_focus = false, m_anyway = false;
    double m_changed = -1.0; // when the path was typed last; < 0: m_plan is about it
    char m_to[512] = {};
    std::string m_project, m_asset, m_error;
    std::vector<mkcontract::AssetUse> m_uses;
    mkcontract::AssetRename m_plan;
};

} // namespace mkkit
