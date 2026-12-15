// Oyuncular, top, düzlemsel gölgeler ve zemin işaretleri
#pragma once
#include "renderer.h"
#include "../world/character.h"

struct ActorDraw {
    float bones[NBONES * 12];
    const Appearance* look = nullptr;
    vec3 pos;       // ayak tabanı (görünürlük testleri için)
    int lod = 1;
    float select = 0;  // kontrol edilen oyuncu vurgusu
    bool visible = true;
};

struct BallDraw {
    vec3 pos;
    quat rot;
    vec3 colA{0.10f, 0.12f, 0.35f}, colB{0.85f, 0.15f, 0.12f};
};

class ActorRenderer {
public:
    int shadowLights = 4;   // kaliteye göre gölge düşüren ışık sayısı
    bool init(const std::vector<uint8_t>& numberFont);
    // Gölgeler sahadan sonra, oyunculardan önce çizilir
    void drawShadows(Renderer& r, const std::vector<ActorDraw>& actors, const BallDraw* ball, const vec3* goalPos = nullptr);
    void drawActors(Renderer& r, const std::vector<ActorDraw>& actors);
    void drawBall(Renderer& r, const BallDraw& b);
    void drawMarker(Renderer& r, vec3 center, float size, float yaw, vec4 color, float pulse);
    CharacterAsset asset;
private:
    gfx::Shader sSkin, sSkinShadow, sObjShadow, sShadowFS, sBall, sMark;
    gfx::Mesh ball, markQuad;
    GLuint tDigits = 0;
};
