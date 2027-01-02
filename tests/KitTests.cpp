// The parts of MkKit that work without a window: the language files and the suite language setting.
#include "mkkit/FuzzyMatch.h"
#include "mkkit/GraphLayout.h"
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

// Language files of an app, the kit and the user's packs, and the language of the first start
void testStrings(const std::filesystem::path& user) {
    namespace fs = std::filesystem;
    const std::string own = mkcontract::utf8Of(user / "app/strings"), kit = own + "/mkkit", packs = mkcontract::utf8Of(user / "languages");
    fs::create_directories(user / "app/strings/mkkit");
    fs::create_directories(user / "languages");
    const auto write = [](const std::string& folder, const char* name, const std::string& text) { CHECK(mkcontract::writeFile(folder + "/" + name, text)); };
    write(own, "ko.txt",
          "\xEF\xBB\xBF# comment\r\n#name = 한국어\r\nSave = 저장\r\n%d files = 파일 %d개\r\n\r\nSave = second line\r\nno translation here\r\n"
          "Off \\= 0 = 0 = 끔\r\nTwo\\nlines\\\\ = 두\\n줄\\\\\r\n\\#1 = 1번\r\n%s of %d = %d의 %s\r\n%.1f m = %.0f미터\r\nEmpty = \r\n%d%% done = %d%% 됨\r\nOver 100 % it crackles = 100 %가 넘으면 끊겨요\r\n#name = late\r\nLast = 끝");
    write(own, "en.txt", "Save = no file for English\n");
    write(own, "notes.md", "Save = no language\n");
    write(own, "1x.txt", "Save = no language code\n");
    write(kit, "ko.txt", "#name = kit\nSave = kit\nOK = 확인\n");
    write(kit, "ja.txt", "OK = はい\n");
    write(packs, "ko.txt", "Open = 열기\nSave = pack\n");
    write(packs, "pt-BR.txt", "#name = Português\nSave = Salvar\n");
    mkkit::loadStrings({own, kit, packs, own + "/not there", ""});

    const auto& all = mkkit::languages();
    CHECK(all.size() == 4 && all[0].code == "ja" && all[0].name == "ja" && all[1].code == "ko" && all[1].name == "한국어" && all[2].name == "Português" && all[3].code == "en");
    const std::vector<std::string> problems = {"ko.txt:6: a second line for \"Save\"", "ko.txt:7: no \" = \"", "ko.txt:11: other printf formats than \"%s of %d\"",
                                               "ko.txt:13: no translation of \"Empty\""};
    CHECK(mkkit::stringProblems() == problems);

    CHECK(app::setLanguage("ko") && std::strcmp(app::language(), "ko") == 0);
    const auto shows = [](const char* english, const char* text) { return std::strcmp(app::tr(english), text) == 0; };
    CHECK(shows("Save", "저장") && shows("OK", "확인") && shows("Open", "열기") && shows("Last", "끝")); // the app's, the kit's, the pack's
    CHECK(shows("Off = 0", "0 = 끔") && shows("Two\nlines\\", "두\n줄\\") && shows("#1", "1번"));
    CHECK(shows("%s of %d", "%s of %d") && shows("Empty", "Empty") && shows("Over 100 % it crackles", "100 %가 넘으면 끊겨요") && shows("Quit", "Quit"));
    CHECK(app::trf("%d files", 3) == "파일 3개" && app::trf("%.1f m", 2.0) == "2미터" && app::trf("%d%% done", 5) == "5% 됨");
    CHECK(app::hasTranslation("OK") == false && !app::hasTranslation("Quit")); // pt-BR has no OK
    CHECK(app::setLanguage("pt-BR") && shows("Save", "Salvar") && shows("OK", "OK"));
    CHECK(!app::setLanguage("fr") && std::strcmp(app::language(), "en") == 0 && shows("Save", "Save"));
    CHECK(app::setLanguage("en"));

    using mkkit::matchLanguage;
    CHECK(matchLanguage({"ko-KR", "en-US"}) == "ko" && matchLanguage({"en-US", "ko-KR"}) == "en" && matchLanguage({"fr-FR", "KO_kr"}) == "ko");
    CHECK(matchLanguage({"pt"}) == "pt-BR" && matchLanguage({"pt-BR"}) == "pt-BR" && matchLanguage({"pt-PT", "ja-Jpan-JP"}) == "ja");
    CHECK(matchLanguage({}) == "en" && matchLanguage({"fr", "", "-"}) == "en");
#if !defined(_WIN32) && !defined(__APPLE__)
    const auto system = [](const char* all, const char* lang, const char* list) {
        setenv("LC_ALL", all, 1), setenv("LANG", lang, 1), setenv("LANGUAGE", list, 1);
        return mkkit::systemLanguages();
    };
    using Names = std::vector<std::string>;
    unsetenv("LC_MESSAGES");
    CHECK(system("", "ko_KR.UTF-8", "") == Names{"ko-KR"} && (system("", "de_DE@euro", "sr_RS@latin:fr") == Names{"sr-RS", "fr", "de-DE"}));
    CHECK(system("C.UTF-8", "ko_KR.UTF-8", "ko").empty() && system("", "", "ko").empty());
    system("", "ko_KR.UTF-8", "");
#endif

    // Before a load or save, following only notes the file: the language set in code stays
    CHECK(!mkkit::followLanguage() && std::strcmp(mkkit::language(), "en") == 0);
    mkkit::loadLanguage(); // no setting yet: the system's, and it isn't written
    CHECK(mkkit::language() == matchLanguage(mkkit::systemLanguages()) && mkcontract::editorSetting("language").empty());
#if !defined(_WIN32) && !defined(__APPLE__)
    CHECK(std::strcmp(mkkit::language(), "ko") == 0);
#endif
    CHECK(mkkit::saveLanguage("en") && mkcontract::editorSetting("language") == "en" && std::strcmp(mkkit::language(), "en") == 0);

    // A pack installed while the program runs, and picked in MkManager
    app::setLanguage("ko");
    const char* before = app::tr("Save");
    write(packs, "de.txt", "Save = Speichern\n");
    CHECK(mkcontract::setEditorSetting("language", "de"));
    mkkit::loadLanguage();
    CHECK(std::strcmp(mkkit::language(), "de") == 0 && shows("Save", "Speichern") && std::strcmp(before, "저장") == 0);
    mkkit::embedStrings({{"de", "Save = embedded\nQuit = Beenden\n"}}); // a file's line wins
    CHECK(shows("Save", "Speichern") && shows("Quit", "Beenden"));
    mkkit::embedStrings({});
    // ... and removed again
    fs::remove(user / "languages/de.txt");
    mkkit::reloadStrings();
    CHECK(std::strcmp(mkkit::language(), "en") == 0 && mkkit::languages().size() == 4);
}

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
    { // before the program has to end: at once, without the wait
        Recovery r;
        CHECK(!r.saveNow([] { return Files{{"assets/a b.fx", "edit"}}; })); // no project yet
        r.open(user, project);
        CHECK(r.saveNow([] { return Files{{"assets/a b.fx", "edit"}}; }));
        CHECK(left() == 3);
        r.close();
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

void testGraphLayout() {
    // 0 -> 1 -> 2, 0 -> 2 and back to 0; 3 alone; 4 to itself
    const std::vector<mkkit::LayoutBox> boxesSizes(5, {10, 4});
    const std::vector<mkkit::LayoutPoint> boxes = mkkit::layoutGraph(boxesSizes, {{0, 1, 2, 2}, {1, 2, 2, 2}, {0, 2, 3, 2}, {2, 0, 2, 2}, {4, 4}, {0, 9}, {-1, 0}});
    CHECK(boxes[0].x == 0 && boxes[1].x == 15 && boxes[2].x == 30); // the longest way counts
    CHECK(boxes[3].x == 0 && boxes[4].x == 0 && boxes[3].y >= boxes[0].y + 7 && boxes[4].y >= boxes[3].y + 7);
    // Two ways that would cross stand uncrossed, and nothing overlaps
    const std::vector<mkkit::LayoutBox> pairsSizes(4, {10, 4});
    const std::vector<mkkit::LayoutPoint> pairs = mkkit::layoutGraph(pairsSizes, {{0, 3, 2, 2}, {1, 2, 2, 2}, {0, 2, 1, 2}});
    CHECK(pairs[2].y >= pairs[3].y + 4 || pairs[3].y >= pairs[2].y + 4);
    CHECK((pairs[0].y < pairs[1].y) == (pairs[3].y < pairs[2].y));
    // A long chain with a way back
    const std::vector<mkkit::LayoutBox> chainSizes(5000, {1, 1});
    std::vector<mkkit::LayoutLink> links{{4999, 0}};
    for (int i = 0; i + 1 < 5000; ++i) links.push_back({i, i + 1});
    const std::vector<mkkit::LayoutPoint> chain = mkkit::layoutGraph(chainSizes, links);
    CHECK(mkkit::layoutGraph({}, {}).empty());
    CHECK(chain[4999].x > chain[4998].x || chain[0].x > chain[4999].x);
}

int main() {
    testGraphLayout();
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
    // Every text the kit shows, and the first screen of a new tool, has its line in every language file
    CHECK(mkkit::checkStrings(MKKIT_SOURCE_DIR, MKKIT_STRINGS_DIR, 15) == 0);
    CHECK(mkkit::checkStrings(MKKIT_TEMPLATE_DIR "/tool", MKKIT_TEMPLATE_DIR "/strings", 10) == 0);
    testStrings(user);

    testRecovery(user / "recovery");
    fs::remove_all(user);
    if (g_failed) {
        std::printf("FAIL (%d)\n", g_failed);
        return 1;
    }
    std::printf("PASS\n");
    return 0;
}
