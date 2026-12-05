#pragma once
// Linux platform abstraction for PSteroid5: SDL2 window, GameController (with
// DualSense touchpad), optional keyboard controls, SDL2 audio output and XDG paths.
#include <cstdint>
#include <string>
#include <vector>

namespace psteroid5 {

enum PadButton : uint32_t {
    PAD_UP = 1u << 0,
    PAD_DOWN = 1u << 1,
    PAD_LEFT = 1u << 2,
    PAD_RIGHT = 1u << 3,
    PAD_CROSS = 1u << 4,
    PAD_CIRCLE = 1u << 5,
    PAD_SQUARE = 1u << 6,
    PAD_TRIANGLE = 1u << 7,
    PAD_L1 = 1u << 8,
    PAD_R1 = 1u << 9,
    PAD_L3 = 1u << 10,
    PAD_R3 = 1u << 11,
    PAD_OPTIONS = 1u << 12,
    PAD_TOUCH_PAD = 1u << 13,
    PAD_INTERCEPTED = 1u << 14,
};

struct PadState {
    uint32_t held = 0;
    uint32_t pressed = 0;
    float left_x = 0.f;
    float left_y = 0.f;
    float right_x = 0.f;
    float right_y = 0.f;
    float l2 = 0.f;
    float r2 = 0.f;
    int touch_count = 0;
    float touch_x = 0.f;
    float touch_y = 0.f;
    int touch_id = 0;
};

using AudioCallback = void (*)(int16_t *frames, int count, void *user);

void say(const char *fmt, ...);

struct LaunchOptions {
    bool windowed = false;
    int windowWidth = 1280;
    int windowHeight = 720;
    unsigned smokeFrames = 0;
    std::string smokeScreenshot;
    std::string serverOverride;
    bool startInGame = false;
    bool showFps = false;
};

class Platform {
public:
    Platform();
    ~Platform();
    Platform(const Platform &) = delete;
    Platform &operator=(const Platform &) = delete;

    bool init(const LaunchOptions &opts);
    void shutdown();

    bool pollEvents(PadState &pad, bool menuStickNav);
    void swapWindow();
    void drawableSize(int &w, int &h) const;
    float tickSeconds();

    bool startAudio(AudioCallback cb, void *user);
    void stopAudio();

    bool saveFramebufferPPM(const std::string &path) const;

    // Filesystem helpers (XDG_DATA_HOME / XDG_CONFIG_HOME / AppDir / binary dir)
    static std::string exeDir();
    static std::string dataDir();
    static bool ensureDir(const std::string &path);
    static std::string dataPath(const std::string &filename);
    static std::vector<std::string> serverConfigCandidates(const std::string &cliOverride);
    static std::string findFontPath();

    bool shouldQuit() const { return quitRequested_; }
    void requestQuit() { quitRequested_ = true; }

private:
    struct Impl;
    Impl *impl_ = nullptr;
    bool quitRequested_ = false;
};

} // namespace psteroid5
