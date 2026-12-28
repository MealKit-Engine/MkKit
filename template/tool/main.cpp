// __Name__ executable: SDL3 window + SDL_Renderer + Dear ImGui (docking), through MkKit. The screen is App.
//   __Name__ [--lang <code>] [--command <name>] [--palette <text>] [--frames N --capture <png>]
#include "App.h"

#include <mkkit/SdlApp.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstring>

int main(int argc, char** argv) {
    mkkit::CommonArgs common; // --frames, --capture, --lang, --select, --command, --palette (mkkit/AppFrame.h)
    for (int i = 1; i < argc; ++i) {
        if (common.take(i, argc, argv)) continue;
        if (std::strcmp(argv[i], "--version") == 0) {
            SDL_Log("__Name__ %s", __NAME___VERSION);
            return 0;
        }
    }
    __name__::App app;
    mkkit::SdlAppHooks hooks;
    hooks.start = [&](const mkkit::SdlAppHost& host) {
        app.iconFont = host.iconFont;
        app.languageOverride = common.lang;
        app.init(common.userDir("__Name__"));
        app.shell().commandLine(common.commands, common.palette ? common.palette->c_str() : nullptr);
    };
    hooks.done = [&] { return app.wantsQuit(); };
    hooks.frame = [&](double) { app.frame(); };
    return mkkit::runSdlApp({.title = "__Name__", .width = 1200, .height = 780, .docking = true, .layoutName = "__Name__"}, common, hooks);
}
