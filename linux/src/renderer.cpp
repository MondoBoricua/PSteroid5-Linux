#include "renderer.hpp"
#include "platform.hpp"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

namespace {

// Minimal dynamic OpenGL 3.3 Core loader via SDL_GL_GetProcAddress so the binary
// has no hard DT_NEEDED dependency on libGL.so.1 vs libOpenGL.so.0 across X11/Wayland.
struct GLFuncs {
    void (APIENTRY *ClearColor)(GLclampf, GLclampf, GLclampf, GLclampf) = nullptr;
    void (APIENTRY *Clear)(GLbitfield) = nullptr;
    void (APIENTRY *Viewport)(GLint, GLint, GLsizei, GLsizei) = nullptr;
    void (APIENTRY *Scissor)(GLint, GLint, GLsizei, GLsizei) = nullptr;
    void (APIENTRY *Enable)(GLenum) = nullptr;
    void (APIENTRY *Disable)(GLenum) = nullptr;
    void (APIENTRY *BlendFunc)(GLenum, GLenum) = nullptr;
    void (APIENTRY *PixelStorei)(GLenum, GLint) = nullptr;
    void (APIENTRY *GetIntegerv)(GLenum, GLint *) = nullptr;
    const GLubyte *(APIENTRY *GetString)(GLenum) = nullptr;

    void (APIENTRY *GenTextures)(GLsizei, GLuint *) = nullptr;
    void (APIENTRY *DeleteTextures)(GLsizei, const GLuint *) = nullptr;
    void (APIENTRY *BindTexture)(GLenum, GLuint) = nullptr;
    void (APIENTRY *TexParameteri)(GLenum, GLenum, GLint) = nullptr;
    void (APIENTRY *TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *) = nullptr;
    void (APIENTRY *TexSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *) = nullptr;
    PFNGLACTIVETEXTUREPROC ActiveTexture = nullptr;

    PFNGLCREATESHADERPROC CreateShader = nullptr;
    PFNGLSHADERSOURCEPROC ShaderSource = nullptr;
    PFNGLCOMPILESHADERPROC CompileShader = nullptr;
    PFNGLGETSHADERIVPROC GetShaderiv = nullptr;
    PFNGLGETSHADERINFOLOGPROC GetShaderInfoLog = nullptr;
    PFNGLDELETESHADERPROC DeleteShader = nullptr;

    PFNGLCREATEPROGRAMPROC CreateProgram = nullptr;
    PFNGLATTACHSHADERPROC AttachShader = nullptr;
    PFNGLLINKPROGRAMPROC LinkProgram = nullptr;
    PFNGLGETPROGRAMIVPROC GetProgramiv = nullptr;
    PFNGLGETPROGRAMINFOLOGPROC GetProgramInfoLog = nullptr;
    PFNGLUSEPROGRAMPROC UseProgram = nullptr;
    PFNGLDELETEPROGRAMPROC DeleteProgram = nullptr;
    PFNGLGETUNIFORMLOCATIONPROC GetUniformLocation = nullptr;
    PFNGLUNIFORM2FPROC Uniform2f = nullptr;
    PFNGLUNIFORM1FPROC Uniform1f = nullptr;
    PFNGLUNIFORM1IPROC Uniform1i = nullptr;

    PFNGLGENVERTEXARRAYSPROC GenVertexArrays = nullptr;
    PFNGLDELETEVERTEXARRAYSPROC DeleteVertexArrays = nullptr;
    PFNGLBINDVERTEXARRAYPROC BindVertexArray = nullptr;

    PFNGLGENBUFFERSPROC GenBuffers = nullptr;
    PFNGLDELETEBUFFERSPROC DeleteBuffers = nullptr;
    PFNGLBINDBUFFERPROC BindBuffer = nullptr;
    PFNGLBUFFERDATAPROC BufferData = nullptr;
    PFNGLENABLEVERTEXATTRIBARRAYPROC EnableVertexAttribArray = nullptr;
    PFNGLVERTEXATTRIBPOINTERPROC VertexAttribPointer = nullptr;

    void (APIENTRY *DrawElements)(GLenum, GLsizei, GLenum, const void *) = nullptr;
};

template <typename T>
bool loadGL(T &fn, const char *name) {
    void *p = SDL_GL_GetProcAddress(name);
    if (!p) {
        psteroid5::say("PSteroid5 GL: missing function %s", name);
        return false;
    }
    std::memcpy(&fn, &p, sizeof(fn));
    return true;
}

bool loadAllGL(GLFuncs &gl) {
    bool ok = true;
    ok &= loadGL(gl.ClearColor, "glClearColor");
    ok &= loadGL(gl.Clear, "glClear");
    ok &= loadGL(gl.Viewport, "glViewport");
    ok &= loadGL(gl.Scissor, "glScissor");
    ok &= loadGL(gl.Enable, "glEnable");
    ok &= loadGL(gl.Disable, "glDisable");
    ok &= loadGL(gl.BlendFunc, "glBlendFunc");
    ok &= loadGL(gl.PixelStorei, "glPixelStorei");
    ok &= loadGL(gl.GetIntegerv, "glGetIntegerv");
    ok &= loadGL(gl.GetString, "glGetString");
    ok &= loadGL(gl.GenTextures, "glGenTextures");
    ok &= loadGL(gl.DeleteTextures, "glDeleteTextures");
    ok &= loadGL(gl.BindTexture, "glBindTexture");
    ok &= loadGL(gl.TexParameteri, "glTexParameteri");
    ok &= loadGL(gl.TexImage2D, "glTexImage2D");
    ok &= loadGL(gl.TexSubImage2D, "glTexSubImage2D");
    ok &= loadGL(gl.ActiveTexture, "glActiveTexture");
    ok &= loadGL(gl.CreateShader, "glCreateShader");
    ok &= loadGL(gl.ShaderSource, "glShaderSource");
    ok &= loadGL(gl.CompileShader, "glCompileShader");
    ok &= loadGL(gl.GetShaderiv, "glGetShaderiv");
    ok &= loadGL(gl.GetShaderInfoLog, "glGetShaderInfoLog");
    ok &= loadGL(gl.DeleteShader, "glDeleteShader");
    ok &= loadGL(gl.CreateProgram, "glCreateProgram");
    ok &= loadGL(gl.AttachShader, "glAttachShader");
    ok &= loadGL(gl.LinkProgram, "glLinkProgram");
    ok &= loadGL(gl.GetProgramiv, "glGetProgramiv");
    ok &= loadGL(gl.GetProgramInfoLog, "glGetProgramInfoLog");
    ok &= loadGL(gl.UseProgram, "glUseProgram");
    ok &= loadGL(gl.DeleteProgram, "glDeleteProgram");
    ok &= loadGL(gl.GetUniformLocation, "glGetUniformLocation");
    ok &= loadGL(gl.Uniform2f, "glUniform2f");
    ok &= loadGL(gl.Uniform1f, "glUniform1f");
    ok &= loadGL(gl.Uniform1i, "glUniform1i");
    ok &= loadGL(gl.GenVertexArrays, "glGenVertexArrays");
    ok &= loadGL(gl.DeleteVertexArrays, "glDeleteVertexArrays");
    ok &= loadGL(gl.BindVertexArray, "glBindVertexArray");
    ok &= loadGL(gl.GenBuffers, "glGenBuffers");
    ok &= loadGL(gl.DeleteBuffers, "glDeleteBuffers");
    ok &= loadGL(gl.BindBuffer, "glBindBuffer");
    ok &= loadGL(gl.BufferData, "glBufferData");
    ok &= loadGL(gl.EnableVertexAttribArray, "glEnableVertexAttribArray");
    ok &= loadGL(gl.VertexAttribPointer, "glVertexAttribPointer");
    ok &= loadGL(gl.DrawElements, "glDrawElements");
    return ok;
}

const char *kVertexShader = R"GLSL(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aLocal;
layout(location = 2) in vec4 aParams;
layout(location = 3) in vec4 aColor;
layout(location = 4) in float aKind;

uniform vec2 uBoardSize;

out vec2 vLocal;
out vec4 vParams;
out vec4 vColor;
out float vKind;

void main() {
    vec2 ndc = vec2((aPos.x / uBoardSize.x) * 2.0 - 1.0,
                    1.0 - (aPos.y / uBoardSize.y) * 2.0);
    gl_Position = vec4(ndc, 0.0, 1.0);
    vLocal = aLocal;
    vParams = aParams;
    vColor = aColor;
    vKind = aKind;
}
)GLSL";

const char *kFragmentShader = R"GLSL(#version 330 core
in vec2 vLocal;
in vec4 vParams;
in vec4 vColor;
in float vKind;

uniform float uPixelSize;
uniform sampler2D uAtlas;

out vec4 FragColor;

void main() {
    float aa = max(uPixelSize * 0.9, 0.35);
    float cov = 0.0;

    if (vKind < 0.5) {
        // 0: capsule line (p0=halfLen, p1=halfWidth)
        float hw = max(vParams.y, uPixelSize * 0.45);
        float d = length(vec2(max(abs(vLocal.x) - vParams.x, 0.0), vLocal.y)) - hw;
        cov = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, d);
    } else if (vKind < 1.5) {
        // 1: filled circle (p0=radius)
        float r = max(vParams.x, uPixelSize * 0.45);
        float d = length(vLocal) - r;
        cov = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, d);
    } else if (vKind < 2.5) {
        // 2: ring (p0=radius, p1=halfThickness)
        float ht = max(vParams.y, uPixelSize * 0.45);
        float d = abs(length(vLocal) - vParams.x) - ht;
        cov = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, d);
    } else if (vKind < 3.5) {
        // 3: filled rounded rect (p0=halfW, p1=halfH, p2=radius)
        vec2 hs = max(vParams.xy, vec2(uPixelSize * 0.45));
        float rad = min(vParams.z, min(hs.x, hs.y));
        vec2 q = abs(vLocal) - (hs - vec2(rad));
        float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - rad;
        cov = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, d);
    } else if (vKind < 4.5) {
        // 4: rounded rect border (p0=halfW, p1=halfH, p2=radius, p3=borderWidth)
        vec2 hs = max(vParams.xy, vec2(uPixelSize * 0.45));
        float rad = min(vParams.z, min(hs.x, hs.y));
        float bw = max(vParams.w, uPixelSize * 0.9);
        vec2 q = abs(vLocal) - (hs - vec2(rad));
        float dbox = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - rad;
        float d = abs(dbox + bw * 0.5) - bw * 0.5;
        cov = 1.0 - smoothstep(-aa * 0.5, aa * 0.5, d);
    } else {
        // 5: FreeType glyph alpha mask
        cov = texture(uAtlas, vLocal).r;
    }

    float a = vColor.a * cov;
    if (a <= 0.001) discard;
    FragColor = vec4(vColor.rgb, a);
}
)GLSL";

uint32_t nextUtf8(const std::string &s, size_t &i) {
    const unsigned char c0 = static_cast<unsigned char>(s[i++]);
    if (c0 < 0x80u) return c0;
    if ((c0 & 0xE0u) == 0xC0u && i < s.size()) {
        const unsigned char c1 = static_cast<unsigned char>(s[i++]);
        return ((c0 & 0x1Fu) << 6) | (c1 & 0x3Fu);
    }
    if ((c0 & 0xF0u) == 0xE0u && i + 1 < s.size()) {
        const unsigned char c1 = static_cast<unsigned char>(s[i++]);
        const unsigned char c2 = static_cast<unsigned char>(s[i++]);
        return ((c0 & 0x0Fu) << 12) | ((c1 & 0x3Fu) << 6) | (c2 & 0x3Fu);
    }
    if ((c0 & 0xF8u) == 0xF0u && i + 2 < s.size()) {
        const unsigned char c1 = static_cast<unsigned char>(s[i++]);
        const unsigned char c2 = static_cast<unsigned char>(s[i++]);
        const unsigned char c3 = static_cast<unsigned char>(s[i++]);
        return ((c0 & 0x07u) << 18) | ((c1 & 0x3Fu) << 12) | ((c2 & 0x3Fu) << 6) | (c3 & 0x3Fu);
    }
    return '?';
}

} // namespace

namespace hui::gfx {

void DrawList::push_quad(const Vertex &v0, const Vertex &v1, const Vertex &v2, const Vertex &v3) {
    const uint32_t base = static_cast<uint32_t>(vertices_.size());
    vertices_.push_back(v0);
    vertices_.push_back(v1);
    vertices_.push_back(v2);
    vertices_.push_back(v3);
    indices_.push_back(base + 0);
    indices_.push_back(base + 1);
    indices_.push_back(base + 2);
    indices_.push_back(base + 0);
    indices_.push_back(base + 2);
    indices_.push_back(base + 3);
}

void DrawList::line(float x1, float y1, float x2, float y2, float width, Color color) {
    const float dx = x2 - x1;
    const float dy = y2 - y1;
    const float len = std::hypot(dx, dy);
    const float halfLen = len * 0.5f;
    const float halfW = std::max(width * 0.5f, 0.25f);
    const float pad = 3.0f;
    const float ux = len > 1e-5f ? dx / len : 1.f;
    const float uy = len > 1e-5f ? dy / len : 0.f;
    const float nx = -uy;
    const float ny = ux;
    const float cx = (x1 + x2) * 0.5f;
    const float cy = (y1 + y2) * 0.5f;
    const float extU = halfLen + halfW + pad;
    const float extV = halfW + pad;

    auto mk = [&](float lu, float lv) -> Vertex {
        return {
            cx + ux * lu + nx * lv,
            cy + uy * lu + ny * lv,
            lu, lv,
            halfLen, halfW, 0.f, 0.f,
            color.r, color.g, color.b, color.a,
            0.f,
        };
    };
    push_quad(mk(-extU, -extV), mk(extU, -extV), mk(extU, extV), mk(-extU, extV));
}

void DrawList::circle(float cx, float cy, float radius, Color color) {
    const float r = std::max(radius, 0.25f);
    const float ext = r + 3.0f;
    auto mk = [&](float lu, float lv) -> Vertex {
        return {
            cx + lu, cy + lv,
            lu, lv,
            r, 0.f, 0.f, 0.f,
            color.r, color.g, color.b, color.a,
            1.f,
        };
    };
    push_quad(mk(-ext, -ext), mk(ext, -ext), mk(ext, ext), mk(-ext, ext));
}

void DrawList::ring(float cx, float cy, float radius, float thickness, Color color) {
    const float r = std::max(radius, 0.25f);
    const float ht = std::max(thickness * 0.5f, 0.25f);
    const float ext = r + ht + 3.0f;
    auto mk = [&](float lu, float lv) -> Vertex {
        return {
            cx + lu, cy + lv,
            lu, lv,
            r, ht, 0.f, 0.f,
            color.r, color.g, color.b, color.a,
            2.f,
        };
    };
    push_quad(mk(-ext, -ext), mk(ext, -ext), mk(ext, ext), mk(-ext, ext));
}

void DrawList::rounded_rect(Rect rect, float radius, Color color) {
    if (rect.w <= 0.f || rect.h <= 0.f) return;
    const float hw = rect.w * 0.5f;
    const float hh = rect.h * 0.5f;
    const float cx = rect.x + hw;
    const float cy = rect.y + hh;
    const float pad = 3.0f;
    const float extX = hw + pad;
    const float extY = hh + pad;
    auto mk = [&](float lu, float lv) -> Vertex {
        return {
            cx + lu, cy + lv,
            lu, lv,
            hw, hh, std::max(radius, 0.f), 0.f,
            color.r, color.g, color.b, color.a,
            3.f,
        };
    };
    push_quad(mk(-extX, -extY), mk(extX, -extY), mk(extX, extY), mk(-extX, extY));
}

void DrawList::bordered_rect(Rect rect, float radius, Color fill, float border_width, Color border_color) {
    rounded_rect(rect, radius, fill);
    if (rect.w <= 0.f || rect.h <= 0.f || border_width <= 0.f) return;
    const float hw = rect.w * 0.5f;
    const float hh = rect.h * 0.5f;
    const float cx = rect.x + hw;
    const float cy = rect.y + hh;
    const float pad = 3.0f;
    const float extX = hw + pad;
    const float extY = hh + pad;
    auto mk = [&](float lu, float lv) -> Vertex {
        return {
            cx + lu, cy + lv,
            lu, lv,
            hw, hh, std::max(radius, 0.f), border_width,
            border_color.r, border_color.g, border_color.b, border_color.a,
            4.f,
        };
    };
    push_quad(mk(-extX, -extY), mk(extX, -extY), mk(extX, extY), mk(-extX, extY));
}

void DrawList::push_glyph(float x0, float y0, float x1, float y1,
                          float u0, float v0, float u1, float v1, Color color) {
    push_quad(
        {x0, y0, u0, v0, 0, 0, 0, 0, color.r, color.g, color.b, color.a, 5.f},
        {x1, y0, u1, v0, 0, 0, 0, 0, color.r, color.g, color.b, color.a, 5.f},
        {x1, y1, u1, v1, 0, 0, 0, 0, color.r, color.g, color.b, color.a, 5.f},
        {x0, y1, u0, v1, 0, 0, 0, 0, color.r, color.g, color.b, color.a, 5.f});
}

} // namespace hui::gfx

namespace psteroid5 {

struct Glyph {
    int width = 0;
    int height = 0;
    int bearingX = 0;
    int bearingY = 0;
    float advance = 0.f;
    float u0 = 0.f, v0 = 0.f, u1 = 0.f, v1 = 0.f;
};

struct Font::Impl {
    static constexpr int kAtlasSize = 2048;

    FT_Library ft = nullptr;
    FT_Face face = nullptr;
    float scale = 1.f;
    int currentPixelSize = -1;

    std::vector<uint8_t> pixels;
    int penX = 1, penY = 1, shelfH = 0;
    bool dirty = false;
    bool fullReset = true;

    // key = (uint64_t(pixelSize) << 32) | codepoint
    std::unordered_map<uint64_t, Glyph> cache;

    void resetAtlas() {
        pixels.assign(size_t(kAtlasSize) * size_t(kAtlasSize), 0);
        penX = 1;
        penY = 1;
        shelfH = 0;
        cache.clear();
        dirty = true;
        fullReset = true;
    }

    int rasterPixelSize(float logicalSize) const {
        return std::clamp(int(std::lround(logicalSize * scale)), 8, 160);
    }

    const Glyph *getGlyph(uint32_t cp, int pxSize) {
        if (!face) return nullptr;
        const uint64_t key = (uint64_t(uint32_t(pxSize)) << 32) | uint64_t(cp);
        if (auto it = cache.find(key); it != cache.end()) return &it->second;

        if (currentPixelSize != pxSize) {
            FT_Set_Pixel_Sizes(face, 0, FT_UInt(pxSize));
            currentPixelSize = pxSize;
        }
        FT_UInt gi = FT_Get_Char_Index(face, cp);
        if (gi == 0 && cp != '?') gi = FT_Get_Char_Index(face, '?');
        if (FT_Load_Glyph(face, gi, FT_LOAD_RENDER) != 0) return nullptr;

        const FT_GlyphSlot slot = face->glyph;
        const FT_Bitmap &bm = slot->bitmap;
        const int w = int(bm.width);
        const int h = int(bm.rows);

        Glyph g;
        g.width = w;
        g.height = h;
        g.bearingX = slot->bitmap_left;
        g.bearingY = slot->bitmap_top;
        g.advance = float(slot->advance.x) / 64.f;

        if (w > 0 && h > 0) {
            if (penX + w + 1 >= kAtlasSize) {
                penX = 1;
                penY += shelfH + 1;
                shelfH = 0;
            }
            if (penY + h + 1 >= kAtlasSize) {
                resetAtlas();
            }
            for (int row = 0; row < h; ++row) {
                const uint8_t *src = bm.buffer + row * bm.pitch;
                uint8_t *dst = pixels.data() + size_t(penY + row) * size_t(kAtlasSize) + size_t(penX);
                std::memcpy(dst, src, size_t(w));
            }
            const float inv = 1.f / float(kAtlasSize);
            g.u0 = float(penX) * inv;
            g.v0 = float(penY) * inv;
            g.u1 = float(penX + w) * inv;
            g.v1 = float(penY + h) * inv;
            penX += w + 1;
            shelfH = std::max(shelfH, h);
            dirty = true;
        }

        auto [it, _] = cache.emplace(key, g);
        return &it->second;
    }
};

Font::Font() : impl_(new Impl()) {
    impl_->resetAtlas();
}

Font::~Font() {
    if (impl_->face) FT_Done_Face(impl_->face);
    if (impl_->ft) FT_Done_FreeType(impl_->ft);
    delete impl_;
}

bool Font::load(const std::string &path) {
    if (FT_Init_FreeType(&impl_->ft) != 0) {
        say("PSteroid5 font: FT_Init_FreeType failed");
        return false;
    }
    if (FT_New_Face(impl_->ft, path.c_str(), 0, &impl_->face) != 0) {
        say("PSteroid5 font: failed to open %s", path.c_str());
        return false;
    }
    impl_->currentPixelSize = -1;
    impl_->resetAtlas();
    say("PSteroid5 font: loaded %s", path.c_str());
    return true;
}

void Font::setScale(float logicalToPhysical) {
    const float clamped = std::clamp(logicalToPhysical, 0.5f, 2.5f);
    if (std::fabs(clamped - impl_->scale) > 0.05f) {
        impl_->scale = clamped;
        impl_->resetAtlas();
    }
}

float Font::measure(const std::string &text, float size) const {
    if (!impl_->face || text.empty() || size <= 0.f) return 0.f;
    const int px = impl_->rasterPixelSize(size);
    const float inv = size / float(px);
    float w = 0.f;
    for (size_t i = 0; i < text.size();) {
        const uint32_t cp = nextUtf8(text, i);
        const Glyph *g = impl_->getGlyph(cp, px);
        if (g) w += g->advance * inv;
    }
    return w;
}

void Font::emit(hui::gfx::DrawList &list, const std::string &text, float x, float y, float size, hui::gfx::Color color) {
    if (!impl_->face || text.empty() || size <= 0.f) return;
    const int px = impl_->rasterPixelSize(size);
    const float inv = size / float(px);
    float penX = x;
    for (size_t i = 0; i < text.size();) {
        const uint32_t cp = nextUtf8(text, i);
        const Glyph *g = impl_->getGlyph(cp, px);
        if (!g) continue;
        if (g->width > 0 && g->height > 0) {
            const float x0 = penX + float(g->bearingX) * inv;
            const float y0 = y - float(g->bearingY) * inv;
            const float x1 = x0 + float(g->width) * inv;
            const float y1 = y0 + float(g->height) * inv;
            list.push_glyph(x0, y0, x1, y1, g->u0, g->v0, g->u1, g->v1, color);
        }
        penX += g->advance * inv;
    }
}

bool Font::atlasDirty() const { return impl_->dirty; }
const uint8_t *Font::atlasData() const { return impl_->pixels.data(); }
void Font::clearAtlasDirty() { impl_->dirty = false; impl_->fullReset = false; }
int Font::atlasWidth() const { return Font::Impl::kAtlasSize; }
int Font::atlasHeight() const { return Font::Impl::kAtlasSize; }

struct Renderer::GLState {
    GLFuncs fn;
    GLuint program = 0;
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ibo = 0;
    GLuint atlasTex = 0;
    GLint locBoardSize = -1;
    GLint locPixelSize = -1;
    GLint locAtlas = -1;
};

Renderer::Renderer() : gl_(new GLState()) {}
Renderer::~Renderer() {
    shutdown();
    delete gl_;
}

static GLuint compileShader(const GLFuncs &gl, GLenum type, const char *src) {
    GLuint s = gl.CreateShader(type);
    gl.ShaderSource(s, 1, &src, nullptr);
    gl.CompileShader(s);
    GLint ok = 0;
    gl.GetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024]{};
        gl.GetShaderInfoLog(s, sizeof(log) - 1, nullptr, log);
        say("PSteroid5 shader compile failed: %s", log);
        gl.DeleteShader(s);
        return 0;
    }
    return s;
}

bool Renderer::init(const std::string &fontPath) {
    if (!loadAllGL(gl_->fn)) return false;
    const auto &fn = gl_->fn;
    const char *vendor = reinterpret_cast<const char *>(fn.GetString(GL_VENDOR));
    const char *renderer = reinterpret_cast<const char *>(fn.GetString(GL_RENDERER));
    const char *version = reinterpret_cast<const char *>(fn.GetString(GL_VERSION));
    say("PSteroid5 GL: %s | %s | %s", vendor ? vendor : "?", renderer ? renderer : "?", version ? version : "?");

    GLuint vs = compileShader(fn, GL_VERTEX_SHADER, kVertexShader);
    GLuint fs = compileShader(fn, GL_FRAGMENT_SHADER, kFragmentShader);
    if (!vs || !fs) {
        if (vs) fn.DeleteShader(vs);
        if (fs) fn.DeleteShader(fs);
        return false;
    }

    gl_->program = fn.CreateProgram();
    fn.AttachShader(gl_->program, vs);
    fn.AttachShader(gl_->program, fs);
    fn.LinkProgram(gl_->program);
    fn.DeleteShader(vs);
    fn.DeleteShader(fs);

    GLint linked = 0;
    fn.GetProgramiv(gl_->program, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[1024]{};
        fn.GetProgramInfoLog(gl_->program, sizeof(log) - 1, nullptr, log);
        say("PSteroid5 shader link failed: %s", log);
        return false;
    }

    gl_->locBoardSize = fn.GetUniformLocation(gl_->program, "uBoardSize");
    gl_->locPixelSize = fn.GetUniformLocation(gl_->program, "uPixelSize");
    gl_->locAtlas = fn.GetUniformLocation(gl_->program, "uAtlas");

    fn.GenVertexArrays(1, &gl_->vao);
    fn.BindVertexArray(gl_->vao);
    fn.GenBuffers(1, &gl_->vbo);
    fn.GenBuffers(1, &gl_->ibo);

    fn.BindBuffer(GL_ARRAY_BUFFER, gl_->vbo);
    fn.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, gl_->ibo);

    using V = hui::gfx::Vertex;
    const GLsizei stride = GLsizei(sizeof(V));
    fn.EnableVertexAttribArray(0);
    fn.VertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void *>(offsetof(V, x)));
    fn.EnableVertexAttribArray(1);
    fn.VertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void *>(offsetof(V, u)));
    fn.EnableVertexAttribArray(2);
    fn.VertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void *>(offsetof(V, p0)));
    fn.EnableVertexAttribArray(3);
    fn.VertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void *>(offsetof(V, r)));
    fn.EnableVertexAttribArray(4);
    fn.VertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void *>(offsetof(V, kind)));
    fn.BindVertexArray(0);

    fn.GenTextures(1, &gl_->atlasTex);
    fn.BindTexture(GL_TEXTURE_2D, gl_->atlasTex);
    fn.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    fn.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    fn.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    fn.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    fn.PixelStorei(GL_UNPACK_ALIGNMENT, 1);
    fn.TexImage2D(GL_TEXTURE_2D, 0, GL_R8, font_.atlasWidth(), font_.atlasHeight(), 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);

    if (!fontPath.empty()) font_.load(fontPath);
    return true;
}

void Renderer::shutdown() {
    if (!gl_ || !gl_->fn.DeleteProgram) return;
    const auto &fn = gl_->fn;
    if (gl_->atlasTex) { fn.DeleteTextures(1, &gl_->atlasTex); gl_->atlasTex = 0; }
    if (gl_->ibo) { fn.DeleteBuffers(1, &gl_->ibo); gl_->ibo = 0; }
    if (gl_->vbo) { fn.DeleteBuffers(1, &gl_->vbo); gl_->vbo = 0; }
    if (gl_->vao) { fn.DeleteVertexArrays(1, &gl_->vao); gl_->vao = 0; }
    if (gl_->program) { fn.DeleteProgram(gl_->program); gl_->program = 0; }
}

void Renderer::beginFrame(int framebufferW, int framebufferH) {
    fbW_ = std::max(1, framebufferW);
    fbH_ = std::max(1, framebufferH);

    // Compute largest centered 16:9 viewport inside the framebuffer.
    if (int64_t(fbW_) * 9 > int64_t(fbH_) * 16) {
        vpH_ = fbH_;
        vpW_ = int((int64_t(fbH_) * 16) / 9);
        vpX_ = (fbW_ - vpW_) / 2;
        vpY_ = 0;
    } else {
        vpW_ = fbW_;
        vpH_ = int((int64_t(fbW_) * 9) / 16);
        vpX_ = 0;
        vpY_ = (fbH_ - vpH_) / 2;
    }

    font_.setScale(float(vpH_) / 1080.f);

    const auto &fn = gl_->fn;
    fn.Disable(GL_SCISSOR_TEST);
    fn.Viewport(0, 0, fbW_, fbH_);
    fn.ClearColor(0.f, 0.f, 0.f, 1.f);
    fn.Clear(GL_COLOR_BUFFER_BIT);

    fn.Enable(GL_SCISSOR_TEST);
    fn.Scissor(vpX_, vpY_, vpW_, vpH_);
    fn.Viewport(vpX_, vpY_, vpW_, vpH_);
}

void Renderer::draw(const hui::gfx::DrawList &list) {
    if (list.indices().empty()) return;
    const auto &fn = gl_->fn;

    if (font_.atlasDirty()) {
        fn.ActiveTexture(GL_TEXTURE0);
        fn.BindTexture(GL_TEXTURE_2D, gl_->atlasTex);
        fn.PixelStorei(GL_UNPACK_ALIGNMENT, 1);
        fn.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, font_.atlasWidth(), font_.atlasHeight(),
                         GL_RED, GL_UNSIGNED_BYTE, font_.atlasData());
        font_.clearAtlasDirty();
    }

    fn.Enable(GL_BLEND);
    fn.BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    fn.UseProgram(gl_->program);
    fn.Uniform2f(gl_->locBoardSize, 1920.f, 1080.f);
    fn.Uniform1f(gl_->locPixelSize, 1920.f / float(std::max(1, vpW_)));
    fn.ActiveTexture(GL_TEXTURE0);
    fn.BindTexture(GL_TEXTURE_2D, gl_->atlasTex);
    fn.Uniform1i(gl_->locAtlas, 0);

    fn.BindVertexArray(gl_->vao);
    fn.BindBuffer(GL_ARRAY_BUFFER, gl_->vbo);
    fn.BufferData(GL_ARRAY_BUFFER, GLsizeiptr(list.vertices().size() * sizeof(hui::gfx::Vertex)),
                  list.vertices().data(), GL_STREAM_DRAW);
    fn.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, gl_->ibo);
    fn.BufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(list.indices().size() * sizeof(uint32_t)),
                  list.indices().data(), GL_STREAM_DRAW);

    fn.DrawElements(GL_TRIANGLES, GLsizei(list.indices().size()), GL_UNSIGNED_INT, nullptr);
    fn.BindVertexArray(0);
}

} // namespace psteroid5
