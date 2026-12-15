// OpenGL ES 3 yardımcıları: shader, mesh, doku, çerçeve tamponu
#pragma once
#include <GLES3/gl3.h>
#include <string>
#include <vector>
#include <unordered_map>
#include "../core/common.h"

namespace gfx {

struct Shader {
    GLuint prog = 0;
    std::string name;
    std::unordered_map<std::string, GLint> cache;
    bool build(const char* name, const std::string& vs, const std::string& fs);
    GLint u(const char* n);
    void use() const { glUseProgram(prog); }
    void set(const char* n, float v) { glUniform1f(u(n), v); }
    void set(const char* n, int v) { glUniform1i(u(n), v); }
    void set(const char* n, vec2 v) { glUniform2f(u(n), v.x, v.y); }
    void set(const char* n, vec3 v) { glUniform3f(u(n), v.x, v.y, v.z); }
    void set(const char* n, vec4 v) { glUniform4f(u(n), v.x, v.y, v.z, v.w); }
    void set(const char* n, const mat4& m) { glUniformMatrix4fv(u(n), 1, GL_FALSE, m.m); }
};

// Öznitelik tanımı: konum, bileşen sayısı, tür, normalize, ofset
struct Attr { GLuint loc; int comps; GLenum type; bool norm; int offset; bool integer = false; };

struct Mesh {
    GLuint vao = 0, vbo = 0, ibo = 0;
    int count = 0;            // indeks veya köşe sayısı
    GLenum indexType = GL_UNSIGNED_SHORT;
    GLenum prim = GL_TRIANGLES;
    void create(const void* verts, size_t vbytes, int stride, const std::vector<Attr>& attrs,
                const void* idx, int icount, bool idx32);
    void draw() const;
    void drawInstanced(int n) const;
    void destroy();
};

// Basit statik köşe: konum, normal, renk(rgba8: a = ışıma), uv
struct StdVert {
    float px, py, pz;
    float nx, ny, nz;
    uint8_t r, g, b, a;
    float u, v;
};

struct MeshBuilder {
    std::vector<StdVert> v;
    std::vector<uint32_t> idx;
    uint32_t add(vec3 p, vec3 n, uint32_t rgba, vec2 uv = vec2()) {
        StdVert s{p.x, p.y, p.z, n.x, n.y, n.z, (uint8_t)(rgba >> 24), (uint8_t)(rgba >> 16), (uint8_t)(rgba >> 8), (uint8_t)rgba, uv.x, uv.y};
        v.push_back(s);
        return (uint32_t)v.size() - 1;
    }
    void tri(uint32_t a, uint32_t b, uint32_t c) { idx.push_back(a); idx.push_back(b); idx.push_back(c); }
    void quad(uint32_t a, uint32_t b, uint32_t c, uint32_t d) { tri(a, b, c); tri(a, c, d); }
    // Düz renkli dörtgen (köşeler saat yönü tersine, normal otomatik)
    void quadFlat(vec3 a, vec3 b, vec3 c, vec3 d, uint32_t rgba);
    void box(vec3 mn, vec3 mx, uint32_t rgba);
    // Silindir: a'dan b'ye, yarıçap r
    void cylinder(vec3 a, vec3 b, float r, int seg, uint32_t rgba, bool caps = true);
    Mesh build() const;
};

GLuint makeTexture(int w, int h, GLenum internalFmt, GLenum fmt, GLenum type, const void* data,
                   bool mip, GLenum wrap, GLenum minF = GL_LINEAR, GLenum magF = GL_LINEAR);

struct RenderTarget {
    GLuint fbo = 0, color = 0, depth = 0, colorTex = 0;
    int w = 0, h = 0, samples = 0;
    bool create(int w, int h, int samples, bool withTexture);
    void destroy();
};

void checkGL(const char* where);
uint32_t rgba(float r, float g, float b, float a = 0.0f);
}  // namespace gfx

// Basit GPU profil işaretleri (yalnız test aracında açılır: glFinish ile geçiş sürelerini ölçer)
namespace gfx {
extern bool profOn;
void profBegin();
void profMark(const char* name);
void profReport(int frames);
}
