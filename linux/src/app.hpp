#pragma once
#include "platform.hpp"

namespace psteroid5 {

class App {
public:
    App();
    ~App();
    App(const App &) = delete;
    App &operator=(const App &) = delete;

    bool init(Platform &platform, const LaunchOptions &opts);
    bool step(Platform &platform);
    void shutdown(Platform &platform);

private:
    struct Impl;
    Impl *impl_ = nullptr;
};

} // namespace psteroid5
