// Sahne çizimi: gökyüzü, saha, stadyum, seyirci, kaleler, ışıklar; oyuncular ve top ayrı modüllerden eklenir
#pragma once
#include "gfx.h"
#include "../world/stadium.h"

struct Camera {
    vec3 eye{0, 20, -60}, target{0, 0, 0};
    float fovy = 30.0f * DEG, znear = 0.5f, zfar = 600.0f;
    mat4 view, proj, vp, invVP;
    vec3 right, up, fwd;
    void update(float aspect);
    // Dünya noktasını ekrana (0..1, y aşağı) izdüşür; arkadaysa false
    bool project(vec3 p, vec2& out) const;
};

struct Lighting {
    vec3 dir[4];   // ışığa doğru yön
    vec3 col[4];
    vec3 ambSky, ambGnd;
    vec4 fog;
    float exposure = 1.0f;
    void nightDefault();
};

class Renderer {
public:
    bool init(uint32_t seed, const std::vector<uint8_t>& fontTTF);
    void setTeamColors(vec3 homeA, vec3 homeB, vec3 awayA, vec3 awayB);
    void setBannerTexts(const std::vector<std::string>& texts);
    void begin(int w, int h, const Camera& cam, float time);
    void drawWorld(float crowdExcite, const vec4 ripple[2], const float rippleT[2]);
    // Ortak ışık uniform'larını bir shader'a yükler (başka modüller de kullanır)
    void applyCommon(gfx::Shader& s);
    void drawGlows();
    const Camera& cam() const { return *cam_; }
    Lighting light;
    StadiumGeo geo;
    float time = 0;
    int width = 0, height = 0;
private:
    gfx::Shader sLit, sGrass, sSky, sLed, sCrowd, sNet, sFlag, sGlow;
    GLuint tGrass = 0, tVar = 0, tCrowd = 0, tNet = 0, tBanner = 0;
    gfx::Mesh skyTri, quad, crowdMesh, glowMesh;
    GLuint crowdInst = 0, glowInst = 0;
    int crowdCount = 0, glowCount = 0;
public:
    float crowdFrac = 1.0f;   // kaliteye göre çizilen seyirci oranı
private:
    vec3 homeA{0.8f, 0.1f, 0.1f}, homeB{1, 1, 1}, awayA{0.1f, 0.2f, 0.7f}, awayB{1, 1, 1};
    const Camera* cam_ = nullptr;
    std::vector<uint8_t> font;
};
