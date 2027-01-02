// The shared editors with a simulated mouse, no window: what a click, a drag and a right click report, and what the property grid does to
// several objects
#include "mkkit/AssetRename.h"
#include "mkkit/Curve.h"
#include "mkkit/Fonts.h"
#include "mkkit/Form.h"
#include "mkkit/Gradient.h"
#include "mkkit/GraphView.h"
#include "mkkit/PropertyGrid.h"
#include "mkkit/Strings.h"
#include "mkkit/Style.h"
#include "mkkit/Timeline.h"
#ifdef MKKIT_TEST_NODES
#include "mkkit/NodeCanvas.h"
#endif

#include <mkcontract/Files.h>

#include <imgui.h>
#include <imgui_internal.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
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

bool near(float a, float b, float by = 0.02f) { return std::fabs(a - b) <= by; }

// One window of 600 x 400 at 0, 0 without padding, so that places are easy to say
struct Screen {
    std::function<void()> draw;
    Screen() {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.DisplaySize = ImVec2(800, 600);
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        mkkit::applyStyle(1.0f);
        mkkit::loadFonts("");
        io.AddMousePosEvent(700, 500);
    }
    ~Screen() { ImGui::DestroyContext(); }
    void frame(int count = 1) {
        while (count-- > 0) {
            ImGui::GetIO().DeltaTime = 1.0f / 60.0f;
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2(0, 0));
            ImGui::SetNextWindowSize(ImVec2(600, 400));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
            ImGui::Begin("test", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
            ImGui::PopStyleVar();
            draw();
            ImGui::End();
            ImGui::Render();
        }
    }
    void to(float x, float y) {
        ImGui::GetIO().AddMousePosEvent(x, y);
        frame();
    }
    void button(int which, bool down) {
        ImGui::GetIO().AddMouseButtonEvent(which, down);
        frame();
    }
    void click(float x, float y, int which = 0) {
        frame(30); // longer than a double click
        to(x, y);
        button(which, true);
        button(which, false);
    }
    void doubleClick(float x, float y) {
        click(x, y);
        button(0, true);
        button(0, false);
    }
    void drag(float x0, float y0, float x1, float y1) {
        frame(30);
        to(x0, y0);
        button(0, true);
        to((x0 + x1) * 0.5f, (y0 + y1) * 0.5f);
        to(x1, y1);
        button(0, false);
    }
};

struct Key {
    float at = 0.0f, value = 0.0f;
};

void points() {
    std::vector<Key> keys = {{0.0f, 1.0f}, {1.0f, 2.0f}};
    CHECK(mkkit::insertPoint(keys, Key{0.50049f, 3.0f}) == 1 && keys[1].at == 0.5f && keys.size() == 3);
    CHECK(mkkit::insertPoint(keys, Key{0.505f, 3.0f}) == -1 && keys.size() == 3); // no room
    mkkit::movePoint(keys, 1, 2.0f);
    CHECK(near(keys[1].at, 0.99f, 1e-4f));
    mkkit::movePoint(keys, 0, 0.3f);
    CHECK(keys[0].at == 0.3f);
}

void curve() {
    Screen screen;
    std::vector<Key> keys = {{0.0f, 0.0f}, {1.0f, 4.0f}};
    mkkit::PointPick picked;
    std::vector<mkkit::PointEdit> edits;
    const auto sample = [&](float t) {
        for (std::size_t i = 1; i < keys.size(); ++i)
            if (t <= keys[i].at) return keys[i - 1].value + (keys[i].value - keys[i - 1].value) * (t - keys[i - 1].at) / (keys[i].at - keys[i - 1].at);
        return keys.back().value;
    };
    screen.draw = [&] {
        std::vector<mkkit::CurvePoint> shown;
        for (const Key& k : keys) shown.push_back({k.at, k.value});
        const mkkit::CurveLine line{shown, sample};
        ImGui::SetCursorPos(ImVec2(0, 0));
        const mkkit::PointEdit e = mkkit::curveEditor("##curve", {&line, 1}, picked, {.positive = true});
        if (!e) return;
        edits.push_back(e);
        if (e.action == mkkit::PointEdit::Action::Add) picked = {0, mkkit::insertPoint(keys, Key{e.at, e.value})};
        if (e.action == mkkit::PointEdit::Action::Remove) keys.erase(keys.begin() + e.point);
        if (e.action == mkkit::PointEdit::Action::Move) mkkit::movePoint(keys, e.point, e.at), keys[static_cast<std::size_t>(e.point)].value = e.value;
    };
    // 600 wide with 8 at each side, 96 high: 0 at the bottom, 5 (4 and a quarter of room) at the top
    const auto x = [](float at) { return 8.0f + 584.0f * at; };
    const auto y = [](float value) { return 88.0f - 80.0f * value / 5.0f; };
    screen.frame(2);
    CHECK(edits.empty() && picked.point == -1);
    screen.doubleClick(x(0.5f), y(3.0f));
    CHECK(keys.size() == 3 && picked.point == 1 && near(keys[1].at, 0.5f) && near(keys[1].value, 3.0f, 0.1f));
    edits.clear();
    screen.drag(x(0.5f), y(3.0f), x(0.25f), y(1.0f));
    CHECK(!edits.empty() && near(keys[1].at, 0.25f) && near(keys[1].value, 1.0f, 0.1f));
    // The range holds still while the highest point is dragged down: the value stays under the mouse
    screen.drag(x(1.0f), y(4.0f), x(1.0f), y(2.0f));
    CHECK(near(keys[2].value, 2.0f, 0.1f) && picked.point == 2);
    screen.click(x(0.25f), 88.0f - 80.0f * keys[1].value / (2.0f * 1.25f), 1);
    CHECK(keys.size() == 2 && picked.point == -1);
    keys.pop_back();
    edits.clear();
    screen.click(x(0.0f), 88.0f, 1);
    CHECK(keys.size() == 1 && edits.empty()); // the last one stays
}

void gradient() {
    Screen screen;
    std::vector<Key> stops = {{0.0f}, {0.5f}, {1.0f}};
    mkkit::PointPick picked;
    screen.draw = [&] {
        std::vector<mkkit::GradientStop> shown;
        for (const Key& k : stops) shown.push_back({k.at, IM_COL32_WHITE});
        ImGui::SetCursorPos(ImVec2(0, 0));
        const mkkit::PointEdit e = mkkit::gradientBar("##bar", shown, [](float) { return IM_COL32_WHITE; }, picked, {.least = 2});
        if (e.action == mkkit::PointEdit::Action::Add) picked = {0, mkkit::insertPoint(stops, Key{e.at})};
        if (e.action == mkkit::PointEdit::Action::Remove) stops.erase(stops.begin() + e.point);
        if (e.action == mkkit::PointEdit::Action::Move) mkkit::movePoint(stops, e.point, e.at);
    };
    screen.frame(2);
    screen.drag(300.0f, 30.0f, 8.0f + 584.0f * 0.75f, 30.0f);
    CHECK(near(stops[1].at, 0.75f) && picked.point == 1);
    screen.doubleClick(8.0f + 584.0f * 0.25f, 10.0f);
    CHECK(stops.size() == 4 && near(stops[1].at, 0.25f) && picked.point == 1);
    screen.click(8.0f, 10.0f, 1);
    CHECK(stops.size() == 3 && picked.point == -1);
    screen.click(8.0f + 584.0f * stops[0].at, 10.0f, 1);
    screen.click(8.0f + 584.0f * stops[0].at, 10.0f, 1);
    CHECK(stops.size() == 2); // as many as have to stay
}

void timeline() {
    CHECK(mkkit::timeStep(1.0f, 600.0f, 56.0f) == 0.1f && mkkit::timeStep(100.0f, 600.0f, 56.0f) == 10.0f && mkkit::timeStep(0.1f, 600.0f, 56.0f) == 0.05f);
    Screen screen;
    float look = -1.0f, end = 1.0f;
    int taken = 0;
    screen.draw = [&] {
        const mkkit::TimeArea area(100.0f, 400.0f, 2.0f);
        CHECK(area.xOf(1.0f) == 300.0f && area.timeAt(300.0f) == 1.0f);
        if (area.ruler("##ruler", 0.0f, 20.0f, 100.0f)) look = area.mouseTime();
        const mkkit::TimeArea::Grip g = area.grip("##end", area.xOf(end) - 4.0f, area.xOf(end) + 4.0f, 40.0f, 60.0f);
        taken += g.taken;
        if (g.dragging) end = area.mouseTime(0.25f);
        area.playhead(look, 0.0f, 100.0f, IM_COL32_WHITE);
    };
    screen.frame(2);
    screen.click(200.0f, 10.0f);
    CHECK(near(look, 0.5f));
    screen.click(95.0f, 10.0f); // beside the start: 0, not less
    CHECK(look == 0.0f);
    screen.drag(300.0f, 50.0f, 355.0f, 50.0f);
    CHECK(taken == 1 && end == 1.25f); // on a quarter
    const ImGuiKey ctrl = ImGui::GetIO().ConfigMacOSXBehaviors ? ImGuiMod_Super : ImGuiMod_Ctrl; // Dear ImGui swaps Cmd and Ctrl on macOS
    ImGui::GetIO().AddKeyEvent(ctrl, true);
    screen.drag(350.0f, 50.0f, 362.0f, 50.0f);
    ImGui::GetIO().AddKeyEvent(ctrl, false);
    CHECK(near(end, 1.31f, 1e-3f)); // free
}

// Types text into the field at this place, as a double click and Enter do
void type(Screen& screen, float x, float y, const char* text) {
    screen.doubleClick(x, y);
    ImGuiIO& io = ImGui::GetIO();
    io.AddKeyEvent(ImGuiMod_Ctrl, true), io.AddKeyEvent(ImGuiKey_A, true);
    screen.frame();
    io.AddKeyEvent(ImGuiKey_A, false), io.AddKeyEvent(ImGuiMod_Ctrl, false);
    screen.frame();
    io.AddInputCharactersUTF8(text);
    screen.frame(2);
    io.AddKeyEvent(ImGuiKey_Enter, true);
    screen.frame();
    io.AddKeyEvent(ImGuiKey_Enter, false);
    screen.frame(2);
}

void properties() {
    using mkkit::PropertyType;
    CHECK(mkkit::propertyNumber(0.1f) == "0.1" && mkkit::propertyNumber(-0.0f) == "0" && mkkit::propertyNumber(12.0f) == "12");
    mkkit::Property p{.key = "mass", .type = PropertyType::Float, .values = {"1", "1.0"}, .standard = "1"};
    CHECK(!mkkit::propertyMixed(p) && mkkit::propertyStandard(p)); // the same number
    p.values[1] = "2";
    CHECK(mkkit::propertyMixed(p) && !mkkit::propertyStandard(p));
    p.type = PropertyType::Text, p.values = {"1", "1.0"};
    CHECK(mkkit::propertyMixed(p));

    Screen screen;
    int changes = 0;
    ImRect row;
    float left = 0.0f; // of the value
    screen.draw = [&] {
        ImGui::SetCursorPos(ImVec2(0, 0));
        left = mktool::form::labelWidth();
        ImGui::BeginGroup();
        changes += mkkit::propertyRow(p, false);
        ImGui::EndGroup();
        row = ImRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
    };
    const float y = 12.0f;

    // A number: typed once, given to all; then back to the default
    p = {.key = "mass", .type = PropertyType::Float, .values = {"1", "2.5", "4"}, .standard = "1"};
    screen.frame(2);
    CHECK(changes == 0);
    type(screen, left + 30.0f, y, "3.25");
    CHECK(p.values == std::vector<std::string>({"3.25", "3.25", "3.25"}));
    screen.click(row.Max.x - 8.0f, y);
    CHECK(p.values == std::vector<std::string>({"1", "1", "1"}));
    // A vector: only the component that is touched
    p = {.key = "position", .type = PropertyType::Vec3, .values = {"1 2 3", "4 5 6"}};
    screen.frame(2);
    type(screen, left + (row.Max.x - left) * 0.5f, y, "9");
    CHECK(p.values == std::vector<std::string>({"1 9 3", "4 9 6"}));
    // A checkbox over different values turns all on, then off
    p = {.key = "on", .type = PropertyType::Bool, .values = {"true", "false"}};
    screen.frame(2);
    screen.click(left + 8.0f, y);
    CHECK(p.values == std::vector<std::string>({"true", "true"}));
    screen.click(left + 8.0f, y);
    CHECK(p.values == std::vector<std::string>({"false", "false"}));
    // Text; and nothing changes a row that is only shown
    p = {.key = "tag", .type = PropertyType::Text, .values = {"a", "b"}};
    screen.frame(2);
    type(screen, left + 30.0f, y, "door");
    CHECK(p.values == std::vector<std::string>({"door", "door"}));
    p = {.key = "id", .type = PropertyType::ReadOnly, .values = {"a", "b"}, .standard = "c"};
    changes = 0;
    screen.frame(2);
    screen.click(left + 8.0f, y);
    CHECK(changes == 0 && p.values == std::vector<std::string>({"a", "b"}));
}

// Boxes at known places, 13 px to the font size times the zoom: a link pulled from dot to dot, one dropped on the canvas, moving, deleting
void graphView() {
    Screen screen;
    mkkit::GraphView graph;
    std::vector<mkkit::GraphBox> boxes(2);
    boxes[0] = {.key = "a", .title = "A", .out = true, .rows = {{.text = "first", .out = true}, {.text = "second"}}, .width = 8.0f};
    boxes[1] = {.key = "b b", .title = "B", .in = true, .out = true, .width = 8.0f}; // keys may hold spaces
    std::vector<mkkit::GraphLink> links;
    mkkit::GraphView::Result last;
    mkkit::GraphView::Where menu;
    int menus = 0, moves = 0;
    bool forbid = false, readOnly = false;
    bool search = false;
    char text[16] = {};
    screen.draw = [&] {
        if (search) {
            ImGui::SetCursorPos(ImVec2(500, 0));
            ImGui::SetNextItemWidth(90.0f);
            ImGui::InputText("##search", text, sizeof(text));
        }
        ImGui::SetCursorPos(ImVec2(0, 0));
        const auto done = graph.draw("##graph", boxes, links, ImVec2(600, 400), {.menu = [&](const mkkit::GraphView::Where& w) {
            menu = w, ++menus;
            ImGui::MenuItem("x");
        }, .allowed = [&](const mkkit::GraphEnd&, const mkkit::GraphEnd&) { return !forbid; }, .readOnly = readOnly});
        if (done.selection || done.linked || done.opened || !done.removed.empty() || done.removedLink >= 0 || done.removedRow >= 0) last = done;
        if (done.linked) links.push_back({done.from, done.to});
        if (done.removedLink >= 0) links.erase(links.begin() + done.removedLink);
        for (const std::string& key : done.removed) std::erase_if(boxes, [&](const mkkit::GraphBox& b) { return b.key == key; });
        moves += done.moved;
    };
    screen.frame(2);
    CHECK(graph.placed().empty()); // placed by itself
    graph.setPlaces("1 1 a\n20 1 b b\nnonsense\n");
    CHECK(graph.placed().size() == 2 && graph.places() == "1.00 1.00 a\n20.00 1.00 b b\n");
    screen.frame(2);
    // Fitted: 27 + 3 font sizes wide, and a box of two rows high
    const float font = ImGui::GetFontSize(), em = font * std::min(1.0f, 600.0f / (30.0f * font));
    const ImVec2 pan((600.0f - 29.0f * em) * 0.5f, 0.0f);
    const float high = 2.0f + 2.0f * (1.25f + 0.7f) + 0.3f, top = (400.0f - (2.0f + high) * em) * 0.5f;
    const auto at = [&](float x, float y) { return ImVec2(pan.x + x * em, top + y * em); };
    const ImVec2 outA = at(9.0f, 2.0f), row = at(9.0f, 1.0f + 2.0f + 0.975f), inB = at(20.0f, 2.0f), titleB = at(24.0f, 2.0f);
    screen.drag(row.x, row.y, inB.x, inB.y);
    CHECK(links.size() == 1 && links[0].from == (mkkit::GraphEnd{"a", 0}) && links[0].to == (mkkit::GraphEnd{"b b", -1}));
    screen.drag(inB.x, inB.y, outA.x, outA.y); // from the other end: the same way round
    CHECK(links.size() == 2 && links[1].from == (mkkit::GraphEnd{"a", -1}));
    forbid = true;
    screen.drag(outA.x, outA.y, titleB.x, titleB.y);
    CHECK(links.size() == 2);
    forbid = false;
    readOnly = true;
    screen.drag(outA.x, outA.y, titleB.x, titleB.y);
    CHECK(links.size() == 2);
    readOnly = false; // it moved the box instead
    graph.setPlaces("1 1 a\n20 1 b b\n"), graph.fit(), graph.clearSelection();
    screen.frame(2);
    // Dropped on the canvas: the menu with where it came from
    const ImVec2 empty = at(14.0f, 7.0f);
    screen.drag(outA.x, outA.y, empty.x, empty.y);
    screen.frame(2);
    CHECK(menus > 0 && menu.pulled && menu.from == (mkkit::GraphEnd{"a", -1}) && near(menu.at.x, 14.0f, 0.2f) && near(menu.at.y, 7.0f, 0.2f));
    screen.click(empty.x, empty.y + 60.0f); // closes the menu
    // A row, a double click, a link
    const ImVec2 second = at(5.0f, 1.0f + 2.0f + 1.95f * 1.5f);
    screen.click(second.x, second.y);
    CHECK(graph.selectedBox() == "a" && graph.selectedRow() == 1);
    screen.doubleClick(titleB.x, titleB.y);
    CHECK(last.opened && last.openedAt.box == "b b" && last.openedAt.row == -1);
    graph.selectLink(mkkit::GraphView::linkKey(links[0]));
    const auto press = [&](ImGuiKey key) {
        for (const bool down : {true, false}) {
            ImGui::GetIO().AddKeyEvent(key, down);
            screen.frame();
        }
    };
    press(ImGuiKey_Delete);
    CHECK(links.size() == 1 && boxes.size() == 2);
    // Moved, renamed, deleted
    moves = 0;
    screen.drag(titleB.x, titleB.y, titleB.x + 3.0f * em, titleB.y + 4.0f * em);
    CHECK(moves == 1 && near(graph.placed().at("b b").x, 23.0f, 0.3f) && near(graph.placed().at("b b").y, 5.0f, 0.3f));
    graph.rename("b b", "c"), boxes[1].key = "c";
    CHECK(graph.selectedBox() == "c" && graph.placed().contains("c") && !graph.placed().contains("b b"));
    // A new one beside what it is linked with, on top of nothing
    boxes.push_back({.key = "new", .title = "New", .in = true, .width = 8.0f});
    links = {{{"c", -1}, {"new", -1}}};
    screen.frame(2);
    CHECK(graph.placed().contains("new") && graph.placed().at("new").x > graph.placed().at("c").x + 8.0f);
    press(ImGuiKey_Delete);
    CHECK(boxes.size() == 2 && boxes[1].key == "new");
    screen.frame(2);
    CHECK(graph.selected().empty());
    // Keys go to what was used last: Delete after a search field deletes nothing
    graph.select("new");
    search = true;
    screen.click(540.0f, 8.0f);
    CHECK(ImGui::GetIO().WantTextInput);
    press(ImGuiKey_Enter), press(ImGuiKey_Delete), press(ImGuiKey_Delete);
    CHECK(!ImGui::GetIO().WantTextInput && boxes.size() == 2);
}

#ifdef MKKIT_TEST_NODES
void nodes() {
    Screen screen;
    mkkit::NodeCanvas canvas;
    std::map<int, ImVec2> graph = {{1, ImVec2(40, 40)}, {2, ImVec2(240, 40)}};
    std::vector<mkkit::NodeLink> links;
    std::map<int, ImVec2> outputs, inputs; // on screen
    bool place = true, add = false;
    int picked = 0;
    screen.draw = [&] {
        canvas.begin();
        for (const auto& [id, at] : graph) {
            if (place) canvas.place(id, at);
            canvas.node(id, "Node", [&, id = id] {
                canvas.input(0, "a");
                inputs[id] = ImVec2(ImGui::GetItemRectMin().x, (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);
                canvas.output(0, "out", 80.0f);
                outputs[id] = ImVec2(ImGui::GetItemRectMax().x, (ImGui::GetItemRectMin().y + ImGui::GetItemRectMax().y) * 0.5f);
            });
        }
        for (const mkkit::NodeLink& l : links) canvas.link(l);
        place = false;
        const mkkit::NodeCanvas::Result done = canvas.end([&] { return std::exchange(add, false) ? 3 : 0; }, true);
        if (done.added) graph[done.added] = {};
        picked = done.picked;
        for (const mkkit::NodeLink& l : done.connected) links.push_back(l);
        for (const mkkit::NodeLink& l : done.removedLinks) std::erase(links, l);
        for (const int id : done.removedNodes) {
            graph.erase(id);
            std::erase_if(links, [&](const mkkit::NodeLink& l) { return l.from == id || l.to == id; });
        }
        if (done.added || !done.removedNodes.empty()) return; // positions from the next frame on
        for (auto& [id, at] : graph) at = canvas.position(id);
    };
    screen.frame(3);
    CHECK(graph[1].x == 40.0f && graph[2].x == 240.0f);
    // A link drawn from the input is the same as one from the output
    const float pad = ImGui::GetStyle().WindowPadding.x + 1.0f;
    screen.drag(inputs[2].x - pad, inputs[2].y, outputs[1].x + pad, outputs[1].y);
    CHECK(links.size() == 1 && links[0] == mkkit::NodeLink({1, 0, 2, 0}));
    // Dragged by its title, picked, deleted with its link
    const ImVec2 title(inputs[2].x + 10.0f, inputs[2].y - 24.0f);
    screen.drag(title.x, title.y, title.x + 50.0f, title.y + 30.0f);
    CHECK(near(graph[2].x, 290.0f, 3.0f) && near(graph[2].y, 70.0f, 3.0f));
    screen.click(title.x + 50.0f, title.y + 30.0f);
    screen.frame();
    CHECK(picked == 2);
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Delete, true);
    screen.frame();
    ImGui::GetIO().AddKeyEvent(ImGuiKey_Delete, false);
    screen.frame(2);
    CHECK(graph.size() == 1 && links.empty() && graph.contains(1));
    // The menu: a new node where it opened
    screen.click(300.0f, 250.0f, 1);
    screen.frame();
    add = true;
    screen.frame(3);
    CHECK(graph.contains(3) && graph[3].y > 200.0f);
}
#endif

// Renaming an asset: typed, checked, written with Enter; not while the app has unsaved work or a use can't be changed
void assetRename() {
    namespace fs = std::filesystem;
    using Kind = mkkit::AssetRename::Result::Kind;
    const fs::path root = fs::current_path() / "asset_rename_test";
    fs::remove_all(root);
    const std::string project = mkcontract::utf8Of(root);
    const auto put = [&](const char* file, const std::string& text) { CHECK(mkcontract::writeFile(mkcontract::joinPath(project, file), text)); };
    const auto there = [&](const char* file) { return mkcontract::pathExists(mkcontract::joinPath(project, file)); };
    put("mealkit.project", "name One\n");
    put("assets/models/tree.glb", "x");
    put("assets/scenes/a.scene", "model models/tree.glb\n");
    put("assets/ui/a.ui", "x\n");
    put("modules/m/assets/ui/b.ui", "use a ui/a.ui\n");

    Screen screen;
    mkkit::AssetRename rename;
    mkkit::AssetRename::Result last;
    bool unsaved = true;
    screen.draw = [&] {
        if (auto r = rename.draw(unsaved, false); r.kind != Kind::None) last = std::move(r);
    };
    const auto key = [&](ImGuiKey k) {
        for (const bool down : {true, false}) {
            ImGui::GetIO().AddKeyEvent(k, down);
            screen.frame();
        }
    };
    const auto type = [&](const char* text) { // over all of it: the field starts selected
        screen.frame(3);
        ImGui::GetIO().AddInputCharactersUTF8(text);
        screen.frame(30); // half a second
    };
    rename.openRename(project, "models/tree.glb");
    type("models/oak.glb");
    key(ImGuiKey_Enter);
    CHECK(rename.isOpen() && last.kind == Kind::None && there("assets/models/tree.glb")); // unsaved work
    key(ImGuiKey_Escape);
    if (rename.isOpen()) key(ImGuiKey_Escape); // the first one left the field
    CHECK(!rename.isOpen());

    unsaved = false;
    rename.openRename(project, "models/tree.glb");
    type("models/oak.png"); // another ending
    key(ImGuiKey_Enter);
    CHECK(rename.isOpen() && there("assets/models/tree.glb"));
    rename = {};
    screen.frame(2);
    rename.openRename(project, "models/tree.glb");
    type("models/oak.glb");
    key(ImGuiKey_Enter);
    CHECK(!rename.isOpen() && last.kind == Kind::Renamed && last.done.places() == 1 && there("assets/models/oak.glb") && !there("assets/models/tree.glb"));
    CHECK(mkkit::AssetRename::sentence(last.done) == "Renamed models/tree.glb to models/oak.glb. Places changed: 1");
    mkcontract::AssetRename back;
    std::string notice;
    CHECK(mkkit::AssetRename::undo(project, back, notice) && back.to == "models/tree.glb" && there("assets/models/tree.glb"));
    CHECK(notice == "Renamed models/oak.glb to models/tree.glb. Places changed: 1");
    CHECK(!mkkit::AssetRename::undo(project, back, notice) && notice.starts_with("Cannot undo the rename: "));

    last = {};
    rename.openRename(project, "ui/a.ui"); // a module names it
    type("ui/c.ui");
    key(ImGuiKey_Enter);
    CHECK(rename.isOpen() && last.kind == Kind::None && there("assets/ui/a.ui"));
    rename = {};
    screen.frame(2);
    fs::remove_all(root);
}

} // namespace

int main() {
    mkkit::setLanguage("en");
    points();
    curve();
    gradient();
    timeline();
    properties();
    assetRename();
    graphView();
#ifdef MKKIT_TEST_NODES
    nodes();
#endif
    std::printf(g_failed ? "FAIL: %d\n" : "PASS\n", g_failed);
    return g_failed ? 1 : 0;
}
