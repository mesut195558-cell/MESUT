// Maç sahnesini çizme: kamera kontrolü (yayın, tekrar, giriş), oyuncu/top çizim listeleri
#pragma once
#include "../gfx/actors.h"
#include "../sim/match.h"

enum { CAM_YAYIN, CAM_TELE, CAM_YAKIN, CAM_DINAMIK, CAM_KALE, CAM_KUS, CAM_COUNT };
extern const char* CAM_NAMES[CAM_COUNT];

struct CamCtl {
    vec3 eye{0, 18, 60}, target{0, 0, 0};
    vec3 follow;
    float fov = 28.0f;
    int zoom = 1;   // eski yakınlık ayarı (kullanılmıyor)
    int mode = 0;   // CAM_* kamera açısı
    vec2 fwd{0, -1};   // yer düzleminde ekranın "yukarı" yönü (giriş eşlemesi için)
    bool initd = false;
    void broadcast(const Match& m, float dt);
    void apply(Camera& c, float aspect) const;
};

class MatchView {
public:
    bool init(Renderer* r, ActorRenderer* ar);
    void setTeams(const TeamInfo& home, const TeamInfo& away);
    // canlı maç ya da tekrar karesi çizer
    void draw(const Match& m, const Camera& cam, float time, int w, int h, bool markers);
    void drawReplay(const Match& m, const ReplayFrame& f, const Camera& cam, float time, int w, int h);
    std::vector<ActorDraw> actors;
private:
    Renderer* r = nullptr;
    ActorRenderer* ar = nullptr;
    const Appearance* looks[NALL] = {};
    void fillActors(const Match& m, const Camera& cam);
};
