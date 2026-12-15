#include "actors.h"
#include "shaders.h"
#include "../sim/pitch.h"
#include "../../third_party/stb_truetype.h"
#include <utility>
#include <map>

using namespace gfx;

static GLuint makeDigits(const std::vector<uint8_t>& ttf) {
    const int CW = 64, CH = 96, W = CW * 10;
    std::vector<uint8_t> px(W * CH, 0);
    stbtt_fontinfo fi;
    if (!ttf.empty() && stbtt_InitFont(&fi, ttf.data(), 0)) {
        float scale = stbtt_ScaleForPixelHeight(&fi, 112.0f);
        for (int d = 0; d < 10; d++) {
            int cp = '0' + d, x0, y0, x1, y1;
            stbtt_GetCodepointBitmapBox(&fi, cp, scale, scale, &x0, &y0, &x1, &y1);
            int gw = x1 - x0, gh = y1 - y0;
            std::vector<uint8_t> g(std::max(1, gw * gh));
            stbtt_MakeCodepointBitmap(&fi, g.data(), gw, gh, gw, scale, scale, cp);
            int ox = d * CW + (CW - gw) / 2, oy = (CH - gh) / 2;
            for (int y = 0; y < gh; y++)
                for (int x = 0; x < gw; x++) {
                    int X = ox + x, Y = oy + y;
                    if (X >= d * CW && X < (d + 1) * CW && Y >= 0 && Y < CH) px[Y * W + X] = g[y * gw + x];
                }
        }
    }
    return makeTexture(W, CH, GL_R8, GL_RED, GL_UNSIGNED_BYTE, px.data(), true, GL_CLAMP_TO_EDGE);
}

static std::string fsp(const char* body) { return std::string(sh::FS_PRE) + body; }

bool ActorRenderer::init(const std::vector<uint8_t>& font) {
    if (!asset.load()) return false;
    bool ok = true;
    ok &= sSkin.build("skin", sh::VS_SKIN, fsp(sh::FS_SKIN));
    ok &= sSkinShadow.build("skinShadow", sh::VS_SKIN_SHADOW, sh::FS_SHADOW);
    ok &= sObjShadow.build("objShadow", sh::VS_OBJ_SHADOW, sh::FS_SHADOW);
    ok &= sBall.build("ball", sh::VS_BALL, fsp(sh::FS_BALL));
    ok &= sMark.build("mark", sh::VS_MARK, sh::FS_MARK);
    if (!ok) return false;
    tDigits = makeDigits(font);
    // Top: alt bölümlü ikosahedron (yarıçap 1, model matrisi ölçekler)
    {
        std::vector<vec3> v;
        std::vector<uint32_t> f;
        const float t = 1.618034f;
        vec3 iv[12] = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t}, {0, -1, -t}, {0, 1, -t},
                       {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
        for (auto& p : iv) v.push_back(normalize(p));
        uint32_t fi[] = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8,
                         3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
        f.assign(fi, fi + 60);
        for (int it = 0; it < 3; it++) {
            std::vector<uint32_t> nf;
            std::map<std::pair<uint32_t, uint32_t>, uint32_t> mid;
            auto midp = [&](uint32_t a, uint32_t b) {
                auto k = std::make_pair(std::min(a, b), std::max(a, b));
                auto i = mid.find(k);
                if (i != mid.end()) return i->second;
                v.push_back(normalize(v[a] + v[b]));
                return mid[k] = (uint32_t)v.size() - 1;
            };
            for (size_t i = 0; i < f.size(); i += 3) {
                uint32_t a = f[i], b = f[i + 1], c = f[i + 2], ab = midp(a, b), bc = midp(b, c), ca = midp(c, a);
                uint32_t add[] = {a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca};
                nf.insert(nf.end(), add, add + 12);
            }
            f.swap(nf);
        }
        MeshBuilder mb;
        for (auto& p : v) mb.add(p, p, 0xFFFFFFFF);
        mb.idx = f;
        ball = mb.build();
    }
    float q[] = {-0.5f, 0, 0.5f, 0, 0.5f, 1, -0.5f, 1};
    uint16_t qi[] = {0, 1, 2, 0, 2, 3};
    markQuad.create(q, sizeof(q), 8, {{0, 2, GL_FLOAT, false, 0}}, qi, 6, false);
    return true;
}

void ActorRenderer::drawShadows(Renderer& r, const std::vector<ActorDraw>& actors, const BallDraw* b, const vec3*) {
    // Her ışık kendi stencil bitini kullanır: bir ışığın gölgesi tek kat koyulaşır
    glEnable(GL_BLEND);
    glBlendFunc(GL_ZERO, GL_SRC_COLOR);
    glDepthMask(GL_FALSE);
    glEnable(GL_STENCIL_TEST);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-1, -2);
    glDisable(GL_CULL_FACE);
    const float dark[4] = {0.30f, 0.27f, 0.22f, 0.22f};
    static const int order[4] = {0, 2, 1, 3};   // 2 ışıkta çapraz çift
    int nl = std::max(1, std::min(4, shadowLights));
    for (int oi = 0; oi < nl; oi++) {
        int li = order[oi];
        vec3 sdir = -r.light.dir[li];
        glStencilMask(1u << li);
        glStencilFunc(GL_EQUAL, 0, 1u << li);
        glStencilOp(GL_KEEP, GL_KEEP, GL_INVERT);
        sSkinShadow.use();
        sSkinShadow.set("uVP", r.cam().vp);
        sSkinShadow.set("uSDir", sdir);
        sSkinShadow.set("uDark", nl < 4 ? dark[li] * 0.82f : dark[li]);
        for (auto& a : actors) {
            if (!a.visible) continue;
            glUniform4fv(sSkinShadow.u("uBones"), NBONES * 3, a.bones);
            asset.lod[2].draw();
        }
        if (b) {
            sObjShadow.use();
            sObjShadow.set("uVP", r.cam().vp);
            sObjShadow.set("uSDir", sdir);
            sObjShadow.set("uDark", dark[li] * 1.2f);
            sObjShadow.set("uModel", mat4::translate(b->pos) * mat4::scale(vec3(pitch::BALL_R)));
            ball.draw();
        }
    }
    glStencilMask(0xFF);
    glDisable(GL_STENCIL_TEST);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
}

void ActorRenderer::drawActors(Renderer& r, const std::vector<ActorDraw>& actors) {
    r.applyCommon(sSkin);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tDigits);
    sSkin.set("uDigits", 0);
    for (auto& a : actors) {
        if (!a.visible || !a.look) continue;
        const Appearance& l = *a.look;
        glUniform4fv(sSkin.u("uBones"), NBONES * 3, a.bones);
        sSkin.set("uHairVol", l.hairVolume);
        sSkin.set("uSkin", l.skin); sSkin.set("uHair", l.hair);
        sSkin.set("uShirt", l.shirt); sSkin.set("uShirt2", l.shirt2); sSkin.set("uShorts", l.shorts);
        sSkin.set("uSocks", l.socks); sSkin.set("uBoots", l.boots); sSkin.set("uNumCol", l.numberCol);
        sSkin.set("uStyle", l.style); sSkin.set("uNumber", l.number);
        sSkin.set("uSelect", a.select);
        asset.lod[std::min(2, std::max(0, a.lod))].draw();
    }
}

void ActorRenderer::drawBall(Renderer& r, const BallDraw& b) {
    r.applyCommon(sBall);
    sBall.set("uModel", mat4::translate(b.pos) * mat4::rotation(b.rot) * mat4::scale(vec3(pitch::BALL_R)));
    sBall.set("uRot", mat4::rotation(b.rot));
    sBall.set("uBallA", b.colA);
    sBall.set("uBallB", b.colB);
    ball.draw();
}

void ActorRenderer::drawMarker(Renderer& r, vec3 c, float size, float yaw, vec4 color, float pulse) {
    sMark.use();
    sMark.set("uVP", r.cam().vp);
    sMark.set("uCenter", c);
    sMark.set("uSize", size);
    sMark.set("uYaw", yaw);
    sMark.set("uColor", color);
    sMark.set("uPulse", pulse);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    markQuad.draw();
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
}
