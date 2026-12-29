#include "App.h"
#include "Strings.h"

#include <mkkit/Controls.h>
#include <mkkit/Form.h>
#include <mkkit/FuzzyMatch.h>
#include <mkkit/Language.h>

#include <imgui.h>
#include <imgui_internal.h> // DockBuilder

#include <algorithm>
#include <cstdio>
#include <utility>

namespace __name__ {
namespace form = mktool::form;
namespace {

// Glyphs from engine docs/TOOL_DESIGN.md section 2 (Fluent UI System Icons, names in comments)
constexpr const char* kIconAdd = "\xEF\x84\x89";       // add
constexpr const char* kIconRemove = "\xEE\xAF\x90";    // subtract
constexpr const char* kIconList = "\xEF\x9E\xAE";      // text_bullet_list_tree
constexpr const char* kIconInspector = "\xEE\xA2\xBD"; // panel_right

} // namespace

void App::init(const std::string& userDir) {
    mkkit::loadLanguage();
    if (!languageOverride.empty()) setLanguage(languageOverride);
    buildCommands(userDir);
}

void App::buildCommands(const std::string& userDir) {
    const auto item = [this] { return selected(); };
    using namespace mkkit::keys;
    // Help > Manual opens this page of MealKit-Docs, at the label `section`; a panel can have a place of its own (Shell.h)
    m_shell.help = {.page = "manual/tools.html", .section = "__name__", .panels = {}, .about = "__Name__ " __NAME___VERSION};
    m_shell.setup(&tr, userDir, iconFont, {
        {.name = trn("Quit"), .run = [this] { m_quit = true; }, .section = trn("File")},
        {.name = trn("Undo"), .chord = kUndo, .enabled = [this] { return m_history.canStep(true); }, .run = [this] { undo(false); },
         .section = trn("Edit"), .flags = mkkit::kRepeat},
        {.name = trn("Redo"), .chord = kRedo, .chord2 = kRedoAlt, .enabled = [this] { return m_history.canStep(false); },
         .run = [this] { undo(true); }, .section = trn("Edit"), .flags = mkkit::kRepeat},
        {.name = trn("New item"), .chord = kNew, .run = [this] { newItem(); }, .section = trn("Edit")},
        {.name = trn("Delete item"), .chord = kDelete, .enabled = item, .run = [this] { deleteItem(); }, .section = trn("Edit"),
         .keysApply = [this] { return m_listFocused; }},
        {.name = trn("Search"), .chord = kFind,
         .run = [this] {
             m_shell.dock.show("Items");
             m_focusSearch = true;
         },
         .section = trn("Edit"), .flags = mkkit::kWhileTyping},
        {.name = trn("Items"), .run = [this] { m_shell.dock.show("Items"); }, .section = trn("View")},
        {.name = trn("Item"), .run = [this] { m_shell.dock.show("Item"); }, .section = trn("View")},
    });
}

void App::frame() {
    if (languageOverride.empty()) mkkit::followLanguage(); // MkManager or another Mk tool changed the suite language
    // The palette finds the commands and the items
    m_shell.frame([this](const char* query, const mkkit::Palette::Add& add) {
        for (int i = 0; i < static_cast<int>(m_items.size()); ++i) {
            const std::string& name = m_items[static_cast<size_t>(i)];
            add(name, tr("Item"), [this, i] { m_selected = i; }, mkkit::fuzzyScore(name, query));
        }
    });
    drawMenu();
    const ImGuiID dockspace = m_shell.dock.overViewport(0, ImGuiDockNodeFlags_PassthruCentralNode);
    if (!m_layoutDone) layoutDocks(dockspace);
    drawList();
    drawItem();
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float gap = 12.0f * form::dpi();
    m_notices.drawToast(ImVec2(vp->WorkPos.x + vp->WorkSize.x - gap, vp->WorkPos.y + vp->WorkSize.y - gap), iconFont);
}

void App::layoutDocks(unsigned dockspace) {
    m_layoutDone = true;
    if (ImGui::DockBuilderGetNode(dockspace) && ImGui::DockBuilderGetNode(dockspace)->IsSplitNode() &&
        ImGui::FindWindowSettingsByID(ImHashStr("###Items")))
        return; // imgui.ini has a layout
    m_shell.dock.reset(); // a maximized panel goes back into the new layout
    m_shell.dock.openAll();
    ImGui::DockBuilderRemoveNode(dockspace);
    ImGui::DockBuilderAddNode(dockspace, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspace, ImGui::GetMainViewport()->WorkSize);
    ImGuiID rest = dockspace;
    const ImGuiID left = ImGui::DockBuilderSplitNode(rest, ImGuiDir_Left, 0.3f, nullptr, &rest);
    ImGui::DockBuilderDockWindow("###Items", left);
    ImGui::DockBuilderDockWindow("###Item", rest);
    ImGui::DockBuilderFinish(dockspace);
}

std::string App::panelTitle(const char* glyph, const char* name) const {
    return mkkit::panelTitle(iconFont ? glyph : nullptr, tr(name), name);
}

void App::drawMenu() {
    if (!ImGui::BeginMainMenuBar()) return;
    mkkit::Commands& c = m_shell.commands;
    if (ImGui::BeginMenu(tr("File"))) {
        c.menuItem("Quit");
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(tr("Edit"))) {
        for (const char* name : {"Undo", "Redo", "New item", "Delete item", "Search"}) c.menuItem(name);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(tr("View"))) {
        c.menuItem("Command Palette");
        c.menuItem("Keyboard Shortcuts");
        ImGui::Separator();
        m_shell.panelItems({"Items", "Item"});
        ImGui::Separator();
        c.menuItem("Maximize Panel", m_shell.dock.maximized());
        m_shell.viewItems(); // saved layouts, settings
        ImGui::EndMenu();
    }
    m_shell.helpMenu();
    const mkkit::LanguagePick pick = mkkit::languageButton(iconFont, tr("Language"));
    if (pick != mkkit::LanguagePick::None) languageOverride.clear();
    if (pick == mkkit::LanguagePick::NotSaved) m_notices.add(tr("Cannot save the language"), true);
    ImGui::EndMainMenuBar();
}

void App::drawList() {
    m_listFocused = false;
    bool* open = m_shell.dock.panel("Items"); // nullptr: closed
    if (!open) return;
    if (ImGui::Begin(panelTitle(kIconList, "Items").c_str(), open)) {
        m_listFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        const auto matches = [this](const std::string& name) { return !m_search[0] || name.find(m_search) != std::string::npos; };
        const int shown = static_cast<int>(std::count_if(m_items.begin(), m_items.end(), matches));
        mkkit::searchField("##search", trf("Search (%s)", m_shell.commands.shortcutOf("Search").c_str()).c_str(), m_search,
                           sizeof(m_search),
                           {.shown = shown, .total = static_cast<int>(m_items.size()), .focus = std::exchange(m_focusSearch, false)});
        if (mkkit::iconButton(kIconAdd, tr("New item"), {.iconFont = iconFont})) newItem();
        ImGui::SameLine();
        ImGui::BeginDisabled(!selected());
        if (mkkit::iconButton(kIconRemove, tr("Delete item"), {.iconFont = iconFont})) deleteItem();
        ImGui::EndDisabled();
        if (m_items.empty())
            mkkit::emptyState(tr("No items yet."), [this] {
                if (mkkit::actionButton(kIconAdd, tr("New item"), {.primary = true, .iconFont = iconFont})) newItem();
            });
        else if (shown == 0)
            mkkit::noMatches();
        for (int i = 0; i < static_cast<int>(m_items.size()); ++i) {
            if (!matches(m_items[static_cast<size_t>(i)])) continue;
            ImGui::PushID(i);
            if (ImGui::Selectable(m_items[static_cast<size_t>(i)].c_str(), i == m_selected)) m_selected = i;
            ImGui::PopID();
        }
    }
    ImGui::End();
}

void App::drawItem() {
    bool* open = m_shell.dock.panel("Item"); // nullptr: closed
    if (!open) return;
    if (ImGui::Begin(panelTitle(kIconInspector, "Item").c_str(), open)) {
        if (!selected()) {
            mkkit::emptyState(tr("Select or add an item."));
        } else {
            std::string& name = m_items[static_cast<size_t>(m_selected)];
            char text[64];
            std::snprintf(text, sizeof(text), "%s", name.c_str());
            form::label(tr("Name"));
            const bool changed = ImGui::InputText("##name", text, sizeof(text));
            if (ImGui::IsItemActivated()) m_history.push(m_items); // one undo step per edit
            if (changed) name = text;
        }
    }
    ImGui::End();
}

void App::newItem() {
    m_history.push(m_items);
    m_items.push_back("item" + std::to_string(m_next++));
    m_selected = static_cast<int>(m_items.size()) - 1;
    m_notices.add(trf("Added %s", m_items.back().c_str()));
}

void App::deleteItem() {
    if (!selected()) return;
    m_history.push(m_items);
    const std::string name = m_items[static_cast<size_t>(m_selected)];
    m_items.erase(m_items.begin() + m_selected);
    m_selected = std::min(m_selected, static_cast<int>(m_items.size()) - 1);
    m_notices.add(trf("Deleted %s", name.c_str()));
}

void App::undo(bool redo) {
    if (m_history.step(!redo, m_items)) m_selected = std::min(m_selected, static_cast<int>(m_items.size()) - 1);
}

} // namespace __name__
