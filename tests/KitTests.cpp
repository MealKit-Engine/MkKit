// The parts of MkKit that work without a window: the string tables and the suite language setting.
#include "mkkit/FuzzyMatch.h"
#include "mkkit/KitText.h"
#include "mkkit/Language.h"
#include "mkkit/StringsTest.h"
#include "mkkit/Strings.h"

#include <mkcontract/User.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>

namespace app {
MKKIT_APP_STRINGS
namespace {
constexpr mkkit::Translation kKorean[] = {{"Save", "저장"}, {"%d files", "파일 %d개"}, {"Save", "second line"}};
}
const mkkit::Strings kStrings(kKorean);
} // namespace app

namespace {

int g_failed = 0;
#define CHECK(x)                                                  \
    do {                                                          \
        if (!(x)) {                                               \
            std::printf("  FAIL line %d: %s\n", __LINE__, #x);   \
            ++g_failed;                                           \
        }                                                         \
    } while (0)

} // namespace

int main() {
    namespace fs = std::filesystem;
    const fs::path user = fs::temp_directory_path() / "mkkit_tests_user";
    fs::remove_all(user);
    fs::create_directories(user);
#if defined(_WIN32)
    _putenv_s("MEALKIT_USER_DIR", user.string().c_str());
#else
    setenv("MEALKIT_USER_DIR", user.string().c_str(), 1);
#endif

    // The palette's matching
    CHECK(mkkit::fuzzyScore("Save Scene", "") == 0);
    CHECK(mkkit::fuzzyScore("Save Scene", "svsc") > 0);
    CHECK(mkkit::fuzzyScore("Save Scene", "SAVE") > mkkit::fuzzyScore("Save Scene", "ave"));
    CHECK(mkkit::fuzzyScore("Save Scene", "xyz") == -1);
    CHECK(mkkit::fuzzyScore("\xEC\x94\xAC \xEC\xA0\x80\xEC\x9E\xA5", "\xE3\x85\x86\xE3\x85\x88") > 0); // Korean initials
    // Every text the kit shows has its Korean line
    CHECK(mkkit::checkStrings(MKKIT_SOURCE_DIR, &mkkit::hasKitText, 15) == 0);

    app::setLanguage("fr"); // anything but "en" is Korean
    CHECK(std::strcmp(app::language(), "ko") == 0);
    CHECK(std::strcmp(app::tr("Save"), "저장") == 0);
    CHECK(app::trf("%d files", 3) == "파일 3개");
    CHECK(std::strcmp(app::tr("Open"), "Open") == 0);
    CHECK(app::hasTranslation("Save") && !app::hasTranslation("Open"));
    app::setLanguage("en");
    CHECK(std::strcmp(app::tr("Save"), "Save") == 0);

    // Before a load or save, following only notes the file: the language set in code stays
    CHECK(!mkkit::followLanguage());
    CHECK(std::strcmp(mkkit::language(), "en") == 0);

    mkkit::loadLanguage(); // no setting yet: Korean
    CHECK(std::strcmp(mkkit::language(), "ko") == 0);
    CHECK(mkkit::saveLanguage("en"));
    CHECK(mkcontract::editorSetting("language") == "en");
    CHECK(std::strcmp(mkkit::language(), "en") == 0);

    fs::remove_all(user);
    if (g_failed) {
        std::printf("FAIL (%d)\n", g_failed);
        return 1;
    }
    std::printf("PASS\n");
    return 0;
}
