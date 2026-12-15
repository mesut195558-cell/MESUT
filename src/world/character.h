// Futbolcu modeli: iskelet, LOD'lu derili örgü, görünüm (forma, ten, saç), deri matrisleri
#pragma once
#include "../gfx/gfx.h"

constexpr int NBONES = 22;
enum BoneId {
    B_HIPS, B_SPINE1, B_SPINE2, B_CHEST, B_NECK, B_HEAD,
    B_CLAV_L, B_UARM_L, B_FARM_L, B_HAND_L, B_CLAV_R, B_UARM_R, B_FARM_R, B_HAND_R,
    B_THIGH_L, B_SHIN_L, B_FOOT_L, B_TOE_L, B_THIGH_R, B_SHIN_R, B_FOOT_R, B_TOE_R
};

struct Skeleton {
    int parent[NBONES];
    vec3 rest[NBONES];
    char names[NBONES][16];
};

// Yerel "dinlenme pozuna göre" dönüşler + kök kayması (model uzayı, metre)
struct Pose {
    quat q[NBONES];
    vec3 root;
    void identity() { for (auto& x : q) x = quat(); root = vec3(); }
};

struct Appearance {
    vec3 skin{0.78f, 0.57f, 0.44f}, hair{0.08f, 0.06f, 0.05f};
    vec3 shirt{0.8f, 0.1f, 0.1f}, shirt2{1, 1, 1}, shorts{1, 1, 1}, socks{0.8f, 0.1f, 0.1f}, boots{0.05f, 0.05f, 0.05f};
    vec3 numberCol{1, 1, 1};
    int style = 0;      // 0 düz, 1 dikey çizgili, 2 yatay çizgili, 3 yarım, 4 kuşak
    int number = 10;
    float hairVolume = 0.006f;
    float height = 1.0f;  // ölçek (boy)
    float build = 1.0f;   // genişlik
};

struct CharacterAsset {
    Skeleton skel;
    gfx::Mesh lod[3];
    bool load();
};

// Yalnız iskeleti oku (GL gerekmez)
bool loadSkeleton(Skeleton& sk);
// Pozdan dünya uzayında 3x4 deri matrisleri (NBONES*12 float) ve eklem konumları
void computeSkin(const Skeleton& sk, const Pose& pose, vec3 pos, float yaw, float scaleH, float scaleW,
                 float* out3x4, vec3* jointsWorld);
