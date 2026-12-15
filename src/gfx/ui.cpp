#include "ui.h"
#include "../../third_party/stb_truetype.h"

using namespace gfx;

bool Font::build(const std::vector<uint8_t>& ttf) {
    stbtt_fontinfo fi;
    if (ttf.empty() || !stbtt_InitFont(&fi, ttf.data(), 0)) return false;
    const int AW = 1024, AH = 1024, PAD = 6;
    std::vector<uint8_t> atlas(AW * AH, 0);
    float scale = stbtt_ScaleForPixelHeight(&fi, base);
    int a, d, g;
    stbtt_GetFontVMetrics(&fi, &a, &d, &g);
    ascent = a * scale; descent = d * scale; lineGap = g * scale;
    std::vector<uint32_t> cps;
    for (uint32_t c = 32; c < 127; c++) cps.push_back(c);
    for (uint32_t c = 160; c < 384; c++) cps.push_back(c);
    for (uint32_t c : {0x2022u, 0x2013u, 0x2014u, 0x2019u, 0x201Cu, 0x201Du, 0x2026u, 0x20ACu, 0x2032u, 0x2039u, 0x203Au, 0x2190u, 0x2192u}) cps.push_back(c);
    int x = 1, y = 1, rowH = 0;
    for (uint32_t cp : cps) {
        int gi = stbtt_FindGlyphIndex(&fi, (int)cp);
        if (gi == 0 && cp != 32) continue;
        int adv, lsb;
        stbtt_GetGlyphHMetrics(&fi, gi, &adv, &lsb);
        int w = 0, h = 0, xo = 0, yo = 0;
        unsigned char* sdf = stbtt_GetGlyphSDF(&fi, scale, gi, PAD, 128, 128.0f / PAD, &w, &h, &xo, &yo);
        Glyph gl{};
        gl.adv = adv * scale;
        if (sdf && w > 0 && h > 0) {
            if (x + w + 1 >= AW) { x = 1; y += rowH + 1; rowH = 0; }
            if (y + h + 1 >= AH) { stbtt_FreeSDF(sdf, nullptr); break; }
            for (int yy = 0; yy < h; yy++) memcpy(&atlas[(y + yy) * AW + x], &sdf[yy * w], w);
            gl.u0 = (float)x / AW; gl.v0 = (float)y / AH; gl.u1 = (float)(x + w) / AW; gl.v1 = (float)(y + h) / AH;
            gl.w = (float)w; gl.h = (float)h; gl.xoff = (float)xo; gl.yoff = (float)yo;
            x += w + 1; rowH = std::max(rowH, h);
        }
        if (sdf) stbtt_FreeSDF(sdf, nullptr);
        glyphs[cp] = gl;
    }
    tex = makeTexture(AW, AH, GL_R8, GL_RED, GL_UNSIGNED_BYTE, atlas.data(), false, GL_CLAMP_TO_EDGE);
    return true;
}

const Font::Glyph* Font::get(uint32_t cp) const {
    auto it = glyphs.find(cp);
    if (it != glyphs.end()) return &it->second;
    it = glyphs.find('?');
    return it != glyphs.end() ? &it->second : nullptr;
}

static const char* VS_UI = R"(#version 300 es
layout(location=0) in vec2 aPos; layout(location=1) in vec2 aUV; layout(location=2) in vec4 aCol; layout(location=3) in vec4 aP;
uniform vec2 uScreen;
out vec2 vUV; out vec4 vCol; out vec4 vP;
void main(){ vUV=aUV; vCol=aCol; vP=aP; gl_Position=vec4(aPos.x/uScreen.x*2.0-1.0, 1.0-aPos.y/uScreen.y*2.0, 0.0, 1.0); }
)";
static const char* FS_UI = R"(#version 300 es
precision highp float;
in vec2 vUV; in vec4 vCol; in vec4 vP;
uniform sampler2D uTex;
out vec4 oCol;
void main(){
  float m=vP.x;
  if(m<0.5){ oCol=vCol; }
  else if(m<1.5){ vec2 q=abs(vUV)-vec2(vP.y,vP.z)+vP.w; float d=length(max(q,0.0))+min(max(q.x,q.y),0.0)-vP.w; oCol=vec4(vCol.rgb, vCol.a*clamp(0.5-d,0.0,1.0)); }
  else if(m<2.5){ oCol=texture(uTex,vUV)*vCol; }
  else if(m<3.5){ float d=texture(uTex,vUV).r; float w=max(fwidth(d)*0.75,0.02); float a=smoothstep(0.5-w,0.5+w,d); oCol=vec4(vCol.rgb,vCol.a*a); }
  else if(m<4.5){ float r=length(vUV); float d = vP.z>0.0 ? abs(r-vP.y+vP.z*0.5)-vP.z*0.5 : r-vP.y; oCol=vec4(vCol.rgb, vCol.a*clamp(0.5-d,0.0,1.0)); }
  else { float d=texture(uTex,vUV).r; float a=smoothstep(0.18,0.55,d); oCol=vec4(vCol.rgb,vCol.a*a); }
}
)";

bool UI::init(const std::vector<uint8_t>& f0, const std::vector<uint8_t>& f1) {
    if (!sh.build("ui", VS_UI, FS_UI)) return false;
    if (!fonts[0].build(f0) || !fonts[1].build(f1)) return false;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ibo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(V), (void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(V), (void*)8);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(V), (void*)16);
    glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(V), (void*)20);
    glBindVertexArray(0);
    uint8_t wpx[4] = {255, 255, 255, 255};
    white = makeTexture(1, 1, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, wpx, false, GL_CLAMP_TO_EDGE);
    return true;
}

void UI::begin(int w, int h, float t) {
    W = w; H = h; time = t;
    u = h / 400.0f;
    verts.clear(); idx.clear();
    curTex = white;
}

void UI::useTex(GLuint t) {
    if (t != curTex && !verts.empty()) flush();
    curTex = t;
}

void UI::flush() {
    if (verts.empty()) return;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    sh.use();
    glUniform2f(sh.u("uScreen"), (float)W, (float)H);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, curTex);
    sh.set("uTex", 0);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(V), verts.data(), GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, idx.size() * 2, idx.data(), GL_STREAM_DRAW);
    glDrawElements(GL_TRIANGLES, (GLsizei)idx.size(), GL_UNSIGNED_SHORT, nullptr);
    glBindVertexArray(0);
    verts.clear(); idx.clear();
}

void UI::end() {
    flush();
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    for (auto it = pointers.begin(); it != pointers.end();) {
        it->pressed = false;
        if (it->released) it = pointers.erase(it);
        else { it->downTime += 1.0f / 60.0f; ++it; }
    }
}

void UI::quad(vec2 p0, vec2 p1, vec2 p2, vec2 p3, vec2 t0, vec2 t1, vec2 t2, vec2 t3, vec4 c, float m, float a, float b, float d, GLuint tex) {
    useTex(tex);
    if (verts.size() > 60000) flush();
    uint16_t base = (uint16_t)verts.size();
    auto cb = [](float x) { return (uint8_t)(saturate(x) * 255.0f + 0.5f); };
    uint8_t r = cb(c.x), g = cb(c.y), bb = cb(c.z), al = cb(c.w);
    verts.push_back({p0.x, p0.y, t0.x, t0.y, r, g, bb, al, m, a, b, d});
    verts.push_back({p1.x, p1.y, t1.x, t1.y, r, g, bb, al, m, a, b, d});
    verts.push_back({p2.x, p2.y, t2.x, t2.y, r, g, bb, al, m, a, b, d});
    verts.push_back({p3.x, p3.y, t3.x, t3.y, r, g, bb, al, m, a, b, d});
    uint16_t q[6] = {base, (uint16_t)(base + 1), (uint16_t)(base + 2), base, (uint16_t)(base + 2), (uint16_t)(base + 3)};
    idx.insert(idx.end(), q, q + 6);
}

void UI::rect(Rect r, vec4 c) {
    quad({r.x, r.y}, {r.x + r.w, r.y}, {r.x + r.w, r.y + r.h}, {r.x, r.y + r.h}, {}, {}, {}, {}, c, 0, 0, 0, 0, curTex == 0 ? white : curTex);
}

void UI::gradV(Rect r, vec4 top, vec4 bot) {
    useTex(curTex);
    uint16_t base = (uint16_t)verts.size();
    auto cb = [](float x) { return (uint8_t)(saturate(x) * 255.0f + 0.5f); };
    verts.push_back({r.x, r.y, 0, 0, cb(top.x), cb(top.y), cb(top.z), cb(top.w), 0, 0, 0, 0});
    verts.push_back({r.x + r.w, r.y, 0, 0, cb(top.x), cb(top.y), cb(top.z), cb(top.w), 0, 0, 0, 0});
    verts.push_back({r.x + r.w, r.y + r.h, 0, 0, cb(bot.x), cb(bot.y), cb(bot.z), cb(bot.w), 0, 0, 0, 0});
    verts.push_back({r.x, r.y + r.h, 0, 0, cb(bot.x), cb(bot.y), cb(bot.z), cb(bot.w), 0, 0, 0, 0});
    uint16_t q[6] = {base, (uint16_t)(base + 1), (uint16_t)(base + 2), base, (uint16_t)(base + 2), (uint16_t)(base + 3)};
    idx.insert(idx.end(), q, q + 6);
}

void UI::para(Rect r, float sk, vec4 c) {
    quad({r.x + sk, r.y}, {r.x + r.w + sk, r.y}, {r.x + r.w, r.y + r.h}, {r.x, r.y + r.h}, {}, {}, {}, {}, c, 0, 0, 0, 0, curTex);
}

void UI::roundRect(Rect r, float rad, vec4 c) {
    float hw = r.w * 0.5f, hh = r.h * 0.5f;
    rad = std::min(rad, std::min(hw, hh));
    quad({r.x, r.y}, {r.x + r.w, r.y}, {r.x + r.w, r.y + r.h}, {r.x, r.y + r.h}, {-hw, -hh}, {hw, -hh}, {hw, hh}, {-hw, hh}, c, 1, hw, hh, rad, curTex);
}

void UI::circle(vec2 c, float rad, vec4 col, float th) {
    float e = rad + 1;
    quad({c.x - e, c.y - e}, {c.x + e, c.y - e}, {c.x + e, c.y + e}, {c.x - e, c.y + e}, {-e, -e}, {e, -e}, {e, e}, {-e, e}, col, 4, rad, th, 0, curTex);
}

void UI::image(Rect r, GLuint tex, vec4 tint, vec4 uv) {
    if (!tex) return;
    quad({r.x, r.y}, {r.x + r.w, r.y}, {r.x + r.w, r.y + r.h}, {r.x, r.y + r.h}, {uv.x, uv.y}, {uv.z, uv.y}, {uv.z, uv.w}, {uv.x, uv.w}, tint, 2, 0, 0, 0, tex);
}

void UI::line(vec2 a, vec2 b, float w, vec4 c) {
    vec2 d = normalize(b - a), n = perp(d) * (w * 0.5f);
    quad(a + n, b + n, b - n, a - n, {}, {}, {}, {}, c, 0, 0, 0, 0, curTex);
}

float UI::textW(int f, float size, const std::string& s) const {
    const Font& F = fonts[f];
    float k = size / F.base, w = 0;
    const char* p = s.c_str();
    uint32_t cp;
    while ((cp = utf8Next(p)) != 0) { const Font::Glyph* g = F.get(cp); if (g) w += g->adv * k; }
    return w;
}

float UI::text(int f, float x, float y, float size, const std::string& s, vec4 c, Align al, float maxW) {
    const Font& F = fonts[f];
    float k = size / F.base;
    float w = textW(f, size, s);
    if (maxW > 0 && w > maxW) { k *= maxW / w; size *= maxW / w; w = maxW; }
    if (al == AL_CENTER) x -= w * 0.5f;
    else if (al == AL_RIGHT) x -= w;
    // y: satır üst kenarı; taban çizgisi = y + ascent
    float base = y + F.ascent * k;
    const char* p = s.c_str();
    uint32_t cp;
    while ((cp = utf8Next(p)) != 0) {
        const Font::Glyph* g = F.get(cp);
        if (!g) continue;
        if (g->w > 0) {
            float x0 = x + g->xoff * k, y0 = base + g->yoff * k, x1 = x0 + g->w * k, y1 = y0 + g->h * k;
            quad({x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {g->u0, g->v0}, {g->u1, g->v0}, {g->u1, g->v1}, {g->u0, g->v1}, c, 3, 0, 0, 0, F.tex);
        }
        x += g->adv * k;
    }
    return w;
}

void UI::textShadow(int f, float x, float y, float size, const std::string& s, vec4 c, Align al) {
    const Font& F = fonts[f];
    float k = size / F.base;
    float w = textW(f, size, s);
    float xx = x;
    if (al == AL_CENTER) xx -= w * 0.5f; else if (al == AL_RIGHT) xx -= w;
    float base = y + F.ascent * k + size * 0.06f;
    const char* p = s.c_str();
    uint32_t cp;
    float sx = xx + size * 0.04f;
    while ((cp = utf8Next(p)) != 0) {
        const Font::Glyph* g = F.get(cp);
        if (!g) continue;
        if (g->w > 0) {
            float x0 = sx + g->xoff * k, y0 = base + g->yoff * k, x1 = x0 + g->w * k, y1 = y0 + g->h * k;
            quad({x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, {g->u0, g->v0}, {g->u1, g->v0}, {g->u1, g->v1}, {g->u0, g->v1}, vec4(0, 0, 0, c.w * 0.55f), 5, 0, 0, 0, F.tex);
        }
        sx += g->adv * k;
    }
    text(f, x, y, size, s, c, al);
}

void UI::pointerDown(int id, vec2 p) {
    for (auto& q : pointers) if (q.id == id) { q.pos = p; q.down = true; return; }
    pointers.push_back({id, p, p, true, true, false, 0, false});
}
void UI::pointerMove(int id, vec2 p) { for (auto& q : pointers) if (q.id == id) q.pos = p; }
void UI::pointerUp(int id, vec2 p) {
    for (auto& q : pointers) if (q.id == id) { q.pos = p; q.down = false; q.released = true; }
}
bool UI::clicked(Rect r) {
    for (auto& q : pointers)
        if (q.released && !q.consumed && r.contains(q.pos) && r.contains(q.start) && length(q.pos - q.start) < 30 * u) { q.consumed = true; return true; }
    return false;
}
bool UI::hovered(Rect r) const {
    for (auto& q : pointers) if (q.down && r.contains(q.pos)) return true;
    return false;
}
