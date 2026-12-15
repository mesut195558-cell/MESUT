// 2B arayüz: SDF yazı tipi, şekiller (paralelkenar, yuvarlak köşe, halka), görseller, dokunma girişi
#pragma once
#include "gfx.h"
#include <unordered_map>

struct Font {
    struct Glyph { float u0, v0, u1, v1, w, h, xoff, yoff, adv; };
    std::unordered_map<uint32_t, Glyph> glyphs;
    GLuint tex = 0;
    float base = 44, ascent = 0, descent = 0, lineGap = 0;
    bool build(const std::vector<uint8_t>& ttf);
    const Glyph* get(uint32_t cp) const;
};

enum Align { AL_LEFT = 0, AL_CENTER = 1, AL_RIGHT = 2 };

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    Rect() {}
    Rect(float x_, float y_, float w_, float h_) : x(x_), y(y_), w(w_), h(h_) {}
    bool contains(vec2 p) const { return p.x >= x && p.x <= x + w && p.y >= y && p.y <= y + h; }
    vec2 center() const { return {x + w * 0.5f, y + h * 0.5f}; }
    Rect inset(float d) const { return Rect(x + d, y + d, w - 2 * d, h - 2 * d); }
};

struct Pointer { int id; vec2 pos, start; bool down, pressed, released; float downTime; bool consumed; };

class UI {
public:
    bool init(const std::vector<uint8_t>& uiFont, const std::vector<uint8_t>& displayFont);
    void begin(int w, int h, float time);
    void end();
    // şekiller (renk: rgb + a)
    void rect(Rect r, vec4 c);
    void gradV(Rect r, vec4 top, vec4 bottom);
    void para(Rect r, float skewPx, vec4 c);          // eğik paralelkenar (sağa yatık)
    void roundRect(Rect r, float radius, vec4 c);
    void circle(vec2 c, float radius, vec4 col, float thickness = 0);
    void image(Rect r, GLuint tex, vec4 tint = vec4(1, 1, 1, 1), vec4 uv = vec4(0, 0, 1, 1));
    void line(vec2 a, vec2 b, float w, vec4 c);
    // yazı
    float text(int font, float x, float y, float size, const std::string& s, vec4 c, Align al = AL_LEFT, float maxW = 0);
    float textW(int font, float size, const std::string& s) const;
    void textShadow(int font, float x, float y, float size, const std::string& s, vec4 c, Align al = AL_LEFT);
    // giriş (çoklu dokunma)
    void pointerDown(int id, vec2 p);
    void pointerMove(int id, vec2 p);
    void pointerUp(int id, vec2 p);
    bool clicked(Rect r);           // içinde bırakıldı (ve içinde basılmıştı)
    bool hovered(Rect r) const;     // basılı ve içinde
    std::vector<Pointer> pointers;
    int W = 0, H = 0;
    float u = 1;    // ölçek birimi (yükseklik/400)
    float time = 0;
    Font fonts[2];
    void flush();
private:
    struct V { float x, y, u, v; uint8_t r, g, b, a; float m, p0, p1, p2; };
    std::vector<V> verts;
    std::vector<uint16_t> idx;
    GLuint curTex = 0;
    gfx::Shader sh;
    GLuint vao = 0, vbo = 0, ibo = 0;
    GLuint white = 0;
    void quad(vec2 p0, vec2 p1, vec2 p2, vec2 p3, vec2 t0, vec2 t1, vec2 t2, vec2 t3, vec4 c, float m, float a, float b, float d, GLuint tex);
    void useTex(GLuint t);
};

inline vec4 rgbaHex(uint32_t hex, float a = 1.0f) {
    return vec4(((hex >> 16) & 255) / 255.0f, ((hex >> 8) & 255) / 255.0f, (hex & 255) / 255.0f, a);
}
