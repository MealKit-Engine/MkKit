// Large tables and trees (Table.h), the asset picker, its pictures and drags to another program, without a window.
#include "mkkit/AssetDrag.h"
#include "mkkit/AssetPicker.h"
#include "mkkit/Fonts.h"
#include "mkkit/Strings.h"
#include "mkkit/Style.h"

#include <mkcontract/Files.h>

#include <imgui_internal.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <utility>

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

void frame(const std::function<void()>& draw) {
    ImGui::GetIO().DeltaTime = 1.0f / 60.0f;
    ImGui::NewFrame();
    ImGui::SetNextWindowPos({});
    ImGui::SetNextWindowSize(ImVec2(800, 600));
    if (ImGui::Begin("Host", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove)) draw();
    ImGui::End();
    ImGui::Render();
}
void click(ImVec2 at, const std::function<void()>& draw, ImGuiKey mod = ImGuiKey_None) {
    ImGuiIO& io = ImGui::GetIO();
    if (mod) io.AddKeyEvent(mod, true);
    io.AddMousePosEvent(at.x, at.y);
    for (int i = 0; i < 2; ++i) frame(draw);
    io.AddMouseButtonEvent(0, true);
    frame(draw);
    io.AddMouseButtonEvent(0, false);
    frame(draw);
    if (mod) io.AddKeyEvent(mod, false);
    for (int i = 0; i < 40; ++i) frame(draw); // no double click with the next one
}

void tables() {
    mkkit::BigTable table;
    table.multiSelect = true;
    const int rows = 100000;
    int clicked = -1;
    float first = 0.0f, height = 0.0f;
    const std::vector<mkkit::TableColumn> columns = {{.name = "Name"}, {.name = "Number", .width = 100.0f, .number = true, .less = [&](int a, int b) { return (a * 7919L) % rows < (b * 7919L) % rows; }}};
    const auto draw = [&] {
        first = 0.0f;
        const auto r = table.draw("t", columns, rows, [&](int row, int column) {
            if (column == 0 && first == 0.0f) first = ImGui::GetCursorScreenPos().y;
            else if (column == 0 && height == 0.0f) height = ImGui::GetCursorScreenPos().y - first;
            mkkit::cellText(std::to_string(column ? (row * 7919L) % rows : row), column == 1);
        });
        if (r.clicked >= 0) clicked = r.clicked;
    };
    for (int i = 0; i < 4; ++i) frame(draw);
    CHECK(table.drawn() > 5 && table.drawn() < 100);
    const auto rowAt = [&](int i) { return ImVec2(60.0f, first + height * (static_cast<float>(i) + 0.5f)); };
    click(rowAt(2), draw);
    CHECK(clicked == 2 && table.selected() == std::set<int>{2});
    click(rowAt(5), draw, ImGuiMod_Shift);
    CHECK(table.selected() == (std::set<int>{2, 3, 4, 5}));
    click(rowAt(3), draw, ImGui::GetIO().ConfigMacOSXBehaviors ? ImGuiMod_Super : ImGuiMod_Ctrl); // Dear ImGui swaps Cmd and Ctrl on macOS
    CHECK(table.selected() == (std::set<int>{2, 4, 5}));
    click(ImVec2(740.0f, 16.0f), draw); // the header of Number
    CHECK(table.order().size() == static_cast<std::size_t>(rows) && table.order()[1] != 1 && (table.order()[1] * 7919L) % rows == 1);
    CHECK(table.selected() == (std::set<int>{2, 4, 5})); // rows, not places
    table.select(77777, true);
    for (int i = 0; i < 4; ++i) frame(draw);
    CHECK(table.selected() == std::set<int>{77777} && table.drawn() < 200);

    std::vector<mkkit::TreeRow> tree;
    for (int i = 0; i < 1000; ++i) {
        tree.push_back({std::to_string(i), "folder", 0, {}});
        for (int j = 0; j < 50; ++j) tree.push_back({std::to_string(i) + "/" + std::to_string(j), "file", 1, {}});
    }
    mkkit::BigTree big;
    const auto drawTree = [&] { big.draw("tree", tree); };
    for (int i = 0; i < 3; ++i) frame(drawTree);
    CHECK(big.visible().size() == 1000 && big.drawn() < 100);
    big.open("3");
    for (int i = 0; i < 3; ++i) frame(drawTree);
    CHECK(big.visible().size() == 1050 && big.visible()[4] == 3 * 51 + 1);
}

void assets(const fs::path& user) {
    const std::string project = (user / "game").string();
    for (const char* f : {"textures/fire/smoke.png", "textures/wood.PNG", "textures/.hidden.png", "models/crate.glb", "logo.png"}) {
        const fs::path file = fs::path(project) / "assets" / f;
        fs::create_directories(file.parent_path());
        mkcontract::writeFile(file.string(), "x");
    }
    CHECK(mkkit::assetFiles(project, {}).size() == 4 && mkkit::assetFiles(project, {".png"}).size() == 3 && mkkit::assetFiles(project + "none", {}).empty());
    CHECK(mkkit::hasExtension("a/B.PNG", {".jpg", ".png"}) && !mkkit::hasExtension("png", {".png"}) && mkkit::hasExtension("x", {}));

    mkkit::AssetPicker picker;
    picker.project = project;
    picker.extensions = {".png"};
    picker.iconFont = false;
    std::atomic<int> reads{0};
    mkkit::Thumbnails thumbnails;
    thumbnails.decode = [&](const std::string&, mkkit::Pixels& out) {
        ++reads;
        out = {400, 100, std::vector<unsigned char>(400 * 100 * 4, 200)};
        return true;
    };
    ImVec2 shown;
    picker.thumbnail = [&](const std::string& file, ImVec2& size) {
        const ImTextureRef t = thumbnails.get(file, &size);
        if (size.x > 0.0f) shown = size;
        return t;
    };
    std::string value;
    bool open = true;
    const auto draw = [&] {
        if (std::exchange(open, false)) ImGui::OpenPopup("pick");
        picker.popup("pick", value);
    };
    for (int i = 0; i < 300 && (picker.files().size() != 3 || reads < 3 || shown.x == 0.0f); ++i) frame(draw), std::this_thread::sleep_for(std::chrono::milliseconds(5));
    CHECK(picker.files().size() == 3 && reads == 3 && shown.x == 192.0f && shown.y == 48.0f);
    const ImGuiWindow* tiles = nullptr;
    for (const ImGuiWindow* w : ImGui::GetCurrentContext()->Windows)
        if (w->Active && std::string(w->Name).find("##tiles") != std::string::npos) tiles = w;
    CHECK(tiles);
    if (tiles) click(ImVec2(tiles->Pos.x + 50.0f, tiles->Pos.y + 50.0f), draw);
    CHECK(value == "logo.png" && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopup));
    thumbnails.clear();
    frame([] {});

    mkkit::Pixels p{4, 2, {}};
    for (int i = 0; i < 8; ++i) p.rgba.insert(p.rgba.end(), {static_cast<unsigned char>(i % 2 ? 0 : 255), 0, 0, static_cast<unsigned char>(i % 2 ? 0 : 255)});
    mkkit::shrink(p, 2);
    CHECK(p.width == 2 && p.height == 1 && p.rgba[0] == 255 && p.rgba[3] == 127); // the clear half doesn't darken the red

    // A drag that ends outside the window leaves an offer, which this very program doesn't take
    ImGuiIO& io = ImGui::GetIO();
    const fs::path offer = user / "drag_offer.txt";
    const auto drag = [&](ImVec2 end) {
        io.AddMousePosEvent(20.0f, 20.0f);
        io.AddMouseButtonEvent(0, true);
        for (int i = 0; i < 3; ++i) frame([&] { mkkit::updateAssetDrag(), mkkit::offerAssets(project, {"logo.png"}); });
        io.AddMousePosEvent(end.x, end.y);
        io.AddMouseButtonEvent(0, false);
        for (int i = 0; i < 4; ++i) frame([] { mkkit::updateAssetDrag(); });
        mkkit::expectAssetDrop();
    };
    drag(ImVec2(-300.0f, 40.0f));
    CHECK(fs::exists(offer) && mkkit::takeAssetDrop().empty());
    std::string text;
    mkcontract::readFile(offer.string(), text);
    const std::size_t from = text.find("from ");
    CHECK(from != std::string::npos);
    const auto fromAnother = [&](std::string t) { mkcontract::writeFile(offer.string(), t.insert(t.find("from ") + 5, "other")); };
    fromAnother(text);
    CHECK(mkkit::takeAssetDrop().size() == 1 && !fs::exists(offer) && mkkit::takeAssetDrop().empty());
    fromAnother("time 5\n" + text.substr(from)); // long ago
    mkkit::expectAssetDrop();
    CHECK(mkkit::takeAssetDrop().empty());
}

} // namespace

int main() {
    const fs::path user = fs::temp_directory_path() / ("mkkit_assets_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directories(user);
#ifdef _WIN32
    _putenv_s("MEALKIT_USER_DIR", user.string().c_str());
#else
    setenv("MEALKIT_USER_DIR", user.string().c_str(), 1);
#endif
    mkkit::setLanguage("en");
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(800, 600);
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    mkkit::applyStyle(1.0f);
    mkkit::loadFonts("");
    tables();
    assets(user);
    ImGui::DestroyContext();
    std::error_code ec;
    fs::remove_all(user, ec);
    std::printf(g_failed ? "FAIL: %d\n" : "PASS\n", g_failed);
    return g_failed ? 1 : 0;
}
