// loadFonts finds a font with Hangul on this system: without one the whole Korean UI shows as "??".
#include "mkkit/Fonts.h"

#include <cstdio>

int main() {
    ImGui::CreateContext();
    const mkkit::Fonts& fonts = mkkit::loadFonts("");
    int failed = 0;
    for (ImFont* font : {fonts.regular, fonts.semibold}) {
        // a syllable and a compatibility jamo
        if (!font || !font->IsGlyphInFont(0xD55C) || !font->IsGlyphInFont(0x3146)) ++failed;
    }
    ImGui::DestroyContext();
    std::printf(failed ? "FAIL: no Korean glyphs (candidate list in src/Fonts.cpp)\n" : "PASS\n");
    return failed ? 1 : 0;
}
