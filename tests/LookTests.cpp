// The look (Style.h, Appearance.h), the settings window, layouts and the way to the manual (Shell.h), without a window.
#include "mkkit/Appearance.h"
#include "mkkit/Fonts.h"
#include "mkkit/KitText.h"
#include "mkkit/Settings.h"
#include "mkkit/Shell.h"
#include "mkkit/Strings.h"

#include <mkcontract/Files.h>
#include <mkcontract/User.h>

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <thread>

namespace {

namespace fs = std::filesystem;
int g_failed = 0;
#define CHECK(x)                                                \
    do {                                                        \
        if (!(x)) {                                             \
            std::printf("  FAIL line %d: %s\n", __LINE__, #x); \
            ++g_failed;                                         \
        }                                                       \
    } while (0)

// WCAG 2 contrast of two colors, 1 to 21
double contrast(unsigned a, unsigned b) {
    const auto luminance = [](unsigned c) {
        const auto line = [](unsigned v) {
            const double s = v / 255.0;
            return s <= 0.04045 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * line(c >> 16 & 255) + 0.7152 * line(c >> 8 & 255) + 0.0722 * line(c & 255);
    };
    const double x = luminance(a), y = luminance(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}
void atLeast(const char* theme, const char* what, unsigned a, unsigned b, double least) {
    const double c = contrast(a, b);
    if (c >= least) return;
    std::printf("  FAIL %s: %s has a contrast of %.2f, not %.1f\n", theme, what, c, least);
    ++g_failed;
}

void themes() {
    const std::pair<const char*, const mkkit::tokens::Colors*> all[] = {{"dark", &mkkit::tokens::kDark}, {"light", &mkkit::tokens::kLight}, {"contrast", &mkkit::tokens::kContrast}};
    for (const auto& [name, c] : all) {
        const double text = c->outlines ? 7.0 : 4.5, mark = c->outlines ? 4.5 : 3.0;
        for (const int ground : {2, 3}) { // panels and popups
            atLeast(name, "text", c->gray[12], c->gray[ground], text);
            atLeast(name, "a title", c->textStrong, c->gray[ground], text);
            atLeast(name, "a warning", c->warning, c->gray[ground], mark);
            atLeast(name, "an error", c->danger, c->gray[ground], mark);
            atLeast(name, "a success", c->good, c->gray[ground], mark);
            atLeast(name, "the keyboard focus", c->focus, c->gray[ground], 3.0);
        }
        atLeast(name, "text on the accent", c->onAccent, c->accent, 4.5);
    }
    // The dark theme is what the suite always had
    CHECK(std::equal(std::begin(mkkit::tokens::kGray), std::end(mkkit::tokens::kGray), std::begin(mkkit::tokens::kDark.gray)));
}

struct Context {
    Context() {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        io.DisplaySize = ImVec2(1000, 700);
        io.IniFilename = nullptr;
        mkkit::applyStyle(1.0f);
        mkkit::loadFonts("");
    }
    ~Context() { ImGui::DestroyContext(); }
};

void sizes(const fs::path& user) {
    using mkkit::Appearance;
    Appearance look = mkkit::readAppearance();
    CHECK(look == Appearance{}); // nothing written: the dark theme at 100 %
    mkcontract::writeFile((user / "editor_settings.txt").string(), "language ko\nuiScale 1.25\nmyKey 5\n");
    look = mkkit::readAppearance();
    CHECK(look.textScale == 1.25f && look.scale == 1.0f); // the editor's older line
    mkkit::loadAppearance();
    look.theme = Appearance::Pick::Light;
    look.scale = 1.5f;
    CHECK(mkkit::saveAppearance(look) && mkkit::readAppearance() == look && mkkit::theme() == mkkit::Theme::Light);
    CHECK(mkcontract::editorSetting("myKey") == "5" && mkcontract::editorSetting("interfaceScale") == "150"); // other lines stay
    look.scale = 40.0f;
    mkkit::setAppearance(look);
    CHECK(mkkit::appearance().scale == 2.0f);
    // Another program changes it
    mkkit::loadAppearance();
    mkkit::followAppearance();
    CHECK(mkcontract::setEditorSetting("theme", "contrast"));
    std::this_thread::sleep_for(std::chrono::milliseconds(1100));
    CHECK(mkkit::followAppearance() && mkkit::theme() == mkkit::Theme::Contrast && !mkkit::followAppearance());
    // The system's choice counts only when picked
    mkkit::setSystemLight(true);
    CHECK(mkkit::theme() == mkkit::Theme::Contrast);
    mkkit::setAppearance({.theme = Appearance::Pick::System});
    CHECK(mkkit::theme() == mkkit::Theme::Light);
    mkkit::setSystemLight(false);
    CHECK(mkkit::theme() == mkkit::Theme::Dark);
    Appearance::Pick pick;
    CHECK(mkkit::themeFromCode("system", pick) && pick == Appearance::Pick::System && !mkkit::themeFromCode("pink", pick));
    // Larger text, the same spacing
    Context context;
    const float before = ImGui::GetStyle().ItemSpacing.x;
    mkkit::setAppearance({.textScale = 1.5f});
    ImGui::NewFrame();
    CHECK(std::fabs(ImGui::GetFontSize() - 24.0f) < 0.01f && ImGui::GetStyle().ItemSpacing.x == before);
    ImGui::Render();
    mkkit::setAppearance({});
}

std::string g_opened;
mkkit::Shell* g_shell = nullptr;
void frames(int count) {
    for (int i = 0; i < count; ++i) {
        ImGui::GetIO().DeltaTime = 1.0f / 60.0f;
        ImGui::NewFrame();
        g_shell->frame();
        const ImGuiID id = g_shell->dock.overViewport(0, ImGuiDockNodeFlags_None);
        for (const char* name : {"###One", "###Two"}) {
            ImGui::SetNextWindowDockID(id, ImGuiCond_FirstUseEver);
            if (bool* open = g_shell->dock.panel(name + 3)) ImGui::Begin((std::string("Panel") + name).c_str(), open), ImGui::End();
        }
        ImGui::Render();
    }
}
void press(ImGuiKey key) {
    ImGuiIO& io = ImGui::GetIO();
    io.AddKeyEvent(key, true);
    frames(1);
    io.AddKeyEvent(key, false);
    frames(2);
}
const ImGuiWindow* window(const char* id) { return ImGui::FindWindowByName(id); }

void shell(const fs::path& user) {
    mkkit::setLanguage("en");
    Context context;
    ImGui::GetPlatformIO().Platform_OpenInShellFn = [](ImGuiContext*, const char* url) { return g_opened = url, true; };
    mkkit::Shell s;
    g_shell = &s;
    s.help = {.page = "manual/sound.html", .section = "mkfx", .panels = {{"Two", "#two"}}, .about = "Tool 1.0"};
    int drawn = 0;
    s.settings.pages = {{"Mine", [&] { ++drawn; }}};
    s.setup(nullptr, (user / "tool").string() + "/", false, {});
    frames(4);
    // Settings, a page of the app, Esc
    CHECK(s.commands.run("Settings") && s.settings.isOpen());
    frames(3);
    CHECK(drawn == 0 && window("###MkKitSettings") && window("###MkKitSettings")->Active);
    s.settings.open("Mine");
    frames(3);
    CHECK(drawn > 0);
    press(ImGuiKey_Escape);
    CHECK(!s.settings.isOpen());
    // The manual at the panel with the focus
    s.dock.show("One");
    frames(5);
    CHECK(s.commands.run("Manual") && g_opened == "https://mealkit.readthedocs.io/en/latest/manual/sound.html#mkfx");
    s.dock.show("Two");
    frames(5);
    mkkit::setLanguage("ko");
    s.openManual();
    CHECK(g_opened == "https://mealkit.readthedocs.io/ko/latest/manual/sound.html#two");
    mkkit::setLanguage("en");
    // Layouts: what was open comes back
    CHECK(!s.saveLayout("a/b").empty() && !s.saveLayout("").empty() && s.saveLayout("Both").empty());
    s.dock.close("Two");
    frames(4);
    CHECK(s.saveLayout("\xED\x95\x98\xEB\x82\x98").empty() && s.layouts().size() == 2); // a Korean name
    CHECK(s.loadLayout("Both"));
    frames(6);
    CHECK(s.dock.isOpen("One") && s.dock.isOpen("Two"));
    CHECK(s.loadLayout("\xED\x95\x98\xEB\x82\x98"));
    frames(6);
    CHECK(s.dock.isOpen("One") && !s.dock.isOpen("Two") && !s.loadLayout("None"));
    s.deleteLayout("Both");
    CHECK(s.layouts().size() == 1);
    g_shell = nullptr;
}

} // namespace

int main() {
    const fs::path user = fs::temp_directory_path() / ("mkkit_look_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(user);
#ifdef _WIN32
    _putenv_s("MEALKIT_USER_DIR", user.string().c_str());
#else
    setenv("MEALKIT_USER_DIR", user.string().c_str(), 1);
#endif
    mkkit::loadStrings({MKKIT_STRINGS_DIR});
    themes();
    sizes(user);
    shell(user);
    std::error_code ec;
    fs::remove_all(user, ec);
    std::printf(g_failed ? "FAIL: %d\n" : "PASS\n", g_failed);
    return g_failed ? 1 : 0;
}
