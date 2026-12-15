#include "anim.h"
#include "../platform/platform.h"

void Clip::sample(float t, Pose& out) const {
    if (frames <= 0) { out.identity(); return; }
    float f = t * fps;
    int i0, i1; float a;
    if (loop) {
        f = std::fmod(f, (float)frames);
        if (f < 0) f += frames;
        i0 = (int)f; a = f - i0; i1 = (i0 + 1) % frames;
    } else {
        f = clampf(f, 0, (float)(frames - 1));
        i0 = (int)f; a = f - i0; i1 = std::min(i0 + 1, frames - 1);
    }
    const quat* q0 = &q[i0 * NBONES];
    const quat* q1 = &q[i1 * NBONES];
    for (int b = 0; b < NBONES; b++) out.q[b] = nlerp(q0[b], q1[b], a);
    out.root = lerp(root[i0], root[i1], a);
}

bool AnimLib::load(const Skeleton& s) {
    skel = &s;
    std::vector<uint8_t> d;
    if (!plat::readAsset("anims.bin", d)) { LOGI("anims.bin yok"); return false; }
    BinReader r(d);
    char magic[4]; r.read(magic, 4);
    if (memcmp(magic, "SANM", 4)) return false;
    r.get<uint32_t>();
    uint32_t n = r.get<uint32_t>();
    clips.resize(n);
    for (auto& c : clips) {
        char nm[24]; r.read(nm, 24); nm[23] = 0; c.name = nm;
        c.frames = (int)r.get<uint32_t>();
        c.fps = r.get<float>();
        c.loop = r.get<uint32_t>() != 0;
        float m[6]; r.read(m, sizeof(m));
        c.speed = m[0]; c.contact = m[1]; c.footspeed = m[2]; c.apex = m[3];
        c.root.resize(c.frames); c.q.resize(c.frames * NBONES);
        for (int f = 0; f < c.frames; f++) {
            float rp[3]; r.read(rp, 12);
            c.root[f] = vec3(rp[0], rp[1], rp[2]);
            for (int b = 0; b < NBONES; b++) {
                int16_t v[4]; r.read(v, 8);
                c.q[f * NBONES + b] = normalize(quat(v[0] / 32767.0f, v[1] / 32767.0f, v[2] / 32767.0f, v[3] / 32767.0f));
            }
        }
    }
    const char* names[C_COUNT] = {"idle", "walk", "jog", "run", "sprint", "backpedal", "kick_shot_R", "kick_shot_L",
                                  "kick_pass_R", "kick_pass_L", "jump", "feint", "spin", "pickup"};
    for (int k = 0; k < C_COUNT; k++) {
        id[k] = 0;
        for (size_t i = 0; i < clips.size(); i++)
            if (clips[i].name == names[k]) id[k] = (int)i;
    }
    // Kemik dinlenme yönleri
    for (int b = 0; b < NBONES; b++) {
        int child = -1;
        for (int k = 0; k < NBONES; k++)
            if (s.parent[k] == b) { child = k; break; }
        if (b == B_HIPS) child = B_SPINE1;
        if (b == B_CHEST) child = B_NECK;
        if (child >= 0) restDir[b] = normalize(s.rest[child] - s.rest[b]);
        else if (b == B_HEAD) restDir[b] = vec3(0, 1, 0);
        else if (s.parent[b] >= 0) restDir[b] = normalize(s.rest[b] - s.rest[s.parent[b]]);
    }
    LOGI("animasyon: %d klip", (int)clips.size());
    return r.ok(0);
}

void blendPose(const Pose& a, const Pose& b, float w, Pose& out) {
    for (int i = 0; i < NBONES; i++) out.q[i] = nlerp(a.q[i], b.q[i], w);
    out.root = lerp(a.root, b.root, w);
}

void globalRots(const Skeleton& s, const Pose& p, quat* G) {
    for (int i = 0; i < NBONES; i++) G[i] = s.parent[i] < 0 ? p.q[i] : G[s.parent[i]] * p.q[i];
}

void aimBone(const AnimLib& lib, Pose& p, int b, vec3 dir, float w) {
    quat G[NBONES];
    globalRots(*lib.skel, p, G);
    vec3 cur = G[b].rotate(lib.restDir[b]);
    quat d = fromTo(cur, normalize(dir));
    if (w < 1) d = nlerp(quat(), d, w);
    quat ng = d * G[b];
    int par = lib.skel->parent[b];
    quat pg = par >= 0 ? G[par] : quat();
    p.q[b] = normalize(pg.conj() * ng);
}

void AnimState::play(const AnimLib& lib, ClipId c, float contactIn, float rate) {
    const Clip& cl = lib.c(c);
    action = (int)c;
    actRate = rate;
    actT = 0;
    if (contactIn >= 0 && cl.contact > 0) {
        if (contactIn < cl.contact) actT = cl.contact - contactIn;
        else actRate = clampf(cl.contact / std::max(0.05f, contactIn), 0.6f, 1.4f);
    }
    actDur = cl.duration();
    if (actW < 0.01f) actW = 0.0f;
}

static vec3 mirrorX(vec3 v, float s) { return vec3(v.x * s, v.y, v.z); }

static void procPose(const AnimLib& L, const AnimInput& in, Pose& p) {
    const float t = in.procT;
    switch (in.proc) {
    case P_GK_READY:
    case P_GK_SET: {
        bool set = in.proc == P_GK_SET;
        p.root.y -= 0.14f;
        addLocal(p, B_SPINE2, quat::axisAngle(vec3(1, 0, 0), 0.22f));
        for (int s = -1; s <= 1; s += 2) {
            int th = s > 0 ? B_THIGH_L : B_THIGH_R, sh = th + 1, ft = th + 2;
            aimBone(L, p, th, mirrorX(vec3(0.22f, -0.8f, 0.45f), (float)s));
            aimBone(L, p, sh, mirrorX(vec3(0.12f, -0.92f, -0.2f), (float)s));
            aimBone(L, p, ft, vec3(mirrorX(vec3(0.15f, -0.35f, 1.0f), (float)s)));
            int ua = s > 0 ? B_UARM_L : B_UARM_R;
            aimBone(L, p, ua, mirrorX(set ? vec3(0.95f, -0.25f, 0.25f) : vec3(0.55f, -0.55f, 0.6f), (float)s));
            aimBone(L, p, ua + 1, mirrorX(set ? vec3(0.9f, 0.1f, 0.3f) : vec3(0.3f, 0.15f, 0.95f), (float)s));
        }
        break;
    }
    case P_GK_DIVE: {
        float side = in.diveSide, h = in.diveHeight;
        float a = smoothstepf(0.0f, 0.28f, t);
        float land = smoothstepf(0.55f, 0.85f, t);
        addLocal(p, B_HIPS, quat::axisAngle(vec3(0, 0, 1), -side * (1.25f + 0.2f * h) * a));
        addLocal(p, B_HIPS, quat::axisAngle(vec3(1, 0, 0), 0.12f * a));
        float rise = lerpf(0.0f, -0.55f + h * 0.75f, a);
        p.root.y += lerpf(rise, -0.78f, land) - p.root.y * a;
        vec3 reach = normalize(vec3(side, 0.25f + 0.55f * h, 0.25f));
        aimBone(L, p, B_UARM_L, normalize(reach + vec3(0.1f, 0.05f, 0)), a);
        aimBone(L, p, B_FARM_L, reach, a);
        aimBone(L, p, B_UARM_R, normalize(reach + vec3(-0.1f, -0.05f, 0)), a);
        aimBone(L, p, B_FARM_R, reach, a);
        vec3 trail = normalize(vec3(-side, -0.25f - 0.4f * (1 - h), 0.05f));
        aimBone(L, p, B_THIGH_L, normalize(trail + vec3(0.1f, 0, 0.1f)), a);
        aimBone(L, p, B_SHIN_L, trail, a * 0.8f);
        aimBone(L, p, B_THIGH_R, normalize(trail + vec3(-0.1f, 0, -0.1f)), a);
        aimBone(L, p, B_SHIN_R, trail, a * 0.8f);
        break;
    }
    case P_GK_HOLD: {
        aimBone(L, p, B_UARM_L, vec3(0.3f, -0.55f, 0.75f));
        aimBone(L, p, B_FARM_L, vec3(-0.55f, 0.35f, 0.7f));
        aimBone(L, p, B_UARM_R, vec3(-0.3f, -0.55f, 0.75f));
        aimBone(L, p, B_FARM_R, vec3(0.55f, 0.35f, 0.7f));
        break;
    }
    case P_THROWIN: {
        float k = smooth01(in.throwPhase);
        addLocal(p, B_CHEST, quat::axisAngle(vec3(1, 0, 0), lerpf(-0.3f, 0.35f, k)));
        for (int s = -1; s <= 1; s += 2) {
            int ua = s > 0 ? B_UARM_L : B_UARM_R;
            aimBone(L, p, ua, mirrorX(normalize(lerp(vec3(0.25f, 0.85f, -0.45f), vec3(0.2f, 0.55f, 0.8f), k)), (float)s));
            aimBone(L, p, ua + 1, mirrorX(normalize(lerp(vec3(-0.15f, 0.6f, -0.8f), vec3(-0.1f, 0.4f, 0.9f), k)), (float)s));
        }
        break;
    }
    case P_SLIDE: {
        float a = smoothstepf(0.0f, 0.18f, t);
        p.root.y += -0.62f * a;
        addLocal(p, B_HIPS, quat::axisAngle(vec3(1, 0, 0), -0.75f * a));
        aimBone(L, p, B_THIGH_R, vec3(-0.12f, -0.18f, 1.0f), a);
        aimBone(L, p, B_SHIN_R, vec3(-0.1f, -0.22f, 1.0f), a);
        aimBone(L, p, B_THIGH_L, vec3(0.3f, -0.45f, 0.7f), a);
        aimBone(L, p, B_SHIN_L, vec3(0.2f, -0.55f, -0.8f), a);
        aimBone(L, p, B_UARM_L, vec3(0.45f, -0.75f, -0.45f), a);
        aimBone(L, p, B_UARM_R, vec3(-0.6f, 0.1f, 0.4f), a);
        break;
    }
    case P_FALLEN: {
        float a = smoothstepf(0.0f, 0.35f, t);
        p.root.y += -0.86f * a;
        addLocal(p, B_HIPS, quat::axisAngle(vec3(1, 0, 0), -1.45f * a));
        aimBone(L, p, B_UARM_L, vec3(0.8f, 0.1f, -0.5f), a);
        aimBone(L, p, B_UARM_R, vec3(-0.8f, 0.2f, -0.4f), a);
        aimBone(L, p, B_THIGH_L, vec3(0.15f, -0.05f, 1.0f), a * 0.6f);
        aimBone(L, p, B_SHIN_L, vec3(0.15f, -0.3f, 0.95f), a * 0.6f);
        break;
    }
    case P_CELEBRATE: {
        float a = smoothstepf(0.0f, 0.3f, t);
        float wave = std::sin(t * 9.0f) * 0.15f;
        addLocal(p, B_CHEST, quat::axisAngle(vec3(1, 0, 0), -0.2f * a));
        aimBone(L, p, B_UARM_L, vec3(0.5f, 0.85f + wave, 0.15f), a);
        aimBone(L, p, B_FARM_L, vec3(0.3f, 0.95f, 0.1f), a);
        aimBone(L, p, B_UARM_R, vec3(-0.5f, 0.85f - wave, 0.15f), a);
        aimBone(L, p, B_FARM_R, vec3(-0.3f, 0.95f, 0.1f), a);
        break;
    }
    case P_TACKLE: {
        float a = smoothstepf(0.0f, 0.12f, t) * (1.0f - smoothstepf(0.45f, 0.7f, t));
        p.root.y -= 0.18f * a;
        addLocal(p, B_CHEST, quat::axisAngle(vec3(1, 0, 0), 0.25f * a));
        aimBone(L, p, B_THIGH_R, vec3(-0.35f, -0.55f, 0.75f), a);
        aimBone(L, p, B_SHIN_R, vec3(-0.3f, -0.72f, 0.62f), a);
        break;
    }
    case P_HEADER: {
        float k = smoothstepf(0.25f, 0.5f, t) - smoothstepf(0.55f, 0.8f, t) * 0.6f;
        addLocal(p, B_CHEST, quat::axisAngle(vec3(1, 0, 0), lerpf(-0.25f, 0.35f, smoothstepf(0.3f, 0.5f, t)) * (1 - smoothstepf(0.7f, 1.0f, t))));
        addLocal(p, B_NECK, quat::axisAngle(vec3(1, 0, 0), 0.3f * k));
        aimBone(L, p, B_UARM_L, vec3(0.75f, -0.1f, 0.35f), 0.8f);
        aimBone(L, p, B_UARM_R, vec3(-0.75f, -0.1f, 0.35f), 0.8f);
        break;
    }
    default: break;
    }
}

void AnimState::update(const AnimLib& lib, const AnimInput& in, float dt, Pose& out) {
    speedS = damp(speedS, in.speed, 10.0f, dt);
    idleT += dt;
    float s = speedS;
    float fwd = in.localVel.y, lat = in.localVel.x;
    float spd2 = std::sqrt(fwd * fwd + lat * lat);
    float backW = (spd2 > 0.2f && fwd < 0) ? saturate((-fwd / std::max(spd2, 0.01f) - 0.55f) / 0.3f) : 0.0f;

    // ---- İleri hareket karışımı ----
    static const ClipId loco[5] = {C_IDLE, C_WALK, C_JOG, C_RUN, C_SPRINT};
    float sp[5] = {0, lib.c(C_WALK).speed, lib.c(C_JOG).speed, lib.c(C_RUN).speed, lib.c(C_SPRINT).speed};
    int k = 0;
    while (k < 3 && s > sp[k + 1]) k++;
    float w = saturate((s - sp[k]) / std::max(0.01f, sp[k + 1] - sp[k]));
    auto cycleDist = [&](int i) { const Clip& c = lib.c(loco[i]); return c.speed * c.duration(); };
    float dist;
    if (k == 0) dist = cycleDist(1);
    else dist = lerpf(cycleDist(k), cycleDist(k + 1), w);
    if (s > sp[4]) dist = cycleDist(4) * (1.0f + 0.35f * saturate((s - sp[4]) / 3.0f));
    if (s > 0.05f) phase += dt * s / std::max(0.5f, dist);
    phase -= std::floor(phase);
    Pose a, b;
    if (k == 0) {
        lib.c(C_IDLE).sample(idleT, a);
        lib.c(C_WALK).sample(phase * lib.c(C_WALK).duration(), b);
    } else {
        lib.c(loco[k]).sample(phase * lib.c(loco[k]).duration(), a);
        int k2 = std::min(4, k + 1);
        lib.c(loco[k2]).sample(phase * lib.c(loco[k2]).duration(), b);
    }
    Pose base;
    blendPose(a, b, s > sp[4] ? 1.0f : w, base);
    // ---- Geri geri ----
    if (backW > 0.01f) {
        Pose bp, idle;
        const Clip& bc = lib.c(C_BACK);
        float bs = saturate(s / std::max(0.1f, bc.speed));
        bc.sample(phase * bc.duration(), bp);
        lib.c(C_IDLE).sample(idleT, idle);
        Pose bb;
        blendPose(idle, bp, bs, bb);
        blendPose(base, bb, backW, base);
    }
    // ---- Yanlama: kalçayı hareket yönüne çevir, gövdeyi ileri tut ----
    float wantTwist = 0;
    if (spd2 > 0.4f && backW < 0.5f) wantTwist = clampf(std::atan2(lat, std::max(0.2f, std::fabs(fwd))), -1.1f, 1.1f);
    twist = damp(twist, wantTwist, 6.0f, dt);
    if (std::fabs(twist) > 0.01f) {
        addLocal(base, B_HIPS, yawQuat(twist));
        addLocal(base, B_SPINE1, yawQuat(-twist * 0.45f));
        addLocal(base, B_CHEST, yawQuat(-twist * 0.4f));
    }
    // ---- Eğilme ----
    float wantLean = clampf(-in.turnRate * s * 0.045f, -0.35f, 0.35f);
    lean = damp(lean, wantLean, 5.0f, dt);
    addLocal(base, B_HIPS, quat::axisAngle(vec3(0, 0, 1), lean));
    float fwdLean = 0.05f * saturate(s / 7.0f) + 0.12f * in.fatigue * saturate(s / 3.0f);
    addLocal(base, B_SPINE1, quat::axisAngle(vec3(1, 0, 0), fwdLean));

    // ---- Tek seferlik hareket ----
    if (action >= 0) {
        const Clip& ac = lib.clips[lib.id[action]];
        actT += dt * actRate;
        float remain = actDur - actT;
        float target = remain < 0.18f ? saturate(remain / 0.18f) : 1.0f;
        actW = std::min(target, actW + dt / 0.08f);
        Pose ap;
        ac.sample(actT, ap);
        ap.root.x = base.root.x; ap.root.z = base.root.z;
        blendPose(base, ap, actW, base);
        if (actT >= actDur) { action = -1; actW = 0; }
    }
    // ---- Prosedürel poz ----
    float wantP = in.proc != P_NONE ? 1.0f : 0.0f;
    float rate = in.proc == P_GK_DIVE || in.proc == P_SLIDE ? 14.0f : 8.0f;
    procW = damp(procW, wantP, rate, dt);
    if (in.proc != P_NONE) lastProc = in.proc;
    if (procW > 0.01f && lastProc != P_NONE) {
        Pose pp = base;
        AnimInput pi = in;
        pi.proc = lastProc;
        procPose(lib, pi, pp);
        blendPose(base, pp, procW, base);
    }
    // ---- Baş: topa bak ----
    float wy = 0, wp = 0;
    if (in.hasLook) {
        vec3 d = in.lookAt - vec3(0, 1.65f, 0);
        wy = clampf(std::atan2(d.x, std::max(0.1f, d.z)), -1.1f, 1.1f);
        if (d.z < 0) wy = clampf(wy, -0.7f, 0.7f);
        wp = clampf(std::atan2(-d.y, std::max(0.5f, length(vec2(d.x, d.z)))), -0.5f, 0.6f);
    }
    headYaw = damp(headYaw, wy, 6.0f, dt);
    headPitch = damp(headPitch, wp, 6.0f, dt);
    addLocal(base, B_NECK, yawQuat(headYaw * 0.4f));
    addLocal(base, B_HEAD, yawQuat(headYaw * 0.5f));
    addLocal(base, B_HEAD, quat::axisAngle(vec3(1, 0, 0), headPitch * 0.7f));
    out = base;
}
