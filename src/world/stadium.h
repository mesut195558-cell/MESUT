// Prosedürel stadyum: çim zemin, tribünler, çatı, ışıklar, kaleler, ağlar, reklam panoları, seyirci yerleşimi
#pragma once
#include "../gfx/gfx.h"
#include <vector>

struct CrowdInst {
    float x, y, z;
    uint8_t yaw, variant, tint, phase;  // tint: 0 ev, 1 deplasman, 2 nötr
};

struct LightSprite { vec3 pos; float size; };

struct StadiumGeo {
    gfx::Mesh ground;      // saha + çevresi (çim shader'ı)
    gfx::Mesh apron;       // tribün önü zemin
    gfx::Mesh stands;      // tribün + çatı + duvarlar
    gfx::Mesh ledBands;    // ışıklı şeritler (tribün önü ve kat arası)
    gfx::Mesh boards;      // saha kenarı reklam panoları
    gfx::Mesh goalFrames;  // direkler, arka çerçeve, korner direkleri
    gfx::Mesh nets[2];     // 0: x=-52.5, 1: x=+52.5
    gfx::Mesh flags;       // korner bayrakları (dalgalanma shader'da)
    std::vector<CrowdInst> crowd;
    std::vector<LightSprite> lights;
    void build(uint32_t seed);
};

// Çim dokuları (CPU'da üretilir)
void makeGrassTextures(GLuint& detail, GLuint& variation, uint32_t seed);
// Seyirci figür atlası: 16 varyant x 2 poz (kollar aşağı/yukarı), RGBA
GLuint makeCrowdAtlas(uint32_t seed);
// Ağ dokusu (alfa ile delikli altıgen örgü)
GLuint makeNetTexture();
