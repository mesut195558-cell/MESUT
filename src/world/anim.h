// Animasyon: mocap klipleri, hıza göre yürüme/koşu karışımı, tek seferlik hareketler ve prosedürel pozlar
#pragma once
#include "character.h"
#include <string>
#include <vector>

struct Clip {
    std::string name;
    int frames = 0;
    float fps = 30, speed = 0, contact = 0, footspeed = 0, apex = 0;
    bool loop = false;
    std::vector<vec3> root;
    std::vector<quat> q;  // frames * NBONES
    float duration() const { return loop ? frames / fps : (frames - 1) / fps; }
    void sample(float t, Pose& out) const;
};

enum ClipId { C_IDLE, C_WALK, C_JOG, C_RUN, C_SPRINT, C_BACK, C_SHOT_R, C_SHOT_L, C_PASS_R, C_PASS_L, C_JUMP, C_FEINT, C_SPIN, C_PICKUP, C_COUNT };

struct AnimLib {
    std::vector<Clip> clips;
    int id[C_COUNT];
    vec3 restDir[NBONES];   // kemik dinlenme yönleri (model uzayı)
    const Skeleton* skel = nullptr;
    bool load(const Skeleton& s);
    const Clip& c(ClipId k) const { return clips[id[k]]; }
};

void blendPose(const Pose& a, const Pose& b, float w, Pose& out);
// Model uzayı küresel dönüşleri hesaplar
void globalRots(const Skeleton& s, const Pose& p, quat* G);
// Bir kemiği model uzayında verilen yöne çevirir (alt kemikler onunla döner)
void aimBone(const AnimLib& lib, Pose& p, int bone, vec3 dirModel, float weight = 1.0f);
// Ebeveyn uzayında ek dönüş
inline void addLocal(Pose& p, int bone, quat r) { p.q[bone] = normalize(r * p.q[bone]); }

// Oyuncu animasyon girdisi (simülasyondan)
enum ProcKind { P_NONE, P_GK_READY, P_GK_DIVE, P_GK_HOLD, P_THROWIN, P_SLIDE, P_FALLEN, P_CELEBRATE, P_TACKLE, P_HEADER, P_GK_SET };
struct AnimInput {
    float speed = 0;          // m/s
    vec2 localVel;            // (x: sol+, y: ileri+) model uzayında
    float turnRate = 0;       // rad/s
    float fatigue = 0;
    vec3 lookAt; bool hasLook = false;  // model uzayında bakış hedefi
    ProcKind proc = P_NONE;
    float procT = 0;          // prosedürel pozun ilerleme zamanı (s)
    float diveSide = 0;       // -1 sağ, +1 sol (model x)
    float diveHeight = 0;     // 0 yer, 1 yüksek
    float throwPhase = 0;     // 0..1
};

struct AnimState {
    float phase = 0, speedS = 0, lean = 0, twist = 0, idleT = 0;
    int action = -1; float actT = 0, actRate = 1, actW = 0, actDur = 0;
    float procW = 0; ProcKind lastProc = P_NONE;
    float headYaw = 0, headPitch = 0;
    // tek seferlik hareket başlat: temas anı 'contactIn' saniye sonra olacak şekilde hız ayarlanır
    void play(const AnimLib& lib, ClipId c, float contactIn = -1, float rate = 1);
    void update(const AnimLib& lib, const AnimInput& in, float dt, Pose& out);
};
