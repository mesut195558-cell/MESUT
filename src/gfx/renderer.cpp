#include <random>
#include <algorithm>
#include "renderer.h"
#include "shaders.h"
#include "../../third_party/stb_truetype.h"

using namespace gfx;

void Camera::update(float aspect) {
    view = mat4::lookAt(eye, target, vec3(0, 1, 0));
    proj = mat4::perspective(fovy, aspect, znear, zfar);
    vp = proj * view;
    fwd = normalize(target - eye);
    right = normalize(cross(fwd, vec3(0, 1, 0)));
    up = cross(right, fwd);
    // Ters VP (yalnız gökyüzü ışınları için): görüş ve izdüşüm ayrı ters alınır
    float f = 1.0f / std::tan(fovy * 0.5f);
    mat4 ip;
    for (float& x : ip.m) x = 0;
    ip.at(0, 0) = aspect / f; ip.at(1, 1) = 1.0f / f; ip.at(2, 3) = -1.0f;
    ip.at(3, 2) = (znear - zfar) / (2 * zfar * znear); ip.at(3, 3) = (zfar + znear) / (2 * zfar * znear);
    mat4 iv;  // görüş matrisinin tersi
    iv.at(0, 0) = right.x; iv.at(1, 0) = right.y; iv.at(2, 0) = right.z;
    iv.at(0, 1) = up.x; iv.at(1, 1) = up.y; iv.at(2, 1) = up.z;
    iv.at(0, 2) = -fwd.x; iv.at(1, 2) = -fwd.y; iv.at(2, 2) = -fwd.z;
    iv.at(0, 3) = eye.x; iv.at(1, 3) = eye.y; iv.at(2, 3) = eye.z;
    invVP = iv * ip;
}

bool Camera::project(vec3 p, vec2& out) const {
    vec4 c = vp.transform(vec4(p, 1));
    if (c.w <= 0.01f) return false;
    out = vec2(c.x / c.w * 0.5f + 0.5f, 1.0f - (c.y / c.w * 0.5f + 0.5f));
    return true;
}

void Lighting::nightDefault() {
    dir[0] = normalize(vec3(0.15f, 1.25f, -1.0f));
    dir[1] = normalize(vec3(-0.15f, 1.25f, 1.0f));
    dir[2] = normalize(vec3(1.3f, 1.5f, 0.12f));
    dir[3] = normalize(vec3(-1.3f, 1.5f, -0.12f));
    col[0] = vec3(0.62f, 0.60f, 0.56f);
    col[1] = vec3(0.55f, 0.55f, 0.56f);
    col[2] = vec3(0.42f, 0.42f, 0.44f);
    col[3] = vec3(0.42f, 0.41f, 0.40f);
    ambSky = vec3(0.09f, 0.11f, 0.16f);
    ambGnd = vec3(0.05f, 0.07f, 0.04f);
    fog = vec4(0.035f, 0.04f, 0.055f, 0.0042f);
    exposure = 1.05f;
}

static std::string fs(const char* body) { return std::string(sh::FS_PRE) + body; }

// Afiş metni dokusu (R8): stb_truetype ile CPU'da
static GLuint makeBanner(const std::vector<uint8_t>& ttf, const std::vector<std::string>& texts) {
    const int W = 2048, H = 64;
    std::vector<uint8_t> px(W * H, 0);
    stbtt_fontinfo fi;
    if (ttf.empty() || !stbtt_InitFont(&fi, ttf.data(), 0)) return makeTexture(W, H, GL_R8, GL_RED, GL_UNSIGNED_BYTE, px.data(), true, GL_REPEAT);
    float scale = stbtt_ScaleForPixelHeight(&fi, 50.0f);
    int asc, desc, gap;
    stbtt_GetFontVMetrics(&fi, &asc, &desc, &gap);
    int baseline = (int)(H * 0.5f + (asc + desc) * 0.5f * scale);
    int x = 20;
    size_t ti = 0;
    while (x < W - 40) {
        std::string s = texts.empty() ? std::string("SAHA") : texts[ti % texts.size()];
        ti++;
        const char* p = s.c_str();
        uint32_t cp;
        while ((cp = utf8Next(p)) != 0) {
            int adv, lsb;
            stbtt_GetCodepointHMetrics(&fi, cp, &adv, &lsb);
            int x0, y0, x1, y1;
            stbtt_GetCodepointBitmapBox(&fi, cp, scale, scale, &x0, &y0, &x1, &y1);
            int gw = x1 - x0, gh = y1 - y0;
            if (gw > 0 && gh > 0 && x + x0 + gw < W) {
                std::vector<uint8_t> g(gw * gh);
                stbtt_MakeCodepointBitmap(&fi, g.data(), gw, gh, gw, scale, scale, cp);
                for (int yy = 0; yy < gh; yy++)
                    for (int xx = 0; xx < gw; xx++) {
                        int X = x + x0 + xx, Y = baseline + y0 + yy;
                        if (X >= 0 && X < W && Y >= 0 && Y < H) px[Y * W + X] = std::max(px[Y * W + X], g[yy * gw + xx]);
                    }
            }
            x += (int)(adv * scale);
            if (x >= W - 40) break;
        }
        x += 60;  // ayraç boşluğu
        // ayraç: küçük paralelkenar
        for (int yy = 22; yy < 42 && x - 34 > 0; yy++)
            for (int xx = 0; xx < 10; xx++) {
                int X = x - 36 + xx + (42 - yy) / 3;
                if (X > 0 && X < W) px[yy * W + X] = 200;
            }
    }
    return makeTexture(W, H, GL_R8, GL_RED, GL_UNSIGNED_BYTE, px.data(), true, GL_REPEAT);
}

bool Renderer::init(uint32_t seed, const std::vector<uint8_t>& fontTTF) {
    font = fontTTF;
    bool ok = true;
    ok &= sLit.build("lit", sh::VS_STD, fs(sh::FS_LIT));
    ok &= sGrass.build("grass", sh::VS_STD, fs(sh::FS_GRASS));
    ok &= sSky.build("sky", sh::VS_SKY, fs(sh::FS_SKY));
    ok &= sLed.build("led", sh::VS_STD, fs(sh::FS_LED));
    ok &= sCrowd.build("crowd", sh::VS_CROWD, fs(sh::FS_CROWD));
    ok &= sNet.build("net", sh::VS_NET, fs(sh::FS_NET));
    ok &= sFlag.build("flag", sh::VS_FLAG, fs(sh::FS_LIT));
    ok &= sGlow.build("glow", sh::VS_GLOW, fs(sh::FS_GLOW));
    if (!ok) return false;
    light.nightDefault();
    geo.build(seed);
    makeGrassTextures(tGrass, tVar, seed);
    tCrowd = makeCrowdAtlas(seed);
    tNet = makeNetTexture();
    setBannerTexts({"SAHA", "FUTBOL GECESİ", "İYİ OYUNLAR", "TRİBÜN TV"});
    // Gökyüzü üçgeni
    {
        float v[] = {-1, -1, 0, 3, -1, 0, -1, 3, 0};
        skyTri.create(v, sizeof(v), 12, {{0, 3, GL_FLOAT, false, 0}}, nullptr, 0, false);
    }
    // Örnekli dörtgen (seyirci ve parıltı)
    float q[] = {-0.5f, 0, 0.5f, 0, 0.5f, 1, -0.5f, 1};
    uint16_t qi[] = {0, 1, 2, 0, 2, 3};
    crowdMesh.create(q, sizeof(q), 8, {{0, 2, GL_FLOAT, false, 0}}, qi, 6, false);
    glBindVertexArray(crowdMesh.vao);
    glGenBuffers(1, &crowdInst);
    glBindBuffer(GL_ARRAY_BUFFER, crowdInst);
    // sıra karıştırılır: düşük kalitede ilk N örnek çizilince seyirci tribünlere eşit dağılır
    { std::mt19937 g(1234); std::shuffle(geo.crowd.begin(), geo.crowd.end(), g); }
    glBufferData(GL_ARRAY_BUFFER, geo.crowd.size() * sizeof(CrowdInst), geo.crowd.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, sizeof(CrowdInst), (void*)0);
    glVertexAttribDivisor(4, 1);
    glEnableVertexAttribArray(5);
    glVertexAttribPointer(5, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(CrowdInst), (void*)12);
    glVertexAttribDivisor(5, 1);
    glBindVertexArray(0);
    crowdCount = (int)geo.crowd.size();

    glowMesh.create(q, sizeof(q), 8, {{0, 2, GL_FLOAT, false, 0}}, qi, 6, false);
    glBindVertexArray(glowMesh.vao);
    std::vector<vec4> gl;
    for (auto& l : geo.lights) gl.push_back(vec4(l.pos, l.size));
    glGenBuffers(1, &glowInst);
    glBindBuffer(GL_ARRAY_BUFFER, glowInst);
    glBufferData(GL_ARRAY_BUFFER, gl.size() * sizeof(vec4), gl.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(vec4), (void*)0);
    glVertexAttribDivisor(4, 1);
    glBindVertexArray(0);
    glowCount = (int)gl.size();
    LOGI("Stadyum: seyirci %d, ışık %d", crowdCount, glowCount);
    return true;
}

void Renderer::setTeamColors(vec3 ha, vec3 hb, vec3 aa, vec3 ab) { homeA = ha; homeB = hb; awayA = aa; awayB = ab; }

void Renderer::setBannerTexts(const std::vector<std::string>& texts) {
    if (tBanner) glDeleteTextures(1, &tBanner);
    tBanner = makeBanner(font, texts);
}

void Renderer::applyCommon(Shader& s) {
    s.use();
    s.set("uVP", cam_->vp);
    s.set("uEye", cam_->eye);
    glUniform3fv(s.u("uLDir"), 4, &light.dir[0].x);
    glUniform3fv(s.u("uLCol"), 4, &light.col[0].x);
    s.set("uAmbSky", light.ambSky);
    s.set("uAmbGnd", light.ambGnd);
    s.set("uFog", light.fog);
    s.set("uExposure", light.exposure);
    s.set("uTime", time);
}

void Renderer::begin(int w, int h, const Camera& c, float t) {
    width = w; height = h; cam_ = &c; time = t;
    glViewport(0, 0, w, h);
    glClearColor(0, 0, 0, 1);
    glClearStencil(0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glDisable(GL_BLEND);
}

void Renderer::drawWorld(float crowdExcite, const vec4 ripple[2], const float rippleT[2]) {
    gfx::profMark("gök");
    // Zemin
    applyCommon(sGrass);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tGrass);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, tVar);
    sGrass.set("uGrass", 0); sGrass.set("uVar", 1);
    geo.ground.draw();
    gfx::profMark("zemin");
    // Tribünler
    glDisable(GL_CULL_FACE);
    applyCommon(sLit);
    geo.stands.draw();
    geo.goalFrames.draw();
    gfx::profMark("tribün");
    // LED ve panolar
    applyCommon(sLed);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tBanner);
    sLed.set("uText", 0);
    sLed.set("uTeamA", homeA); sLed.set("uTeamB", awayA);
    sLed.set("uMode", 0.0f);
    geo.ledBands.draw();
    sLed.set("uMode", 1.0f);
    geo.boards.draw();
    gfx::profMark("pano");
    // Bayraklar
    applyCommon(sFlag);
    geo.flags.draw();
    gfx::profMark("bayrak");
    // Gökyüzü: opak geometriden sonra, yalnız görünen piksellerde gölgelenir
    glDepthMask(GL_FALSE);
    applyCommon(sSky);
    sSky.set("uInvVP", cam_->invVP);
    skyTri.draw();
    glDepthMask(GL_TRUE);
    // Seyirci (MSAA ile alfa->kapsama)
    applyCommon(sCrowd);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tCrowd);
    sCrowd.set("uAtlas", 0);
    sCrowd.set("uExcite", crowdExcite);
    vec3 hc[2] = {homeA, homeB}, ac[2] = {awayA, awayB};
    glUniform3fv(sCrowd.u("uHome"), 2, &hc[0].x);
    glUniform3fv(sCrowd.u("uAway"), 2, &ac[0].x);
    glEnable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    crowdMesh.drawInstanced(std::max(1, (int)(crowdCount * crowdFrac)));
    gfx::profMark("seyirci");
    // Ağlar
    applyCommon(sNet);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tNet);
    sNet.set("uTex", 0);
    for (int i = 0; i < 2; i++) {
        sNet.set("uRipple", ripple[i]);
        sNet.set("uRippleT", rippleT[i]);
        geo.nets[i].draw();
    }
    glDisable(GL_SAMPLE_ALPHA_TO_COVERAGE);
    glEnable(GL_CULL_FACE);
    gfx::profMark("ağ");
}

void Renderer::drawGlows() {
    applyCommon(sGlow);
    sGlow.set("uRight", cam_->right);
    sGlow.set("uUp", cam_->up);
    sGlow.set("uGlow", 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glowMesh.drawInstanced(glowCount);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
}
