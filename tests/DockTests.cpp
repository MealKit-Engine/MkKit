// Maximizing a panel (Dock.h) with simulated input: what is shown, the layout that comes back, and the layout file on disk.
#include "mkkit/IdleLoop.h"
#include "mkkit/Controls.h"
#include "mkkit/Fonts.h"
#include "mkkit/HistoryPanel.h"
#include "mkkit/Shell.h"
#include "mkkit/Strings.h"

#include <imgui_internal.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {

int g_failed = 0;
#define CHECK(x)                                                \
    do {                                                        \
        if (!(x)) {                                             \
            std::printf("  FAIL line %d: %s\n", __LINE__, #x); \
            ++g_failed;                                         \
        }                                                       \
    } while (0)

mkkit::Shell* g_shell = nullptr;
bool g_view = false;      // nothing docked in the middle
bool g_float = false;     // a third, undocked panel
int g_pressed = 0;        // the button in A
bool g_laidOut = false;
bool g_history = false;   // the history panel, which the layout doesn't know
int g_steps = 0;          // what it returned

void frame() {
    ImGuiIO& io = ImGui::GetIO();
    io.DeltaTime = 1.0f / 60.0f;
    ImGui::NewFrame();
    g_shell->frame();
    const ImGuiID id = g_shell->dock.overViewport(0, ImGuiDockNodeFlags_PassthruCentralNode);
    if (!g_laidOut) {
        g_laidOut = true;
        g_shell->dock.reset();
        ImGui::DockBuilderRemoveNode(id);
        ImGui::DockBuilderAddNode(id, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(id, ImGui::GetMainViewport()->WorkSize);
        ImGuiID rest = id;
        const ImGuiID left = ImGui::DockBuilderSplitNode(rest, ImGuiDir_Left, 0.3f, nullptr, &rest);
        ImGui::DockBuilderDockWindow("###A", left);
        if (g_view) rest = ImGui::DockBuilderSplitNode(rest, ImGuiDir_Right, 0.3f, nullptr, &rest);
        ImGui::DockBuilderDockWindow("###B", rest);
        ImGui::DockBuilderFinish(id);
    }
    if (ImGui::Begin("Panel A###A") && ImGui::Button("press")) ++g_pressed;
    ImGui::End();
    if (bool* open = g_shell->dock.panel("B")) {
        ImGui::Begin("Panel B###B", open);
        ImGui::End();
    }
    if (g_history) g_steps += mkkit::historyPanel(g_shell->dock, "B", 1, [] { return std::vector<std::string>{"one", "two"}; });
    if (g_float) {
        ImGui::SetNextWindowPos(ImVec2(500, 300), ImGuiCond_Once);
        ImGui::SetNextWindowSize(ImVec2(200, 150), ImGuiCond_Once);
        ImGui::Begin("Panel C###C");
        ImGui::End();
    }
    ImGui::Render();
}
void frames(int n) {
    while (n-- > 0) frame();
}

ImGuiWindow* window(const char* name) { return ImGui::FindWindowByName(name); }
bool shown(const char* name) { return window(name) && window(name)->Active && !window(name)->Hidden && window(name)->DockTabIsVisible; }
bool fills(const char* name) { return shown(name) && window(name)->Size.x > 990.0f; }
ImVec2 tabOf(const char* name) {
    const ImRect r = window(name)->DC.DockTabItemRect;
    return ImVec2(r.Min.x + 12.0f, (r.Min.y + r.Max.y) * 0.5f);
}
void doubleClick(ImVec2 at) {
    ImGuiIO& io = ImGui::GetIO();
    io.AddMousePosEvent(at.x, at.y);
    frames(30); // longer than a double click, so the one before doesn't count
    for (int i = 0; i < 2; ++i) {
        io.AddMouseButtonEvent(0, true);
        frames(2);
        io.AddMouseButtonEvent(0, false);
        frames(2);
    }
    frames(6);
}
void shiftSpace() {
    ImGuiIO& io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiMod_Shift, true);
    frame();
    io.AddKeyEvent(ImGuiKey_Space, true);
    frames(2);
    io.AddKeyEvent(ImGuiKey_Space, false);
    io.AddKeyEvent(ImGuiMod_Shift, false);
    frames(6);
}
std::string read(const std::string& path) {
    std::ifstream in(path); // text mode, as Dear ImGui writes it: Windows line endings go away
    return {std::istreambuf_iterator<char>(in), {}};
}

void run(bool view) {
    g_view = view;
    g_laidOut = g_float = false;
    g_pressed = 0;
    const std::string ini = (std::filesystem::temp_directory_path() / "mkkit_dock_tests.ini").string();
    std::filesystem::remove(ini);
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.DisplaySize = ImVec2(1000, 600);
    io.IniFilename = ini.c_str();
    mkkit::loadFonts("");
    mkkit::Shell shell;
    g_shell = &shell;
    shell.setup(nullptr, {}, false, {});
    frames(6);
    CHECK(shown("###A") && shown("###B"));
    const ImVec2 sizeA = window("###A")->Size, sizeB = window("###B")->Size, posB = window("###B")->Pos;
    const auto asBefore = [&] {
        const ImGuiWindow &a = *window("###A"), &b = *window("###B");
        return shown("###A") && shown("###B") && a.Size.x == sizeA.x && a.Size.y == sizeA.y && b.Size.x == sizeB.x && b.Pos.x == posB.x &&
               !shell.dock.maximized() && io.IniFilename == ini.c_str();
    };

    // A tab, there and back
    doubleClick(tabOf("###A"));
    CHECK(fills("###A") && !shown("###B") && shell.dock.panelMaximized());
    // The user's layout file has the layout, not the maximized panel, whatever happens now
    const std::string saved = read(ini);
    CHECK(!saved.empty() && saved == shell.dock.layoutText() && !io.IniFilename);
    doubleClick(tabOf("###A"));
    CHECK(asBefore());

    // The shortcut takes the panel under the mouse, not the focused one, and doesn't press the item that has the keyboard
    ImGui::SetWindowFocus("###A");
    io.AddKeyEvent(ImGuiKey_DownArrow, true); // keyboard navigation on
    frame();
    io.AddKeyEvent(ImGuiKey_DownArrow, false);
    frame();
    io.AddMousePosEvent(posB.x + 40.0f, 300.0f);
    frames(2);
    shiftSpace();
    CHECK(fills("###B") && !shown("###A") && g_pressed == 0);
    shiftSpace();
    CHECK(asBefore() && g_pressed == 0);

    // Asking for a hidden panel brings the layout back with that panel in front
    shell.dock.toggle("###B");
    frames(8);
    CHECK(fills("###B"));
    ImGui::SetWindowFocus("###A");
    frames(8);
    CHECK(asBefore() && ImGui::GetCurrentContext()->NavWindow == window("###A"));

    // The maximized panel closed by its tab
    shell.dock.toggle("###B");
    frames(8);
    shell.dock.close("B");
    frames(6);
    CHECK(shown("###A") && !shown("###B") && !shell.dock.maximized() && !shell.dock.isOpen("B")); // and stays closed
    // Opened again: where it was, in front
    shell.dock.show("B");
    frames(8);
    CHECK(asBefore() && ImGui::GetCurrentContext()->NavWindow == window("###B"));

    // The close button on the tab, shown while the mouse is over it; the other panel gets the room
    const ImRect tab = window("###B")->DC.DockTabItemRect;
    io.AddMousePosEvent(tab.Max.x - 10.0f, (tab.Min.y + tab.Max.y) * 0.5f);
    frames(30);
    io.AddMouseButtonEvent(0, true);
    frames(2);
    io.AddMouseButtonEvent(0, false);
    frames(4);
    CHECK(!shell.dock.isOpen("B") && !shown("###B"));
    CHECK(shell.dock.layoutText().find("[MkKit][Panels]\nClosed=B\n") != std::string::npos);
    // A layout read later: with the line closed, without it open
    const std::string closedLayout = shell.dock.layoutText();
    shell.dock.openAll();
    frames(4);
    CHECK(shown("###B") && shell.dock.layoutText().find("Closed=") == std::string::npos);
    const std::string openLayout = shell.dock.layoutText();
    ImGui::LoadIniSettingsFromMemory(closedLayout.c_str(), closedLayout.size());
    frames(4);
    CHECK(!shell.dock.isOpen("B") && !shown("###B"));
    ImGui::LoadIniSettingsFromMemory(openLayout.c_str(), openLayout.size());
    frames(6);
    CHECK(asBefore());
    // Asked for while another panel is maximized
    shell.dock.close("B");
    frames(4);
    shell.dock.toggle("###A");
    frames(8);
    CHECK(fills("###A"));
    shell.dock.show("B");
    frames(8);
    CHECK(asBefore() && ImGui::GetCurrentContext()->NavWindow == window("###B"));

    // A new layout while maximized: the old one isn't read back over it
    shell.dock.toggle("###A");
    frames(8);
    g_laidOut = false;
    frames(8);
    CHECK(asBefore());

    // A floating panel's title bar: maximized instead of rolled up, and floating again
    g_float = true;
    frames(4);
    doubleClick(ImVec2(560, 308));
    CHECK(fills("###C") && !window("###C")->Collapsed);
    doubleClick(tabOf("###C"));
    CHECK(asBefore() && !window("###C")->DockIsActive && window("###C")->Size.x == 200.0f && !window("###C")->Collapsed);
    g_float = false;
    frames(4);

    if (view) { // the app's own picture in the middle
        io.AddMousePosEvent(500.0f, 300.0f);
        frames(2);
        shiftSpace();
        CHECK(shell.dock.viewMaximized() && !shell.dock.panelMaximized() && !shown("###A") && !shown("###B"));
        shiftSpace();
        CHECK(asBefore());
    }
    g_shell = nullptr;
    ImGui::DestroyContext();
    std::filesystem::remove(ini);
}

// The history panel in a layout from before the app had it: a tab behind the panel beside, and a click on a step
void history() {
    g_view = g_laidOut = g_float = false;
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.DisplaySize = ImVec2(1000, 600);
    io.IniFilename = nullptr;
    mkkit::loadFonts("");
    mkkit::Shell shell;
    g_shell = &shell;
    shell.setup(nullptr, {}, false, {});
    frames(6);
    g_history = true;
    frames(6);
    CHECK(window("###History") && window("###History")->DockId == window("###B")->DockId && shown("###B") && !shown("###History"));
    shell.dock.show("History");
    frames(6);
    CHECK(shown("###History") && !shown("###B") && g_steps == 0);
    const auto row = [&](int i) {
        const ImGuiWindow& w = *window("###History");
        io.AddMousePosEvent(w.WorkRect.Min.x + 20.0f, w.WorkRect.Min.y + (static_cast<float>(i) + 0.5f) * ImGui::GetTextLineHeightWithSpacing());
        frames(2);
        io.AddMouseButtonEvent(0, true);
        frame();
        io.AddMouseButtonEvent(0, false);
        frames(2);
        return std::exchange(g_steps, 0);
    };
    CHECK(row(0) == -1 && row(1) == 0 && row(2) == 1); // start, where it is, the undone one
    g_history = false;
    g_shell = nullptr;
    ImGui::DestroyContext();
}

// Tooltips of buttons without words: the name of a command shows its key, anything else only its own text
std::string tooltipText(const char* name, const char* detail) {
    ImGuiIO& io = ImGui::GetIO();
    std::string text;
    for (int i = 0; i < 2; ++i) { // the tooltip window is hidden while it is sized
        io.DeltaTime = 1.0f / 60.0f;
        ImGui::NewFrame();
        ImGui::LogToClipboard();
        mkkit::nameTooltip(name, detail);
        ImGui::LogFinish();
        ImGui::Render();
        text = ImGui::GetClipboardText();
    }
    return text;
}

// The window rests once the picture stays the same, and comes back with the first change
void idle() {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = {640, 480};
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    const auto picture = [&](const char* text) {
        for (int i = 0; i < 3; ++i) {
            io.DeltaTime = 1.0f / 60.0f;
            ImGui::NewFrame();
            ImGui::GetForegroundDrawList()->AddText({10, 10}, 0xFFFFFFFFu, text);
            ImGui::Render();
        }
        return mkkit::drawDataHash(*ImGui::GetDrawData());
    };
    const std::uint64_t one = picture("one"), two = picture("two");
    CHECK(one == picture("one") && one != two);
    ImGui::DestroyContext();

    mkkit::IdleLoop loop;
    const auto step = [&](double now, std::uint64_t hash, bool still, bool focused) {
        const int ms = loop.pause(now, focused);
        loop.drawn(hash, still);
        return ms;
    };
    CHECK(step(0.0, 1, true, true) == 0 && step(0.1, 1, true, true) == 0); // the first picture, then the same one
    CHECK(step(0.7, 1, true, true) == 100);
    CHECK(step(0.8, 2, true, true) == 100 && step(0.9, 2, true, true) == 0); // something moved: full rate from the next frame
    CHECK(step(1.0, 2, true, false) == 33 && step(1.5, 2, true, false) == 100); // in the background
    loop.input();
    CHECK(step(1.6, 2, true, true) == 0);
    CHECK(step(9.0, 2, false, true) == 100 && step(9.1, 2, false, true) == 0 && step(20.0, 2, false, true) == 0); // a preview of its own never rests
}

void tooltips() {
    mkkit::setLanguage("en"); // names are compared as they are on screen
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(800, 600);
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    static std::string clipboard;
    ImGui::GetPlatformIO().Platform_SetClipboardTextFn = [](ImGuiContext*, const char* text) { clipboard = text; };
    ImGui::GetPlatformIO().Platform_GetClipboardTextFn = [](ImGuiContext*) { return clipboard.c_str(); };
    {
        mkkit::Commands commands;
        commands.set({{.name = "Save", .chord = mkkit::keys::kSave}, {.name = "Open project...", .chord = mkkit::keys::kOpen}, {.name = "Quit"}});
        const auto has = [](const std::string& text, const char* part) { return text.find(part) != std::string::npos; };
        std::string text = tooltipText("Save", "Nothing to save");
        CHECK(has(text, "Save") && has(text, "Ctrl+S") && has(text, "Nothing to save"));
        text = tooltipText("Open project\nPicks a folder", nullptr); // both in one string, the command's dots left out
        CHECK(has(text, "Open project") && has(text, "Ctrl+O") && has(text, "Picks a folder"));
        CHECK(!has(tooltipText("Quit", nullptr), "+") && !has(tooltipText("Trim", nullptr), "+"));
        commands.setChord(0, ImGuiMod_Ctrl | ImGuiKey_T); // the user's own key
        CHECK(has(tooltipText("Save", nullptr), "Ctrl+T"));
    }
    CHECK(tooltipText("Save", nullptr).find('+') == std::string::npos); // the table is gone
    ImGui::DestroyContext();
}

} // namespace

int main() {
    run(false);
    run(true);
    idle();
    tooltips();
    history();
    std::printf(g_failed ? "FAIL: %d\n" : "PASS\n", g_failed);
    return g_failed ? 1 : 0;
}
