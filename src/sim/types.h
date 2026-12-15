// Takım/oyuncu veri modeli ve maç sabitleri
#pragma once
#include "../core/common.h"
#include "../world/character.h"
#include "pitch.h"

enum Role { R_GK, R_CB, R_FB, R_DM, R_CM, R_AM, R_WG, R_ST };

// Nitelikler 0..1
struct Attr {
    float pace = 0.6f, accel = 0.6f, stamina = 0.6f, control = 0.6f, dribble = 0.6f, pass = 0.6f, vision = 0.6f,
          shoot = 0.6f, power = 0.6f, head = 0.6f, tackle = 0.6f, marking = 0.6f, strength = 0.6f, agility = 0.6f,
          composure = 0.6f, gk = 0.1f;
};

struct PlayerInfo {
    std::string name, shortName;
    int number = 0;
    Role role = R_CM;
    char pos = 'M';        // G D M F (kaynak veri)
    float rating = 70;     // genel güç (40..95)
    float heightM = 1.80f;
    int age = 26;
    Attr a;
    Appearance look;
    int64_t sourceId = 0;
};

struct TeamInfo {
    std::string name, shortName, country, logoUrl, formation = "4-3-3";
    int64_t sourceId = 0;
    vec3 colA{0.8f, 0.1f, 0.1f}, colB{1, 1, 1};   // forma ana/ikincil
    vec3 awayA{1, 1, 1}, awayB{0.1f, 0.1f, 0.1f};  // deplasman forması
    vec3 gkCol{0.1f, 0.8f, 0.3f};
    int style = 0;
    std::vector<PlayerInfo> squad;  // ilk 11 = ilk kadro (formasyon sırasıyla)
    float strength() const;
    unsigned logoTex = 0;           // GL doku (0 = yok)
};

// Formasyon yuvaları: x (0 savunma .. 1 hücum), z (-1 .. 1, +1 = sol kanat)
struct Slot { float x, z; Role role; };
bool formationSlots(const std::string& f, Slot out[11]);
