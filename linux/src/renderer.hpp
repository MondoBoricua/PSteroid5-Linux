#pragma once
// OpenGL 3.3 Core analytic SDF 2D vector renderer + FreeType glyph atlas for PSteroid5.
// All coordinates are in the 1920x1080 logical board space, mapped into a centered 16:9 viewport.
#include <cstdint>
#include <string>
#include <vector>

namespace hui::gfx {

struct Color {
    float r = 1.f, g = 1.f, b = 1.f, a = 1.f;

    static constexpr Color rgb(uint32_t hex, float alpha = 1.f) {
        return {
            float((hex >> 16) & 0xffu) / 255.f,
            float((hex >> 8) & 0xffu) / 255.f,
            float(hex & 0xffu) / 255.f,
            alpha,
        };
    }
};

struct Rect {
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
};

struct Vertex {
    float x, y;
    float u, v;
    float p0, p1, p2, p3;
    float r, g, b, a;
    float kind;
};

class DrawList {
public:
    void clear() {
        vertices_.clear();
        indices_.clear();
    }

    void line(float x1, float y1, float x2, float y2, float width, Color color);
    void circle(float cx, float cy, float radius, Color color);
    void ring(float cx, float cy, float radius, float thickness, Color color);
    void rounded_rect(Rect rect, float radius, Color color);
    void bordered_rect(Rect rect, float radius, Color fill, float border_width, Color border_color);

    void push_glyph(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, Color color);

    const std::vector<Vertex> &vertices() const { return vertices_; }
    const std::vector<uint32_t> &indices() const { return indices_; }

private:
    void push_quad(const Vertex &v0, const Vertex &v1, const Vertex &v2, const Vertex &v3);
    std::vector<Vertex> vertices_;
    std::vector<uint32_t> indices_;
};

} // namespace hui::gfx

namespace psteroid5 {

class Font {
public:
    Font();
    ~Font();
    Font(const Font &) = delete;
    Font &operator=(const Font &) = delete;

    bool load(const std::string &path);
    void setScale(float logicalToPhysical);
    float measure(const std::string &text, float size) const;
    void emit(hui::gfx::DrawList &list, const std::string &text, float x, float y, float size, hui::gfx::Color color);

    bool atlasDirty() const;
    const uint8_t *atlasData() const;
    void clearAtlasDirty();
    int atlasWidth() const;
    int atlasHeight() const;

private:
    struct Impl;
    Impl *impl_ = nullptr;
};

class Renderer {
public:
    Renderer();
    ~Renderer();
    Renderer(const Renderer &) = delete;
    Renderer &operator=(const Renderer &) = delete;

    bool init(const std::string &fontPath);
    void shutdown();

    void beginFrame(int framebufferW, int framebufferH);
    void draw(const hui::gfx::DrawList &list);

    Font &font() { return font_; }
    const Font &font() const { return font_; }

    int viewportX() const { return vpX_; }
    int viewportY() const { return vpY_; }
    int viewportW() const { return vpW_; }
    int viewportH() const { return vpH_; }

private:
    struct GLState;
    GLState *gl_ = nullptr;
    Font font_;
    int fbW_ = 1920, fbH_ = 1080;
    int vpX_ = 0, vpY_ = 0, vpW_ = 1920, vpH_ = 1080;
};

} // namespace psteroid5

namespace hui::ui {

struct FontHandle {
    psteroid5::Font *font = nullptr;
};

inline void text(hui::gfx::DrawList &scene, const FontHandle &fh, const std::string &s,
                 float x, float y, float size, hui::gfx::Color color) {
    if (fh.font) fh.font->emit(scene, s, x, y, size, color);
}

} // namespace hui::ui
