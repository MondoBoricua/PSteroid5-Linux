#include "app.hpp"
#include "platform.hpp"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

volatile std::sig_atomic_t g_signalStop = 0;
void onSignal(int) { g_signalStop = 1; }

void printUsage(const char *argv0) {
    std::printf(
        "PSteroid5 (Linux port of PSteroid5 / CSSteroids-2, GPL-3.0-or-later)\n"
        "Usage: %s [options]\n"
        "  --windowed                 Start in a resizable window instead of fullscreen\n"
        "  --width <px>               Initial window width (default 1280)\n"
        "  --height <px>              Initial window height (default 720)\n"
        "  --server <url-or-file>     Server URL or path to server.txt\n"
        "  --play                     Start directly in single-player flight\n"
        "  --fps                      Show frame rate overlay\n"
        "  --smoke-frames <N>         Auto-play N frames then exit cleanly\n"
        "  --smoke-screenshot <path>  Write final frame as PPM when smoke test finishes\n"
        "  --version                  Print version and exit\n"
        "  -h, --help                 Show this help\n",
        argv0);
}

} // namespace

int main(int argc, char **argv) {
    // Prevent closed TCP/TLS sockets from killing the process via SIGPIPE.
    std::signal(SIGPIPE, SIG_IGN);
    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    psteroid5::LaunchOptions opts;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "--version") {
            std::puts("PSteroid5 Linux 01.004.002 (port of futurepr0n/PSteroid5 & CSSteroids-2)");
            return 0;
        } else if (arg == "--windowed") {
            opts.windowed = true;
        } else if (arg == "--play") {
            opts.startInGame = true;
        } else if (arg == "--fps") {
            opts.showFps = true;
        } else if (arg == "--width" && i + 1 < argc) {
            opts.windowWidth = std::max(320, std::atoi(argv[++i]));
        } else if (arg == "--height" && i + 1 < argc) {
            opts.windowHeight = std::max(180, std::atoi(argv[++i]));
        } else if (arg == "--server" && i + 1 < argc) {
            opts.serverOverride = argv[++i];
        } else if (arg == "--smoke-frames" && i + 1 < argc) {
            opts.smokeFrames = unsigned(std::max(0, std::atoi(argv[++i])));
        } else if (arg == "--smoke-screenshot" && i + 1 < argc) {
            opts.smokeScreenshot = argv[++i];
        } else {
            psteroid5::say("PSteroid5: unknown argument: %s", arg.c_str());
            printUsage(argv[0]);
            return 2;
        }
    }

    psteroid5::Platform platform;
    if (!platform.init(opts)) return 1;

    psteroid5::App app;
    if (!app.init(platform, opts)) {
        platform.shutdown();
        return 1;
    }

    while (!g_signalStop && app.step(platform)) {}

    app.shutdown(platform);
    platform.shutdown();
    return 0;
}
