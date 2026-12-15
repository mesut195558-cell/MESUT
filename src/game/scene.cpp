#include "scene.h"

const char* CAM_NAMES[CAM_COUNT] = {"YAYIN", "TELE", "YAKIN", "DİNAMİK", "KALE ARKASI", "KUŞ BAKIŞI"};

void CamCtl::broadcast(const Match& m, float dt) {
    vec2 bp = xz(m.ball.pos);
    vec2 bv(m.ball.vel.x, m.ball.vel.z);
    vec2 f = bp + clampLen(bv, 12.0f) * 0.35f;
    bool user = m.controlled >= 0 && m.userTeam >= 0;
    if (user) f = lerp(f, m.pl[m.controlled].pos, mode == CAM_DINAMIK ? 0.45f : 0.25f);
    if (m.phase == PH_SETPIECE && m.restart == RS_PENALTY) f = m.restartPos + vec2(m.dir[m.restartTeam] * 6.0f, 0);
    f.x = clampf(f.x, -46, 46);
    f.y = clampf(f.y, -26, 26);
    vec3 fw(f.x, 0, f.y);
    float rate = mode == CAM_KUS ? 2.6f : 3.2f;
    if (!initd) follow = fw;
    follow.x = damp(follow.x, fw.x, rate, dt);
    follow.z = damp(follow.z, fw.z, rate * 0.7f, dt);
    float ad = (float)m.dir[m.userTeam >= 0 ? m.userTeam : 0];   // kullanıcı takımının hücum yönü (x işareti)
    vec3 e, t; float fv;
    switch (mode) {
    default:
    case CAM_YAYIN: {   // TV ana kamerası: orta çizgi hizasında tribünde sabit, topu döndürerek (pan) izler
        e = vec3(follow.x * 0.35f, 24.0f, 62.0f);
        t = vec3(follow.x, 0.5f, follow.z - 3.0f);
        float d = length(t - e);
        float hw = 23.0f;
        fv = 2.0f * std::atan(hw / d / 2.15f) * 57.2958f;   // dikey görüş (yatay/dikey ≈ 2.15)
        break;
    }
    case CAM_TELE: case CAM_YAKIN: {
        int k = mode == CAM_TELE ? 1 : (mode == CAM_YAKIN ? 2 : 0);
        static const float Hh[3] = {15.5f, 24.0f, 10.5f}, Dd[3] = {31.0f, 52.0f, 21.0f}, Fv[3] = {31.0f, 24.0f, 36.0f};
        e = vec3(follow.x * 0.9f, Hh[k], follow.z * 0.55f + Dd[k] + 6.0f);
        t = vec3(follow.x, 0.6f, follow.z - 1.0f);
        fv = Fv[k];
        break;
    }
    case CAM_DINAMIK: {   // hücum yönüne ~35° dönük, alçak ve yakın 3/4 açı
        e = vec3(follow.x - ad * 12.5f, 9.0f, std::min(follow.z * 0.6f + 18.5f, 40.0f));
        t = vec3(follow.x + ad * 4.0f, 0.5f, follow.z);
        fv = 40.0f;
        break;
    }
    case CAM_KALE: {      // hücum yönünün arkasından, sahanın boyuna
        e = vec3(clampf(follow.x - ad * 21.0f, -58.0f, 58.0f), 10.5f, follow.z * 0.85f);
        t = vec3(follow.x + ad * 14.0f, 0.5f, follow.z * 0.95f);
        fv = 48.0f;
        break;
    }
    case CAM_KUS: {       // tepeden taktik görünüm
        e = vec3(follow.x, 52.0f, follow.z + 10.0f);
        t = vec3(follow.x, 0.0f, follow.z - 1.0f);
        fv = 44.0f;
        break;
    }
    }
    if (!initd) { eye = e; target = t; fov = fv; initd = true; }
    float k = 1.0f - std::exp(-6.0f * dt);
    eye = eye + (e - eye) * k;
    target = target + (t - target) * k;
    fov += (fv - fov) * k;
    vec2 g(target.x - eye.x, target.z - eye.z);
    if (length(g) > 0.01f) fwd = normalize(g);
}

void CamCtl::apply(Camera& c, float aspect) const {
    c.eye = eye; c.target = target; c.fovy = fov * DEG;
    c.update(aspect);
}

bool MatchView::init(Renderer* rr, ActorRenderer* a) {
    r = rr; ar = a;
    actors.resize(NALL);
    return true;
}

void MatchView::setTeams(const TeamInfo& h, const TeamInfo& a) {
    r->setTeamColors(h.colA, h.colB, a.colA, a.colB);
    r->setBannerTexts({upperTR(h.name), "SAHA", upperTR(a.name), "İYİ OYUNLAR", "FUTBOL GECESİ"});
}

void MatchView::fillActors(const Match& m, const Camera& cam) {
    for (int i = 0; i < NALL; i++) {
        const Player& p = m.pl[i];
        ActorDraw& a = actors[i];
        a.look = &p.info->look;
        a.pos = vec3(p.pos.x, 0, p.pos.y);
        float d = length(a.pos - cam.eye);
        a.lod = d < 18 ? 0 : (d < 70 ? 1 : 2);
        a.visible = !(p.sentOff && std::fabs(p.pos.y) > pitch::HW + 5);
        float yaw = PI * 0.5f - p.facing;
        vec3 base(p.pos.x, p.y, p.pos.y);
        computeSkin(*m.skel, p.pose, base, yaw, p.info->look.height, p.info->look.build, a.bones, nullptr);
        a.select = (i == m.controlled && m.userTeam >= 0) ? 0.35f : 0.0f;
    }
}

static void markersAndBall(Renderer* r, ActorRenderer* ar, const Match& m, float time, bool markers) {
    if (markers && m.userTeam >= 0 && m.controlled >= 0 && (m.phase == PH_PLAY || m.phase == PH_SETPIECE)) {
        const Player& p = m.pl[m.controlled];
        float pulse = 0.5f + 0.5f * std::sin(time * 6.0f);
        ar->drawMarker(*r, vec3(p.pos.x, 0, p.pos.y), 0.85f, p.facing, vec4(1.0f, 0.82f, 0.18f, 0.95f), pulse);
        // pas alıcısı
        if (m.passReceiver >= 0 && m.passReceiver != m.controlled && m.ball.owner < 0) {
            const Player& q = m.pl[m.passReceiver];
            if (q.team == m.userTeam) ar->drawMarker(*r, vec3(q.pos.x, 0, q.pos.y), 0.7f, q.facing, vec4(0.5f, 0.9f, 1.0f, 0.6f), 0);
        }
    }
}

void MatchView::draw(const Match& m, const Camera& cam, float time, int w, int h, bool markers) {
    fillActors(m, cam);
    r->begin(w, h, cam, time);
    gfx::profBegin();
    r->drawWorld(m.excitement * 0.85f + 0.08f, m.ripple, m.rippleT);
    BallDraw b; b.pos = m.ball.pos; b.rot = m.ball.rot;
    ar->drawShadows(*r, actors, &b);
    gfx::profMark("gölge");
    markersAndBall(r, ar, m, time, markers);
    ar->drawActors(*r, actors);
    gfx::profMark("oyuncular");
    ar->drawBall(*r, b);
    r->drawGlows();
    gfx::profMark("top+ışık");
}

void MatchView::drawReplay(const Match& m, const ReplayFrame& f, const Camera& cam, float time, int w, int h) {
    for (int i = 0; i < NALL; i++) {
        const Player& p = m.pl[i];
        ActorDraw& a = actors[i];
        Pose pose;
        for (int b = 0; b < NBONES; b++) {
            const int16_t* q = f.q[i][b];
            pose.q[b] = normalize(quat(q[0] / 32767.0f, q[1] / 32767.0f, q[2] / 32767.0f, q[3] / 32767.0f));
        }
        pose.root = f.root[i];
        a.look = &p.info->look;
        a.pos = vec3(f.pos[i].x, 0, f.pos[i].y);
        float d = length(a.pos - cam.eye);
        a.lod = d < 18 ? 0 : (d < 70 ? 1 : 2);
        a.visible = !p.sentOff || std::fabs(f.pos[i].y) < pitch::HW + 5;
        computeSkin(*m.skel, pose, vec3(f.pos[i].x, f.y[i], f.pos[i].y), PI * 0.5f - f.facing[i], p.info->look.height, p.info->look.build, a.bones, nullptr);
        a.select = 0;
    }
    r->begin(w, h, cam, time);
    float rt[2] = {f.rippleT[0], f.rippleT[1]};
    r->drawWorld(0.9f, f.ripple, rt);
    BallDraw b; b.pos = f.ball; b.rot = f.ballRot;
    ar->drawShadows(*r, actors, &b);
    ar->drawActors(*r, actors);
    ar->drawBall(*r, b);
    r->drawGlows();
}
