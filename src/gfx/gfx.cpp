#include "gfx.h"

namespace gfx {

static GLuint compile(GLenum type, const std::string& src, const char* name) {
    GLuint s = glCreateShader(type);
    const char* p = src.c_str();
    glShaderSource(s, 1, &p, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096]; GLsizei n = 0;
        glGetShaderInfoLog(s, sizeof(log), &n, log);
        LOGI("SHADER HATA [%s %s]: %s", name, type == GL_VERTEX_SHADER ? "vs" : "fs", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

bool Shader::build(const char* n, const std::string& vs, const std::string& fs) {
    name = n;
    GLuint v = compile(GL_VERTEX_SHADER, vs, n), f = compile(GL_FRAGMENT_SHADER, fs, n);
    if (!v || !f) return false;
    prog = glCreateProgram();
    glAttachShader(prog, v); glAttachShader(prog, f);
    glLinkProgram(prog);
    glDeleteShader(v); glDeleteShader(f);
    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096]; GLsizei k = 0;
        glGetProgramInfoLog(prog, sizeof(log), &k, log);
        LOGI("LINK HATA [%s]: %s", n, log);
        return false;
    }
    cache.clear();
    return true;
}

GLint Shader::u(const char* n) {
    auto it = cache.find(n);
    if (it != cache.end()) return it->second;
    GLint l = glGetUniformLocation(prog, n);
    cache[n] = l;
    return l;
}

void Mesh::create(const void* verts, size_t vbytes, int stride, const std::vector<Attr>& attrs,
                  const void* idx, int icount, bool idx32) {
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vbytes, verts, GL_STATIC_DRAW);
    for (auto& a : attrs) {
        glEnableVertexAttribArray(a.loc);
        if (a.integer)
            glVertexAttribIPointer(a.loc, a.comps, a.type, stride, (const void*)(intptr_t)a.offset);
        else
            glVertexAttribPointer(a.loc, a.comps, a.type, a.norm ? GL_TRUE : GL_FALSE, stride, (const void*)(intptr_t)a.offset);
    }
    if (idx && icount) {
        glGenBuffers(1, &ibo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (size_t)icount * (idx32 ? 4 : 2), idx, GL_STATIC_DRAW);
        indexType = idx32 ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT;
        count = icount;
    } else {
        count = (int)(vbytes / stride);
    }
    glBindVertexArray(0);
}

void Mesh::draw() const {
    if (!vao) return;
    glBindVertexArray(vao);
    if (ibo) glDrawElements(prim, count, indexType, nullptr);
    else glDrawArrays(prim, 0, count);
}

void Mesh::drawInstanced(int n) const {
    if (!vao || n <= 0) return;
    glBindVertexArray(vao);
    if (ibo) glDrawElementsInstanced(prim, count, indexType, nullptr, n);
    else glDrawArraysInstanced(prim, 0, count, n);
}

void Mesh::destroy() {
    if (vbo) glDeleteBuffers(1, &vbo);
    if (ibo) glDeleteBuffers(1, &ibo);
    if (vao) glDeleteVertexArrays(1, &vao);
    vao = vbo = ibo = 0;
}

void MeshBuilder::quadFlat(vec3 a, vec3 b, vec3 c, vec3 d, uint32_t col) {
    vec3 n = normalize(cross(b - a, c - a));
    uint32_t i0 = add(a, n, col, {0, 0}), i1 = add(b, n, col, {1, 0}), i2 = add(c, n, col, {1, 1}), i3 = add(d, n, col, {0, 1});
    quad(i0, i1, i2, i3);
}

void MeshBuilder::box(vec3 mn, vec3 mx, uint32_t col) {
    vec3 p[8] = {{mn.x, mn.y, mn.z}, {mx.x, mn.y, mn.z}, {mx.x, mx.y, mn.z}, {mn.x, mx.y, mn.z},
                 {mn.x, mn.y, mx.z}, {mx.x, mn.y, mx.z}, {mx.x, mx.y, mx.z}, {mn.x, mx.y, mx.z}};
    quadFlat(p[1], p[0], p[3], p[2], col);  // -z
    quadFlat(p[4], p[5], p[6], p[7], col);  // +z
    quadFlat(p[0], p[4], p[7], p[3], col);  // -x
    quadFlat(p[5], p[1], p[2], p[6], col);  // +x
    quadFlat(p[3], p[7], p[6], p[2], col);  // +y
    quadFlat(p[0], p[1], p[5], p[4], col);  // -y
}

void MeshBuilder::cylinder(vec3 a, vec3 b, float r, int seg, uint32_t col, bool caps) {
    vec3 ax = normalize(b - a);
    vec3 t = std::fabs(ax.y) < 0.9f ? normalize(cross(ax, vec3(0, 1, 0))) : normalize(cross(ax, vec3(1, 0, 0)));
    vec3 s = cross(ax, t);
    uint32_t base = (uint32_t)v.size();
    for (int i = 0; i <= seg; i++) {
        float ang = TAU * i / seg;
        vec3 n = t * std::cos(ang) + s * std::sin(ang);
        add(a + n * r, n, col, {(float)i / seg, 0});
        add(b + n * r, n, col, {(float)i / seg, 1});
    }
    for (int i = 0; i < seg; i++) {
        uint32_t k = base + i * 2;
        quad(k, k + 2, k + 3, k + 1);
    }
    if (caps) {
        for (int e = 0; e < 2; e++) {
            vec3 c = e ? b : a, n = e ? ax : -ax;
            uint32_t ci = add(c, n, col);
            uint32_t first = (uint32_t)v.size();
            for (int i = 0; i <= seg; i++) {
                float ang = TAU * i / seg;
                add(c + (t * std::cos(ang) + s * std::sin(ang)) * r, n, col);
            }
            for (int i = 0; i < seg; i++) {
                if (e) tri(ci, first + i, first + i + 1);
                else tri(ci, first + i + 1, first + i);
            }
        }
    }
}

Mesh MeshBuilder::build() const {
    Mesh m;
    std::vector<Attr> at = {{0, 3, GL_FLOAT, false, 0}, {1, 3, GL_FLOAT, false, 12},
                            {2, 4, GL_UNSIGNED_BYTE, true, 24}, {3, 2, GL_FLOAT, false, 28}};
    bool big = v.size() > 65535;
    if (big) {
        m.create(v.data(), v.size() * sizeof(StdVert), sizeof(StdVert), at, idx.data(), (int)idx.size(), true);
    } else {
        std::vector<uint16_t> s(idx.begin(), idx.end());
        m.create(v.data(), v.size() * sizeof(StdVert), sizeof(StdVert), at, s.data(), (int)s.size(), false);
    }
    return m;
}

GLuint makeTexture(int w, int h, GLenum internalFmt, GLenum fmt, GLenum type, const void* data, bool mip, GLenum wrap,
                   GLenum minF, GLenum magF) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFmt, w, h, 0, fmt, type, data);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    if (mip) {
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    } else {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minF);
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magF);
    return t;
}

bool RenderTarget::create(int w_, int h_, int samples_, bool withTexture) {
    w = w_; h = h_; samples = samples_;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    if (withTexture) {
        colorTex = makeTexture(w, h, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, nullptr, false, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorTex, 0);
    } else {
        glGenRenderbuffers(1, &color);
        glBindRenderbuffer(GL_RENDERBUFFER, color);
        if (samples > 0) glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA8, w, h);
        else glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color);
    }
    glGenRenderbuffers(1, &depth);
    glBindRenderbuffer(GL_RENDERBUFFER, depth);
    if (samples > 0 && !withTexture) glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH24_STENCIL8, w, h);
    else glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depth);
    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (st != GL_FRAMEBUFFER_COMPLETE) { LOGI("FBO eksik: %x", st); return false; }
    return true;
}

void RenderTarget::destroy() {
    if (colorTex) glDeleteTextures(1, &colorTex);
    if (color) glDeleteRenderbuffers(1, &color);
    if (depth) glDeleteRenderbuffers(1, &depth);
    if (fbo) glDeleteFramebuffers(1, &fbo);
    fbo = color = depth = colorTex = 0;
}

void checkGL(const char* where) {
    GLenum e = glGetError();
    if (e != GL_NO_ERROR) LOGI("GL hata %x @ %s", e, where);
}

uint32_t rgba(float r, float g, float b, float a) {
    auto c = [](float x) { return (uint32_t)(saturate(x) * 255.0f + 0.5f); };
    return (c(r) << 24) | (c(g) << 16) | (c(b) << 8) | c(a);
}
}  // namespace gfx

#include <chrono>
#include <map>
#include <string>
namespace gfx {
bool profOn = false;
static std::map<std::string, double> profAcc;
static std::vector<std::string> profOrder;
static double profLast = 0;
static double profNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
void profBegin() { if (!profOn) return; glFinish(); profLast = profNow(); }
void profMark(const char* name) {
    if (!profOn) return;
    glFinish();
    double t = profNow();
    if (!profAcc.count(name)) profOrder.push_back(name);
    profAcc[name] += t - profLast;
    profLast = t;
}
void profReport(int frames) {
    double tot = 0;
    for (auto& n : profOrder) tot += profAcc[n];
    for (auto& n : profOrder) logMsg("  %-14s %7.2f ms  %%%4.1f", n.c_str(), profAcc[n] * 1000.0 / frames, 100.0 * profAcc[n] / tot);
    logMsg("  %-14s %7.2f ms", "TOPLAM", tot * 1000.0 / frames);
    profAcc.clear(); profOrder.clear();
}
}
