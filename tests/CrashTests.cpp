// Crash reports (Crash.h): this program starts itself, that one crashes, and the next start finds the report.
//   mkkit_crash_tests --child <null|abort|throw|overflow|thread|none>
#include "mkkit/Crash.h"
#include "mkkit/Jobs.h"

#include <mkcontract/Files.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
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

int* volatile g_nowhere = nullptr;
volatile int g_deep = 0;

#ifdef _MSC_VER
#pragma warning(disable : 4717) // it never returns: that is the point
#endif
int overflow(int n) {
    volatile char room[4096];
    room[n % 4096] = static_cast<char>(n);
    g_deep = g_deep + 1;
    return overflow(n + 1) + room[(n + 1) % 4096];
}

int child(const std::string& what) {
    const std::string report = mkkit::installCrashReports("MkTest", "1.2.3", {});
    std::printf("%s", report.c_str());
    std::fflush(stdout);
    mkkit::crashInfo("project", "/games/old");
    mkkit::crashInfo("project", "/games/a b\nc");
    for (int i = 0; i < 1000; ++i) mkkit::crashLog("line " + std::to_string(i));
    mkkit::crashLog("Save failed", mkkit::CrashLog::Warning);
    if (what == "null") *g_nowhere = 1;
    if (what == "abort") std::abort();
    if (what == "throw") throw std::runtime_error("out of cheese");
    if (what == "overflow") return overflow(0);
    if (what == "thread") std::thread([] { *g_nowhere = 1; }).join();
    return 0;
}

std::string content(const std::string& path) {
    std::ifstream in(mkcontract::pathOf(path), std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

int zips(const fs::path& root, int* others = nullptr) {
    int n = 0;
    std::error_code ec;
    for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() == ".zip") ++n;
        else if (others) ++*others;
    }
    return n;
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::strcmp(argv[1], "--child") == 0) return child(argv[2]);
    const std::string self = argv[0];
    const fs::path root = fs::temp_directory_path() / "mkkit crash tests";
    fs::remove_all(root);
    mkkit::RunOptions options;
    options.environment = {{"MEALKIT_CRASH_DIR", mkcontract::utf8Of(root)}};
    const auto run = [&](const char* what) { return mkkit::runProgram({self, "--child", what}, options); };

    CHECK(run("none").exitCode == 0);
    CHECK(!fs::exists(root)); // no crash, no folder

    int count = 0;
    for (const char* what : {"null", "abort", "throw", "overflow", "thread"}) {
        const mkkit::RunResult crashed = run(what);
        CHECK(crashed.exitCode != 0);
#ifndef _WIN32 // ends as it would without the handler
        CHECK(crashed.exitCode == 128 + (std::strcmp(what, "abort") == 0 || std::strcmp(what, "throw") == 0 ? 6 : 11));
#endif
        const mkkit::RunResult next = run("none");
        const std::string text = content(next.output);
        CHECK(next.exitCode == 0 && !text.empty());
        CHECK(text.find("# MkTest crash report\nprogram = MkTest\nversion = 1.2.3\n") != std::string::npos);
        CHECK(text.find("project = /games/a b c\n") != std::string::npos);
        // Not in the texts. The memory dump, last in the file (Windows), can hold what a variable was before
        CHECK(text.substr(0, text.find("crash.dmp")).find("/games/old") == std::string::npos);
        // The end of the log, in order
        CHECK(text.find("][INFO ] line 998\n") < text.find("][INFO ] line 999\n") && text.find("line 999\n") < text.find("][WARN ] Save failed\n"));
        CHECK(text.find("line 10\n") == std::string::npos);
        CHECK((text.find("][ERROR] Uncaught exception: out of cheese\n") != std::string::npos) == (std::strcmp(what, "throw") == 0));
#ifdef _WIN32
        CHECK(text.find("exception = ") != std::string::npos && text.find("crash.dmp") != std::string::npos);
#else
        CHECK(text.find(std::strcmp(what, "abort") == 0 || std::strcmp(what, "throw") == 0 ? "signal = 6\n" : "signal = 11\n") != std::string::npos);
        CHECK(text.find("place = mkkit_crash_tests+0x") != std::string::npos && text.find("\nstack:\n") != std::string::npos);
#endif
        int others = 0;
        CHECK(zips(root, &others) == ++count && others == 0);
        CHECK(run("none").output.empty()); // told once
    }

    // Two at the same time: a report each. A handler that died too leaves a part, which counts a little later
    run("null");
    run("null");
    CHECK(run("none").output.find(".zip") != std::string::npos);
    CHECK(zips(root) == count + 2);
    fs::create_directories(root / "pending-1");
    std::ofstream(root / "pending-1" / "crash.part", std::ios::binary) << "signal = 11\n";
    CHECK(run("none").output.empty());
    fs::last_write_time(root / "pending-1" / "crash.part", fs::file_time_type::clock::now() - std::chrono::minutes(1));
    CHECK(content(run("none").output).find("signal = 11\n") != std::string::npos);
    CHECK(zips(root) == count + 3);

    fs::remove_all(root);
    std::printf(g_failed ? "FAIL (%d)\n" : "PASS\n", g_failed);
    return g_failed ? 1 : 0;
}
