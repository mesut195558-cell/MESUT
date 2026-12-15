#include "match.h"
#include <algorithm>

using namespace pitch;

static const float G = 9.81f, DRAG = 0.0135f, MAGNUS = 0.0042f;

float TeamInfo::strength() const {
    float s = 0; int n = 0;
    for (size_t i = 0; i < squad.size() && i < 11; i++) { s += squad[i].rating; n++; }
    return n ? s / n : 60;
}

// ---------------- Formasyonlar ----------------
bool formationSlots(const std::string& f, Slot out[11]) {
    std::vector<int> lines;
    for (char c : f) if (c >= '1' && c <= '6') lines.push_back(c - '0');
    int sum = 0; for (int v : lines) sum += v;
    if (sum != 10 || lines.size() < 2) { lines = {4, 3, 3}; }
    out[0] = {-0.35f, 0, R_GK};
    int k = 1;
    int L = (int)lines.size();
    for (int li = 0; li < L; li++) {
        int n = lines[li];
        float x = L == 1 ? 0.5f : (float)li / (L - 1) * 0.95f;
        if (li > 0 && li < L - 1) x = 0.22f + (x - 0.0f) * 0.75f;
        for (int j = 0; j < n; j++) {
            float z;
            if (n == 1) z = 0;
            else {
                float w = n == 2 ? (li == L - 1 ? 0.22f : 0.3f) : (n == 3 ? 0.55f : (n == 4 ? 0.85f : 0.9f));
                z = -w + 2 * w * j / (n - 1);
            }
            Role r;
            if (li == 0) r = std::fabs(z) > 0.6f ? R_FB : R_CB;
            else if (li == L - 1) r = std::fabs(z) > 0.6f ? R_WG : R_ST;
            else if (x < 0.36f) r = R_DM;
            else if (std::fabs(z) > 0.65f) r = R_WG;
            else if (li == L - 2 && L >= 4) r = R_AM;
            else r = R_CM;
            // kanat bekleri ileri
            if (li == 0 && n >= 5 && std::fabs(z) > 0.8f) x = 0.12f;
            out[k++] = {x, z, r};
        }
    }
    return true;
}

float Player::maxSpeed() const {
    float base = 5.6f + 4.0f * info->a.pace;
    float f = stamina < 0.5f ? 0.84f + 0.32f * stamina : 1.0f;
    return base * f;
}

// ---------------- Kurulum ----------------
void Match::buildTables() {
    // Yerden pas: başlangıç hızı -> bitiş hızına ulaşınca kat edilen mesafe tablosu
    const float vEnds[4] = {3, 6, 9, 12};
    for (int e = 0; e < 4; e++) {
        for (int di = 0; di <= 140; di++) {
            float target = di * 0.5f;
            float lo = vEnds[e], hi = 40;
            for (int it = 0; it < 22; it++) {
                float v0 = (lo + hi) * 0.5f, v = v0, d = 0;
                while (v > vEnds[e] && d < 80) {
                    float h = 0.01f;
                    v -= (0.55f + DRAG * v * v) * h;
                    d += v * h;
                }
                if (d < target) lo = v0; else hi = v0;
            }
            passTable[e][di] = (lo + hi) * 0.5f;
        }
    }
}

float Match::groundPassSpeed(float dist, float vEnd) const {
    vEnd = clampf(vEnd, 3, 12);
    float ef = (vEnd - 3) / 3.0f;
    int e0 = std::min(2, (int)ef);
    float ew = ef - e0;
    float df = clampf(dist / 0.5f, 0, 139.99f);
    int d0 = (int)df; float dw = df - d0;
    auto t = [&](int e) { return lerpf(passTable[e][d0], passTable[e][d0 + 1], dw); };
    return lerpf(t(e0), t(e0 + 1), ew);
}

float Match::lobSpeed(float dist, float ang) const {
    float lo = 3, hi = 45;
    for (int it = 0; it < 20; it++) {
        float v0 = (lo + hi) * 0.5f;
        float vx = v0 * std::cos(ang), vy = v0 * std::sin(ang), x = 0, y = BALL_R + 0.1f;
        for (int s = 0; s < 1500; s++) {
            float h = 0.01f, sp = std::sqrt(vx * vx + vy * vy);
            vx -= DRAG * sp * vx * h;
            vy -= (G + DRAG * sp * vy) * h;
            x += vx * h; y += vy * h;
            if (y < BALL_R && vy < 0) break;
        }
        if (x < dist) lo = v0; else hi = v0;
    }
    return (lo + hi) * 0.5f;
}

void Match::init(TeamInfo* home, TeamInfo* away, int ut, float halfLen, uint32_t seed) {
    teams[0] = home; teams[1] = away;
    userTeam = ut;
    halfLenReal = halfLen;
    rng = Rng(seed * 7919 + 13);
    buildTables();
    for (int t = 0; t < 2; t++) formationSlots(teams[t]->formation, slots[t]);
    for (int t = 0; t < 2; t++) {
        float s = 0;
        for (int i = 0; i < NPL; i++) s += teams[t]->squad[i].rating;
        quality[t] = s / NPL;
    }
    for (int t = 0; t < 2; t++) mentality[t] = clampf((quality[t] - quality[1 - t]) / 22.0f, -0.8f, 0.8f);
    for (int t = 0; t < 2; t++)
        for (int i = 0; i < NPL; i++) {
            Player& p = pl[t * NPL + i];
            p = Player();
            p.id = t * NPL + i; p.team = t; p.idx = i;
            p.info = &teams[t]->squad[i];
            p.role = i == 0 ? R_GK : slots[t][i].role;
            p.stamina = 1.0f;
            p.anim.phase = rng.uniform();
            p.pose.identity();
        }
    score[0] = score[1] = 0;
    stats[0] = stats[1] = TeamStats();
    half = 1; gameSec = 0;
    dir[0] = 1; dir[1] = -1;
    addedTime = (float)rng.irange(60, 180);
    resetPositions(0);
    phase = PH_INTRO; phaseT = 0;
    controlled = userTeam >= 0 ? userTeam * NPL + 10 : -1;
}

int Match::minute() const { return (int)(gameSec / 60.0f) + 1; }

void Match::resetPositions(int kickTeam) {
    for (int id = 0; id < NALL; id++) {
        Player& p = pl[id];
        if (p.sentOff) { p.pos = vec2(0, HW + 8); continue; }
        int t = p.team;
        const Slot& s = slots[t][p.idx];
        float xl = p.idx == 0 ? -HL + 1.0f : -HL * 0.86f + s.x * (HL * 0.80f);   // kendi yarı sahası
        xl = std::min(xl, -1.5f);
        float zl = s.z * 28.0f;
        p.pos = vec2(xl * dir[t], zl * dir[t]);
        p.vel = vec2(); p.prevPos = p.pos;
        p.facing = angleOf(vec2((float)dir[t], 0));
        p.prevFacing = p.facing;
        p.state = S_MOVE; p.stT = 0; p.y = 0; p.proc = P_NONE;
        p.useTarget = false;
    }
    // başlama vuruşu yapacak oyuncu
    int best = -1; float bd = 1e9f;
    for (int i = 1; i < NPL; i++) {
        Player& p = pl[kickTeam * NPL + i];
        if (p.sentOff) continue;
        float d = length(p.pos);
        if (d < bd) { bd = d; best = p.id; }
    }
    // başlama vuruşu: atıcı topun başında, bir arkadaşı yanında; diğer herkes orta yuvarlağın dışında
    int partner = -1; float pd = 1e9f;
    for (int i = 1; i < NPL; i++) {
        Player& p = pl[kickTeam * NPL + i];
        if (p.sentOff || p.id == best) continue;
        float d = length(p.pos);
        if (d < pd) { pd = d; partner = p.id; }
    }
    for (int id = 0; id < NALL; id++) {
        Player& p = pl[id];
        if (p.sentOff || id == best || id == partner) continue;
        float d = length(p.pos);
        if (d < 9.9f) {
            vec2 n = d > 0.1f ? p.pos / d : vec2(-(float)dir[p.team], 0);
            p.pos = n * 9.9f;
            if (p.pos.x * dir[p.team] > -0.6f) p.pos.x = -0.6f * dir[p.team];
            p.prevPos = p.pos;
        }
    }
    if (best >= 0) { pl[best].pos = vec2(-0.35f * dir[kickTeam], 0.0f); pl[best].facing = angleOf(vec2((float)dir[kickTeam], 0)); pl[best].prevPos = pl[best].pos; }
    if (partner >= 0) { pl[partner].pos = vec2(-1.2f * dir[kickTeam], 2.6f); pl[partner].prevPos = pl[partner].pos; }
    ball = Ball();
    ball.pos = vec3(0, BALL_R, 0); ball.prevPos = ball.pos;
    restart = RS_KICKOFF; restartTeam = kickTeam; restartPos = vec2(0, 0); taker = best;
    offsideTeam = -1;
    for (bool& b : offsideFlag) b = false;
}

int Match::nearestToBall(int team, bool exGK) const {
    int best = -1; float bd = 1e9f;
    for (int i = 0; i < NPL; i++) {
        const Player& p = pl[team * NPL + i];
        if (p.sentOff || (exGK && i == 0)) continue;
        float d = length2(p.pos - xz(ball.pos));
        if (d < bd) { bd = d; best = p.id; }
    }
    return best;
}

vec2 Match::receivePoint(const Player& p) const {
    vec2 b = xz(ball.pos), v(ball.vel.x, ball.vel.z);
    float s = length(v);
    if (s < 0.3f) return b;
    vec2 d = v / s;
    // havadaki top yere inene kadar düz gider (kaba ama yeterli)
    float tLand = 0;
    float h = ball.pos.y - BALL_R;
    if (h > 0.4f || ball.vel.y > 1.0f) tLand = (ball.vel.y + std::sqrt(std::max(0.0f, ball.vel.y * ball.vel.y + 2.0f * G * h))) / G;
    float spd = p.maxSpeed();
    float tStop = tLand + s / 0.9f;
    for (float t = 0.08f; t < 4.0f; t += 0.04f) {
        float tg = std::max(0.0f, t - tLand);
        float dist = t <= tLand ? s * t * 0.97f : s * tLand * 0.97f + s * tg - 0.45f * tg * tg;
        if (t > tStop) dist = s * tLand * 0.97f + s * s / 0.9f * 0.5f;
        vec2 bt = b + d * dist;
        bt.x = clampf(bt.x, -HL - 1.0f, HL + 1.0f); bt.y = clampf(bt.y, -HW - 1.0f, HW + 1.0f);
        float reach = length(bt - p.pos) / spd + 0.12f;
        if (t >= tLand * 0.85f && reach <= t) return bt;
    }
    return b + d * std::min(30.0f, s * s / 0.9f * 0.5f);
}

void Match::resetTraining() {
    int t = userTeam >= 0 ? userTeam : 0;
    Player& q = pl[t * NPL + 10];
    q.pos = vec2(dir[t] * 22.0f, 0); q.vel = vec2(); q.state = S_MOVE; q.facing = angleOf(vec2((float)dir[t], 0)); q.prevPos = q.pos;
    Player& gk = pl[(1 - t) * NPL];
    gk.pos = vec2(dir[t] * (HL - 1.0f), 0); gk.vel = vec2(); gk.state = S_MOVE; gk.prevPos = gk.pos;
    ball = Ball(); ball.pos = vec3(q.pos.x + dir[t] * 0.8f, BALL_R, 0);
    phase = PH_PLAY; phaseT = 0; passReceiver = -1; controlled = q.id; trainIdle = 0;
    for (auto& p : pl) if (p.state == S_KICK || p.state == S_GKHOLD || p.state == S_THROWIN) p.state = S_MOVE;
}

float Match::lineReadErr(const Player& p) const {
    // yavaş değişen, oyuncuya özgü algı hatası: dikkat (vizyon + soğukkanlılık) düştükçe büyür
    float focus = 0.5f * (p.info->a.vision + p.info->a.composure);
    float sigma = 0.6f + 1.6f * (1.0f - focus);
    float ph = p.id * 2.399f;
    float e = 0.6f * std::sin(simTime * 0.43f + ph) + 0.4f * std::sin(simTime * 1.07f + ph * 1.7f);
    return e * sigma;
}

float Match::secondLastDefenderX(int def) const {
    // savunan takımın oyuncularını, saldıran takımın hücum yönüne göre sırala
    int att = 1 - def;
    float a = -1e9f, b = -1e9f;
    for (int i = 0; i < NPL; i++) {
        const Player& p = pl[def * NPL + i];
        if (p.sentOff) continue;
        float x = attX(att, p.pos);
        if (x > a) { b = a; a = x; } else if (x > b) b = x;
    }
    return b;
}

// ---------------- Tekme ----------------
void Match::requestKick(Player& p, const KickReq& k) {
    if (p.state != S_MOVE && p.state != S_SKILL && p.state != S_GKHOLD && p.state != S_THROWIN) return;
    p.kick = k;
    p.kickDone = false;
    p.stT = 0;
    float wind = k.windup;
    if (k.type == K_HEADER) { p.state = S_JUMP; p.stDur = 0.7f; }
    else if (k.type == K_THROW) { p.state = S_THROWIN; p.stDur = 0.9f; wind = 0.55f; }
    else if (k.type == K_GKTHROW || k.type == K_GKKICK) { p.state = S_KICK; p.stDur = 0.9f; wind = k.type == K_GKKICK ? 0.45f : 0.35f; }
    else { p.state = S_KICK; p.stDur = wind + 0.45f; }
    p.kick.windup = wind;
    // yüzü hedefe çevir
    vec2 d = xz(k.target) - p.pos;
    if (length2(d) > 0.01f) { p.faceTarget = xz(k.target); p.hasFaceTarget = true; }
    // animasyon
    if (anim) {
        bool shot = k.type == K_SHOT || k.type == K_CLEAR || k.type == K_GKKICK || k.type == K_PENALTY || k.power > 0.75f;
        vec2 f = dirFromAngle(p.facing);
        vec2 toBall = xz(ball.pos) - p.pos;
        bool left = cross(f, toBall) > 0.0f ? false : true;  // top sağ tarafta ise sağ ayak
        left = rng.chance(0.18f) ? !left : left;
        if (k.type == K_HEADER) p.anim.play(*anim, C_JUMP, 0.32f);
        else if (k.type == K_THROW || k.type == K_GKTHROW) {}
        else p.anim.play(*anim, shot ? (left ? C_SHOT_L : C_SHOT_R) : (left ? C_PASS_L : C_PASS_R), wind);
    }
}

void Match::doKick(Player& p) {
    p.kickDone = true;
    const KickReq& k = p.kick;
    vec2 bp = xz(ball.pos);
    float d = length(bp - p.pos);
    bool held = ball.owner == p.id && (p.state == S_THROWIN || k.type == K_GKTHROW || k.type == K_GKKICK);
    if (!held) {
        if (k.type == K_HEADER) { if (d > 1.1f || ball.pos.y < 1.0f || ball.pos.y > 2.9f) return; }
        else if (d > 1.25f || ball.pos.y > 1.2f) return;  // ıska
    }
    const Attr& a = p.info->a;
    vec3 from = ball.pos;
    if (held) { from = vec3(p.pos.x, k.type == K_THROW ? 2.0f : 1.2f, p.pos.y) + fromXZ(dirFromAngle(p.facing) * 0.4f); }
    vec2 tgt = xz(k.target);
    vec2 dv = tgt - xz(from);
    float dist = std::max(0.5f, length(dv));
    vec2 dir2 = dv / dist;
    // baskı: en yakın rakip
    float press = 0;
    for (int i = 0; i < NPL; i++) {
        const Player& o = pl[(1 - p.team) * NPL + i];
        if (o.sentOff) continue;
        float od = length(o.pos - p.pos);
        if (od < 3.0f) press = std::max(press, 1.0f - od / 3.0f);
    }
    float faceErr = std::fabs(wrapAngle(angleOf(dir2) - p.facing));
    float fatigue = 1.0f - p.stamina;
    float diffK = (userTeam >= 0 && p.team != userTeam) ? (1.25f - 0.5f * difficulty) : 1.0f;
    auto rot = [](vec2 v, float a) { float c = std::cos(a), s = std::sin(a); return vec2(v.x * c - v.y * s, v.x * s + v.y * c); };
    vec3 vel;
    vec3 spin;
    switch (k.type) {
    case K_PASS:
    case K_THROUGH: {
        // pas sert ve hızlı gitsin: varışta 9-12 m/s (ara pas 6.5-10 m/s)
        float vEnd = k.type == K_THROUGH ? 6.5f + k.power * 3.5f : 9.0f + k.power * 3.0f;
        if (k.receiver >= 0 && pl[k.receiver].idx == 0 && pl[k.receiver].team == p.team) vEnd = 4.5f;   // kaleciye yumuşak geri pas
        float v0 = groundPassSpeed(dist, vEnd);
        float mp = 1 - a.pass;   // pas kalitesi: zayıf pasörde hata hızla büyür
        float sig = (0.008f + 0.05f * mp + 0.15f * mp * mp + 0.07f * press * (1.35f - a.composure) + 0.04f * saturate(faceErr - 0.8f) + 0.02f * fatigue) * diffK;
        if (assist && p.team == userTeam && k.type != K_SHOT) sig *= 0.55f;
        float e = rng.normal() * sig;
        vec2 h = rot(dir2, e) * (v0 * (1.0f + rng.normal() * sig * 0.6f));
        vel = vec3(h.x, 0.25f, h.y);
        break;
    }
    case K_LOB:
    case K_CROSS:
    case K_CLEAR:
    case K_GKKICK:
    case K_THROW:
    case K_GKTHROW: {
        float ang = k.type == K_CROSS ? 0.36f : (k.type == K_CLEAR ? 0.55f : (k.type == K_GKKICK ? 0.62f : (k.type == K_THROW ? 0.42f : (k.type == K_GKTHROW ? 0.12f : 0.48f))));
        float v0 = lobSpeed(dist, ang);
        if (k.type == K_THROW) v0 = std::min(v0, 16.0f);
        if (k.type == K_GKTHROW) v0 = std::min(groundPassSpeed(dist, 9.0f) * 1.05f, 22.0f);
        float mp = 1 - a.pass;
        float sig = (0.015f + 0.06f * mp + 0.15f * mp * mp + 0.03f * press + 0.02f * fatigue) * diffK;
        if (k.type == K_CLEAR) sig += 0.08f;
        float e = rng.normal() * sig;
        vec2 h = rot(dir2, e) * (v0 * std::cos(ang) * (1.0f + rng.normal() * sig * 0.5f));
        vel = vec3(h.x, v0 * std::sin(ang), h.y);
        if (k.type == K_CROSS) spin = vec3(0, k.curl * 9.0f, 0);
        break;
    }
    case K_SHOT:
    case K_PENALTY:
    case K_HEADER: {
        float speed = k.type == K_HEADER ? 8.0f + 8.0f * k.power * (0.5f + 0.5f * a.head)
                                         : 15.0f + 18.0f * k.power * (0.6f + 0.4f * a.power);
        vec3 to = k.target - from;
        float dh = length(vec2(to.x, to.z));
        float t = dh / std::max(5.0f, speed);
        float vy = to.y / t + 0.5f * G * t * 0.92f;
        vec2 h = vec2(to.x, to.z) / dh * speed;
        float skill = k.type == K_HEADER ? a.head : a.shoot;
        float ms = 1 - skill;
        float sig = (0.012f + 0.06f * ms + 0.16f * ms * ms + 0.05f * press + 0.05f * saturate(faceErr - 0.9f) + 0.02f * fatigue + 0.04f * (1 - a.composure) * press) * diffK;
        if (k.power > 0.82f) sig += (k.power - 0.82f) * 0.22f;
        if (ball.pos.y > 0.35f && k.type != K_HEADER) sig += 0.03f;  // vole
        h = rot(h, rng.normal() * sig);
        vy += rng.normal() * sig * speed * 0.55f + (k.power > 0.85f ? (k.power - 0.85f) * 9.0f : 0.0f);
        vel = vec3(h.x, vy, h.y);
        spin = vec3(0, k.curl * 14.0f, 0) + cross(vec3(0, 1, 0), vel) * (-0.2f);
        break;
    }
    }
    ball.vel = vel;
    ball.spin = spin;
    if (held) ball.pos = from;
    ball.owner = -1;
    ball.lastTouch = p.id; ball.lastTeam = p.team;
    p.touchCooldown = 0.28f;
    lastKicker = p.id;
    passReceiver = k.receiver;
    dbgKicks[k.type]++;
    MatchEvent ev{MatchEvent::KICK, p.team, p.id, length(vel), (float)minute()};
    events.push_back(ev);
    TeamStats& st = stats[p.team];
    if (k.type == K_SHOT || k.type == K_PENALTY || (k.type == K_HEADER && length(k.target - from) < 25 && std::fabs(k.target.x) > HL - 0.5f)) {
        st.shots++; p.ps.shots++;
        // isabetli mi: kale çizgisine izdüşüm
        vec3 tv = vel;
        float tx = dir[p.team] * HL;
        if (std::fabs(tv.x) > 0.1f) {
            float tt = (tx - from.x) / tv.x;
            if (tt > 0) {
                float zz = from.z + tv.z * tt, yy = from.y + tv.y * tt - 0.5f * G * tt * tt;
                if (std::fabs(zz) < GOAL_HW && yy < GOAL_H && yy > -0.5f) st.onTarget++;
            }
        }
    } else if (k.type != K_GKKICK || true) {
        if (k.type == K_PASS || k.type == K_THROUGH || k.type == K_LOB || k.type == K_CROSS || k.type == K_GKTHROW || k.type == K_THROW) { st.passes++; p.ps.passes++; }
    }
    // ofsayt anlık görüntüsü (taç ve kornerde ofsayt yok)
    bool noOffside = (phase == PH_SETPIECE && (restart == RS_THROWIN || restart == RS_CORNER || restart == RS_GOALKICK)) || k.type == K_THROW;
    for (bool& b : offsideFlag) b = false;
    offsideTeam = noOffside ? -1 : p.team;
    if (!noOffside) {
        int def = 1 - p.team;
        float line = std::max(secondLastDefenderX(def), attX(p.team, xz(ball.pos)));
        for (int i = 0; i < NPL; i++) {
            Player& q = pl[p.team * NPL + i];
            if (q.id == p.id || q.sentOff) continue;
            float x = attX(p.team, q.pos);
            if (x > 0 && x > line + 0.15f) offsideFlag[q.id] = true;
        }
        if (k.type == K_THROUGH && k.receiver >= 0) {
            float r = attX(p.team, pl[k.receiver].pos) - line;
            dbgThroughRel[r < -6 ? 0 : r < -3 ? 1 : r < -1 ? 2 : r < 0 ? 3 : r < 0.15f ? 4 : 5]++;
        }
    }
    // kullanıcının takımı pas verdiyse kontrol alıcıya geçer
    // pas alıcısı kullanıcıya geçer (kaleci hariç: geri pası kaleci kendisi karşılar)
    if (userTeam == p.team && k.receiver >= 0 && k.type != K_SHOT && pl[k.receiver].idx != 0) { controlled = k.receiver; autoSwitchCooldown = 0.6f; }
    if (phase == PH_SETPIECE) { dbgSetT[restart] += phaseT; dbgSetN[restart]++; phase = PH_PLAY; phaseT = 0; }
}

// ---------------- Top fiziği ----------------
static bool capsuleHit(vec3& pos, vec3& vel, vec3 a, vec3 b, float r, float rest) {
    vec3 ab = b - a;
    float t = clampf(dot(pos - a, ab) / dot(ab, ab), 0, 1);
    vec3 c = a + ab * t;
    vec3 d = pos - c;
    float dl = length(d);
    float rr = r + BALL_R;
    if (dl >= rr || dl < 1e-5f) return false;
    vec3 n = d / dl;
    pos = c + n * rr;
    float vn = dot(vel, n);
    if (vn < 0) {
        vec3 vt = vel - n * vn;
        vel = vt * 0.88f - n * vn * rest;
        return std::fabs(vn) > 2.5f;
    }
    return false;
}

void Match::stepBall(float dt) {
    ball.prevPos = ball.pos;
    // tutulan top (kaleci/taç)
    if (ball.owner >= 0 && (pl[ball.owner].state == S_GKHOLD || pl[ball.owner].state == S_THROWIN ||
                            (pl[ball.owner].state == S_KICK && (pl[ball.owner].kick.type == K_GKTHROW || pl[ball.owner].kick.type == K_GKKICK) && !pl[ball.owner].kickDone))) {
        Player& h = pl[ball.owner];
        vec2 f = dirFromAngle(h.facing);
        float yh = h.state == S_THROWIN ? 2.1f : 1.15f;
        ball.pos = vec3(h.pos.x + f.x * 0.35f, yh, h.pos.y + f.y * 0.35f);
        ball.vel = vec3(h.vel.x, 0, h.vel.y);
        ball.spin = vec3();
        return;
    }
    const int SUB = 4;
    float h = dt / SUB;
    for (int s = 0; s < SUB; s++) {
        vec3& p = ball.pos; vec3& v = ball.vel;
        bool air = p.y > BALL_R + 0.005f || v.y > 0.2f;
        float sp = length(v);
        vec3 a(0, 0, 0);
        a -= v * (DRAG * sp);
        if (air) {
            a.y -= G;
            a += cross(ball.spin, v) * MAGNUS;
            v += a * h;
        } else {
            v += a * h;
            vec2 vh(v.x, v.z);
            float s2 = length(vh);
            if (s2 > 0) {
                float ns = std::max(0.0f, s2 - 0.55f * h);
                vh = vh * (ns / s2);
            }
            v = vec3(vh.x, 0, vh.y);
            p.y = BALL_R;
            ball.spin = vec3(v.z, 0, -v.x) / BALL_R;
        }
        p += v * h;
        if (p.y < BALL_R) {
            p.y = BALL_R;
            if (v.y < -0.8f) {
                float e = clampf(0.66f - 0.012f * (-v.y), 0.45f, 0.66f);
                if (-v.y > 3.0f) events.push_back({MatchEvent::BOUNCE, -1, -1, -v.y});
                v.y = -v.y * e;
                v.x *= 0.86f; v.z *= 0.86f;
                ball.spin = lerp(ball.spin, vec3(v.z, 0, -v.x) / BALL_R, 0.5f);
            } else v.y = 0;
        }
        // direkler ve üst direk
        for (int sd = -1; sd <= 1; sd += 2) {
            float gx = sd * HL;
            if (std::fabs(p.x - gx) > 1.0f) continue;
            float pz = GOAL_HW + POST_R, top = GOAL_H + POST_R;
            bool hit = false;
            hit |= capsuleHit(p, v, vec3(gx, 0, -pz), vec3(gx, top + POST_R, -pz), POST_R, 0.72f);
            hit |= capsuleHit(p, v, vec3(gx, 0, pz), vec3(gx, top + POST_R, pz), POST_R, 0.72f);
            hit |= capsuleHit(p, v, vec3(gx, top, -pz), vec3(gx, top, pz), POST_R, 0.72f);
            if (hit) { events.push_back({MatchEvent::POST, -1, -1, length(v)}); ball.lastTouch = -2; }
        }
        // ağ
        for (int sd = -1; sd <= 1; sd += 2) {
            float lx = sd * p.x - HL;  // kale çizgisinin arkasına mesafe
            float plx = sd * ball.prevPos.x - HL;
            if (lx < -0.3f || lx > 2.3f || std::fabs(p.z) > GOAL_HW + 0.5f || p.y > GOAL_H + 0.5f) continue;
            float backD = lerpf(2.0f, 1.6f, saturate(p.y / 2.25f)) - BALL_R;
            float topY = lerpf(GOAL_H, 2.25f, saturate(lx / 1.6f)) - BALL_R;
            int gi = sd > 0 ? 1 : 0;
            bool inside = ball.inGoal && ball.goalSide == sd;
            if (!inside && plx <= 0 && lx > 0 && std::fabs(p.z) < GOAL_HW && p.y < GOAL_H) {
                ball.inGoal = true; ball.goalSide = sd; inside = true;
            }
            auto hitNet = [&](float strength) {
                if (rippleT[gi] > 0.4f || strength > ripple[gi].w * 1.5f) {
                    ripple[gi] = vec4(p.x, p.y, p.z, clampf(strength * 0.02f, 0.05f, 0.35f));
                    rippleT[gi] = 0;
                    events.push_back({MatchEvent::NET, -1, -1, strength});
                }
            };
            if (inside) {
                if (lx > backD) { float sp0 = std::fabs(v.x); p.x = sd * (HL + backD); v.x *= -0.12f; v.y *= 0.5f; v.z *= 0.5f; hitNet(sp0); }
                if (std::fabs(p.z) > GOAL_HW - BALL_R) { float sp0 = std::fabs(v.z); p.z = signf(p.z) * (GOAL_HW - BALL_R); v.z *= -0.15f; v.x *= 0.6f; hitNet(sp0); }
                if (p.y > topY) { float sp0 = std::fabs(v.y); p.y = topY; v.y *= -0.1f; v.x *= 0.6f; hitNet(sp0); }
            } else if (lx > 0 && lx < backD + 0.2f && std::fabs(p.z) < GOAL_HW + 0.1f && p.y < topY + 0.15f) {
                // dışarıdan ağa çarpma
                if (std::fabs(ball.prevPos.z) >= GOAL_HW + 0.05f) { p.z = signf(p.z) * (GOAL_HW + 0.12f); v.z *= -0.25f; v.x *= 0.6f; hitNet(std::fabs(v.z) * 4); }
                else if (ball.prevPos.y >= topY) { p.y = topY + 0.16f; v.y *= -0.3f; hitNet(std::fabs(v.y) * 4); }
                else { p.x = sd * (HL + backD + 0.22f); v.x *= -0.3f; hitNet(std::fabs(v.x) * 4); }
            }
        }
    }
    ball.spin = ball.spin * std::exp(-0.4f * dt);
    float w = length(ball.spin);
    if (w > 1e-3f) ball.rot = normalize(quat::axisAngle(ball.spin / w, w * dt) * ball.rot);
    for (int i = 0; i < 2; i++) rippleT[i] += dt;
}

// ---------------- Oyuncu hareketi ----------------
void Match::movePlayer(Player& p, float dt) {
    p.prevPos = p.pos; p.prevFacing = p.facing;
    float maxS = p.maxSpeed();
    if (ball.owner == p.id) maxS *= 0.9f;
    float runS = maxS * 0.78f;
    vec2 want;
    bool locked = p.state == S_FALLEN || p.state == S_DIVE || p.state == S_SLIDE || p.state == S_RECOVER || p.state == S_CELEBRATE && false;
    if (p.state == S_FALLEN || p.state == S_RECOVER) want = vec2();
    else if (p.state == S_KICK && !p.kickDone && ball.owner != p.id && p.kick.type != K_GKTHROW && p.kick.type != K_GKKICK) {
        // topun arkasına, hedefe dönük yaklaş
        vec2 bp = xz(ball.pos) + vec2(ball.vel.x, ball.vel.z) * std::max(0.0f, p.kick.windup - p.stT);
        vec2 aim = normalize(xz(p.kick.target) - bp + vec2(1e-4f, 0));
        vec2 ap = bp - aim * 0.5f;
        float rem = std::max(0.06f, p.kick.windup - p.stT);
        want = clampLen((ap - p.pos) / rem, 7.0f);
    }
    else if (p.state == S_KICK || p.state == S_THROWIN || p.state == S_GKHOLD) want = (p.state == S_KICK && !p.kickDone) ? p.vel * 0.6f : vec2();
    else if (userControls(p.id) && (phase == PH_PLAY || (phase == PH_SETPIECE && (p.id != taker || length(p.pos - p.moveTarget) < 0.6f)))) {
        want = p.id == taker && phase == PH_SETPIECE ? vec2() : p.wishVel;
    } else if (p.useTarget) {
        vec2 to = p.moveTarget - p.pos;
        float d = length(to);
        float sp = std::min(p.moveSpeed, std::sqrt(2.0f * 6.0f * std::max(0.0f, d - 0.15f)));
        if (d < 0.25f) sp = 0;
        want = d > 1e-3f ? to / d * sp : vec2();
    }
    want = clampLen(want, maxS);
    if (!locked) {
        vec2 dv = want - p.vel;
        float sp = length(p.vel);
        // çevik ivmelenme ve sert frenleme (oyun hissi için gerçeğe göre biraz canlı)
        float acc = 5.2f + 4.0f * p.info->a.accel;
        if (dot(dv, p.vel) < 0 || length(want) < sp) acc = 12.0f;
        // yüksek hızda keskin dönüş yavaşlatır
        if (sp > 3.5f && length(want) > 0.5f) {
            float ang = std::fabs(wrapAngle(angleOf(want) - angleOf(p.vel)));
            if (ang > 0.6f) { want = want * std::max(0.4f, 1.0f - (ang - 0.6f) * 0.45f * (1.4f - p.info->a.agility)); dv = want - p.vel; acc = 12.0f; }
        }
        p.vel += clampLen(dv, acc * dt);
    } else if (p.state == S_SLIDE) {
        p.vel *= std::exp(-1.8f * dt);
    } else {
        p.vel *= std::exp(-6.0f * dt);
    }
    p.pos += p.vel * dt;
    // yön
    float sp = length(p.vel);
    float wantFace = p.facing;
    if (p.hasFaceTarget) wantFace = angleOf(p.faceTarget - p.pos);
    else if (sp > 0.6f) wantFace = angleOf(p.vel);
    float turnRate = (p.state == S_KICK ? 8.0f : lerpf(14.0f, 5.5f, saturate(sp / 9.0f))) * (0.8f + 0.4f * p.info->a.agility);
    if (!locked) p.facing += clampf(wrapAngle(wantFace - p.facing), -turnRate * dt, turnRate * dt);
    p.facing = wrapAngle(p.facing);
    // yorulma
    if (sp > runS * 1.03f) p.stamina -= dt * 0.040f * (1.35f - p.info->a.stamina);
    else if (sp < 2.2f) p.stamina += dt * 0.030f;
    else p.stamina += dt * 0.006f;
    float cap = 1.0f - 0.22f * saturate(gameSec / 5400.0f) * (1.1f - p.info->a.stamina);
    p.stamina = clampf(p.stamina, 0.12f, cap);
    p.distance += sp * dt;
    // saha sınırı (top dışarıdayken biraz dışarı çıkabilir)
    p.pos.x = clampf(p.pos.x, -HL - 4, HL + 4);
    p.pos.y = clampf(p.pos.y, -HW - 4, HW + 4);
}

void Match::updateAnimation(Player& p, float dt) {
    if (!anim) return;
    AnimInput in;
    vec2 v = p.vel;
    float sp = length(v);
    in.speed = sp;
    // model uzayı: +z ileri, +x sol. Dünyada sol = (f.y, -f.x)
    vec2 f = dirFromAngle(p.facing);
    vec2 lft(f.y, -f.x);
    in.localVel = vec2(dot(v, lft), dot(v, f));
    float dF = wrapAngle(p.facing - p.prevFacing) / std::max(dt, 1e-4f);
    in.turnRate = dF;
    in.fatigue = 1.0f - p.stamina;
    vec3 rel = ball.pos - vec3(p.pos.x, 0, p.pos.y);
    in.lookAt = vec3(rel.x * lft.x + rel.z * lft.y, rel.y, rel.x * f.x + rel.z * f.y);
    in.hasLook = true;
    in.proc = p.proc; in.procT = p.procT; in.diveSide = p.diveSide; in.diveHeight = p.diveHeight; in.throwPhase = p.throwPhase;
    p.anim.update(*anim, in, dt, p.pose);
}

// ---------------- Kaleci ----------------
bool Match::predictCross(float gx, float& tt, float& zc, float& yc) const {
    vec3 p = ball.pos, v = ball.vel, sp = ball.spin;
    const float h = 1.0f / 120.0f;
    for (int i = 0; i < 200; i++) {
        float s = length(v);
        vec3 a = v * (-DRAG * s);
        bool air = p.y > BALL_R + 0.005f || v.y > 0.2f;
        if (air) { a.y -= G; a += cross(sp, v) * MAGNUS; }
        else a += vec3(v.x, 0, v.z) * -0.35f;
        v += a * h;
        vec3 np = p + v * h;
        if (np.y < BALL_R) { np.y = BALL_R; if (v.y < 0) v.y = -v.y * 0.55f; }
        sp = sp * (1.0f - 0.4f * h);
        if ((p.x - gx) * (np.x - gx) <= 0 && std::fabs(np.x - p.x) > 1e-6f) {
            float f = (gx - p.x) / (np.x - p.x);
            vec3 c = p + (np - p) * f;
            tt = (i + f) * h; zc = c.z; yc = c.y;
            return true;
        }
        p = np;
    }
    return false;
}

void Match::stepGK(Player& gk) {
    int t = gk.team;
    vec2 own = goalCenter(t);
    float sdir = (float)-dir[t];  // kalenin x işareti
    if (gk.state == S_DIVE) {
        float T = gk.stT;
        // dalış hareketi: yana ve yukarı
        vec2 tgt = xz(gk.diveTarget);
        float k = smoothstepf(0.0f, 0.42f, T);
        vec2 start = gk.prevPos;
        (void)start;
        vec2 to = tgt - gk.pos;
        float reach = 0.95f + 0.85f * gk.info->a.gk;
        gk.vel = to / std::max(0.06f, 0.42f - T) * 0.9f;
        gk.vel = clampLen(gk.vel, 6.5f * reach);
        if (T > 0.45f) gk.vel *= 0.2f;
        gk.y = gk.diveHeight * 1.6f * std::sin(clampf(T / 0.6f, 0, 1) * PI) * k;
        // dalış başında yörüngeyi izleyip hedefi düzelt (falso, sürtünme)
        if (!gk.saveDone && T > -0.05f && T < 0.30f && ball.owner < 0) {
            float t2, z2, y2;
            if (predictCross(gk.prevPos.x, t2, z2, y2)) {
                float a = clampf((0.35f + 0.55f * gk.info->a.gk) * 10.0f * SIM_DT, 0.0f, 1.0f);
                gk.diveTarget.z = lerpf(gk.diveTarget.z, z2, a);
                gk.diveTarget.y = lerpf(gk.diveTarget.y, y2, a);
            }
        }
        // kurtarış kontrolü
        if (!gk.saveDone && T < 0.95f) {
            vec3 body(gk.pos.x, 0.35f + gk.diveHeight * 1.5f * k, gk.pos.y);
            vec2 side = vec2(0, gk.diveSide);
            vec3 hand = body + vec3(0, 0.35f * k, 0) + fromXZ(normalize(tgt - gk.pos + vec2(1e-4f, 0)) * 0.9f * k);
            vec3 bp = ball.pos;
            auto segDist = [](vec3 p, vec3 a, vec3 b) { vec3 ab = b - a; float tt = clampf(dot(p - a, ab) / dot(ab, ab), 0, 1); return length(p - (a + ab * tt)); };
            float d = segDist(bp, vec3(gk.pos.x, 0.2f, gk.pos.y), hand);
            float catchR = 0.30f + 0.38f * gk.info->a.gk;
            if (d < catchR && ball.vel.x * sdir > -2.0f + 0) {
                gk.saveDone = true;
                float spd = length(ball.vel);
                bool catchIt = spd < 13.0f + 10.0f * gk.info->a.gk && rng.chance(0.35f + 0.5f * gk.info->a.gk) && pitch::inPenaltyBox(gk.pos, sdir);
                if (catchIt) {
                    ball.owner = gk.id; ball.vel = vec3(); ball.lastTouch = gk.id; ball.lastTeam = t;
                    gk.state = S_GKHOLD; gk.stT = 0; gk.proc = P_GK_HOLD; gk.procT = 0; gk.y = 0;
                } else {
                    // çeldi: topu yana/yukarı sektir
                    vec3 v = ball.vel;
                    v.x = -v.x * rng.range(0.15f, 0.45f);
                    v.z = v.z * 0.4f + signf(ball.pos.z + rng.normal() * 0.5f) * rng.range(2.0f, 6.0f);
                    v.y = std::fabs(v.y) * 0.5f + rng.range(0.5f, 3.5f);
                    ball.vel = v; ball.lastTouch = gk.id; ball.lastTeam = t; ball.owner = -1;
                    gk.touchCooldown = 0.8f;
                }
                stats[t].saves++; gk.ps.saves++;
                events.push_back({MatchEvent::SAVE, t, gk.id, length(ball.vel)});
            }
        }
        if (T > 1.25f) { gk.state = S_RECOVER; gk.stT = 0; gk.stDur = 0.5f; gk.proc = P_NONE; gk.y = 0; }
        return;
    }
    if (gk.state != S_MOVE) return;
    // tehlikeli şut algıla
    vec3 bv = ball.vel;
    // kendi takımının topu: kaleciye verilen pas değilse ve hızlıysa kurtarmaya çalış (geri pası ayakla karşılar)
    bool ownBall = ball.lastTeam == t;
    if (ball.owner < 0 && (!ownBall || passReceiver != gk.id) && bv.x * sdir > (ownBall ? 7.0f : 6.0f)) {
        float gx = gk.pos.x;
        float tt = (gx - ball.pos.x) / bv.x;
        float zc = ball.pos.z + bv.z * tt;
        float yc = ball.pos.y + bv.y * tt - 0.5f * G * tt * tt;
        float pt, pz, py;
        if (predictCross(gx, pt, pz, py)) { tt = pt; zc = pz; yc = py; } else tt = -1;
        if (tt > 0.05f && tt < 1.6f) {
            // kale içine gidiyor mu?
            float tl = (own.x - ball.pos.x) / bv.x;
            float zl = ball.pos.z + bv.z * tl, yl = ball.pos.y + bv.y * tl - 0.5f * G * tl * tl;
            if (predictCross(own.x, pt, pz, py)) { tl = pt; zl = pz; yl = py; }
            bool onTarget = std::fabs(zl) < GOAL_HW + 0.4f && yl < GOAL_H + 0.3f;
            float react = (0.24f - 0.16f * gk.info->a.gk) * ((userTeam >= 0 && t != userTeam) ? (1.3f - 0.6f * difficulty) : 1.0f);
            if (onTarget && tt > react * 0.5f && tt < 0.62f + react) {
                float dz = zc - gk.pos.y;
                float err = rng.normal() * (0.18f + 0.60f * (1 - gk.info->a.gk));
                if (std::fabs(dz) < 0.55f && yc < 1.9f) {
                    // ayakta karşıla
                    gk.diveTarget = vec3(gk.pos.x, yc, zc + err * 0.3f);
                    gk.diveSide = 0; gk.diveHeight = clampf(yc / 2.2f, 0, 1);
                } else {
                    gk.diveTarget = vec3(gk.pos.x, yc, zc + err);
                    gk.diveHeight = clampf((yc - 0.2f) / 2.0f, 0, 1);
                }
                // dalış yönü model uzayında: +1 sol (yüze göre)
                vec2 f = dirFromAngle(gk.facing);
                vec2 lft(f.y, -f.x);
                float lat = dot(vec2(gk.diveTarget.x, gk.diveTarget.z) - gk.pos, lft);
                gk.diveSide = lat > 0 ? 1.0f : -1.0f;
                if (std::fabs(dz) < 0.55f) gk.diveSide *= 0.25f;
                gk.state = S_DIVE; gk.stT = -react; gk.saveDone = false; gk.proc = P_GK_DIVE; gk.procT = -react;
                gk.prevPos = gk.pos;
            }
        }
    }
}

// ---------------- Top kontrolü ----------------
void Match::ballControl() {
    vec2 bp = xz(ball.pos);
    // sahibi topu sürer
    if (ball.owner >= 0) {
        Player& o = pl[ball.owner];
        if (o.state == S_GKHOLD || o.state == S_THROWIN) return;
        float d = length(bp - o.pos);
        bool sprinting = length(o.vel) > o.maxSpeed() * 0.8f;
        if (d > (sprinting ? 2.2f : 1.6f) || ball.pos.y > 0.9f) { ball.owner = -1; }
        else if (o.state == S_MOVE || o.state == S_SKILL || (o.state == S_KICK && !o.kickDone)) {
            vec2 f = dirFromAngle(o.facing);
            float sp = length(o.vel);
            vec2 mv = sp > 0.3f ? o.vel / sp : f;
            vec2 fwd = normalize(f * 0.5f + mv * 0.5f);
            float lead = 0.5f + 0.09f * sp;
            if (o.state == S_KICK) lead = 0.45f;
            vec2 want = o.pos + fwd * lead;
            vec2 vh(ball.vel.x, ball.vel.z);
            if (sprinting && o.state == S_MOVE) {
                // ileri vuruşlarla sürme
                // depar: top 0.7-1.3 m önde, sık ve kısa dokunuşlarla (top kendi kendine gitmesin)
                float ahead = dot(bp - o.pos, mv);
                float side = cross(mv, bp - o.pos);
                bool helped = assist && o.team == userTeam;
                if (ahead < 0.62f) {
                    vec2 push = o.vel * 1.08f + mv * (helped ? 0.55f : 0.75f) - vec2(-mv.y, mv.x) * side * 2.0f;
                    vh = push + vec2(rng.normal(), rng.normal()) * ((helped ? 0.08f : 0.15f) * (1.1f - o.info->a.dribble));
                } else if (ahead > 1.35f) {
                    vh = vh * 0.92f;   // fazla açılan topu yavaşlat (oyuncu yetişsin)
                }
            } else {
                float k = 0.18f + 0.35f * o.info->a.dribble;
                vec2 tv = o.vel + (want - bp) * 5.0f;
                vh = lerp(vh, tv, k);
            }
            ball.vel = vec3(vh.x, ball.vel.y > 0 ? ball.vel.y : 0, vh.y);
            ball.ownerTime += SIM_DT;
        }
        // yakın rakip baskısı: top ayaktan uzaklaşmışsa dürtme
        if (ball.owner >= 0) {
            int ot = 1 - o.team;
            for (int i = 0; i < NPL; i++) {
                Player& q = pl[ot * NPL + i];
                if (q.sentOff || q.state != S_MOVE || q.touchCooldown > 0) continue;
                float qd = length(bp - q.pos);
                if (qd < 0.75f) {
                    float exposed = saturate((d - 0.45f) / 0.6f);
                    float rate = (0.15f + 1.1f * exposed) * (0.5f + q.info->a.tackle) * (1.4f - o.info->a.dribble) * (o.skillT > 0 ? 0.25f : 1.0f) * (o.shieldT > 0 ? 0.3f : 1.0f);
                    if (assist && o.team == userTeam) rate *= 0.6f;
                    bool userDefender = userControls(q.id);
                    if (!userDefender && userTeam >= 0 && q.team != userTeam) rate *= 0.55f + 0.7f * difficulty;
                    if (rng.uniform() < rate * SIM_DT) {
                        ball.owner = -1;
                        vec2 kv = normalize(bp - o.pos + (bp - q.pos)) * rng.range(2.0f, 4.5f) + q.vel * 0.4f;
                        ball.vel = vec3(kv.x, 0.1f, kv.y);
                        ball.lastTouch = q.id; ball.lastTeam = q.team;
                        o.touchCooldown = 0.35f;
                        stats[q.team].tackles++; q.ps.tackles++;
                        break;
                    }
                }
            }
        }
        if (ball.owner >= 0) return;
    }
    // serbest top: en yakın uygun oyuncu kontrol eder
    int best = -1; float bd = 1e9f;
    for (int id = 0; id < NALL; id++) {
        Player& p = pl[id];
        if (p.sentOff || p.touchCooldown > 0) continue;
        if (!(p.state == S_MOVE || p.state == S_SKILL || p.state == S_RECOVER)) continue;
        float d = length(bp - p.pos);
        float reach = 0.72f + 0.18f * p.info->a.agility;
        if (id == passReceiver && ball.lastTeam == p.team) reach += 0.2f;
        float h = ball.pos.y - BALL_R;
        if (h > 1.3f) continue;
        if (h > 0.55f) reach *= 0.75f;
        if (d < reach && d < bd) { bd = d; best = id; }
    }
    if (best < 0) return;
    Player& p = pl[best];
    vec2 vh(ball.vel.x, ball.vel.z);
    float rel = length(vh - p.vel) + std::fabs(ball.vel.y) * 0.5f;
    float ctrl = p.info->a.control;
    float limit = 6.0f + 18.0f * ctrl;
    bool intended = p.id == passReceiver && ball.lastTeam == p.team;
    if (intended) limit = std::max(limit, 16.0f) + (assist && p.team == userTeam ? 4.0f : 0.0f);
    if (p.idx == 0 && ball.lastTeam == p.team) limit = std::max(limit, 22.0f);   // kaleci geri pası kaçırıp gol yemesin
    // ofsayt ve pas istatistiği
    int prevTeam = ball.lastTeam;
    auto onTouch = [&]() {
        if (offsideTeam == p.team && offsideFlag[p.id] && ball.lastTouch != p.id) {
            stats[p.team].offsides++;
            events.push_back({MatchEvent::OFFSIDE, p.team, p.id, 0, (float)minute()});
            beginRestart(RS_INDIRECT, 1 - p.team, p.pos);
            return false;
        }
        if (p.team != offsideTeam) { offsideTeam = -1; for (bool& b : offsideFlag) b = false; }
        if (prevTeam == p.team && ball.lastTouch >= 0 && ball.lastTouch != p.id && lastKicker == ball.lastTouch) {
            stats[p.team].passesOk++; pl[ball.lastTouch].ps.passOk++;
            assistFrom = ball.lastTouch; assistTo = p.id;
        } else if (prevTeam != p.team) { assistFrom = assistTo = -1; }
        return true;
    };
    if (rel < limit) {
        if (!onTouch()) return;
        if (possTeam != p.team) dbgPossChanges++;
        ball.owner = p.id; ball.ownerTime = 0;
        ball.lastTouch = p.id; ball.lastTeam = p.team;
        possTeam = p.team;
        float rp = 0;   // alıcıya rakip baskısı
        for (int j = 0; j < NPL; j++) {
            const Player& o = pl[(1 - p.team) * NPL + j];
            if (!o.sentOff) rp = std::max(rp, saturate(1.0f - length(o.pos - p.pos) / 2.5f));
        }
        float err = rel / limit * (1.15f - 0.85f * ctrl) * (1.0f + rp * (1.5f - ctrl));
        vec2 f = dirFromAngle(p.facing);
        vec2 nv = p.vel + f * 0.6f + vec2(rng.normal(), rng.normal()) * (err * 2.6f);
        ball.vel = vec3(nv.x, 0, nv.y);
        if (ball.pos.y > BALL_R + 0.1f) ball.vel.y = -0.5f;
        // kontrol kullanıcının takımına geçtiyse oyuncuyu seç
        if (userTeam == p.team && autoSwitchCooldown <= 0) controlled = p.id;
        else if (userTeam == p.team && passReceiver == p.id) controlled = p.id;
    } else {
        if (!onTouch()) return;
        // sekti
        vec2 n = normalize(bp - p.pos);
        vec3 v = ball.vel;
        float vn = v.x * n.x + v.z * n.y;
        if (vn < 0) { v.x -= 1.4f * vn * n.x; v.z -= 1.4f * vn * n.y; }
        v.x *= 0.55f; v.z *= 0.55f;
        v.y = std::fabs(v.y) * 0.4f + 0.5f;
        ball.vel = v;
        ball.lastTouch = p.id; ball.lastTeam = p.team;
        p.touchCooldown = 0.25f;
    }
}

// ---------------- Müdahale ve faul ----------------
void Match::resolveTackle(Player& p, bool slide) {
    vec2 f = dirFromAngle(p.facing);
    vec2 foot = p.pos + f * (slide ? 0.95f : 0.75f);
    vec2 bp = xz(ball.pos);
    bool gotBall = length(bp - foot) < (slide ? 0.85f : 0.8f) && ball.pos.y < 0.6f;
    int ownerId = ball.owner;
    // en yakın rakip (temas)
    int victim = -1; float vd = 1e9f;
    for (int i = 0; i < NPL; i++) {
        Player& q = pl[(1 - p.team) * NPL + i];
        if (q.sentOff || q.state == S_FALLEN) continue;
        float d = length(q.pos - foot);
        if (d < vd) { vd = d; victim = q.id; }
    }
    if (gotBall) {
        float pSucc = 0.62f + 0.45f * p.info->a.tackle;
        if (ownerId >= 0) {
            Player& o = pl[ownerId];
            pSucc -= 0.45f * o.info->a.dribble;
            if (o.skillT > 0) pSucc -= 0.35f;
            float ballOff = length(bp - o.pos);
            pSucc += saturate((ballOff - 0.5f) / 0.6f) * 0.3f;
            vec2 of = dirFromAngle(o.facing);
            if (dot(of, f) > 0.5f) pSucc -= 0.2f;  // arkadan
        }
        if (slide) pSucc += 0.15f;
        if (userTeam >= 0 && p.team != userTeam && !userControls(p.id)) pSucc *= 0.75f + 0.45f * difficulty;
        if (rng.chance(clampf(pSucc, 0.08f, 0.95f))) {
            vec2 kv = f * (slide ? rng.range(5.0f, 9.0f) : rng.range(2.5f, 4.5f)) + vec2(rng.normal(), rng.normal()) * 1.0f;
            ball.owner = -1;
            ball.vel = vec3(kv.x, 0.15f, kv.y);
            ball.lastTouch = p.id; ball.lastTeam = p.team;
            stats[p.team].tackles++; p.ps.tackles++;
            if (ownerId >= 0) pl[ownerId].touchCooldown = 0.4f;
            if (slide && victim >= 0 && vd < 0.7f && rng.chance(0.35f)) { pl[victim].state = S_FALLEN; pl[victim].stT = 0; pl[victim].stDur = 1.0f; pl[victim].proc = P_FALLEN; pl[victim].procT = 0; }
            return;
        }
    }
    // topu alamadı: temas varsa faul olabilir
    if (victim >= 0 && vd < (slide ? 0.9f : 0.7f)) {
        Player& v = pl[victim];
        vec2 vf = dirFromAngle(v.facing);
        bool behind = dot(vf, normalize(v.pos - p.pos)) > 0.4f;
        float pf = slide ? (behind ? 0.85f : 0.45f) : (behind ? 0.35f : 0.09f);
        pf *= 1.1f - 0.4f * p.info->a.tackle;
        if (v.id == ownerId || length(bp - v.pos) < 2.0f) {
            if (rng.chance(pf)) {
                float sev = (slide ? 0.55f : 0.3f) + (behind ? 0.3f : 0.0f) + rng.range(-0.1f, 0.2f);
                dbgFoulSrc[slide ? 1 : 0]++;
                foul(p, v, sev, v.pos);
            }
        }
    }
}

void Match::foul(Player& off, Player& vic, float sev, vec2 at) {
    if (phase != PH_PLAY) return;
    stats[off.team].fouls++; off.ps.fouls++;
    vic.state = S_FALLEN; vic.stT = 0; vic.stDur = 1.4f; vic.proc = P_FALLEN; vic.procT = 0;
    events.push_back({MatchEvent::FOUL, off.team, off.id, sev, (float)minute()});
    // kart
    int vt = vic.team;
    float toGoal = length(at - attackGoal(vt));
    bool lastMan = true;
    for (int i = 1; i < NPL; i++) {
        const Player& q = pl[off.team * NPL + i];
        if (q.id == off.id || q.sentOff) continue;
        if (attX(vt, q.pos) > attX(vt, at)) { lastMan = false; break; }
    }
    bool dogso = lastMan && toGoal < 28.0f && (ball.owner == vic.id || length(xz(ball.pos) - vic.pos) < 2.0f);
    bool red = dogso && rng.chance(0.75f);
    bool yellow = !red && sev > 0.62f && rng.chance(clampf((sev - 0.55f) * 1.6f, 0, 0.9f));
    if (sev > 0.92f && rng.chance(0.25f)) red = true;
    if (yellow) {
        off.yellow++;
        stats[off.team].yellows++;
        events.push_back({MatchEvent::YELLOW, off.team, off.id, 0, (float)minute()});
        timeline.push_back({gameSec, strf("%d' Sarı kart: %s", minute(), off.info->shortName.c_str())});
        if (off.yellow >= 2) red = true;
    }
    if (red) {
        off.sentOff = true;
        stats[off.team].reds++;
        events.push_back({MatchEvent::RED, off.team, off.id, 0, (float)minute()});
        timeline.push_back({gameSec, strf("%d' Kırmızı kart: %s", minute(), off.info->shortName.c_str())});
        if (controlled == off.id) controlled = -1;
        if (ball.owner == off.id) ball.owner = -1;
    }
    float side = (float)dir[vt];
    if (pitch::inPenaltyBox(at, side)) {
        events.push_back({MatchEvent::PENALTY, vt, vic.id, 0, (float)minute()});
        beginRestart(RS_PENALTY, vt, vec2(side * (HL - SPOT_D), 0));
    } else {
        beginRestart(RS_FREEKICK, vt, at);
    }
}

// ---------------- Kurallar ----------------
void Match::goalScored(int team) {
    score[team]++;
    stats[team].goals++;
    int scorer = ball.lastTeam == team ? ball.lastTouch : -1;
    if (scorer < 0 || scorer >= NALL) scorer = -1;
    lastGoalScorer = scorer; lastGoalTeam = team;
    bool own = ball.lastTeam != team && ball.lastTouch >= 0 && ball.lastTouch < NALL;
    if (scorer >= 0 && !own) {
        pl[scorer].ps.goals++;
        if (assistTo == scorer && assistFrom >= 0 && assistFrom != scorer && pl[assistFrom].team == team) pl[assistFrom].ps.assists++;
    }
    assistFrom = assistTo = -1;
    std::string nm = scorer >= 0 ? pl[scorer].info->shortName : (own ? pl[ball.lastTouch].info->shortName + " (k.k.)" : "Gol");
    timeline.push_back({gameSec, strf("%d' GOL %s: %s", minute(), teams[team]->shortName.c_str(), nm.c_str())});
    events.push_back({MatchEvent::GOAL, team, own ? ball.lastTouch : scorer, 0, (float)minute()});
    phase = PH_GOAL; phaseT = 0;
    goalReplayFrames = (int)replay.size();
    excitement = 1.0f;
    if (scorer >= 0) {
        Player& s = pl[scorer];
        s.state = S_CELEBRATE; s.stT = 0; s.proc = P_CELEBRATE; s.procT = 0;
    }
}

void Match::beginRestart(Restart r, int team, vec2 at, bool whistle) {
    if (phase == PH_GOAL || phase == PH_HALFTIME || phase == PH_FULLTIME) return;
    phase = PH_STOPPED; phaseT = 0;
    restart = r; restartTeam = team; restartPos = at;
    if (whistle) events.push_back({MatchEvent::WHISTLE, team, -1, (float)r});
    MatchEvent::Kind k = r == RS_CORNER ? MatchEvent::CORNER : r == RS_THROWIN ? MatchEvent::THROWIN : r == RS_GOALKICK ? MatchEvent::GOALKICK : MatchEvent::WHISTLE;
    if (k != MatchEvent::WHISTLE) events.push_back({k, team, -1, 0, (float)minute()});
    if (r == RS_CORNER) stats[team].corners++;
    offsideTeam = -1;
    for (bool& b : offsideFlag) b = false;
    for (auto& p : pl) { if (p.state == S_KICK || p.state == S_TACKLE || p.state == S_SKILL) { p.state = S_MOVE; } }
}

void Match::airBalls() {
    if (ball.owner >= 0 || ball.pos.y < 0.9f) return;
    for (float tt = 0.12f; tt <= 0.36f; tt += 0.08f) {
        vec3 bp = ball.pos + ball.vel * tt;
        bp.y -= 0.5f * 9.81f * tt * tt;
        if (bp.y < 1.35f || bp.y > 2.75f) continue;
        for (int t = 0; t < 2; t++) {
            int best = -1; float bd = 1.5f;
            for (int i = 0; i < NPL; i++) {
                Player& p = pl[t * NPL + i];
                if (p.sentOff || p.state != S_MOVE || p.touchCooldown > 0) continue;
                if (i == 0 && pitch::inPenaltyBox(p.pos, (float)-dir[t])) continue;
                float d = length(xz(bp) - p.pos);
                if (d < bd) { bd = d; best = p.id; }
            }
            if (best < 0) continue;
            Player& p = pl[best];
            if (ball.lastTouch == p.id) continue;
            KickReq k; k.type = K_HEADER; k.windup = tt;
            vec2 goal = attackGoal(t);
            float x = attX(t, p.pos);
            if (x > pitch::HL - 18 && std::fabs(p.pos.y) < 14) {
                k.target = vec3(goal.x, rng.range(0.2f, 1.4f), rng.range(-2.8f, 2.8f)); k.power = 0.8f;
            } else if (x < -pitch::HL + 30) {
                k.target = vec3(p.pos.x + dir[t] * 25, 0, p.pos.y * 1.2f); k.power = 1.0f;
            } else {
                int r = passTarget(p, dirFromAngle(p.facing), false);
                k.target = r >= 0 ? fromXZ(pl[r].pos) : vec3(p.pos.x + dir[t] * 15, 0, p.pos.y); k.receiver = r; k.power = 0.5f;
            }
            p.state = S_MOVE;
            p.useTarget = true; p.moveTarget = xz(bp); p.moveSpeed = p.maxSpeed();
            requestKick(p, k);
            return;
        }
        return;
    }
}

void Match::checkRules() {
    if (phase != PH_PLAY) return;
    vec3 b = ball.pos;
    // gol
    if (ball.inGoal && std::fabs(b.x) > HL + BALL_R) {
        int side = ball.goalSide;
        int scoringTeam = dir[0] == side ? 0 : 1;
        goalScored(scoringTeam);
        return;
    }
    if (ball.owner >= 0 && pl[ball.owner].state == S_GKHOLD) return;
    // taç
    if (std::fabs(b.z) > HW + BALL_R) {
        int t = ball.lastTeam >= 0 ? 1 - ball.lastTeam : 0;
        beginRestart(RS_THROWIN, t, vec2(clampf(b.x, -HL + 1, HL - 1), signf(b.z) * HW));
        return;
    }
    // aut / korner
    if (std::fabs(b.x) > HL + BALL_R && !ball.inGoal) {
        int side = b.x > 0 ? 1 : -1;
        int defTeam = dir[0] == side ? 1 : 0;   // bu kaleyi savunan takım
        if (ball.lastTeam == defTeam) beginRestart(RS_CORNER, 1 - defTeam, vec2(side * (HL - 0.3f), signf(b.z) * (HW - 0.3f)));
        else beginRestart(RS_GOALKICK, defTeam, vec2(side * (HL - SIX_D), signf(b.z) * 3.5f));
        return;
    }
}

// ---------------- Duran top dizilişi ----------------
void Match::setPiecePositions() {
    vec2 rp = restartPos;
    int at = restartTeam, df = 1 - at;
    for (auto& p : pl) { p.useTarget = true; p.hasFaceTarget = true; p.faceTarget = rp; p.moveSpeed = 4.5f; }
    auto setT = [&](Player& p, vec2 t, float sp = 5.0f) { p.moveTarget = t; p.moveSpeed = sp; p.useTarget = true; };
    // santra: herkes resetPositions'taki yerinde kalır (orta yuvarlağa girilmez, kendi yarı sahası)
    if (restart == RS_KICKOFF) {
        for (auto& p : pl) if (!p.sentOff) { setT(p, p.pos, 3.0f); p.faceTarget = vec2(0, 0); }
        return;
    }
    // genel: şekil konumları
    for (auto& p : pl) if (!p.sentOff) setT(p, shapeTarget(p), 4.0f);
    // atıcıyı seç
    int best = -1; float bd = 1e9f;
    for (int i = (restart == RS_GOALKICK ? 0 : 1); i < NPL; i++) {
        Player& p = pl[at * NPL + i];
        if (p.sentOff) continue;
        if (restart == RS_GOALKICK && i != 0) continue;
        float d = length(p.pos - rp);
        if (restart == RS_PENALTY || restart == RS_FREEKICK) d -= p.info->a.shoot * 15.0f + (restart == RS_FREEKICK ? p.info->a.pass * 8 : 0);
        if (d < bd) { bd = d; best = p.id; }
    }
    taker = best;
    float gs = (float)dir[at];
    if (restart == RS_CORNER) {
        vec2 spots[5] = {vec2(HL - 3.5f, 2.5f), vec2(HL - 6.0f, -2.0f), vec2(HL - 10.5f, 1.0f), vec2(HL - 14.0f, -5.0f), vec2(HL - 16.0f, 8.0f)};
        int k = 0;
        for (int i = 1; i < NPL && k < 5; i++) {
            Player& p = pl[at * NPL + i];
            if (p.sentOff || p.id == taker || p.role == R_CB && i > 3 && k > 3) continue;
            if (p.role == R_FB) continue;
            vec2 s = spots[k++];
            setT(p, vec2(gs * s.x, s.y * signf(rp.y) * 1.0f + rng.normal() * 0.8f));
        }
        // savunma: adam adama
        int m = 0;
        for (int i = 1; i < NPL; i++) {
            Player& d = pl[df * NPL + i];
            if (d.sentOff) continue;
            if (m < 2) { setT(d, vec2(gs * (HL - 0.8f), (m == 0 ? -1 : 1) * 3.2f)); m++; continue; }
            // en yakın saldırana yapış
            vec2 t = shapeTarget(d);
            float best2 = 1e9f;
            for (int j = 1; j < NPL; j++) {
                Player& a = pl[at * NPL + j];
                if (a.sentOff || a.id == taker) continue;
                if (std::fabs(a.moveTarget.x) > HL - 18 && length(a.moveTarget - t) < best2) { best2 = length(a.moveTarget - t); }
            }
            float tx = clampf(t.x, -HL + 3, HL - 3);
            setT(d, vec2(gs * std::max(gs * tx, HL - 14.0f), clampf(t.y, -14, 14)));
        }
        setT(pl[df * NPL], vec2(gs * (HL - 0.6f), 0));
    } else if (restart == RS_PENALTY) {
        for (auto& p : pl) {
            if (p.sentOff || p.id == taker) continue;
            vec2 t = p.pos;
            if (gs * t.x > HL - BOX_D - 1) t.x = gs * (HL - BOX_D - 2.0f - rng.uniform() * 3);
            setT(p, t);
        }
        setT(pl[df * NPL], vec2(gs * (HL - 0.1f), 0));
        pl[df * NPL].hasFaceTarget = true; pl[df * NPL].faceTarget = rp;
    } else if (restart == RS_GOALKICK) {
        for (int i = 1; i < NPL; i++) {
            Player& a = pl[df * NPL + i];
            if (a.sentOff) continue;
            vec2 t = a.moveTarget;
            float g2 = (float)dir[df];
            if (-g2 * t.x > HL - BOX_D - 1) t.x = -g2 * (HL - BOX_D - 2.0f);
            setT(a, t);
        }
    } else if (restart == RS_FREEKICK) {
        vec2 goal = attackGoal(at);
        float dg = length(goal - rp);
        if (dg < 32.0f) {
            // baraj
            vec2 dirToGoal = normalize(goal - rp);
            vec2 wallC = rp + dirToGoal * 9.15f;
            vec2 side = perp(dirToGoal);
            int nWall = dg < 22 ? 4 : 3, w = 0;
            for (int i = 1; i < NPL && w < nWall; i++) {
                Player& d = pl[df * NPL + i];
                if (d.sentOff) continue;
                setT(d, wallC + side * ((w - (nWall - 1) * 0.5f) * 0.62f), 5.5f);
                w++;
            }
            int k = 0;
            for (int i = 1; i < NPL; i++) {
                Player& a = pl[at * NPL + i];
                if (a.sentOff || a.id == taker) continue;
                if (a.role == R_ST || a.role == R_CB || a.role == R_AM) {
                    setT(a, vec2(gs * (HL - 8.0f - (k % 3) * 2.5f), (k - 2) * 3.5f));
                    k++;
                }
            }
        }
    }
    if (taker >= 0) {
        Player& t = pl[taker];
        vec2 goal = attackGoal(at);
        vec2 aim = normalize((restart == RS_THROWIN ? vec2(rp.x, 0) : goal) - rp);
        vec2 stand = rp - aim * (restart == RS_PENALTY ? 1.4f : 0.6f);
        if (restart == RS_THROWIN) stand = vec2(rp.x, rp.y + signf(rp.y) * 0.4f);
        setT(t, stand, 6.0f);
        t.faceTarget = rp + aim * 5.0f;
    }
}

// ---------------- Kullanıcı ----------------
void Match::handleUser(const UserInput* in) {
    if (!in || userTeam < 0) return;
    if (controlled < 0 || pl[controlled].sentOff || pl[controlled].team != userTeam) {
        controlled = nearestToBall(userTeam, true);
        if (controlled < 0) return;
    }
    Player& p = pl[controlled];
    float maxS = p.maxSpeed();
    float runS = maxS * 0.80f;
    vec2 mv = clampLen(in->move, 1.0f);
    p.sprint = in->sprint;
    p.wishVel = mv * (in->sprint ? maxS : runS);
    bool walkingToSpot = phase == PH_SETPIECE && p.id == taker;
    if (!walkingToSpot) { p.hasFaceTarget = false; p.useTarget = false; }
    // yardımlı top alma: pas bu oyuncuya geliyorsa ve kullanıcı yön vermiyorsa topu karşılamaya kendisi koşar
    if (assist && phase == PH_PLAY && passReceiver == p.id && ball.owner < 0 && ball.lastTeam == userTeam && length(mv) < 0.35f) {
        vec2 tgt = receivePoint(p);
        vec2 to = tgt - p.pos;
        float d = length(to);
        float sp = std::min(maxS, std::max(1.5f, d * 2.6f));
        p.wishVel = d > 0.15f ? to / d * sp : vec2();
        p.sprint = d > 4.0f;
        p.hasFaceTarget = true; p.faceTarget = xz(ball.pos);
    }
    bool hasBall = ball.owner == p.id;
    vec2 aimDir = in->hasAim && length(in->aim) > 0.1f ? normalize(in->aim) : (length(mv) > 0.2f ? normalize(mv) : dirFromAngle(p.facing));
    // pas ver ve koş: pası atan oyuncu kaydırılan yöne koşu yapar (artık YZ yönetir)
    if (in->passGo && lastKicker >= 0 && pl[lastKicker].team == userTeam && lastKicker != p.id) {
        Player& q = pl[lastKicker];
        vec2 gd = length(in->goDir) > 0.1f ? normalize(in->goDir) : vec2((float)dir[userTeam], 0);
        q.moveTarget = q.pos + gd * 16.0f; q.moveTarget.x = clampf(q.moveTarget.x, -HL + 2, HL - 2); q.moveTarget.y = clampf(q.moveTarget.y, -HW + 1, HW - 1);
        q.moveSpeed = q.maxSpeed(); q.useTarget = true; q.runT = 2.2f;
    }
    // oyuncu değiştir
    if (in->switchP && !hasBall) {
        int best = -1; float bs = -1e9f;
        vec2 bp = xz(ball.pos);
        for (int i = 1; i < NPL; i++) {
            Player& q = pl[userTeam * NPL + i];
            if (q.sentOff || q.id == controlled) continue;
            float d = length(q.pos - bp);
            float s = -d;
            if (length(mv) > 0.3f) s += dot(normalize(q.pos - p.pos), aimDir) * 8.0f;
            // kaleyle top arasında olana öncelik
            s += (attX(userTeam, bp) - attX(userTeam, q.pos)) > 0 ? 3.0f : 0.0f;
            if (s > bs) { bs = s; best = q.id; }
        }
        if (best >= 0) { controlled = best; autoSwitchCooldown = 1.2f; }
        return;
    }
    if (phase == PH_SETPIECE && taker == p.id && (restart != RS_KICKOFF || true)) {
        // duran topta kullanıcı atıcıysa düğmeler vuruşu tetikler (aşağıda)
        if (!hasBall && length(xz(ball.pos) - p.pos) > 1.2f && restart != RS_THROWIN) return;
    }
    bool canAct = p.state == S_MOVE || p.state == S_SKILL || p.state == S_GKHOLD || (p.state == S_THROWIN && ball.owner == p.id);
    if (!canAct) return;
    bool atBall = hasBall || length(xz(ball.pos) - p.pos) < 1.1f;
    // ani duruş / kaleyi karşına al
    if (in->faceGoal && phase == PH_PLAY && (hasBall || (ball.owner < 0 && length(xz(ball.pos) - p.pos) < 3.0f))) {
        p.vel *= 0.25f;
        p.facing = angleOf(attackGoal(userTeam) - p.pos);
        if (hasBall) ball.vel = vec3(p.vel.x, 0, p.vel.y);
    }
    // top koruma: yavaş ve gövdeyle saklayarak
    if (in->shield && hasBall) { p.wishVel *= 0.35f; p.shieldT = 0.25f; }
    if (atBall && (phase == PH_PLAY || (phase == PH_SETPIECE && taker == p.id))) {
        // ---- hücum ----
        if (in->skill && p.state == S_MOVE && hasBall) {
            p.state = S_SKILL; p.stT = 0; p.stDur = 0.6f; p.skillT = 0.8f;
            vec2 side = perp(aimDir) * (rng.chance(0.5f) ? 1.0f : -1.0f);
            p.vel = normalize(aimDir + side * 0.9f) * std::max(4.0f, length(p.vel));
            if (anim) p.anim.play(*anim, rng.chance(0.5f) ? C_FEINT : C_SPIN, -1, 1.4f);
            return;
        }
        bool isThrow = p.state == S_THROWIN || (phase == PH_SETPIECE && restart == RS_THROWIN);
        bool gkHold = p.state == S_GKHOLD;
        if (in->shootRel && !isThrow && !gkHold) {
            float power = in->finesse ? clampf(0.45f + in->shootHeld * 0.6f, 0.45f, 0.72f) : clampf(0.35f + in->shootHeld * 1.1f, 0.3f, 1.0f);
            vec2 goal = attackGoal(userTeam);
            float side = 0;
            vec2 gdir = normalize(goal - p.pos);
            float lat = cross(gdir, aimDir);  // nişan: köşe seçimi
            side = clampf(-lat * 2.2f, -1, 1);
            if (length(mv) < 0.2f) side = p.pos.y > 0 ? -0.7f : 0.7f;   // uzak direk
            float zAim = clampf(side * (GOAL_HW - (in->finesse ? 0.32f : 0.45f)), -GOAL_HW + 0.3f, GOAL_HW - 0.3f);
            float yAim = in->finesse ? 0.45f + power * 0.7f : 0.35f + power * 1.1f;
            KickReq k; k.type = restart == RS_PENALTY && phase == PH_SETPIECE ? K_PENALTY : K_SHOT;
            k.target = vec3(goal.x, yAim, zAim); k.power = power; k.windup = 0.16f + power * 0.14f;
            k.curl = -side * (in->finesse ? 0.95f : 0.5f * (1.0f - power));
            requestKick(p, k);
            return;
        }
        if (in->passRel || in->throughRel || in->lobRel) {
            bool through = in->throughRel, lob = in->lobRel;
            float held = through ? in->throughHeld : (lob ? in->lobHeld : in->passHeld);
            int rcv = passTarget(p, aimDir, through);
            KickReq k;
            k.receiver = rcv;
            k.power = clampf(held * 1.2f, 0, 1);
            vec2 tp;
            if (rcv >= 0) {
                Player& r = pl[rcv];
                float d = length(r.pos - p.pos);
                float t = d / 16.0f;
                tp = r.pos + r.vel * t;
                if (through) tp += normalize(attackGoal(userTeam) - r.pos) * (3.0f + k.power * 7.0f) + r.vel * 0.3f;
            } else tp = p.pos + aimDir * (12.0f + k.power * 20.0f);
            tp.x = clampf(tp.x, -HL + 0.5f, HL - 0.5f); tp.y = clampf(tp.y, -HW + 0.5f, HW - 0.5f);
            bool cross = lob && std::fabs(p.pos.y) > 16 && attX(userTeam, p.pos) > 20;
            k.type = isThrow ? K_THROW : gkHold ? (lob ? K_GKKICK : K_GKTHROW) : through ? K_THROUGH : (lob ? (cross ? K_CROSS : K_LOB) : K_PASS);
            if (cross && rcv < 0) tp = vec2(dir[userTeam] * (HL - 8), -signf(p.pos.y) * 2.0f);
            k.target = fromXZ(tp);
            k.windup = 0.14f + k.power * 0.1f;
            if (cross) k.curl = signf(p.pos.y) * 0.6f;
            requestKick(p, k);
            return;
        }
    } else if (phase == PH_PLAY && !hasBall && p.team == userTeam) {
        // ---- savunma ----
        vec2 bp = xz(ball.pos);
        if (in->passDown && ball.owner >= 0 && pl[ball.owner].team != userTeam) {
            // pres: rakibe doğru git, kale tarafında kal
            Player& o = pl[ball.owner];
            vec2 goal = goalCenter(userTeam);
            vec2 t = o.pos + normalize(goal - o.pos) * 1.1f;
            vec2 to = t - p.pos;
            float sp = std::min(in->sprint ? maxS : runS, length(to) * 3.0f);
            if (length(mv) < 0.2f) p.wishVel = normalize(to) * sp;
            p.hasFaceTarget = true; p.faceTarget = o.pos;
            if (length(o.pos - p.pos) < 1.4f && p.stT > 0.25f && rng.chance(0.06f)) {
                p.state = S_TACKLE; p.stT = 0; p.stDur = 0.45f; p.proc = P_TACKLE; p.procT = 0;
            }
        }
        if (in->shoulder && ball.owner >= 0 && pl[ball.owner].team != userTeam && length(pl[ball.owner].pos - p.pos) < 2.2f) {
            p.state = S_TACKLE; p.stT = 0; p.stDur = 0.45f; p.proc = P_TACKLE; p.procT = 0;
            p.hasFaceTarget = true; p.faceTarget = pl[ball.owner].pos;
        }
        if (in->passRel && in->passHeld < 0.18f && length(bp - p.pos) < 1.8f) {
            p.state = S_TACKLE; p.stT = 0; p.stDur = 0.45f; p.proc = P_TACKLE; p.procT = 0;
        }
        if (in->shootRel) {
            p.state = S_SLIDE; p.stT = 0; p.stDur = 0.95f; p.proc = P_SLIDE; p.procT = 0;
            vec2 d = length(mv) > 0.2f ? aimDir : dirFromAngle(p.facing);
            p.facing = angleOf(d);
            p.vel = d * std::max(6.0f, length(p.vel) * 1.05f);
        }
        if (in->throughDown) {
            // ikinci adam presi
            int helper = -1; float hd = 1e9f;
            for (int i = 1; i < NPL; i++) {
                Player& q = pl[userTeam * NPL + i];
                if (q.id == controlled || q.sentOff) continue;
                float d = length(q.pos - bp);
                if (d < hd) { hd = d; helper = q.id; }
            }
            if (helper >= 0) { pl[helper].moveTarget = bp; pl[helper].moveSpeed = pl[helper].maxSpeed(); pl[helper].useTarget = true; pl[helper].decisionT = 0.5f; }
        }
    }
}

int Match::passTarget(const Player& p, vec2 aim, bool through) const {
    int best = -1; float bs = -1e9f;
    for (int i = 0; i < NPL; i++) {
        const Player& q = pl[p.team * NPL + i];
        if (q.id == p.id || q.sentOff) continue;
        vec2 d = q.pos - p.pos;
        float dl = length(d);
        if (dl < 2.0f || dl > 55.0f) continue;
        float ang = std::acos(clampf(dot(d / dl, aim), -1, 1));
        bool help = assist && p.team == userTeam;   // yardımda daha geniş arama konisi
        if (ang > (help ? 1.25f : 0.95f)) continue;
        float s = -ang * 22.0f - dl * 0.12f;
        if (through) s += attX(p.team, q.pos) * 0.15f;
        if (i == 0) s -= help ? 9 : 8;   // kaleciye yalnız açıkça geri yönde
        if (s > bs) { bs = s; best = q.id; }
    }
    return best;
}

// ---------------- Ana adım ----------------
void Match::step(const UserInput* in) {
    events.clear();
    phaseT += SIM_DT;
    simTime += SIM_DT;
    if (trainingMode) {   // antrenman: top dışarı çıkınca ya da golden sonra hemen yeniden başla
        if (phase == PH_PLAY) trainIdle = 0;
        else if ((trainIdle += SIM_DT) > (phase == PH_GOAL ? 2.2f : 0.9f)) resetTraining();
    }
    dbgPhaseT[phase] += SIM_DT;
    autoSwitchCooldown -= SIM_DT;
    excitement = std::max(0.0f, excitement - SIM_DT * 0.12f);
    // saat
    if (phase == PH_PLAY || phase == PH_STOPPED || (phase == PH_SETPIECE && restart != RS_KICKOFF)) {   // santrada saat beklemez
        gameSec += SIM_DT * (2700.0f / halfLenReal);
        if (phase == PH_PLAY && ball.owner >= 0) possTime[pl[ball.owner].team] += SIM_DT;   // yalnız topa sahip olunan süre
        float halfEnd = (half == 1 ? 2700.0f : 5400.0f) + addedTime;
        bool safe = phase != PH_PLAY || (std::fabs(ball.pos.x) < HL - 25);
        if (gameSec >= halfEnd && safe && !trainingMode) {
            endHalf();
            return;
        }
    }
    switch (phase) {
    case PH_INTRO:
        if (phaseT > introLen) { phase = PH_KICKOFF; phaseT = 0; }
        break;
    case PH_KICKOFF:
        if (phaseT > 1.2f) {
            events.push_back({MatchEvent::KICKOFF, restartTeam, -1});
            phase = PH_SETPIECE; phaseT = 0; restart = RS_KICKOFF;
            setPiecePositions();
        }
        break;
    case PH_STOPPED:
        ball.vel = ball.vel * std::exp(-3.0f * SIM_DT);
        if (phaseT > 1.1f) {
            ball.pos = vec3(restartPos.x, restart == RS_THROWIN ? 2.0f : BALL_R, restartPos.y);
            ball.vel = vec3(); ball.spin = vec3(); ball.owner = -1; ball.inGoal = false;
            phase = PH_SETPIECE; phaseT = 0;
            setPiecePositions();
        }
        break;
    case PH_GOAL:
        if (phaseT > 1.5f) excitement = 1.0f;
        if (phaseT > 6.0f) {
            int kt = 1 - lastGoalTeam;
            resetPositions(kt);
            phase = PH_KICKOFF; phaseT = 0;
        }
        break;
    case PH_SETPIECE: {
        if (phaseT > 15.0f && phaseT - SIM_DT <= 15.0f && taker >= 0) {
            Player& t = pl[taker];
            LOGI("TAKILDI: restart %d taker %d state %d kickType %d kickDone %d d2target %.2f d2ball %.2f owner %d ball %.1f %.1f %.1f",
                 restart, taker, t.state, t.kick.type, t.kickDone, length(t.pos - t.moveTarget), length(xz(ball.pos) - t.pos), ball.owner, ball.pos.x, ball.pos.y, ball.pos.z);
        }
        if (taker >= 0) {
            Player& t = pl[taker];
            float d = length(t.pos - t.moveTarget);
            bool ready = d < 0.6f || phaseT > 5.0f;
            if (ready && restart == RS_THROWIN && (ball.owner != t.id || t.state != S_THROWIN)) {
                ball.owner = t.id; t.state = S_THROWIN; t.stT = 0; t.proc = P_THROWIN; t.procT = 0; t.throwPhase = 0;
                t.kickDone = false; t.kick.type = K_THROW; t.kick.windup = 1e9f;  // komut bekliyor
            }
            if (ready && restart == RS_GOALKICK) { /* top yerde, kaleci vurur */ }
            bool userTaker = userControls(t.id);
            if (ready && !userTaker && phaseT > 1.6f && t.state != S_KICK && t.state != S_JUMP) aiSetPiece();
            if (ready && userTaker && phaseT > 12.0f) aiSetPiece();
            if (ready && phaseT > 0.5f && restart == RS_KICKOFF && userTaker && phaseT > 8.0f) aiSetPiece();
        }
        break;
    }
    case PH_HALFTIME:
    case PH_FULLTIME:
        break;
    case PH_PLAY:
        break;
    }
    // kullanıcı kontrolündeki oyuncu duran topta atıcı değilse ve atıcı kullanıcı takımındansa, atıcıya geç
    if (phase == PH_SETPIECE && taker >= 0 && userTeam >= 0 && pl[taker].team == userTeam) controlled = taker;
    if (phase == PH_PLAY || phase == PH_SETPIECE) {
        for (int t = 0; t < 2; t++) aiTeam(t);
        handleUser(in);
    }
    stepPlayers(in);
    stepBall(SIM_DT);
    if (phase == PH_PLAY) {
        airBalls();
        ballControl();
        checkRules();
    } else if (phase == PH_SETPIECE) {
        // atıcı topa dokununca oyun başlar (doKick içinde)
        if (restart != RS_THROWIN && ball.owner < 0) {
            ball.pos = vec3(restartPos.x, BALL_R, restartPos.y);
            ball.vel = vec3();
        }
    }
    // otomatik oyuncu değişimi (savunmada)
    if (userTeam >= 0 && phase == PH_PLAY && autoSwitchCooldown <= 0) {
        int own = ball.owner;
        if (own >= 0 && pl[own].team == userTeam) controlled = own;
        else if (own >= 0 || ball.lastTeam != userTeam) {
            int c = controlled;
            vec2 bp = xz(ball.pos) + vec2(ball.vel.x, ball.vel.z) * 0.6f;
            int best = -1; float bs = 1e9f;
            for (int i = 1; i < NPL; i++) {
                Player& q = pl[userTeam * NPL + i];
                if (q.sentOff) continue;
                float d = length(q.pos - bp) - (attX(userTeam, bp) > attX(userTeam, q.pos) ? 2.0f : 0.0f);
                if (d < bs) { bs = d; best = q.id; }
            }
            if (best >= 0 && c >= 0 && best != c) {
                float dc = length(pl[c].pos - bp);
                bool idle = !in || length(in->move) < 0.25f;
                float margin = idle ? 1.0f : 3.0f;
                if (dc > bs + margin && (!in || (!in->passDown && !in->shootDown))) { controlled = best; autoSwitchCooldown = 0.45f; }
            } else if (c < 0) controlled = best;
        }
    }
    recordReplay();
}

void Match::endHalf() {
    events.push_back({MatchEvent::WHISTLE, -1, -1, 99});
    if (half == 1) {
        events.push_back({MatchEvent::HALFTIME, -1, -1});
        phase = PH_HALFTIME; phaseT = 0;
        half = 2;
        gameSec = 2700.0f;
        addedTime = (float)rng.irange(90, 300);
        dir[0] = -dir[0]; dir[1] = -dir[1];
        for (auto& p : pl) p.stamina = std::min(1.0f, p.stamina + 0.35f);
        resetPositions(1);
    } else {
        events.push_back({MatchEvent::FULLTIME, -1, -1});
        phase = PH_FULLTIME; phaseT = 0;
    }
    float tot = possTime[0] + possTime[1];
    if (tot > 0) { stats[0].possession = possTime[0] / tot; stats[1].possession = possTime[1] / tot; }
}

void Match::stepPlayers(const UserInput*) {
    for (auto& p : pl) {
        if (p.sentOff) {
            // sahadan çıkış
            p.useTarget = true; p.moveTarget = vec2(p.pos.x, signf(p.pos.y + 0.01f) * (HW + 6)); p.moveSpeed = 2.0f;
            p.state = S_MOVE; movePlayer(p, SIM_DT);
            updateAnimation(p, SIM_DT);
            continue;
        }
        p.stT += SIM_DT;
        p.procT += SIM_DT;
        p.touchCooldown -= SIM_DT;
        p.skillT -= SIM_DT;
        p.shieldT -= SIM_DT;
        switch (p.state) {
        case S_KICK:
            if (!p.kickDone && p.stT >= p.kick.windup) doKick(p);
            if (p.stT > p.stDur) { p.state = S_MOVE; p.hasFaceTarget = false; }
            break;
        case S_JUMP:
            p.proc = P_HEADER;
            p.y = std::max(0.0f, std::sin(clampf(p.stT / 0.7f, 0, 1) * PI) * 0.45f);
            if (!p.kickDone && p.stT >= 0.3f) doKick(p);
            if (p.stT > p.stDur) { p.state = S_MOVE; p.proc = P_NONE; p.y = 0; p.hasFaceTarget = false; }
            break;
        case S_THROWIN:
            p.proc = P_THROWIN;
            if (!p.kickDone && p.kick.type == K_THROW && p.kick.windup < 100) p.throwPhase = saturate(p.stT / 0.6f);
            if (p.kick.type == K_THROW && !p.kickDone && p.stT >= p.kick.windup && ball.owner == p.id) doKick(p);
            if (p.kickDone && p.stT > 0.9f) { p.state = S_MOVE; p.proc = P_NONE; }
            break;
        case S_TACKLE:
            if (p.stT >= 0.16f && p.stT - SIM_DT < 0.16f) resolveTackle(p, false);
            if (p.stT > p.stDur) { p.state = S_MOVE; p.proc = P_NONE; }
            break;
        case S_SLIDE:
            if (p.stT > 0.1f && p.stT < 0.55f && !p.kickDone) {
                // kayma boyunca topa ya da rakibe temas kontrolü
                vec2 f = dirFromAngle(p.facing);
                vec2 foot = p.pos + f * 0.95f;
                bool near = length(xz(ball.pos) - foot) < 0.85f;
                bool touchOpp = false;
                for (int i = 0; i < NPL; i++) {
                    Player& q = pl[(1 - p.team) * NPL + i];
                    if (!q.sentOff && length(q.pos - foot) < 0.6f) touchOpp = true;
                }
                if (near || touchOpp) { resolveTackle(p, true); p.kickDone = true; }
            }
            if (p.stT > p.stDur) { p.state = S_RECOVER; p.stT = 0; p.stDur = 0.45f; p.proc = P_NONE; p.kickDone = false; }
            break;
        case S_FALLEN:
            if (p.stT > p.stDur) { p.state = S_RECOVER; p.stT = 0; p.stDur = 0.5f; p.proc = P_NONE; }
            break;
        case S_RECOVER:
            if (p.stT > p.stDur) p.state = S_MOVE;
            break;
        case S_SKILL:
            if (p.stT > p.stDur) p.state = S_MOVE;
            break;
        case S_GKHOLD:
            p.proc = P_GK_HOLD;
            if (ball.owner != p.id) { p.state = S_MOVE; p.proc = P_NONE; }
            break;
        case S_CELEBRATE:
            p.proc = P_CELEBRATE;
            if (phase != PH_GOAL) { p.state = S_MOVE; p.proc = P_NONE; }
            break;
        default: break;
        }
        if (p.state == S_MOVE && p.proc != P_NONE && p.proc != P_GK_READY && p.proc != P_GK_SET) p.proc = P_NONE;
        if (p.idx == 0 && (phase == PH_PLAY || phase == PH_SETPIECE)) stepGK(p);
        movePlayer(p, SIM_DT);
    }
    // çarpışmalar
    for (int i = 0; i < NALL; i++)
        for (int j = i + 1; j < NALL; j++) {
            Player& a = pl[i]; Player& b = pl[j];
            if (a.sentOff || b.sentOff) continue;
            vec2 d = b.pos - a.pos;
            float l = length(d);
            if (l < 0.68f && l > 1e-4f) {
                vec2 n = d / l;
                float push = (0.68f - l) * 0.5f;
                a.pos -= n * push; b.pos += n * push;
                float va = dot(a.vel, n), vb = dot(b.vel, n);
                if (va - vb > 0) {
                    float sa = 0.5f + 0.5f * (b.info->a.strength - a.info->a.strength);
                    a.vel -= n * (va - vb) * clampf(sa, 0.2f, 0.8f) * 0.6f;
                    b.vel += n * (va - vb) * clampf(1 - sa, 0.2f, 0.8f) * 0.6f;
                }
            }
        }
    for (auto& p : pl) updateAnimation(p, SIM_DT);
}

void Match::recordReplay() {
    replayAcc += SIM_DT;
    if (replayAcc < 1.0f / 30.0f) return;
    replayAcc -= 1.0f / 30.0f;
    if (phase == PH_GOAL && phaseT > 2.5f) return;  // gol sonrası kaydı dondur
    ReplayFrame f;
    for (int i = 0; i < NALL; i++) {
        f.pos[i] = pl[i].pos; f.facing[i] = pl[i].facing; f.y[i] = pl[i].y; f.root[i] = pl[i].pose.root;
        for (int b = 0; b < NBONES; b++) {
            const quat& q = pl[i].pose.q[b];
            f.q[i][b][0] = (int16_t)(q.x * 32767); f.q[i][b][1] = (int16_t)(q.y * 32767);
            f.q[i][b][2] = (int16_t)(q.z * 32767); f.q[i][b][3] = (int16_t)(q.w * 32767);
        }
    }
    f.ball = ball.pos; f.ballRot = ball.rot;
    f.ripple[0] = ripple[0]; f.ripple[1] = ripple[1]; f.rippleT[0] = rippleT[0]; f.rippleT[1] = rippleT[1];
    replay.push_back(f);
    while (replay.size() > 30 * 12) replay.pop_front();
}
