#include "platform.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace psteroid5 {

void say(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    std::vfprintf(stderr, fmt, args);
    std::fputc('\n', stderr);
    std::fflush(stderr);
    va_end(args);
}

namespace {

bool fileExists(const std::string &path) {
    struct stat st{};
    return !path.empty() && stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

float applyDeadzone(Sint16 raw, float deadzone = 0.12f) {
    const float v = std::clamp(float(raw) / 32767.f, -1.f, 1.f);
    const float mag = std::fabs(v);
    if (mag < deadzone) return 0.f;
    return std::copysign((mag - deadzone) / (1.f - deadzone), v);
}

} // namespace

struct ControllerEntry {
    SDL_GameController *gc = nullptr;
    SDL_JoystickID id = -1;
    bool axisReady[4] = {false, false, false, false};
};

struct Platform::Impl {
    SDL_Window *window = nullptr;
    SDL_GLContext glContext = nullptr;
    SDL_AudioDeviceID audioDev = 0;
    AudioCallback audioCb = nullptr;
    void *audioUser = nullptr;
    std::vector<ControllerEntry> controllers;
    uint32_t prevHeld = 0;
    uint64_t lastCounter = 0;
    double counterFreq = 1.0;
    bool fullscreen = true;
    bool touchWasDown = false;
    int synthTouchId = 0;

    static void sdlAudioThunk(void *userdata, Uint8 *stream, int len) {
        auto *self = static_cast<Impl *>(userdata);
        if (self->audioCb) {
            self->audioCb(reinterpret_cast<int16_t *>(stream), len / int(sizeof(int16_t) * 2), self->audioUser);
        } else {
            std::memset(stream, 0, size_t(len));
        }
    }

    void openController(int deviceIndex) {
        if (!SDL_IsGameController(deviceIndex)) return;
        SDL_GameController *gc = SDL_GameControllerOpen(deviceIndex);
        if (!gc) return;
        SDL_JoystickID id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(gc));
        for (const auto &existing : controllers) {
            if (existing.id == id) {
                SDL_GameControllerClose(gc);
                return;
            }
        }
        ControllerEntry entry;
        entry.gc = gc;
        entry.id = id;
        // Some non-gamepad HID bridges (e.g. ASUS N-KEY Device) report -32768 on idle stick axes.
        // Only enable a stick axis immediately if it starts near neutral; otherwise wait until it centers.
        constexpr SDL_GameControllerAxis stickAxes[4] = {
            SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY,
            SDL_CONTROLLER_AXIS_RIGHTX, SDL_CONTROLLER_AXIS_RIGHTY,
        };
        for (int a = 0; a < 4; ++a) {
            const Sint16 raw = SDL_GameControllerGetAxis(gc, stickAxes[a]);
            entry.axisReady[a] = std::abs(int(raw)) < 16384;
        }
        controllers.push_back(entry);
        const char *name = SDL_GameControllerName(gc);
        say("PSteroid5 input: connected controller \"%s\" (touchpads=%d)",
            name ? name : "unknown", SDL_GameControllerGetNumTouchpads(gc));
    }

    void closeController(SDL_JoystickID id) {
        for (auto it = controllers.begin(); it != controllers.end(); ++it) {
            if (it->id == id) {
                const char *name = SDL_GameControllerName(it->gc);
                say("PSteroid5 input: disconnected controller \"%s\"", name ? name : "unknown");
                SDL_GameControllerClose(it->gc);
                controllers.erase(it);
                return;
            }
        }
    }
};

Platform::Platform() : impl_(new Impl()) {}
Platform::~Platform() {
    shutdown();
    delete impl_;
}

bool Platform::init(const LaunchOptions &opts) {
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS4, "1");
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        say("PSteroid5: SDL_Init failed: %s", SDL_GetError());
        return false;
    }
    bool audioReady = false;
    if (!std::getenv("SDL_AUDIODRIVER")) {
        // Prefer native PipeWire on modern Linux / SteamOS before PulseAudio compat layers.
        if (SDL_AudioInit("pipewire") == 0) {
            audioReady = true;
        }
    }
    if (!audioReady && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        say("PSteroid5: SDL audio subsystem unavailable (%s); continuing without sound", SDL_GetError());
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);

    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    impl_->fullscreen = !opts.windowed;
    if (impl_->fullscreen) flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

    impl_->window = SDL_CreateWindow(
        "PSteroid5",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        opts.windowWidth, opts.windowHeight,
        flags);
    if (!impl_->window) {
        say("PSteroid5: SDL_CreateWindow failed: %s", SDL_GetError());
        return false;
    }

    impl_->glContext = SDL_GL_CreateContext(impl_->window);
    if (!impl_->glContext) {
        say("PSteroid5: SDL_GL_CreateContext failed: %s", SDL_GetError());
        return false;
    }
    SDL_GL_MakeCurrent(impl_->window, impl_->glContext);

    if (SDL_GL_SetSwapInterval(1) != 0) {
        say("PSteroid5: VSync swap interval 1 unavailable (%s)", SDL_GetError());
    }

    SDL_ShowCursor(impl_->fullscreen ? SDL_DISABLE : SDL_ENABLE);

    const int njoy = SDL_NumJoysticks();
    for (int i = 0; i < njoy; ++i) impl_->openController(i);

    impl_->counterFreq = double(SDL_GetPerformanceFrequency());
    impl_->lastCounter = SDL_GetPerformanceCounter();

    const char *driver = SDL_GetCurrentVideoDriver();
    int dw = 0, dh = 0;
    drawableSize(dw, dh);
    say("PSteroid5 video: driver=%s drawable=%dx%d fullscreen=%d",
        driver ? driver : "?", dw, dh, impl_->fullscreen ? 1 : 0);
    return true;
}

void Platform::shutdown() {
    stopAudio();
    for (auto &entry : impl_->controllers) SDL_GameControllerClose(entry.gc);
    impl_->controllers.clear();
    if (impl_->glContext) {
        SDL_GL_DeleteContext(impl_->glContext);
        impl_->glContext = nullptr;
    }
    if (impl_->window) {
        SDL_DestroyWindow(impl_->window);
        impl_->window = nullptr;
    }
    if (SDL_GetCurrentAudioDriver() != nullptr) SDL_AudioQuit();
    SDL_Quit();
}

bool Platform::pollEvents(PadState &pad, bool menuStickNav) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        switch (ev.type) {
            case SDL_QUIT:
                quitRequested_ = true;
                break;
            case SDL_CONTROLLERDEVICEADDED:
                impl_->openController(ev.cdevice.which);
                break;
            case SDL_CONTROLLERDEVICEREMOVED:
                impl_->closeController(ev.cdevice.which);
                break;
            case SDL_KEYDOWN:
                if (!ev.key.repeat &&
                    (ev.key.keysym.sym == SDLK_F11 ||
                     (ev.key.keysym.sym == SDLK_RETURN && (ev.key.keysym.mod & KMOD_ALT)))) {
                    impl_->fullscreen = !impl_->fullscreen;
                    SDL_SetWindowFullscreen(impl_->window, impl_->fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                    SDL_ShowCursor(impl_->fullscreen ? SDL_DISABLE : SDL_ENABLE);
                }
                break;
            default:
                break;
        }
    }

    PadState next{};
    uint32_t held = 0;

    // Aggregate all connected SDL GameControllers (Steam Input + USB/BT DualSense/Xbox).
    for (auto &entry : impl_->controllers) {
        SDL_GameController *gc = entry.gc;
        if (!SDL_GameControllerGetAttached(gc)) continue;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_UP)) held |= PAD_UP;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_DOWN)) held |= PAD_DOWN;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_LEFT)) held |= PAD_LEFT;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) held |= PAD_RIGHT;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_A)) held |= PAD_CROSS;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_B)) held |= PAD_CIRCLE;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_X)) held |= PAD_SQUARE;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_Y)) held |= PAD_TRIANGLE;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) held |= PAD_L1;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) held |= PAD_R1;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_LEFTSTICK)) held |= PAD_L3;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_RIGHTSTICK)) held |= PAD_R3;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_START)) held |= PAD_OPTIONS;
        if (SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_TOUCHPAD)) held |= PAD_TOUCH_PAD;

        auto readStick = [&](int idx, SDL_GameControllerAxis axis) -> float {
            const Sint16 raw = SDL_GameControllerGetAxis(gc, axis);
            if (!entry.axisReady[idx]) {
                if (std::abs(int(raw)) < 16384) entry.axisReady[idx] = true;
                else return 0.f;
            }
            return applyDeadzone(raw);
        };
        const float lx = readStick(0, SDL_CONTROLLER_AXIS_LEFTX);
        const float ly = readStick(1, SDL_CONTROLLER_AXIS_LEFTY);
        const float rx = readStick(2, SDL_CONTROLLER_AXIS_RIGHTX);
        const float ry = readStick(3, SDL_CONTROLLER_AXIS_RIGHTY);
        if (std::fabs(lx) > std::fabs(next.left_x)) next.left_x = lx;
        if (std::fabs(ly) > std::fabs(next.left_y)) next.left_y = ly;
        if (std::fabs(rx) > std::fabs(next.right_x)) next.right_x = rx;
        if (std::fabs(ry) > std::fabs(next.right_y)) next.right_y = ry;

        const float tl = std::clamp(float(SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERLEFT)) / 32767.f, 0.f, 1.f);
        const float tr = std::clamp(float(SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERRIGHT)) / 32767.f, 0.f, 1.f);
        next.l2 = std::max(next.l2, tl);
        next.r2 = std::max(next.r2, tr);

        // DualSense / DualShock 4 touchpad support for the ship editor.
        if (next.touch_count == 0 && SDL_GameControllerGetNumTouchpads(gc) > 0) {
            const int nfingers = SDL_GameControllerGetNumTouchpadFingers(gc, 0);
            int active = 0;
            float fx = 0.f, fy = 0.f;
            for (int f = 0; f < nfingers; ++f) {
                Uint8 state = 0;
                float x = 0.f, y = 0.f, pressure = 0.f;
                if (SDL_GameControllerGetTouchpadFinger(gc, 0, f, &state, &x, &y, &pressure) == 0 && state) {
                    if (active == 0) { fx = x * 1920.f; fy = y * 1080.f; }
                    ++active;
                }
            }
            if (active > 0) {
                if (!impl_->touchWasDown) ++impl_->synthTouchId;
                impl_->touchWasDown = true;
                next.touch_count = active;
                next.touch_x = fx;
                next.touch_y = fy;
                next.touch_id = impl_->synthTouchId;
            }
        }
    }
    if (next.touch_count == 0) impl_->touchWasDown = false;

    // Optional keyboard bindings (mirrored into the same logical controller state).
    const Uint8 *keys = SDL_GetKeyboardState(nullptr);
    if (keys) {
        const bool altHeld = keys[SDL_SCANCODE_LALT] || keys[SDL_SCANCODE_RALT];
        if (keys[SDL_SCANCODE_UP]) held |= PAD_UP;
        if (keys[SDL_SCANCODE_DOWN]) held |= PAD_DOWN;
        if (keys[SDL_SCANCODE_LEFT]) held |= PAD_LEFT;
        if (keys[SDL_SCANCODE_RIGHT]) held |= PAD_RIGHT;
        if (keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_Z] || (keys[SDL_SCANCODE_RETURN] && !altHeld))
            held |= PAD_CROSS;
        if (keys[SDL_SCANCODE_X] || keys[SDL_SCANCODE_BACKSPACE]) held |= PAD_CIRCLE;
        if (keys[SDL_SCANCODE_C] || keys[SDL_SCANCODE_DELETE]) held |= PAD_SQUARE;
        if (keys[SDL_SCANCODE_V] || keys[SDL_SCANCODE_TAB]) held |= PAD_TRIANGLE;
        if (keys[SDL_SCANCODE_Q]) held |= PAD_L1;
        if (keys[SDL_SCANCODE_E]) held |= PAD_R1;
        if (keys[SDL_SCANCODE_F]) held |= PAD_L3;
        if (keys[SDL_SCANCODE_M]) held |= PAD_R3;
        if (keys[SDL_SCANCODE_ESCAPE] || keys[SDL_SCANCODE_P]) held |= PAD_OPTIONS;
        if (keys[SDL_SCANCODE_1]) next.l2 = 1.f;
        if (keys[SDL_SCANCODE_2]) next.r2 = 1.f;

        float kx = (keys[SDL_SCANCODE_D] ? 1.f : 0.f) - (keys[SDL_SCANCODE_A] ? 1.f : 0.f);
        float ky = (keys[SDL_SCANCODE_S] ? 1.f : 0.f) - (keys[SDL_SCANCODE_W] ? 1.f : 0.f);
        if (kx != 0.f) next.left_x = kx;
        if (ky != 0.f) next.left_y = ky;
    }

    // In pure discrete menus, also allow left-stick (and WASD) navigation.
    if (menuStickNav) {
        if (next.left_y < -0.55f) held |= PAD_UP;
        if (next.left_y > 0.55f) held |= PAD_DOWN;
        if (next.left_x < -0.55f) held |= PAD_LEFT;
        if (next.left_x > 0.55f) held |= PAD_RIGHT;
    }

    next.held = held;
    next.pressed = held & ~impl_->prevHeld;
    impl_->prevHeld = held;
    pad = next;
    return !quitRequested_;
}

void Platform::swapWindow() {
    if (impl_->window) SDL_GL_SwapWindow(impl_->window);
}

void Platform::drawableSize(int &w, int &h) const {
    if (impl_->window) SDL_GL_GetDrawableSize(impl_->window, &w, &h);
    else { w = 1920; h = 1080; }
}

float Platform::tickSeconds() {
    const uint64_t now = SDL_GetPerformanceCounter();
    const float dt = float(double(now - impl_->lastCounter) / impl_->counterFreq);
    impl_->lastCounter = now;
    return std::clamp(dt, 0.f, 0.1f);
}

bool Platform::startAudio(AudioCallback cb, void *user) {
    stopAudio();
    if (SDL_GetCurrentAudioDriver() == nullptr) return false;
    impl_->audioCb = cb;
    impl_->audioUser = user;

    SDL_AudioSpec want{}, have{};
    want.freq = 48000;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 512;
    want.callback = &Impl::sdlAudioThunk;
    want.userdata = impl_;

    impl_->audioDev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
    if (impl_->audioDev == 0) {
        say("PSteroid5 audio: SDL_OpenAudioDevice failed: %s", SDL_GetError());
        return false;
    }
    const char *driver = SDL_GetCurrentAudioDriver();
    SDL_PauseAudioDevice(impl_->audioDev, 0);
    say("PSteroid5 audio: driver=%s %d Hz, %d ch, %u samples",
        driver ? driver : "?", have.freq, int(have.channels), unsigned(have.samples));
    return true;
}

void Platform::stopAudio() {
    if (impl_->audioDev != 0) {
        SDL_PauseAudioDevice(impl_->audioDev, 1);
        SDL_CloseAudioDevice(impl_->audioDev);
        impl_->audioDev = 0;
    }
    impl_->audioCb = nullptr;
    impl_->audioUser = nullptr;
}

bool Platform::saveFramebufferPPM(const std::string &path) const {
    using ReadPixelsFn = void (APIENTRY *)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
    using PixelStoreFn = void (APIENTRY *)(GLenum, GLint);
    void *rp = SDL_GL_GetProcAddress("glReadPixels");
    void *ps = SDL_GL_GetProcAddress("glPixelStorei");
    if (!rp || !ps) return false;
    ReadPixelsFn glReadPixelsFn = nullptr;
    PixelStoreFn glPixelStoreiFn = nullptr;
    std::memcpy(&glReadPixelsFn, &rp, sizeof(glReadPixelsFn));
    std::memcpy(&glPixelStoreiFn, &ps, sizeof(glPixelStoreiFn));

    int w = 0, h = 0;
    drawableSize(w, h);
    if (w <= 0 || h <= 0) return false;

    std::vector<uint8_t> rgb(size_t(w) * size_t(h) * 3);
    glPixelStoreiFn(GL_PACK_ALIGNMENT, 1);
    glReadPixelsFn(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb.data());

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << "P6\n" << w << " " << h << "\n255\n";
    for (int y = h - 1; y >= 0; --y) {
        out.write(reinterpret_cast<const char *>(rgb.data() + size_t(y) * size_t(w) * 3), std::streamsize(w * 3));
    }
    return bool(out.flush());
}

std::string Platform::exeDir() {
    char buf[PATH_MAX]{};
    const ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (n <= 0) return ".";
    std::string p(buf, size_t(n));
    const auto slash = p.find_last_of('/');
    return slash == std::string::npos ? "." : p.substr(0, slash);
}

std::string Platform::dataDir() {
    if (const char *custom = std::getenv("PSTEROID5_DATA_DIR"); custom && *custom) return custom;
    if (const char *xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg) return std::string(xdg) + "/psteroid5";
    if (const char *home = std::getenv("HOME"); home && *home) return std::string(home) + "/.local/share/psteroid5";
    return "./psteroid5-data";
}

bool Platform::ensureDir(const std::string &path) {
    if (path.empty()) return false;
    std::string cur;
    size_t i = 0;
    if (path[0] == '/') { cur = "/"; i = 1; }
    while (i <= path.size()) {
        const auto slash = path.find('/', i);
        const std::string part = slash == std::string::npos ? path.substr(i) : path.substr(i, slash - i);
        if (!part.empty()) {
            if (!cur.empty() && cur.back() != '/') cur += '/';
            cur += part;
            mkdir(cur.c_str(), 0755);
        }
        if (slash == std::string::npos) break;
        i = slash + 1;
    }
    struct stat st{};
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

std::string Platform::dataPath(const std::string &filename) {
    return dataDir() + "/" + filename;
}

std::vector<std::string> Platform::serverConfigCandidates(const std::string &cliOverride) {
    std::vector<std::string> out;
    if (!cliOverride.empty()) out.push_back(cliOverride);
    if (const char *envFile = std::getenv("PSTEROID5_SERVER_FILE"); envFile && *envFile) out.push_back(envFile);
    out.push_back(dataPath("server.txt"));
    if (const char *xdgCfg = std::getenv("XDG_CONFIG_HOME"); xdgCfg && *xdgCfg)
        out.push_back(std::string(xdgCfg) + "/psteroid5/server.txt");
    else if (const char *home = std::getenv("HOME"); home && *home)
        out.push_back(std::string(home) + "/.config/psteroid5/server.txt");
    const std::string dir = exeDir();
    out.push_back(dir + "/server.txt");
    out.push_back(dir + "/../share/psteroid5/server.txt");
    out.push_back("./server.txt");
    return out;
}

std::string Platform::findFontPath() {
    std::vector<std::string> candidates;
    if (const char *envFont = std::getenv("PSTEROID5_FONT"); envFont && *envFont) candidates.push_back(envFont);
    const std::string dir = exeDir();
    candidates.push_back(dir + "/font.ttf");
    candidates.push_back(dir + "/../share/psteroid5/font.ttf");
    candidates.push_back("/usr/share/fonts/liberation/LiberationSans-Regular.ttf");
    candidates.push_back("/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf");
    candidates.push_back("/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf");
    candidates.push_back("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf");
    candidates.push_back("/usr/share/fonts/TTF/DejaVuSans.ttf");
    candidates.push_back("/usr/share/fonts/noto/NotoSans-Regular.ttf");
    candidates.push_back("/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf");
    for (const auto &c : candidates) {
        if (fileExists(c)) return c;
    }
    return {};
}

} // namespace psteroid5
