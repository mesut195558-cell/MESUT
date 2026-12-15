// Takım ve oyuncu yapay zekâsı: diziliş, pres, markaj, destek koşuları, pas/şut/çalım kararları, kaleci, duran toplar
#include "match.h"

using namespace pitch;

namespace {
// Takıma göre tehdit (xT benzeri): kendi kale -HL, rakip kale +HL koordinatında
float threat(float x, float z) {
    float dx = HL - x;
    float t = std::exp(-dx / 16.0f) * (1.0f - std::min(1.0f, std::fabs(z) / 42.0f));
    if (dx < 18 && std::fabs(z) < 20) t += 0.15f * (1 - dx / 18.0f);
    return t;
}
float xg(float x, float z) {  // takım koordinatında şut beklenen gol
    vec2 g(HL, 0);
    vec2 p(x, z);
    float d = length(g - p);
    vec2 a = vec2(HL, -GOAL_HW) - p, b = vec2(HL, GOAL_HW) - p;
    float ang = std::fabs(std::atan2(cross(a, b), dot(a, b)));
    return clampf(1.05f * ang * std::exp(-d / 30.0f) - 0.02f, 0.0f, 0.75f);
}
}  // namespace

vec2 Match::shapeTarget(const Player& p) const {
    int t = p.team;
    const Slot& s = slots[t][p.idx];
    vec2 bp = xz(ball.pos);
    float bx = attX(t, bp), bz = bp.y * dir[t];
    bool att = possTeam == t;
    float men = mentality[t];
    float line = att ? clampf(bx - 30.0f + men * 8.0f, -38.0f, 6.0f + men * 6.0f) : clampf(bx - 20.0f + men * 9.0f, -40.0f, -8.0f + men * 8.0f);
    float depth = (att ? 44.0f : 32.0f) + std::min(0.0f, men) * 7.0f;
    float width = att ? 31.0f : 23.0f;
    float shift = bz * (att ? 0.22f : 0.42f);
    vec2 l;
    if (p.idx == 0) return goalCenter(t) + vec2(dir[t] * 4.0f, 0);
    l.x = line + s.x * depth;
    l.y = s.z * width + shift;
    if (att && (p.role == R_ST || p.role == R_WG || p.role == R_AM)) {
        float off = secondLastDefenderX(1 - t) + lineReadErr(p);
        l.x = std::min(l.x, std::max(off - 0.5f, bx - 2.0f));
    }
    // kanat bekleri hücumda bindirir
    if (att && p.role == R_FB && bx > 5 && signf(bz) == signf(s.z)) l.x += 10.0f;
    l.x = clampf(l.x, -HL + 3, HL - 2);
    l.y = clampf(l.y, -HW + 1.5f, HW - 1.5f);
    return vec2(l.x * dir[t], l.y * dir[t]);
}

// Topun gelecekteki konumu (yer sürtünmesiyle kaba tahmin)
static vec2 ballAt(const Ball& b, float t) {
    vec2 p = xz(b.pos), v(b.vel.x, b.vel.z);
    float s = length(v);
    if (s < 0.05f) return p;
    float dec = 0.55f + 0.0135f * s * s * 0.5f;
    float tStop = s / dec;
    float tt = std::min(t, tStop);
    float dist = s * tt - 0.5f * dec * tt * tt;
    return p + v / s * dist;
}

static float timeToReach(const Player& p, vec2 target) {
    float d = length(target - p.pos);
    float sp = p.maxSpeed();
    float cur = dot(p.vel, normalize(target - p.pos + vec2(1e-4f, 0)));
    return 0.15f + std::max(0.0f, d - 0.6f) / sp + (sp - std::max(0.0f, cur)) / 7.0f * 0.5f;
}

void Match::aiTeam(int t) {
    // serbest topta en kısa sürede ulaşacak oyuncu kovalar
    int owner = ball.owner;
    bool loose = owner < 0;
    int chaser = -1; float bestT = 1e9f; vec2 chasePt;
    if (loose && phase == PH_PLAY) {
        for (int i = 1; i < NPL; i++) {
            Player& p = pl[t * NPL + i];
            if (p.sentOff || p.state != S_MOVE) continue;
            for (float tt = 0.0f; tt <= 3.0f; tt += 0.15f) {
                vec2 bp = ballAt(ball, tt);
                if (timeToReach(p, bp) <= tt + 0.05f || tt >= 3.0f) {
                    if (tt < bestT) { bestT = tt; chaser = p.id; chasePt = bp; }
                    break;
                }
            }
        }
    }
    // rakipte top: pres ve kapatma
    int presser = -1, cover = -1;
    if (!loose && pl[owner].team != t) {
        vec2 op = pl[owner].pos;
        float b1 = 1e9f, b2 = 1e9f;
        for (int i = 1; i < NPL; i++) {
            Player& p = pl[t * NPL + i];
            if (p.sentOff) continue;
            float d = length(p.pos - op) + (attX(t, p.pos) > attX(t, op) ? 4.0f : 0.0f);
            if (d < b1) { b2 = b1; cover = presser; b1 = d; presser = p.id; }
            else if (d < b2) { b2 = d; cover = p.id; }
        }
    }
    for (int i = 0; i < NPL; i++) {
        Player& p = pl[t * NPL + i];
        if (p.sentOff || userControls(p.id)) continue;
        if (phase == PH_SETPIECE) continue;  // duran topta konumlar setPiecePositions'tan
        p.decisionT -= SIM_DT;
        p.runT -= SIM_DT;
        if (i == 0) { aiGoalkeeper(p); continue; }
        if (p.state != S_MOVE) continue;
        if (owner == p.id) { aiCarrier(p); continue; }
        p.useTarget = true;
        p.hasFaceTarget = true;
        p.faceTarget = xz(ball.pos);
        if (p.id == chaser) {
            p.moveTarget = chasePt;
            p.moveSpeed = p.maxSpeed();
            p.hasFaceTarget = false;
            continue;
        }
        if (passReceiver == p.id && loose && ball.lastTeam == t) {
            p.moveTarget = receivePoint(p);
            p.moveSpeed = p.maxSpeed() * 0.95f;
            continue;
        }
        if (p.decisionT > 0 && p.id != presser) continue;
        p.decisionT = rng.range(0.18f, 0.4f);
        aiPlayer(p);
        if (p.id == presser) {
            Player& o = pl[owner];
            vec2 goal = goalCenter(t);
            float dd = length(o.pos - p.pos);
            vec2 tgt = o.pos + normalize(goal - o.pos) * (dd > 4 ? 0.0f : 1.2f) + o.vel * 0.25f;
            p.moveTarget = tgt;
            float aggr = (0.75f + 0.25f * (userTeam >= 0 && t != userTeam ? difficulty : 0.6f)) * (1.0f + 0.3f * mentality[t]);
            p.moveSpeed = (dd > 5 ? p.maxSpeed() : p.maxSpeed() * 0.7f) * aggr;
            float exposed = saturate((length(xz(ball.pos) - o.pos) - 0.45f) / 0.5f);
            bool front = dot(dirFromAngle(o.facing), normalize(p.pos - o.pos)) > -0.2f;
            if (dd < 1.5f && p.decisionT <= 0.4f) {
                float tend = (front ? 0.05f + 0.25f * exposed : 0.015f) * (0.6f + 0.6f * p.info->a.tackle);
                if (userTeam >= 0 && t != userTeam) tend *= 0.6f + 0.8f * difficulty;
                if (rng.chance(tend)) { p.state = S_TACKLE; p.stT = 0; p.stDur = 0.45f; p.proc = P_TACKLE; p.procT = 0; }
                else if (dd < 1.3f && front && rng.chance(0.012f)) {
                    p.state = S_SLIDE; p.stT = 0; p.stDur = 0.9f; p.proc = P_SLIDE; p.procT = 0; p.kickDone = false;
                    p.facing = angleOf(o.pos + o.vel * 0.3f - p.pos);
                    p.vel = dirFromAngle(p.facing) * std::max(5.5f, length(p.vel));
                }
            }
        } else if (p.id == cover) {
            Player& o = pl[owner];
            vec2 goal = goalCenter(t);
            p.moveTarget = o.pos + normalize(goal - o.pos) * std::max(2.5f, 7.0f - 9.0f * std::max(0.0f, mentality[t]));   // güçlü takım çift baskı
            p.moveSpeed = p.maxSpeed() * (0.8f + 0.2f * std::max(0.0f, mentality[t]));
        }
    }
}

void Match::aiPlayer(Player& p) {
    int t = p.team;
    vec2 base = shapeTarget(p);
    bool att = possTeam == t && ball.owner >= 0 && pl[ball.owner].team == t;
    vec2 bp = xz(ball.pos);
    if (phase == PH_GOAL) {
        if (lastGoalTeam == t && lastGoalScorer >= 0) { p.moveTarget = pl[lastGoalScorer].pos; p.moveSpeed = 6; }
        else { p.moveTarget = base * 0.6f; p.moveSpeed = 2; }
        return;
    }
    if (!att) p.runT = 0;
    if (att && p.runT > 0 && attX(t, p.pos) < HL - 12.0f) return;   // başlamış koşuyu sürdür
    if (att) {
        // destek: şekil konumu çevresinde açık ve pas hattı temiz nokta ara
        const Player& c = pl[ball.owner];
        vec2 best = base; float bs = -1e9f;
        for (int k = 0; k < 9; k++) {
            vec2 cand = base + (k == 0 ? vec2() : dirFromAngle(k * TAU / 8 + rng.range(-0.2f, 0.2f)) * rng.range(3.0f, 8.0f));
            cand.x = clampf(cand.x, -HL + 2, HL - 2); cand.y = clampf(cand.y, -HW + 1, HW - 1);
            float open = 1e9f, lane = 1e9f;
            vec2 ab = cand - c.pos; float ab2 = std::max(1.0f, dot(ab, ab));
            for (int i = 0; i < NPL; i++) {
                const Player& o = pl[(1 - t) * NPL + i];
                if (o.sentOff) continue;
                open = std::min(open, length(o.pos - cand));
                float tt = clampf(dot(o.pos - c.pos, ab) / ab2, 0.1f, 0.95f);
                lane = std::min(lane, length(o.pos - (c.pos + ab * tt)));
            }
            float dC = length(ab);
            float s = std::min(open, 8.0f) * 0.35f + std::min(lane, 5.0f) * 0.5f - length(cand - base) * 0.12f + attX(t, cand) * 0.02f;
            if (dC < 6 || dC > 35) s -= 2.0f;
            float off = secondLastDefenderX(1 - t) + lineReadErr(p);
            if (attX(t, cand) > off - 0.3f && attX(t, cand) > attX(t, bp)) s -= 4.0f;  // ofsayt
            if (s > bs) { bs = s; best = cand; }
        }
        // forvet derin koşusu
        if ((p.role == R_ST || p.role == R_WG || p.role == R_AM) && rng.chance(0.25f)) {
            dbgRunTry++;
            float off = secondLastDefenderX(1 - t);
            float myx = attX(t, p.pos) - lineReadErr(p);   // koşu zamanlaması algıya bağlı
            vec2 cf = dirFromAngle(c.facing) * (float)dir[t];
            if (myx < off - 0.2f && myx > off - 12.0f && cf.x > -0.5f && attX(t, c.pos) > -32 && attX(t, c.pos) < off - 4.0f) {
                float zl = p.pos.y * dir[t];
                best = vec2(std::min(off + 10.0f, HL - 8.0f) * dir[t], clampf(zl * 0.6f, -20, 20) * dir[t]);
                p.moveSpeed = p.maxSpeed();
                p.moveTarget = best;
                p.runT = 1.4f + rng.range(0.0f, 0.6f);
                dbgRuns++;
                return;
            }
        }
        p.moveTarget = best;
        p.moveSpeed = length(best - p.pos) > 6 ? p.maxSpeed() * 0.78f : 3.0f;
    } else {
        // savunma: bölgesel adam markajı
        vec2 goal = goalCenter(t);
        int mark = -1; float md = 1e9f;
        for (int i = 1; i < NPL; i++) {
            const Player& o = pl[(1 - t) * NPL + i];
            if (o.sentOff) continue;
            float d = length(o.pos - base);
            float danger = attX(1 - t, o.pos) * 0.05f;
            if (d < 11.0f && d - danger < md) { md = d - danger; mark = o.id; }
        }
        vec2 tgt = base;
        if (mark >= 0) {
            const Player& o = pl[mark];
            vec2 m = o.pos + normalize(goal - o.pos) * 1.6f + normalize(bp - o.pos) * 0.8f;
            float w = (p.role == R_CB || p.role == R_FB) ? 0.55f : 0.65f;
            tgt = lerp(base, m, w);
        }
        // savunma hattı hizası
        if (p.role == R_CB || p.role == R_FB) {
            float lineX = attX(t, base);
            float x = attX(t, tgt);
            if (x > lineX + 1.0f) tgt = vec2(lineX * dir[t], tgt.y);
        }
        // geri koşu: top savunmanın arkasındaysa
        if (attX(t, bp) < attX(t, p.pos) - 3) { tgt = lerp(tgt, goal, 0.35f); p.moveSpeed = p.maxSpeed(); }
        else p.moveSpeed = length(tgt - p.pos) > 5 ? p.maxSpeed() * 0.85f : 4.0f;
        p.moveTarget = tgt;
    }
}

void Match::aiCarrier(Player& p) {
    int t = p.team;
    p.hasFaceTarget = false;
    if (p.decisionT > 0) return;
    float pressDist = 1e9f;
    for (int i = 0; i < NPL; i++) {
        const Player& o = pl[(1 - t) * NPL + i];
        if (!o.sentOff) pressDist = std::min(pressDist, length(o.pos - p.pos));
    }
    bool userTeamAI = (userTeam == t);
    float skill = userTeam >= 0 && !userTeamAI ? 0.55f + 0.45f * difficulty : 0.8f;
    float dq = 0.5f * (p.info->a.vision + p.info->a.composure);   // karar kalitesi
    float noiseK = (0.012f + 0.20f * (1 - dq) * (1 - dq)) * (1.5f - skill) * 1.4f;
    p.decisionT = (pressDist < 3.0f ? 0.12f : 0.25f) + rng.range(0.0f, 0.15f) + (1 - skill) * 0.2f + (1 - dq) * 0.15f;
    float x = attX(t, p.pos), z = p.pos.y * dir[t];
    // ---- seçenekler ----
    float bestS = -1e9f; int action = 0; KickReq bestK; vec2 dribDir;
    // şut
    float xgv = xg(x, z);
    float pressF = saturate(1.0f - pressDist / 4.0f);
    {
        const Player& oppGk = pl[(1 - t) * NPL];
        float s = xgv * 6.0f - 0.05f - pressF * 0.04f + 0.05f * p.info->a.shoot + 0.08f * std::max(0.0f, mentality[t]) + 0.12f * (0.8f - oppGk.info->a.gk);
        if (x > HL - 35 && s > bestS) {
            const Player& gk = pl[(1 - t) * NPL];
            float gz = gk.pos.y * dir[t];
            float side = gz > 0.4f ? -1.0f : (gz < -0.4f ? 1.0f : (rng.chance(0.5f) ? 1.0f : -1.0f));
            float d = length(attackGoal(t) - p.pos);
            KickReq k; k.type = K_SHOT;
            float zAim = side * (GOAL_HW - 0.5f - rng.uniform() * 0.6f);
            k.target = vec3(dir[t] * HL, rng.range(0.2f, 1.6f), zAim * dir[t]);
            k.power = clampf(0.55f + d / 50.0f + rng.range(0.0f, 0.2f), 0.5f, 0.95f);
            k.windup = 0.22f;
            k.curl = d > 18 ? -side * dir[t] * 0.5f : 0;
            bestS = s; action = 1; bestK = k;
        }
    }
    // paslar
    for (int i = 0; i < NPL; i++) {
        const Player& q = pl[t * NPL + i];
        if (q.id == p.id || q.sentOff) continue;
        for (int th = 0; th < 2; th++) {
            bool through = th == 1;
            if (through && !(q.role == R_ST || q.role == R_WG || q.role == R_AM || q.role == R_CM)) continue;
            vec2 tp = q.pos + q.vel * 0.35f;
            if (through) {
                if (length(q.vel) < 3.5f) continue;
                vec2 run = normalize(q.vel);
                if (run.x * dir[t] < 0.4f) continue;
                tp += run * 6.0f;
            }
            tp.x = clampf(tp.x, -HL + 1, HL - 1); tp.y = clampf(tp.y, -HW + 1, HW - 1);
            float d = length(tp - p.pos);
            if (d < 4 || d > 48) continue;
            bool longBall = d > 32;
            float v0 = longBall ? 20.0f : groundPassSpeed(d, through ? 8.0f : 10.0f);
            float vAvg = (v0 + (through ? 8.0f : 10.0f)) * 0.5f;
            float danger = 0;
            float recvPress = 1e9f;
            for (int j = 0; j < NPL; j++) {
                const Player& o = pl[(1 - t) * NPL + j];
                if (o.sentOff) continue;
                recvPress = std::min(recvPress, length(o.pos - tp));
                if (longBall) continue;
                for (float s = 3.0f; s < d; s += 2.5f) {
                    vec2 pt = p.pos + (tp - p.pos) * (s / d);
                    float tb = s / vAvg;
                    float to = (length(o.pos - pt) - 0.9f) / 6.5f + 0.36f;
                    danger = std::max(danger, 1.0f / (1.0f + std::exp(-(tb - to) * 6.0f)));
                }
            }
            if (longBall) danger = 0.35f + saturate(1 - recvPress / 5.0f) * 0.4f;
            danger *= 0.5f + 0.5f * dq;   // zayıf oyuncu pas yolundaki tehlikeyi küçümser
            float pS = (1 - danger) * (1 - 0.4f * saturate(1 - recvPress / 5.0f)) * (0.75f + 0.25f * p.info->a.pass);
            float tx = attX(t, tp), tz = tp.y * dir[t];
            // pasör alıcının ofsayt durumunu kendi algısıyla değerlendirir (yanılırsa ofsayt çalınır)
            float offP = secondLastDefenderX(1 - t) + 0.3f + lineReadErr(p) * 0.7f;
            if (!through && tx > offP) pS *= 0.3f;
            if (through && attX(t, q.pos) > offP - 0.1f) pS *= 0.25f;
            float val = threat(tx, tz) - threat(x, z) * 0.6f + 0.10f + (through ? 0.05f : 0.0f) + saturate(1 - recvPress / 6.0f) * -0.03f;
            // savunma arkasına atılan top: koşucu çizgiye yakınsa oyun kurucu koşuyu görür
            if (through && tx > offP && attX(t, q.pos) > offP - 7.0f) { val += 0.10f + 0.08f * p.info->a.vision; dbgRunCand++; }
            if (i == 0) val -= 0.12f;
            float men = std::max(0.0f, mentality[t]);   // üstün takım daha cesur, ileri oynar
            val += 0.03f * men * clampf((tx - x) / 20.0f, -0.5f, 1.0f);
            float lossCost = (0.15f + threat(-tx, -tz) * 0.6f) * (1.0f - 0.1f * men);
            float s = pS * val - (1 - pS) * lossCost;
            s += rng.normal() * noiseK;
            if (s > bestS) {
                bestS = s; action = 2;
                KickReq k; k.type = through ? K_THROUGH : (longBall ? K_LOB : K_PASS);
                k.target = fromXZ(tp); k.receiver = q.id; k.power = clampf(d / 40.0f, 0.1f, 0.9f); k.windup = 0.17f;
                bestK = k;
            }
        }
    }
    // orta
    if (x > HL - 28 && std::fabs(z) > 14) {
        int inBox = 0;
        for (int i = 1; i < NPL; i++) {
            const Player& q = pl[t * NPL + i];
            if (!q.sentOff && q.id != p.id && attX(t, q.pos) > HL - 18 && std::fabs(q.pos.y) < 14) inBox++;
        }
        float s = 0.05f + inBox * 0.06f;
        if (s > bestS && inBox > 0) {
            bestS = s; action = 3;
            KickReq k; k.type = K_CROSS;
            float tz2 = rng.range(-6.0f, 4.0f) * signf(-z);
            k.target = vec3(dir[t] * (HL - rng.range(6.0f, 11.0f)), 0, tz2 * dir[t]);
            k.power = 0.6f; k.windup = 0.22f; k.curl = signf(z) * dir[t] * 0.6f;
            bestK = k;
        }
    }
    // uzaklaştır: kendi ceza sahasında baskı altında
    if (x < -HL + 20 && pressF > 0.4f) {
        float s = 0.12f;
        if (s > bestS) {
            bestS = s; action = 4;
            KickReq k; k.type = K_CLEAR;
            k.target = vec3(p.pos.x + dir[t] * 40, 0, p.pos.y * 0.6f + rng.range(-10.0f, 10.0f));
            k.power = 0.9f; k.windup = 0.2f;
            bestK = k;
        }
    }
    // çalım/sürme
    {
        float bestD = -1e9f; vec2 bd;
        for (int k = 0; k < 10; k++) {
            float ang = k * TAU / 10;
            vec2 d = dirFromAngle(ang);
            vec2 a = p.pos + d * 4.0f, b = p.pos + d * 8.0f;
            if (std::fabs(b.x) > HL - 1 || std::fabs(b.y) > HW - 1.5f) continue;
            float space = 1e9f;
            for (int j = 0; j < NPL; j++) {
                const Player& o = pl[(1 - t) * NPL + j];
                if (o.sentOff) continue;
                space = std::min(space, std::min(length(o.pos - a), length(o.pos - b) + 1.5f));
            }
            float gain = threat(attX(t, b), b.y * dir[t]) - threat(x, z);
            float s = gain * 1.2f + std::min(space, 7.0f) * 0.02f - (space < 2.0f ? 0.3f : 0.0f) + 0.02f;
            if (s > bestD) { bestD = s; bd = d; }
        }
        float s = bestD * (0.7f + 0.5f * p.info->a.dribble) * (1.0f + 0.2f * std::max(0.0f, mentality[t])) - std::max(0.0f, ball.ownerTime - 1.0f) * 0.08f;
        if (s > bestS || ball.ownerTime < 0.3f) { bestS = s; action = 5; dribDir = bd; }
    }
    if (action == 5 || action == 0) {
        p.useTarget = true;
        p.moveTarget = p.pos + dribDir * 6.0f;
        float space = pressDist;
        p.moveSpeed = space > 6 ? p.maxSpeed() : (space > 3 ? p.maxSpeed() * 0.75f : 3.5f);
        // baskı altında yetenekli oyuncu çalım atar
        if (pressDist < 2.2f && rng.chance(0.08f * p.info->a.dribble) && p.state == S_MOVE) {
            p.state = S_SKILL; p.stT = 0; p.stDur = 0.55f; p.skillT = 0.7f;
            if (anim) p.anim.play(*anim, rng.chance(0.5f) ? C_FEINT : C_SPIN, -1, 1.4f);
        }
    } else {
        requestKick(p, bestK);
    }
}

void Match::aiGoalkeeper(Player& gk) {
    int t = gk.team;
    vec2 goal = goalCenter(t);
    vec2 bp = xz(ball.pos);
    float sdir = (float)-dir[t];
    if (gk.state == S_GKHOLD) {
        gk.useTarget = false;
        if (gk.stT > 1.6f + rng.uniform() * 0.4f && ball.owner == gk.id) {
            // dağıtım
            int best = -1; float bs = -1e9f;
            for (int i = 1; i < NPL; i++) {
                const Player& q = pl[t * NPL + i];
                if (q.sentOff) continue;
                float open = 1e9f;
                for (int j = 0; j < NPL; j++) { const Player& o = pl[(1 - t) * NPL + j]; if (!o.sentOff) open = std::min(open, length(o.pos - q.pos)); }
                float d = length(q.pos - gk.pos);
                float s = std::min(open, 10.0f) - std::fabs(d - 22.0f) * 0.15f;
                if (s > bs) { bs = s; best = q.id; }
            }
            KickReq k;
            if (best >= 0 && bs > 4.5f) { k.type = K_GKTHROW; k.target = fromXZ(pl[best].pos); k.receiver = best; }
            else { k.type = K_GKKICK; k.target = vec3(dir[t] * 12.0f, 0, rng.range(-15.0f, 15.0f)); }
            k.power = 0.7f;
            gk.state = S_MOVE;
            gk.kickDone = false;
            requestKick(gk, k);
            gk.state = S_KICK;
            gk.proc = P_NONE;
        }
        return;
    }
    if (gk.state != S_MOVE) return;
    gk.hasFaceTarget = true; gk.faceTarget = bp;
    gk.useTarget = true;
    // kale tarafında çember konumu
    float db = length(bp - goal);
    float out = clampf(db * 0.11f, 0.6f, 5.5f);
    if (attX(t, bp) > 0) out = clampf(4.0f + attX(t, bp) * 0.12f, 4.0f, 11.0f);
    vec2 tgt = goal + normalize(bp - goal + vec2(sdir * -0.1f, 0)) * out;
    tgt.y = clampf(tgt.y, -GOAL_HW + 0.4f, GOAL_HW - 0.4f);
    if (attX(t, bp) > 0) tgt.y = clampf(bp.y * 0.15f, -8, 8);
    gk.moveTarget = tgt;
    gk.moveSpeed = 4.5f;
    gk.proc = db < 30 ? P_GK_READY : P_NONE;
    // geri pas: kaleci topu karşılamaya gider (ceza sahası dışında da)
    if (ball.owner < 0 && passReceiver == gk.id && ball.lastTeam == t) {
        gk.moveTarget = receivePoint(gk);
        gk.moveSpeed = gk.maxSpeed();
        gk.hasFaceTarget = true; gk.faceTarget = bp;
        gk.proc = P_NONE;
        return;
    }
    // kendi ceza sahasında serbest topu al
    if (ball.owner < 0 && pitch::inPenaltyBox(bp, sdir)) {
        bool backPass = ball.lastTeam == t && ball.lastTouch != gk.id && lastKicker == ball.lastTouch;
        float myT = timeToReach(gk, ballAt(ball, 0.6f));
        bool closest = true;
        for (int i = 0; i < NPL; i++) {
            const Player& o = pl[(1 - t) * NPL + i];
            if (!o.sentOff && length(o.pos - bp) < length(gk.pos - bp) * 0.8f) closest = false;
        }
        if (closest && myT < 1.8f) {
            gk.moveTarget = ballAt(ball, 0.35f);
            gk.moveSpeed = gk.maxSpeed();
            gk.proc = P_NONE;
            float d = length(bp - gk.pos);
            if (d < 1.0f && ball.pos.y < 2.6f && !backPass && ball.lastTouch != gk.id) {
                ball.owner = gk.id; ball.vel = vec3(); ball.lastTouch = gk.id; ball.lastTeam = t;
                possTeam = t;
                gk.state = S_GKHOLD; gk.stT = 0; gk.proc = P_GK_HOLD;
                if (offsideTeam != t) { offsideTeam = -1; for (bool& b : offsideFlag) b = false; }
            }
        }
    }
}

void Match::aiSetPiece() {
    if (taker < 0) return;
    Player& p = pl[taker];
    int t = p.team;
    vec2 goal = attackGoal(t);
    KickReq k;
    // en uygun kısa pas
    auto nearestMate = [&](bool forward) {
        int best = -1; float bs = 1e9f;
        for (int i = 1; i < NPL; i++) {
            const Player& q = pl[t * NPL + i];
            if (q.sentOff || q.id == p.id) continue;
            float d = length(q.pos - p.pos);
            if (d < 3.5f) continue;
            float open = 1e9f;
            for (int j = 0; j < NPL; j++) { const Player& o = pl[(1 - t) * NPL + j]; if (!o.sentOff) open = std::min(open, length(o.pos - q.pos)); }
            float s = d * 0.6f - std::min(open, 8.0f) * 1.5f - (forward ? attX(t, q.pos) * 0.1f : 0);
            if (s < bs) { bs = s; best = q.id; }
        }
        return best;
    };
    switch (restart) {
    case RS_KICKOFF: {
        int r = nearestMate(false);
        k.type = K_PASS; k.receiver = r; k.target = r >= 0 ? fromXZ(pl[r].pos) : vec3(-dir[t] * 8.0f, 0, 3);
        k.power = 0.3f; k.windup = 0.18f;
        break;
    }
    case RS_THROWIN: {
        int r = nearestMate(true);
        k.type = K_THROW; k.receiver = r; k.target = r >= 0 ? fromXZ(pl[r].pos) : vec3(p.pos.x + dir[t] * 10.0f, 0, p.pos.y * 0.7f);
        k.power = 0.4f;
        break;
    }
    case RS_CORNER: {
        k.type = K_CROSS;
        float sz = signf(restartPos.y);
        k.target = vec3(dir[t] * (HL - rng.range(4.0f, 10.0f)), 0, -sz * rng.range(-2.0f, 4.0f));
        k.power = 0.6f; k.windup = 0.25f; k.curl = sz * dir[t] * 0.7f;
        break;
    }
    case RS_GOALKICK: {
        int r = nearestMate(false);
        if (r >= 0 && rng.chance(0.55f) && length(pl[r].pos - p.pos) < 30) { k.type = K_PASS; k.receiver = r; k.target = fromXZ(pl[r].pos); }
        else { k.type = K_GKKICK; k.target = vec3(dir[t] * 10.0f, 0, rng.range(-18.0f, 18.0f)); }
        k.power = 0.8f; k.windup = 0.3f;
        break;
    }
    case RS_PENALTY: {
        float side = rng.chance(0.5f) ? 1.0f : -1.0f;
        k.type = K_PENALTY;
        k.target = vec3(goal.x, rng.range(0.3f, 1.8f), side * rng.range(1.8f, 3.2f));
        k.power = rng.range(0.6f, 0.85f); k.windup = 0.3f;
        break;
    }
    case RS_FREEKICK: {
        float d = length(goal - p.pos);
        if (d < 27 && std::fabs(p.pos.y) < 18) {
            float side = rng.chance(0.5f) ? 1.0f : -1.0f;
            k.type = K_SHOT; k.target = vec3(goal.x, rng.range(1.2f, 2.2f), side * rng.range(1.5f, 3.2f));
            k.power = 0.75f; k.curl = -side * 0.9f; k.windup = 0.3f;
        } else if (attX(t, p.pos) > 15) {
            k.type = K_CROSS; k.target = vec3(dir[t] * (HL - 9), 0, rng.range(-6.0f, 6.0f)); k.power = 0.6f; k.windup = 0.25f;
        } else {
            int r = nearestMate(true);
            k.type = K_PASS; k.receiver = r; k.target = r >= 0 ? fromXZ(pl[r].pos) : vec3(p.pos.x + dir[t] * 15, 0, p.pos.y); k.power = 0.5f;
        }
        break;
    }
    case RS_INDIRECT: {
        int r = nearestMate(false);
        k.type = K_PASS; k.receiver = r; k.target = r >= 0 ? fromXZ(pl[r].pos) : vec3(p.pos.x + dir[t] * 10, 0, p.pos.y);
        k.power = 0.4f;
        break;
    }
    }
    if (restart == RS_THROWIN) {
        if (ball.owner == p.id && p.state == S_THROWIN && p.kick.windup > 100) {
            p.kick = k; p.kickDone = false; p.stT = 0; p.kick.windup = 0.6f;
        }
        return;
    }
    if (length(xz(ball.pos) - p.pos) > 2.2f) return;
    requestKick(p, k);
}
