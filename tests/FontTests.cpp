// loadFonts finds a font with Hangul on this system: without one the whole Korean UI shows as "??". And icons are centered on
// the text beside them, whatever font that is.
#include "mkkit/Controls.h"
#include "mkkit/Fonts.h"

#include <cmath>
#include <cstdio>

namespace {

// The middle of what a glyph draws, from its pixels in the atlas (the boxes of the icon font start at a stray point)
float middle(ImFont* font, float size, ImWchar c) {
    const ImFontGlyph* glyph = font->GetFontBaked(size)->FindGlyph(c);
    ImTextureData* texture = ImGui::GetIO().Fonts->TexData;
    const auto pixel = [](float uv, int length) { return static_cast<int>(uv * static_cast<float>(length) + 0.5f); };
    const int x0 = pixel(glyph->U0, texture->Width), x1 = pixel(glyph->U1, texture->Width);
    const int y0 = pixel(glyph->V0, texture->Height), y1 = pixel(glyph->V1, texture->Height);
    int first = -1, last = -1;
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x) {
            const unsigned char* p = static_cast<const unsigned char*>(texture->GetPixelsAt(x, y));
            if (p[texture->BytesPerPixel - 1] < 96) continue; // alpha
            if (first < 0) first = y;
            last = y;
        }
    if (first < 0) return -1000.0f;
    const float scale = (glyph->Y1 - glyph->Y0) / static_cast<float>(y1 - y0);
    return glyph->Y0 + (static_cast<float>(first - y0) + static_cast<float>(last + 1 - y0)) * 0.5f * scale;
}

} // namespace

int main() {
    ImGui::CreateContext();
    int failed = 0;
    {
        const mkkit::Fonts& fonts = mkkit::loadFonts("");
        for (ImFont* font : {fonts.regular, fonts.semibold}) {
            // a syllable and a compatibility jamo
            if (!font || !font->IsGlyphInFont(0xD55C) || !font->IsGlyphInFont(0x3146)) ++failed;
        }
        if (failed) std::printf("FAIL: no Korean glyphs (candidate list in src/Fonts.cpp)\n");
        // Kana and a Chinese character, where the system has a font for them (not every test machine does)
        if (std::FILE* cjk = std::fopen("/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", "rb")) {
            std::fclose(cjk);
            for (ImFont* font : {fonts.regular, fonts.semibold})
                if (!font->IsGlyphInFont(0x3042) || !font->IsGlyphInFont(0x4E2D)) {
                    std::printf("FAIL: no Japanese or Chinese glyphs\n");
                    ++failed;
                }
        }
    }
    ImGui::DestroyContext();

    // The bundled fonts, then the system's text font with the same icons (no Pretendard beside the icon font)
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(400, 300);
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    const mkkit::Fonts& fonts = mkkit::loadFonts(MKKIT_TEST_ICON_FONT);
    if (!fonts.icons) {
        std::printf("FAIL: no icon font at %s\n", MKKIT_TEST_ICON_FONT);
        ++failed;
    }
    ImGui::NewFrame();
    for (ImFont* font : {fonts.regular, fonts.semibold})
        for (const float size : {13.0f, 16.0f, 18.0f, 20.0f, 24.0f, 32.0f})
            // Stop (a square) and Add against a capital and a syllable: within a pixel (glyphs sit on whole pixels)
            for (const ImWchar icon : {0xF72A, 0xF109})
                for (const ImWchar text : {0x48, 0xAC00}) {
                    const float off = middle(font, size, icon) - middle(font, size, text);
                    if (std::fabs(off) <= 1.0f + size * 0.02f) continue;
                    std::printf("FAIL: icon %X is %.1f px off %X at size %.0f\n", icon, static_cast<double>(off), text, static_cast<double>(size));
                    ++failed;
                }
    // An icon button's glyph is in the middle of its square, also where the padding leaves less room than the glyph needs
    ImGui::GetStyle().FramePadding = ImVec2(8.0f, 4.0f);
    ImGui::SetNextWindowSize(ImVec2(300, 200));
    ImGui::Begin("w");
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const int first = draw->VtxBuffer.Size;
    mkkit::iconButton("\xEF\x9C\xAA", "Stop"); // clear until hovered: the only vertices are the glyph's
    float left = 1e9f;
    for (int i = first; i < draw->VtxBuffer.Size; ++i) left = std::fmin(left, draw->VtxBuffer[i].pos.x);
    const ImFontGlyph* stop = ImGui::GetFontBaked()->FindGlyph(0xF72A);
    const float off = left - stop->X0 + stop->AdvanceX * 0.5f - (ImGui::GetItemRectMin().x + ImGui::GetItemRectMax().x) * 0.5f;
    if (draw->VtxBuffer.Size == first || std::fabs(off) > 1.0f) {
        std::printf("FAIL: the glyph is %.1f px from the middle of its button\n", static_cast<double>(off));
        ++failed;
    }
    ImGui::End();
    ImGui::EndFrame();
    ImGui::DestroyContext();
    if (!failed) std::printf("PASS\n");
    return failed ? 1 : 0;
}
