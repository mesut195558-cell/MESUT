#include "scene.h"

void CamCtl::broadcast(const Match& m, float dt) {
    vec2 bp = xz(m.ball.pos);
    vec2 bv(m.ball.vel.x, m.ball.vel.z);
    vec2 f = bp + clampLen(bv, 12.0f) * 0.35f;
    if (m.controlled >= 0 && m.userTeam >= 0) f = lerp(f, m.pl[m.controlled].pos, 0.25f);
    if (m.phase == PH_SETPIECE && m.restart == RS_PENALTY) f = m.restartPos + vec2(m.dir[m.restartTeam] * 6.0f, 0);
    f.x = clampf(f.x, -46, 46);
    f.y = clampf(f.y, -26, 26);
    vec3 fw(f.x, 0, f.y);
    if (!initd) { follow = fw; initd = true; }
    float rate = 3.2f;
    follow.x = damp(follow.x, fw.x, rate, dt);
    follow.z = damp(follow.z, fw.z, rate * 0.7f, dt);
    static const float H[3] = {11.5f, 15.5f, 22.0f}, D[3] = {24.0f, 31.0f, 44.0f}, FOV[3] = {34.0f, 31.0f, 28.0f};
    eye = vec3(follow.x * 0.9f, H[zoom], follow.z * 0.55f + D[zoom] + 6.0f);
    target = vec3(follow.x, 0.6f, follow.z - 1.0f);
    fov = FOV[zoom];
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
    r->drawWorld(m.excitement * 0.85f + 0.08f, m.ripple, m.rippleT);
    BallDraw b; b.pos = m.ball.pos; b.rot = m.ball.rot;
    ar->drawShadows(*r, actors, &b);
    markersAndBall(r, ar, m, time, markers);
    ar->drawActors(*r, actors);
    ar->drawBall(*r, b);
    r->drawGlows();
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
