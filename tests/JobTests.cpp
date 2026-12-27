// Background jobs (Jobs.h) with real programs: this test runs itself as the other program (--child <what>)
#include "mkkit/Jobs.h"

#include <mkcontract/Files.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>

namespace fs = std::filesystem;
using namespace mkkit;

namespace {

int g_failed = 0;
#define CHECK(x)                                                \
    do {                                                        \
        if (!(x)) {                                             \
            std::printf("  FAIL line %d: %s\n", __LINE__, #x); \
            ++g_failed;                                         \
        }                                                       \
    } while (0)

std::string g_self;

void pause(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

int child(const std::string& what, int argc, char** argv) {
    if (what == "args") {
        for (int i = 3; i < argc; ++i) std::printf("[%s]\n", argv[i]);
        std::fprintf(stderr, "to stderr\n");
        return 3;
    }
    if (what == "progress") {
        reportProgress({500, 1000, -1.0f, "Downloading it"});
        std::printf("Receiving: 10%%\rReceiving: 90%%\rReceiving: 100%%, done.\nlast");
        return 0;
    }
    if (what == "polite") { // stops where it wants to
        std::printf("begun\n");
        std::fflush(stdout);
        for (int i = 0; i < 1000; ++i) {
            if (jobStopRequested()) {
                std::printf("cleaned up\n");
                return 7;
            }
            pause(10);
        }
        return 0;
    }
    if (what == "commit") {
        reportCommit();
        pause(400);
        return jobStopRequested() ? 9 : 0;
    }
    if (what == "deaf") { // has a program of its own that would write a file later
        std::printf("begun\n");
        std::fflush(stdout);
        runProgram({g_self, "--child", "late", argv[3]});
        return 0;
    }
    if (what == "late") {
        pause(1500);
        mkcontract::writeFile(argv[3], "still alive");
        return 0;
    }
    if (what == "env") {
        const char* value = std::getenv("JOBTEST");
        std::printf("%s %s", value ? value : "-", insideJob() ? "inside" : "outside");
        return 0;
    }
    return std::atoi(what.c_str()); // an exit code
}

// Runs one job to its end the way an app's frame loop does
bool finish(Jobs& jobs, const std::function<void()>& meanwhile = {}) {
    for (int i = 0; i < 1000; ++i) {
        if (jobs.takeFinished()) return true;
        if (meanwhile) meanwhile();
        pause(10);
    }
    return false;
}

JobSpec spec(const std::string& what, const std::string& key = {}, StopMode stop = StopMode::None) {
    JobSpec s;
    s.label = "Job " + what;
    s.args = {g_self, "--child", what};
    s.key = key;
    s.stop = stop;
    return s;
}

void testProgram(const fs::path& root) {
    // Arguments arrive as they are, both streams are read, the exit code is the program's
    const RunResult r = runProgram({g_self, "--child", "args", "a b", "", "q\"q", "end\\", "sp ace\\", "\xED\x95\x9C\xEA\xB8\x80"});
    CHECK(r.exitCode == 3 && !r.stopped);
    for (const char* part : {"[a b]", "[]", "[q\"q]", "[end\\]", "[sp ace\\]", "to stderr"}) CHECK(r.output.find(part) != std::string::npos);
#ifndef _WIN32 // argv is in the ANSI code page there
    CHECK(r.output.find("[\xED\x95\x9C\xEA\xB8\x80]") != std::string::npos);
#endif
    const RunResult missing = runProgram({"no-such-program-here"});
    CHECK(missing.exitCode != 0 && missing.output.find("Cannot start no-such-program-here") == 0);

    RunOptions options;
    options.stop = StopMode::Ask;
    options.environment = {{"JOBTEST", "x y"}};
    CHECK(runProgram({g_self, "--child", "env"}, options).output == "x y inside");
    CHECK(runProgram({g_self, "--child", "env"}).output == "- outside");

    // Progress: our own line is taken out, a rewritten line keeps its last state
    std::vector<JobProgress> seen;
    options.progress = [&](const JobProgress& p) { seen.push_back(p); };
    options.readProgress = [](const std::string& line, JobProgress& p) {
        int percent = 0;
        if (std::sscanf(line.c_str(), "Receiving: %d%%", &percent) != 1) return false;
        p.fraction = static_cast<float>(percent) / 100.0f;
        return true;
    };
    const RunResult shown = runProgram({g_self, "--child", "progress"}, options);
    CHECK(shown.output.find("MKJOB") == std::string::npos && shown.output.find("10%") == std::string::npos);
    CHECK(shown.output.find("Receiving: 100%, done.") == 0 && shown.output.find("last") != std::string::npos);
    CHECK(seen.size() == 4);
    if (seen.size() == 4) {
        CHECK(seen[0].done == 500 && seen[0].total == 1000 && seen[0].what == "Downloading it" && seen[0].ratio() == 0.5f);
        CHECK(seen[1].ratio() > 0.09f && seen[1].ratio() < 0.11f && seen[3].ratio() == 1.0f);
    }

    // Killing takes along what the program started
    const fs::path late = root / "late.txt";
    const auto begin = std::chrono::steady_clock::now();
    RunOptions kill;
    kill.stop = StopMode::Kill;
    kill.stopRequested = [&] { return std::chrono::steady_clock::now() - begin > std::chrono::milliseconds(500); };
    const RunResult killed = runProgram({g_self, "--child", "deaf", mkcontract::utf8Of(late)}, kill);
    CHECK(killed.stopped && !killed.timedOut && killed.exitCode != 0 && killed.output.find("begun") == 0);

    // So does the time limit, and one that is kept changes nothing
    RunOptions limit;
    limit.stop = StopMode::Kill;
    limit.timeoutSeconds = 1;
    const RunResult slow = runProgram({g_self, "--child", "deaf", mkcontract::utf8Of(late)}, limit);
    CHECK(slow.timedOut && !slow.stopped && slow.exitCode != 0 && slow.output.find("begun") == 0);
    const RunResult quick = runProgram({g_self, "--child", "5"}, limit);
    CHECK(!quick.timedOut && !quick.stopped && quick.exitCode == 5);
}

void testJobs(const fs::path& root) {
    const std::string file = mkcontract::utf8Of(root / "jobs.txt");
    Jobs jobs;
    jobs.keepHistory(file);
    CHECK(jobs.history().empty());

    // Asked to stop: the program cleans up
    CHECK(jobs.start(spec("polite", "polite", StopMode::Ask)));
    CHECK(jobs.running() && jobs.canStop() && !jobs.start(spec("0")));
    pause(200);
    jobs.stop();
    CHECK(jobs.stopping() && !jobs.canStop());
    CHECK(finish(jobs));
    CHECK(jobs.stopped() && jobs.exitCode() == 7 && jobs.output().find("cleaned up") != std::string::npos);

    // Past its commit it can't be stopped
    CHECK(jobs.start(spec("commit", "commit", StopMode::Ask)));
    for (int i = 0; i < 300 && jobs.canStop(); ++i) pause(1);
    CHECK(!jobs.canStop());
    jobs.stop();
    CHECK(finish(jobs) && jobs.exitCode() == 0 && !jobs.stopped());
    // Nor can a job that never could be
    CHECK(jobs.start(spec("0")));
    CHECK(!jobs.canStop());
    CHECK(finish(jobs));

    // The queue: in order, the same key once, and what needed a failed job goes with it
    jobs.enqueue(spec("4", "engine"));
    JobSpec needs = spec("0", "tool");
    needs.after = "engine";
    jobs.enqueue(needs);
    jobs.enqueue(needs);
    jobs.enqueue(spec("0", "other"));
    jobs.enqueue(spec("4", "engine")); // runs already
    CHECK(jobs.waiting().size() == 2 && jobs.isWaiting("tool"));
    CHECK(finish(jobs) && jobs.exitCode() == 4);
    CHECK(!jobs.isWaiting("tool") && jobs.waiting().size() == 1);
    CHECK(jobs.startNext() && jobs.key() == "other" && !jobs.startNext());
    CHECK(finish(jobs));

    // A job past its limit failed, and the next one runs
    JobSpec slow = spec("polite", "slow", StopMode::Kill);
    slow.timeoutSeconds = 1;
    slow.quiet = true;
    jobs.enqueue(slow);
    CHECK(finish(jobs) && jobs.timedOut() && !jobs.stopped() && jobs.exitCode() != 0);

    // The list: newest first, without the quiet ones, and there again next time
    JobSpec quiet = spec("0");
    quiet.quiet = true;
    CHECK(jobs.start(quiet) && finish(jobs));
    CHECK(jobs.history().size() == 5);
    Jobs later;
    later.keepHistory(file);
    CHECK(later.history().size() == 5);
    if (later.history().size() == 5) {
        CHECK(later.history()[0].key == "other" && later.history()[0].outcome == JobOutcome::Done && later.history()[0].finished > 1000000000);
        CHECK(later.history()[1].outcome == JobOutcome::Failed && later.history()[1].exitCode == 4 && later.history()[1].label == "Job 4");
        CHECK(later.history()[4].outcome == JobOutcome::Stopped && later.history()[4].output.find("begun") == 0);
    }
    later.clearHistory();
    Jobs empty;
    empty.keepHistory(file);
    CHECK(empty.history().empty());
}

void testRecords() {
    std::vector<JobRecord> records(1);
    records[0].label = "Get https://me:secret@host/x.git";
    records[0].key = "get https://me:secret@host/x.git";
    records[0].output = "job done 0 0 0 5\nlabel trap\nfrom https://me:secret@host/x.git\n";
    records.push_back({"Second", "sync /a b", std::string(Jobs::kMostOutput, 'x') + "\nend\n", JobOutcome::Failed, -1, 12, 3.0});
    const std::string text = formatJobRecords(records);
    CHECK(text.find("secret") == std::string::npos);
    const std::vector<JobRecord> back = parseJobRecords(text);
    CHECK(back.size() == 2);
    if (back.size() == 2) {
        CHECK(back[0].label == "Get https://host/x.git" && back[0].key.empty() && back[0].output.find("label trap") != std::string::npos);
        CHECK(back[1].key == "sync /a b" && back[1].output == "end\n" && back[1].exitCode == -1);
    }
    CHECK(parseJobRecords(text.substr(0, text.size() - 20)).size() == 1); // cut off: what is whole stays
    CHECK(parseJobRecords("job done 0 0 0 0\n").empty() && parseJobRecords("").empty());
    CHECK(withoutCredentials("git@host:x.git https://host/a@b") == "git@host:x.git https://host/a@b");

    CHECK(bytesText(0) == "0 KB" && bytesText(1536) == "2 KB" && bytesText(5 * 1024 * 1024) == "5.0 MB" && bytesText(210u * 1024 * 1024) == "210 MB");
    CHECK(progressText({210ull << 20, 500ull << 20, -1.0f, {}}) == "210 MB / 500 MB  42%");
    CHECK(progressText({12ull << 20, 0, 0.45f, {}}) == "12 MB  45%" && progressText({}).empty());
}

} // namespace

int main(int argc, char** argv) {
    g_self = argv[0];
    if (argc > 2 && std::strcmp(argv[1], "--child") == 0) return child(argv[2], argc, argv);
    const fs::path root = fs::temp_directory_path() / "mkkit_job_tests";
    fs::remove_all(root);
    fs::create_directories(root);
    testProgram(root);
    testJobs(root);
    testRecords();
    pause(1200); // the killed job's own program would have written by now
    CHECK(!fs::exists(root / "late.txt"));
    fs::remove_all(root);
    std::printf(g_failed ? "FAIL (%d)\n" : "PASS\n", g_failed);
    return g_failed ? 1 : 0;
}
