#pragma once

// The screen of __Name__: a list of items and the selected one, in docked panels. Replace the items with your document; keep
// the shape (engine docs/TOOL_DESIGN.md section 6): actions in the command table, undo as snapshots, notices for what
// happened, search and an empty state in every list.
#include <mkkit/Shell.h>
#include <mkkit/Status.h>
#include <mkkit/UndoStack.h>

#include <string>
#include <vector>

namespace __name__ {

class App {
public:
    bool iconFont = false;        // the icon font merged into the UI font (mkkit/Fonts.h)
    std::string languageOverride; // --lang: used instead of the suite language, which isn't followed then

    // userDir: where the user's shortcuts are kept (empty: nothing is read or written)
    void init(const std::string& userDir);
    mkkit::Shell& shell() { return m_shell; } // command line --command, --palette
    void frame();
    bool wantsQuit() const { return m_quit; }

private:
    void buildCommands(const std::string& userDir);
    std::string panelTitle(const char* glyph, const char* name) const;
    void layoutDocks(unsigned dockspace);
    void drawMenu();
    void drawList();
    void drawItem();
    void newItem();
    void deleteItem();
    void undo(bool redo);
    bool selected() const { return m_selected >= 0 && m_selected < static_cast<int>(m_items.size()); }

    mkkit::Shell m_shell;
    mkkit::Notices m_notices;
    mkkit::History<std::vector<std::string>> m_history;
    std::vector<std::string> m_items;
    int m_selected = -1;
    int m_next = 1;
    char m_search[64] = {};
    bool m_focusSearch = false, m_listFocused = false;
    bool m_layoutDone = false;
    bool m_quit = false;
};

} // namespace __name__
