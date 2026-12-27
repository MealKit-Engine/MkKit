// The parts of MkKit that work without a window: the string tables and the suite language setting.
#include "mkkit/FuzzyMatch.h"
#include "mkkit/KitText.h"
#include "mkkit/Language.h"
#include "mkkit/Recovery.h"
#include "mkkit/StringsTest.h"
#include "mkkit/UndoStack.h"
#include "mkkit/Strings.h"
#include "mkkit/TextChange.h"

#include <mkcontract/Files.h>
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

// Unsaved work of sessions that end, crash (the object goes away without close()) and run side by side
void testRecovery(const std::filesystem::path& root) {
    namespace fs = std::filesystem;
    using mkkit::Recovery;
    using Files = std::vector<mkkit::RecoveryFile>;
    const std::string user = mkcontract::utf8Of(root / "app"), project = mkcontract::utf8Of(root / "Game"), other = mkcontract::utf8Of(root / "Other");
    fs::create_directories(root / "Game/assets");
    const std::string file = mkcontract::joinPath(project, "assets/a b.fx");
    mkcontract::writeFile(file, "disk");
    const auto left = [&] { std::error_code ec; int n = 0; for (fs::recursive_directory_iterator it(root / "app", ec), end; !ec && it != end; ++it) n += it->is_regular_file(); return n; };
    const double k = Recovery::kSeconds;

    { // a clean end leaves nothing
        Recovery r;
        r.open(user, project);
        CHECK(r.found().empty());
        CHECK(r.update(1.0, [] { return Files{{"assets/a b.fx", "edit"}}; }));
        CHECK(left() == 0); // not at once
        CHECK(r.update(1.0 + k, [] { return Files{{"assets/a b.fx", "edit"}}; }));
        CHECK(left() == 3);
        r.close();
        CHECK(left() == 0);
    }
    { // saved: nothing is kept any more
        Recovery r;
        r.open(user, project);
        r.update(1.0, [] { return Files{}; });
        r.update(1.0 + k, [] { return Files{{"assets/a b.fx", "edit"}}; });
        r.update(1.0 + 2 * k, [] { return Files{}; });
        CHECK(left() == 0);
    }
    { // a crash after two edits, one of them of a new file
        Recovery r;
        r.open(user, project);
        r.update(1.0, [] { return Files{}; });
        r.update(1.0 + k, [] { return Files{{"assets/a b.fx", "first"}}; });
        r.update(1.0 + 2 * k, [] { return Files{{"assets/a b.fx", "second\nline"}, {"assets/new.fx", "new"}}; });
        CHECK(left() == 4);
        Recovery second; // another window while this one works
        second.open(user, project);
        CHECK(second.found().empty());
    }
    {
        Recovery r;
        r.open(user, other); // another project isn't asked about it
        CHECK(r.found().empty());
        r.open("", project);
        CHECK(r.found().empty());
        r.open(user, project);
        CHECK(r.found().size() == 2 && r.foundTime().size() == 16);
        if (r.found().size() == 2) {
            CHECK(r.found()[0].path == "assets/a b.fx" && r.found()[0].text == "second\nline" && !r.found()[0].changed);
            CHECK(r.found()[1].path == "assets/new.fx" && r.found()[1].text == "new" && !r.found()[1].changed);
        }
        r.later();
        CHECK(r.found().empty() && left() == 4);
    }
    mkcontract::writeFile(file, "somebody else's");
    {
        Recovery r;
        r.open(user, project);
        CHECK(r.found().size() == 2 && r.found()[0].changed && !r.found()[1].changed);
        const Files taken = r.take();
        CHECK(taken.size() == 2 && r.found().empty() && left() == 4);
    } // it crashes again right after
    {
        Recovery r;
        r.open(user, project);
        const Files taken = r.take();
        CHECK(taken.size() == 2);
        r.update(1.0, [&] { return taken; });
        r.update(1.0 + k, [&] { return taken; });
        CHECK(left() == 4);
        r.update(1.0 + 2 * k, [] { return Files{}; }); // saved
        CHECK(left() == 0);
        r.update(1.0 + 3 * k, [&] { return taken; });
    }
    { // a file cut short is left out, one that was saved after all isn't asked about
        mkcontract::writeFile(file, "second\nline");
        for (fs::recursive_directory_iterator it(root / "app"), end; it != end; ++it) {
            std::string text;
            if (it->is_regular_file() && it->path().filename() != "lock" && mkcontract::readFile(mkcontract::utf8Of(it->path()), text) && text == "new")
                mkcontract::writeFile(mkcontract::utf8Of(it->path()), "ne");
        }
        Recovery r;
        r.open(user, project);
        CHECK(r.found().empty() && left() == 0);
        r.update(1.0, [] { return Files{}; });
        r.update(1.0 + k, [] { return Files{{"assets/new.fx", "x"}}; });
    }
    {
        Recovery r;
        r.open(user, project);
        CHECK(r.found().size() == 1);
        r.drop();
        CHECK(r.found().empty() && left() == 0);
        // The folder can't be written: said once
        fs::remove_all(root / "app");
        mkcontract::writeFile(user, "a file where the folder should be");
        r.update(1.0, [] { return Files{}; });
        CHECK(!r.update(1.0 + k, [] { return Files{{"assets/new.fx", "x"}}; }));
        CHECK(r.update(1.0 + 2 * k, [] { return Files{{"assets/new.fx", "x"}}; }));
    }
}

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
    // Undo: a marked change settles into one step once no widget is active
    {
        mkkit::UndoStack<int> undo;
        undo.reset(1);
        undo.mark();
        undo.settle(true, [] { return 2; });
        CHECK(!undo.canStep(true));
        undo.settle(false, [] { return 3; });
        int value = 0;
        CHECK(undo.step(true, value) && value == 1);
        CHECK(undo.step(false, value) && value == 3);
        CHECK(!undo.step(false, value));
        mkkit::History<int> history(2);
        int now = 4;
        history.push(1);
        history.push(2);
        history.push(2);
        history.push(3); // the limit drops the oldest
        CHECK(history.step(true, now) && now == 3);
        CHECK(history.peek(false) && *history.peek(false) == 4);
        history.flip(false);
        CHECK(history.step(true, now) && now == 4);
        CHECK(history.step(true, now) && now == 2);
        CHECK(!history.canStep(true));
    }
    // Names of the steps: given, or asked for once and kept over undo and redo
    {
        int asked = 0;
        const auto describe = [&](int before, int after) { return ++asked, std::to_string(before) + ">" + std::to_string(after); };
        using Names = std::vector<std::string>;
        mkkit::History<int> history;
        int now = 5;
        history.push(1);
        history.push(2, "given");
        history.push(3);
        CHECK(history.names(now, describe) == (Names{"1>2", "given", "3>5"}) && asked == 2);
        now = 6; // the newest one goes on
        CHECK(history.names(now, describe) == (Names{"1>2", "given", "3>6"}) && asked == 3);
        CHECK(history.step(true, now) && history.step(true, now) && now == 2 && history.steps(true) == 1 && history.steps(false) == 2);
        CHECK(history.names(now, describe) == (Names{"1>2", "given", "3>6"}));
        asked = 0;
        CHECK(history.names(now, describe).size() == 3 && asked == 0);
        CHECK(history.step(false, now) && now == 3 && history.names(now, describe) == (Names{"1>2", "given", "3>6"}));
        history.push(3);
        CHECK(history.steps(false) == 0);
    }
    // What an edit did
    {
        using mkkit::describeTextChange;
        const std::string ui = "board a\n  frame panel\n    pos 0 0\n    radius 16\n  end\n";
        CHECK(describeTextChange(ui, ui).empty());
        CHECK(describeTextChange(ui, "board a\n  frame panel\n    pos 0 0\n    radius 20\n  end\n") == "panel: radius 16 \xE2\x86\x92 20");
        CHECK(describeTextChange(ui, "board a\n  frame panel\n    pos 0 0\n    radius 16\n    gap 4\n  end\n") == "panel: + gap 4");
        CHECK(describeTextChange(ui, "board a\n") == "a: - frame panel  (4 lines)");
        CHECK(describeTextChange(ui, "board b\n  frame panel\n    pos 0 0\n    radius 16\n  end\n") == "board a \xE2\x86\x92 b");
        CHECK(describeTextChange("event hit\nvolume 1\n", "event hit\nvolume 0.5\npitch 2\n", {"event"}) == "hit: volume 1 \xE2\x86\x92 0.5  (2 lines)");
        // A header written anew is no news beside a real change, and still is one alone
        CHECK(describeTextChange("event hit\nvolume 1\n", "# Written by a tool\n@format x 2\n\nevent hit\nvolume 2\n", {"event"}) == "hit: volume 1 \xE2\x86\x92 2");
        CHECK(describeTextChange("# a\n", "# b\n") == "# a \xE2\x86\x92 b");
        CHECK(describeTextChange("", "event hit\n", {"event"}) == "+ event hit" && !describeTextChange("a\n", "a\n\n").empty());
        CHECK(mkkit::shortText("\xEA\xB0\x80\xEB\x82\x98\xEB\x8B\xA4", 8) == "\xEA\xB0\x80..." && mkkit::shortText("abc", 3) == "abc");
    }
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

    testRecovery(user / "recovery");
    fs::remove_all(user);
    if (g_failed) {
        std::printf("FAIL (%d)\n", g_failed);
        return 1;
    }
    std::printf("PASS\n");
    return 0;
}
