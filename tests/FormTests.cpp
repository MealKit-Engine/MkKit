// Form rows (Form.h) in panels of different widths: controls that never grow across the panel or run out of it.
#include "mkkit/Form.h"

#include <cmath>
#include <cstdio>

namespace form = mktool::form;

namespace {

int g_failed = 0;
#define CHECK(x)                                                \
    do {                                                        \
        if (!(x)) {                                             \
            std::printf("  FAIL line %d: %s\n", __LINE__, #x); \
            ++g_failed;                                         \
        }                                                       \
    } while (0)

struct Row {
    float width = 0.0f, y0 = 0.0f, left = 0.0f, right = 0.0f, panelRight = 0.0f, top = 0.0f;
};

Row row(float panel, float maxWidth = form::kValueWidth) {
    Row r;
    ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(panel, 400));
    ImGui::Begin("panel", nullptr, ImGuiWindowFlags_NoSavedSettings);
    r.panelRight = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    r.y0 = ImGui::GetCursorScreenPos().y;
    static float v = 0.5f;
    r.width = form::label("A name longer than its column", nullptr, maxWidth);
    form::slider("##v", &v, 0.0f, 1.0f);
    r.left = ImGui::GetItemRectMin().x;
    r.right = ImGui::GetItemRectMax().x;
    r.top = ImGui::GetItemRectMin().y;
    ImGui::End();
    ImGui::Render();
    return r;
}

// How many lines four buttons take
int lines(float panel) {
    ImGui::NewFrame();
    ImGui::SetNextWindowSize(ImVec2(panel, 400));
    ImGui::Begin("buttons", nullptr, ImGuiWindowFlags_NoSavedSettings);
    const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    int count = 0;
    float y = -1.0f;
    for (int i = 0; i < 4; ++i) {
        ImGui::PushID(i);
        if (i) form::sameLineIfFits(80.0f);
        ImGui::Button("b", ImVec2(80, 0));
        CHECK(ImGui::GetItemRectMax().x <= right + 0.5f);
        if (ImGui::GetItemRectMin().y != y) ++count;
        y = ImGui::GetItemRectMin().y;
        ImGui::PopID();
    }
    ImGui::End();
    ImGui::Render();
    return count;
}

bool g_open = false;
void fold(bool open) {
    ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(300, 200));
    ImGui::Begin("fold", nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar);
    g_open = form::foldSection("Timing", "0.2 s", open);
    ImGui::End();
    ImGui::Render();
}

} // namespace

int main() {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(2000, 1000);
    io.DeltaTime = 1.0f / 60.0f;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    io.Fonts->AddFontDefault();

    const Row wide = row(1400), middle = row(320), narrow = row(150);
    CHECK(wide.width == form::kValueWidth);
    CHECK(std::fabs(wide.right - wide.left - wide.width) < 1.0f);
    CHECK(wide.top == wide.y0);
    CHECK(row(1400, form::kWide).right > 1300.0f);
    CHECK(middle.right <= middle.panelRight + 0.5f && middle.width > 150.0f && middle.top == middle.y0);
    // Under its name, with the whole width
    CHECK(narrow.top > narrow.y0 && narrow.right <= narrow.panelRight + 0.5f && narrow.width > 120.0f);
    // At 200% the limit is in pixels of that scale
    ImGui::GetStyle().FontScaleDpi = 2.0f;
    CHECK(row(1400).width == form::kValueWidth * 2.0f);
    ImGui::GetStyle().FontScaleDpi = 1.0f;

    CHECK(lines(600) == 1);
    CHECK(lines(220) == 2);
    CHECK(lines(120) == 4);

    fold(false);
    CHECK(!g_open);
    io.AddMousePosEvent(60, 18);
    for (int i = 0; i < 4; ++i) fold(false);
    io.AddMouseButtonEvent(0, true);
    fold(false);
    io.AddMouseButtonEvent(0, false);
    for (int i = 0; i < 3; ++i) fold(false);
    CHECK(g_open); // stays what the user picked

    ImGui::DestroyContext();
    std::printf(g_failed ? "FAIL (%d)\n" : "PASS\n", g_failed);
    return g_failed ? 1 : 0;
}
