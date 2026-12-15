#include "../src/game/data.h"
#include <thread>
#include <chrono>
#include <cstdio>
// Masaüstü testleri: sahneleri çizip PNG kaydeder, simülasyon testlerini koşar
#include "../src/gfx/renderer.h"
#include "../src/platform/platform.h"
#include "../src/gfx/actors.h"
#include "../src/sim/pitch.h"
#include "../src/world/anim.h"
#include "../src/sim/match.h"
#include "../src/game/teams.h"
#include "../src/game/scene.h"
#include "../src/game/app.h"
#include <cmath>
struct Offscreen;
void offBind(Offscreen*); void offSave(Offscreen*, const std::string&);

static void shotStadium(Offscreen* (*makeOff)(int, int), const std::string& outDir) {
    int W = 1280, H = 576;
    Offscreen* off = makeOff(W, H);
    std::vector<uint8_t> ttf; plat::readAsset("font_display.ttf", ttf);
    Renderer r;
    if (!r.init(7, ttf)) { LOGI("renderer init başarısız"); return; }
    r.setTeamColors({0.85f, 0.08f, 0.10f}, {0.95f, 0.85f, 0.10f}, {0.10f, 0.25f, 0.75f}, {0.95f, 0.95f, 0.95f});
    struct View { const char* name; vec3 eye, target; float fov; };
    View views[] = {
        {"tv", {0, 20, -61}, {0, 0, 4}, 24},
        {"tv_goal", {-25, 20, -61}, {-38, 0, 2}, 24},
        {"behind_goal", {-70, 9, 0}, {0, 0, 0}, 45},
        {"overview", {-95, 70, -95}, {0, 0, 0}, 50},
        {"low_side", {10, 1.7f, -30}, {20, 3, 10}, 55},
    };
    vec4 rip[2] = {vec4(0, 0, 0, 0), vec4(0, 0, 0, 0)};
    float rt[2] = {10, 10};
    for (auto& v : views) {
        Camera c; c.eye = v.eye; c.target = v.target; c.fovy = v.fov * DEG; c.update((float)W / H);
        offBind(off);
        r.begin(W, H, c, 12.0f);
        r.drawWorld(0.2f, rip, rt);
        r.drawGlows();
        gfx::checkGL(v.name);
        offSave(off, outDir + "/stadium_" + v.name + ".png");
        LOGI("kaydedildi: %s", v.name);
    }
}

static void shotPlayers(Offscreen* (*makeOff)(int, int), const std::string& outDir) {
    int W = 1280, H = 576;
    Offscreen* off = makeOff(W, H);
    std::vector<uint8_t> ttf, ttf2; plat::readAsset("font_display.ttf", ttf); plat::readAsset("font_ui.ttf", ttf2);
    Renderer r; if (!r.init(7, ttf)) return;
    ActorRenderer ar; if (!ar.init(ttf2)) { LOGI("actor init başarısız"); return; }
    Appearance looks[4];
    looks[0].shirt = {0.85f, 0.08f, 0.10f}; looks[0].shirt2 = {0.95f, 0.85f, 0.1f}; looks[0].shorts = {0.95f, 0.95f, 0.95f}; looks[0].socks = looks[0].shirt; looks[0].number = 10; looks[0].style = 1;
    looks[1] = looks[0]; looks[1].number = 7; looks[1].skin = {0.45f, 0.30f, 0.21f}; looks[1].style = 0;
    looks[2].shirt = {0.1f, 0.25f, 0.75f}; looks[2].shirt2 = {1, 1, 1}; looks[2].shorts = {0.1f, 0.15f, 0.4f}; looks[2].socks = {1, 1, 1}; looks[2].number = 4; looks[2].style = 2; looks[2].hair = {0.45f, 0.3f, 0.15f};
    looks[3] = looks[2]; looks[3].number = 23; looks[3].style = 4; looks[3].boots = {0.95f, 0.4f, 0.05f};
    std::vector<ActorDraw> actors(4);
    float yaws[4] = {0, PI, 0.6f, -2.4f};
    for (int i = 0; i < 4; i++) {
        Pose p; p.identity();
        vec3 pos(-3.0f + i * 2.0f, 0, 0);
        computeSkin(ar.asset.skel, p, pos, yaws[i], 1.0f, 1.0f, actors[i].bones, nullptr);
        actors[i].look = &looks[i]; actors[i].lod = 0; actors[i].pos = pos;
    }
    actors[0].select = 1;
    BallDraw ball; ball.pos = vec3(0.5f, pitch::BALL_R, 1.2f);
    struct V { const char* n; vec3 e, t; float fov; int lod; } views[] = {
        {"close", {0, 1.4f, 6.5f}, {0, 1.0f, 0}, 40, 0}, {"back", {0, 1.6f, -5.5f}, {0, 1.1f, 0}, 40, 0},
        {"tv", {0, 20, 61}, {0, 0, -4}, 24, 1}, {"mid", {0, 7, 18}, {0, 1, 0}, 30, 1}};
    vec4 rip[2]; float rt[2] = {10, 10};
    for (auto& v : views) {
        Camera c; c.eye = v.e; c.target = v.t; c.fovy = v.fov * DEG; c.update((float)W / H);
        for (auto& a : actors) a.lod = v.lod;
        offBind(off);
        r.begin(W, H, c, 3.0f);
        r.drawWorld(0.1f, rip, rt);
        ar.drawShadows(r, actors, &ball);
        ar.drawMarker(r, actors[0].pos, 0.9f, 1.57f, vec4(1.0f, 0.85f, 0.2f, 0.9f), 1.0f);
        ar.drawActors(r, actors);
        ar.drawBall(r, ball);
        r.drawGlows();
        gfx::checkGL(v.n);
        offSave(off, outDir + "/players_" + v.n + ".png");
    }
}

// Her klipten 6 an: animasyon aktarımının görsel kontrolü
static void shotAnims(Offscreen* (*makeOff)(int, int), const std::string& outDir) {
    int W = 1280, H = 576;
    Offscreen* off = makeOff(W, H);
    std::vector<uint8_t> ttf, ttf2; plat::readAsset("font_display.ttf", ttf); plat::readAsset("font_ui.ttf", ttf2);
    Renderer r; if (!r.init(7, ttf)) return;
    ActorRenderer ar; if (!ar.init(ttf2)) return;
    AnimLib lib; if (!lib.load(ar.asset.skel)) return;
    Appearance look; look.shirt = {0.85f, 0.08f, 0.10f}; look.shirt2 = {1, 1, 1}; look.shorts = {1, 1, 1}; look.socks = look.shirt;
    vec4 rip[2]; float rt[2] = {10, 10};
    for (size_t ci = 0; ci < lib.clips.size(); ci++) {
        const Clip& c = lib.clips[ci];
        std::vector<ActorDraw> actors(6);
        for (int i = 0; i < 6; i++) {
            Pose p; c.sample(c.duration() * i / 6.0f, p);
            vec3 pos(-6.25f + i * 2.5f, 0, 0);
            computeSkin(ar.asset.skel, p, pos, PI * 0.5f, 1.0f, 1.0f, actors[i].bones, nullptr);
            actors[i].look = &look; actors[i].lod = 0; actors[i].pos = pos;
        }
        Camera cam; cam.eye = vec3(0, 1.3f, 11.0f); cam.target = vec3(0, 0.9f, 0); cam.fovy = 42 * DEG; cam.update((float)W / H);
        offBind(off);
        r.begin(W, H, cam, 3.0f);
        r.drawWorld(0.1f, rip, rt);
        ar.drawShadows(r, actors, nullptr);
        ar.drawActors(r, actors);
        offSave(off, outDir + "/anim_" + c.name + ".png");
    }
    // yan görünüm: koşu ve şut
    for (const char* nm : {"sprint", "kick_shot_R"}) {
        int ci = 0; for (size_t i = 0; i < lib.clips.size(); i++) if (lib.clips[i].name == nm) ci = (int)i;
        const Clip& c = lib.clips[ci];
        std::vector<ActorDraw> actors(6);
        for (int i = 0; i < 6; i++) {
            Pose p; c.sample(c.duration() * i / 6.0f, p);
            vec3 pos(-6.25f + i * 2.5f, 0, 0);
            computeSkin(ar.asset.skel, p, pos, 0.0f, 1.0f, 1.0f, actors[i].bones, nullptr);
            actors[i].look = &look; actors[i].lod = 0; actors[i].pos = pos;
        }
        Camera cam; cam.eye = vec3(0, 1.3f, 11.0f); cam.target = vec3(0, 0.9f, 0); cam.fovy = 42 * DEG; cam.update((float)W / H);
        offBind(off); r.begin(W, H, cam, 3.0f); r.drawWorld(0.1f, rip, rt); ar.drawShadows(r, actors, nullptr); ar.drawActors(r, actors);
        offSave(off, outDir + "/animside_" + nm + ".png");
    }
}

// Başsız YZ-YZ maçları: skor ve istatistik makul mü, NaN/sınır dışı var mı
static void simMatches(int n, float halfLen) {
    Skeleton sk; if (!loadSkeleton(sk)) { LOGI("iskelet yok"); return; }
    AnimLib lib; if (!lib.load(sk)) return;
    auto teams = builtinTeams();
    int totG = 0, totS = 0, totOT = 0, totF = 0, totC = 0, totO = 0, totP = 0, totPO = 0, totY = 0, totR = 0, totSv = 0;
    for (int m = 0; m < n; m++) {
        TeamInfo h = teams[(m * 2) % teams.size()], a = teams[(m * 2 + 1) % teams.size()];
        applyKits(h, false, nullptr); applyKits(a, true, &h);
        Match* mt = new Match();
        mt->anim = &lib; mt->skel = &sk;
        mt->init(&h, &a, -1, halfLen, 1000 + m);
        int steps = 0, bad = 0, restarts[8] = {0};
        while (mt->phase != PH_FULLTIME && steps < 60 * 60 * 30) {
            mt->step(nullptr);
            if (mt->phase == PH_HALFTIME && mt->phaseT > 0.5f) { mt->phase = PH_KICKOFF; mt->phaseT = 0; }
            for (auto& e : mt->events) if (e.kind == MatchEvent::WHISTLE && e.strength < 8) restarts[(int)e.strength]++;
            steps++;
            vec3 b = mt->ball.pos;
            if (!std::isfinite(b.x) || !std::isfinite(b.y) || std::fabs(b.x) > 70 || std::fabs(b.z) > 50) { bad++; if (bad < 3) LOGI("top sınır dışı/NaN: %.1f %.1f %.1f faz %d", b.x, b.y, b.z, mt->phase); }
        }
        auto& s0 = mt->stats[0]; auto& s1 = mt->stats[1];
        LOGI("%-22s %d-%d %-22s | şut %d/%d isabet %d/%d pas %d/%d %d/%d faul %d/%d korner %d/%d ofs %d/%d kart %d+%d top %%%.0f | aut %d taç %d serbest %d pen %d gk %d | kurt %d/%d",
             h.name.c_str(), mt->score[0], mt->score[1], a.name.c_str(), s0.shots, s1.shots, s0.onTarget, s1.onTarget, s0.passesOk, s0.passes, s1.passesOk, s1.passes,
             s0.fouls, s1.fouls, s0.corners, s1.corners, s0.offsides, s1.offsides, s0.yellows + s1.yellows, s0.reds + s1.reds, s0.possession * 100,
             restarts[RS_CORNER], restarts[RS_THROWIN], restarts[RS_FREEKICK], restarts[RS_PENALTY], restarts[RS_GOALKICK], s0.saves, s1.saves);
        LOGI("   vuruş: pas %d ara %d lob %d orta %d şut %d uzak %d kafa %d taç %d kl-at %d kl-vur %d pen %d | top değişimi %d | faz sn: oyun %.0f dur %.0f duran %.0f gol %.0f",
             mt->dbgKicks[K_PASS], mt->dbgKicks[K_THROUGH], mt->dbgKicks[K_LOB], mt->dbgKicks[K_CROSS], mt->dbgKicks[K_SHOT], mt->dbgKicks[K_CLEAR], mt->dbgKicks[K_HEADER],
             mt->dbgKicks[K_THROW], mt->dbgKicks[K_GKTHROW], mt->dbgKicks[K_GKKICK], mt->dbgKicks[K_PENALTY], mt->dbgPossChanges, mt->dbgPhaseT[PH_PLAY], mt->dbgPhaseT[PH_STOPPED], mt->dbgPhaseT[PH_SETPIECE], mt->dbgPhaseT[PH_GOAL]);
        printf("   ara pas alıcı-çizgi: <-6:%d <-3:%d <-1:%d <0:%d <0.15:%d ofsayt-konum:%d | koşu denemesi %d koşu %d aday %d\n", mt->dbgThroughRel[0], mt->dbgThroughRel[1], mt->dbgThroughRel[2], mt->dbgThroughRel[3], mt->dbgThroughRel[4], mt->dbgThroughRel[5], mt->dbgRunTry, mt->dbgRuns, mt->dbgRunCand);
        {
            const char* rn[7] = {"başlama", "taç", "korner", "aut", "serbest", "penaltı", "endirekt"};
            std::string o = "   duran top ort sn:";
            for (int r = 0; r < 7; r++) if (mt->dbgSetN[r]) o += strf(" %s %d×%.1f", rn[r], mt->dbgSetN[r], mt->dbgSetT[r] / mt->dbgSetN[r]);
            o += strf(" | faul kaynağı ayakta %d kayarak %d", mt->dbgFoulSrc[0], mt->dbgFoulSrc[1]);
            LOGI("%s", o.c_str());
        }
        totG += mt->score[0] + mt->score[1]; totS += s0.shots + s1.shots; totOT += s0.onTarget + s1.onTarget; totF += s0.fouls + s1.fouls;
        totC += s0.corners + s1.corners; totO += s0.offsides + s1.offsides; totP += s0.passes + s1.passes; totPO += s0.passesOk + s1.passesOk;
        totY += s0.yellows + s1.yellows; totR += s0.reds + s1.reds; totSv += s0.saves + s1.saves;
        delete mt;
    }
    LOGI("ORTALAMA/maç: gol %.2f şut %.1f isabet %.1f pas %.0f (%%%.0f) faul %.1f korner %.1f ofsayt %.1f sarı %.1f kırmızı %.2f kurtarış %.1f",
         totG / (float)n, totS / (float)n, totOT / (float)n, totP / (float)n, 100.0f * totPO / std::max(1, totP), totF / (float)n, totC / (float)n, totO / (float)n, totY / (float)n, totR / (float)n, totSv / (float)n);
}


// Güç farkı testi: A takımı rA, B takımı rB reytingli; güçlü takım sırayla ev ve deplasmanda
static void strengthTest(int n, float halfLen, float rA, float rB) {
    Skeleton sk; if (!loadSkeleton(sk)) return;
    AnimLib lib; if (!lib.load(sk)) return;
    auto teams = builtinTeams();
    int gf = 0, ga = 0, w = 0, d = 0, l = 0, sf = 0, sa = 0, of = 0, oa = 0, pf = 0, pfo = 0, pa = 0, pao = 0; float poss = 0;
    for (int m = 0; m < n; m++) {
        TeamInfo A = teams[0], B = teams[1];
        Rng r(77 + m);
        for (auto* T : {&A, &B})
            for (size_t i = 0; i < T->squad.size(); i++) {
                PlayerInfo& p = T->squad[i];
                p.rating = (T == &A ? rA : rB) + r.normal() * 2.5f;
                derivePlayer(p, (uint32_t)(1000 * m + i + (T == &A ? 0 : 500)));
            }
        bool aHome = (m % 2) == 0;
        TeamInfo h = aHome ? A : B, a = aHome ? B : A;
        applyKits(h, false, nullptr); applyKits(a, true, &h);
        Match* mt = new Match();
        mt->anim = &lib; mt->skel = &sk;
        mt->init(&h, &a, -1, halfLen, 5000 + m);
        int steps = 0;
        while (mt->phase != PH_FULLTIME && steps < 60 * 60 * 30) {
            mt->step(nullptr);
            if (mt->phase == PH_HALFTIME && mt->phaseT > 0.5f) { mt->phase = PH_KICKOFF; mt->phaseT = 0; }
            steps++;
        }
        int ia = aHome ? 0 : 1;
        int g1 = mt->score[ia], g2 = mt->score[1 - ia];
        gf += g1; ga += g2; w += g1 > g2; d += g1 == g2; l += g1 < g2;
        sf += mt->stats[ia].shots; sa += mt->stats[1 - ia].shots; poss += mt->stats[ia].possession;
        of += mt->stats[ia].onTarget; oa += mt->stats[1 - ia].onTarget; pf += mt->stats[ia].passes; pfo += mt->stats[ia].passesOk; pa += mt->stats[1 - ia].passes; pao += mt->stats[1 - ia].passesOk;
        LOGI("maç %d: güçlü (%s) %d - %d zayıf | şut %d-%d top %%%.0f pas %d/%d - %d/%d kapma %d-%d isabet %d-%d", m + 1, aHome ? "ev" : "dep", g1, g2, mt->stats[ia].shots, mt->stats[1 - ia].shots, mt->stats[ia].possession * 100,
             mt->stats[ia].passesOk, mt->stats[ia].passes, mt->stats[1 - ia].passesOk, mt->stats[1 - ia].passes, mt->stats[ia].tackles, mt->stats[1 - ia].tackles, mt->stats[ia].onTarget, mt->stats[1 - ia].onTarget);
        delete mt;
    }
    LOGI("GÜÇ %.0f vs %.0f: ort. gol %.2f - %.2f, şut %.1f - %.1f, isabet %.1f - %.1f, pas %%%.0f - %%%.0f, top %%%.0f, G/B/M %d/%d/%d", rA, rB, gf / (float)n, ga / (float)n, sf / (float)n, sa / (float)n,
         of / (float)n, oa / (float)n, 100.0f * pfo / std::max(1, pf), 100.0f * pao / std::max(1, pa), poss * 100 / n, w, d, l);
}


// Takım gücü: kayıtlı gerçek verilerle (SAHA_MOCK) yükleyip reytingleri yazdır
static void teamPower() {
    DataManager dm;
    dm.init("test");
    int64_t ids[3] = {645, 611, 996};
    for (auto id : ids) { TeamRef r; r.id = id; r.name = strf("takım %lld", (long long)id); dm.loadTeam(r, true); }
    for (int i = 0; i < 400; i++) {
        dm.update();
        bool done = true;
        for (auto id : ids) if (dm.teamState[id] == LS_LOADING) done = false;
        if (done) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    for (auto id : ids) {
        auto it = dm.teams.find(id);
        if (it == dm.teams.end()) { LOGI("takım %lld yüklenemedi (%d)", (long long)id, (int)dm.teamState[id]); continue; }
        LOGI("takım %lld: güç %.1f, ilk 11 reyting: %.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f %.0f", (long long)id, it->second.strength(),
             it->second.squad[0].rating, it->second.squad[1].rating, it->second.squad[2].rating, it->second.squad[3].rating, it->second.squad[4].rating,
             it->second.squad[5].rating, it->second.squad[6].rating, it->second.squad[7].rating, it->second.squad[8].rating, it->second.squad[9].rating, it->second.squad[10].rating);
    }
}

// Maç içi ekran görüntüleri (YZ-YZ), farklı kamera yakınlıkları
static void matchShots(Offscreen* (*makeOff)(int, int), const std::string& outDir, int zoom) {
    int W = 1280, H = 576;
    Offscreen* off = makeOff(W, H);
    std::vector<uint8_t> ttf, ttf2; plat::readAsset("font_display.ttf", ttf); plat::readAsset("font_ui.ttf", ttf2);
    Renderer r; if (!r.init(7, ttf)) return;
    ActorRenderer ar; if (!ar.init(ttf2)) return;
    AnimLib lib; if (!lib.load(ar.asset.skel)) return;
    auto teams = builtinTeams();
    TeamInfo h = teams[0], a = teams[2];
    applyKits(h, false, nullptr); applyKits(a, true, &h);
    Match* m = new Match(); m->anim = &lib; m->skel = &ar.asset.skel;
    m->init(&h, &a, 0, 240, 77);
    MatchView mv; mv.init(&r, &ar); mv.setTeams(h, a);
    CamCtl cc; cc.zoom = zoom;
    float shots[] = {3, 12, 25, 40, 60, 80};
    int si = 0, goalShot = 0;
    for (int step = 0; step < 60 * 90 && si < 6; step++) {
        m->step(nullptr);
        cc.broadcast(*m, SIM_DT);
        float t = step * SIM_DT;
        bool goalNow = false;
        for (auto& e : m->events) if (e.kind == MatchEvent::GOAL) goalNow = true;
        if (t >= shots[si] || (goalNow && goalShot < 1)) {
            if (goalNow) goalShot++; else si++;
            Camera c; cc.apply(c, (float)W / H);
            offBind(off);
            mv.draw(*m, c, t, W, H, true);
            std::string fn = outDir + strf("/match_z%d_%s%02d.png", zoom, goalNow ? "goal" : "t", (int)t);
            offSave(off, fn);
            LOGI("kare %s faz %d skor %d-%d", fn.c_str(), m->phase, m->score[0], m->score[1]);
        }
    }
}


// Geçiş başına çizim süresi (llvmpipe): göreli maliyetleri bulmak için
static void perfTest(Offscreen* (*makeOff)(int, int), int W, int H, int frames) {
    Offscreen* off = makeOff(W, H);
    std::vector<uint8_t> ttf, ttf2; plat::readAsset("font_display.ttf", ttf); plat::readAsset("font_ui.ttf", ttf2);
    Renderer r; if (!r.init(7, ttf)) return;
    ActorRenderer ar; if (!ar.init(ttf2)) return;
    AnimLib lib; if (!lib.load(ar.asset.skel)) return;
    auto teams = builtinTeams();
    TeamInfo h = teams[0], a = teams[2];
    applyKits(h, false, nullptr); applyKits(a, true, &h);
    Match* m = new Match(); m->anim = &lib; m->skel = &ar.asset.skel;
    m->init(&h, &a, -1, 240, 77);
    MatchView mv; mv.init(&r, &ar); mv.setTeams(h, a);
    CamCtl cc; cc.zoom = 1;
    for (int step = 0; step < 60 * 8; step++) { m->step(nullptr); cc.broadcast(*m, SIM_DT); }
    Camera c; cc.apply(c, (float)W / H);
    gfx::profOn = true;
    for (int f = 0; f < frames; f++) { offBind(off); mv.draw(*m, c, 8.0f + f / 60.0f, W, H, false); }
    LOGI("perf %dx%d, %d kare:", W, H, frames);
    gfx::profReport(frames);
    gfx::profOn = false;
    offSave(off, "out/perf.png");
}


// Kullanıcı pası testi: pası atıp çubuğu bırakınca alıcı topu alıyor mu? Kaleciye geri pas gol oluyor mu?
static void passTest(bool assist) {
    auto teams = builtinTeams();
    TeamInfo h = teams[0], a = teams[2];
    applyKits(h, false, nullptr); applyKits(a, true, &h);
    int ok = 0, ownTeam = 0, lost = 0, n = 0, gkOk = 0, gkOwnGoal = 0, gkN = 0;
    Rng rr(99);
    for (int trial = 0; trial < 60; trial++) {
        Match* m = new Match();
        m->init(&h, &a, 0, 240, 1000 + trial);
        m->assist = assist;
        UserInput none;
        for (int i = 0; i < 60 * 4; i++) m->step(&none);   // başlama vuruşunu geç
        for (int i = 0; i < 600 && m->phase != PH_PLAY; i++) m->step(&none);
        bool backPass = trial % 3 == 2;
        // pasör: geri pas için stoper, normalde orta saha
        int passer = backPass ? 2 : 6 + trial % 3;
        Player& p = m->pl[passer];
        if (backPass) p.pos = vec2(-m->dir[0] * 30.0f, rr.range(-12.0f, 12.0f));
        p.vel = vec2(); p.state = S_MOVE;
        m->ball.owner = passer; m->ball.pos = vec3(p.pos.x, pitch::BALL_R, p.pos.y); m->ball.vel = vec3();
        m->ball.lastTouch = passer; m->ball.lastTeam = 0; m->possTeam = 0; m->controlled = passer;
        m->phase = PH_PLAY; m->phaseT = 0; m->taker = -1;
        for (auto& q : m->pl) { q.useTarget = false; q.hasFaceTarget = false; }
        int target = -1;
        if (backPass) target = 0;
        else {
            for (int k = 0; k < 20 && target < 0; k++) {
                int c = 1 + rr.irange(0, 9);
                float d = length(m->pl[c].pos - p.pos);
                if (c != passer && d > 8 && d < 30) target = c;
            }
            if (target < 0) { delete m; continue; }
        }
        vec2 aim = normalize(m->pl[target].pos - p.pos);
        UserInput in; in.move = aim; in.passRel = true; in.passHeld = 0.25f;
        m->step(&in);
        int got = -1; bool ownGoal = false;
        int sc0 = m->score[1];
        for (int i = 0; i < 60 * 5; i++) {
            m->step(&none);
            if (m->score[1] != sc0) { ownGoal = true; break; }
            if (m->ball.owner >= 0 && m->ball.owner != passer) { got = m->ball.owner; break; }
            if (m->pl[0].state == S_GKHOLD && backPass) { got = 0; break; }
            if (m->phase != PH_PLAY) break;
        }
        if (backPass) { gkN++; if (got == 0) gkOk++; if (ownGoal) gkOwnGoal++; if (got != 0 && trial < 12) LOGI("  geri pas %d: alan %d, faz %d, top (%.1f,%.1f) hız %.1f, kaleci (%.1f,%.1f) durum %d", trial, got, m->phase, m->ball.pos.x, m->ball.pos.z, length(vec2(m->ball.vel.x, m->ball.vel.z)), m->pl[0].pos.x, m->pl[0].pos.y, m->pl[0].state); }
        else { n++; if (got == target) ok++; else if (got >= 0 && got < NPL) ownTeam++; else lost++; }
        delete m;
    }
    LOGI("pas testi (yardım %s): %d pas -> hedef aldı %d, başka takım arkadaşı %d, kaybedildi %d | geri pas %d -> kaleci aldı %d, kendi kalesine gol %d",
         assist ? "açık" : "kapalı", n, ok, ownTeam, lost, gkN, gkOk, gkOwnGoal);
}


// İzleme modu: seçim ekranında İZLE, maç YZ-YZ oynanır, hız düğmesi
static void watchFlow(Offscreen* (*makeOff)(int, int), const std::string& outDir) {
    int W = 1356, H = 610;
    Offscreen* off = makeOff(W, H);
    App app;
    if (!app.init()) return;
    app.resize(W, H);
    double t = 1.0;
    float u = H / 400.0f;
    auto run = [&](float sec) { int n = (int)(sec * 60); for (int i = 0; i < n; i++) { t += 1.0 / 60; offBind(off); app.frame(t); } };
    auto shot = [&](const char* n) { offSave(off, outDir + "/watch_" + n + ".png"); LOGI("ekran: %s", n); };
    auto tap = [&](float x, float y) { app.pointer(1, 0, x, y); run(0.05f); app.pointer(1, 2, x, y); run(0.05f); };
    run(0.5f);
    tap(30 * u + 130 * u, 160 * u + 16 * u); run(0.4f);
    float x0 = 22 * u, x1 = W - 22 * u;
    tap(x0 + 104 * u + 75 * u, 320 * u + 14 * u); run(0.4f); shot("secim");
    tap(x1 - 250 * u + 120 * u, H - 72 * u + 25 * u); run(1.0f);
    tap(W * 0.5f, H * 0.5f); run(3.0f);
    Match* m = app.debugMatch();
    LOGI("izleme: kullanıcı takımı %d, kontrol %d", m ? m->userTeam : 99, m ? m->controlled : 99);
    shot("mac");
    float crx = W - 52 * u - 150 * u;
    tap(crx - 96 * u + 44 * u, 11 * u + 13 * u); run(0.2f);
    float g0 = m ? m->gameSec : 0;
    run(2.0f);
    LOGI("2 sn'de oyun saati ilerlemesi: %.1f sn (hız düğmesinden sonra)", m ? m->gameSec - g0 : -1);
    shot("mac_hizli");
}


// Dokun ve İttir: santra (konumlar, saat), sağa kaydırma = pas, sol sürükleme = hareket, sağ dokunuş = şut
static void gestureFlow(Offscreen* (*makeOff)(int, int), const std::string& outDir) {
    std::remove("/tmp/saha_store/settings.json");
    int W = 1356, H = 610;
    Offscreen* off = makeOff(W, H);
    App app;
    if (!app.init()) return;
    app.resize(W, H);
    double t = 1.0;
    float u = H / 400.0f;
    auto run = [&](float sec) { int n = (int)(sec * 60); for (int i = 0; i < n; i++) { t += 1.0 / 60; offBind(off); app.frame(t); } };
    auto shot = [&](const char* n) { offSave(off, outDir + "/gest_" + n + ".png"); LOGI("ekran: %s", n); };
    auto tap = [&](float x, float y) { app.pointer(1, 0, x, y); run(0.05f); app.pointer(1, 2, x, y); run(0.05f); };
    auto swipe = [&](int id, vec2 a, vec2 b, float dur) {
        app.pointer(id, 0, a.x, a.y); int n = std::max(2, (int)(dur * 60));
        for (int i = 1; i <= n; i++) { vec2 c = a + (b - a) * ((float)i / n); app.pointer(id, 1, c.x, c.y); run(1.0f / 60); }
        app.pointer(id, 2, b.x, b.y); run(0.05f);
    };
    run(0.5f);
    tap(30 * u + 130 * u, 160 * u + 16 * u); run(0.4f);
    float x1 = W - 22 * u;
    tap(x1 - 250 * u + 120 * u, H - 72 * u + 25 * u); run(1.0f);
    tap(W * 0.5f, H * 0.5f); run(0.6f);
    Match* m = app.debugMatch();
    if (!m) { LOGI("maç yok"); return; }
    int inCircle = 0;
    for (int i = 0; i < NALL; i++) if (!m->pl[i].sentOff && length(m->pl[i].pos) < 9.15f) inCircle++;
    float g0 = m->gameSec;
    run(2.0f);
    { int c2 = 0; for (int i = 0; i < NALL; i++) if (!m->pl[i].sentOff && length(m->pl[i].pos) < 9.15f) c2++; LOGI("santra 2 sn sonra: orta yuvarlakta %d oyuncu", c2); }
    LOGI("santra: orta yuvarlakta %d oyuncu (beklenen 2), bekleme sırasında saat %.1f sn ilerledi (beklenen 0), faz %d, vuran takım %d", inCircle, m->gameSec - g0, m->phase, m->restartTeam);
    shot("santra");
    // sağ kaydırma: pas (geriye, ekranın soluna)
    int own0 = m->ball.owner;
    swipe(7, vec2(W * 0.78f, H * 0.62f), vec2(W * 0.78f - 110 * u, H * 0.62f + 10 * u), 0.12f);
    run(2.0f);
    LOGI("kaydırma pası: önce top %d, sonra top %d (takım %d), faz %d, saat akıyor: %s", own0, m->ball.owner, m->ball.owner >= 0 ? m->pl[m->ball.owner].team : -1, m->phase, m->gameSec - g0 > 0.5f ? "evet" : "hayır");
    // sol sürükleme: sağa hareket
    int c = m->controlled;
    vec2 p0 = c >= 0 ? m->pl[c].pos : vec2();
    app.pointer(3, 0, W * 0.2f, H * 0.7f);
    for (int i = 0; i < 60; i++) { app.pointer(3, 1, W * 0.2f + 70 * u * std::min(1.0f, i / 10.0f), H * 0.7f); run(1.0f / 60); }
    // sağ taraf basılıyken iz çizimi için ekran görüntüsü
    app.pointer(8, 0, W * 0.75f, H * 0.6f); app.pointer(8, 1, W * 0.75f + 40 * u, H * 0.55f); run(0.05f);
    shot("hareket");
    app.pointer(8, 2, W * 0.75f + 40 * u, H * 0.55f);
    app.pointer(3, 2, W * 0.2f + 70 * u, H * 0.7f); run(0.1f);
    vec2 p1 = c >= 0 ? m->pl[c].pos : vec2();
    LOGI("sol sürükleme: kontrol edilen %d, x yönünde %.1f m ilerledi", c, (p1 - p0).x);
    // sağ dokunuş: şut (top bizdeyse)
    int sh0 = m->stats[m->userTeam].shots;
    {   // topu kontrol edilen oyuncuya ver ve sağ tarafa dokun
        int cc = m->controlled;
        if (cc >= 0) {
            Player& q = m->pl[cc];
            q.pos = vec2(m->dir[m->userTeam] * 30.0f, 4.0f); q.vel = vec2(); q.state = S_MOVE;
            m->ball.owner = cc; m->ball.pos = vec3(q.pos.x + m->dir[m->userTeam] * 0.5f, pitch::BALL_R, q.pos.y); m->ball.vel = vec3();
            m->ball.lastTeam = m->userTeam; m->ball.lastTouch = cc; m->phase = PH_PLAY;
            run(0.1f);
            tap(W * 0.8f, H * 0.55f); run(1.5f);
        }
    }
    LOGI("sağ dokunuş: şut sayısı %d -> %d", sh0, m->stats[m->userTeam].shots);
}


// Kadro, turnuva, kariyer, antrenman sıfırlama
static void modesFlow(Offscreen* (*makeOff)(int, int), const std::string& outDir) {
    std::remove("/tmp/saha_store/settings.json");
    std::remove("/tmp/saha_store/comp_1.json"); std::remove("/tmp/saha_store/comp_2.json");
    int W = 1356, H = 610;
    Offscreen* off = makeOff(W, H);
    App app;
    if (!app.init()) return;
    app.resize(W, H);
    double t = 1.0;
    auto run = [&](float sec) { int n = (int)(sec * 60); for (int i = 0; i < n; i++) { t += 1.0 / 60; offBind(off); app.frame(t); } };
    auto shot = [&](const char* n) { offSave(off, outDir + "/mod_" + n + ".png"); LOGI("ekran: %s", n); };
    run(0.6f);
    // kadro
    TeamInfo* tm = app.debugTeam(0);
    std::string a0 = tm->squad[3].name, b0 = tm->squad[12].name;
    app.debugSquad(0); run(0.5f); shot("kadro");
    std::swap(tm->squad[3], tm->squad[12]);   // dokunuşla aynı işlem (yer değiştirme)
    LOGI("kadro: %s <-> %s, şimdi ilk 11'de %s", a0.c_str(), b0.c_str(), tm->squad[3].name.c_str());
    // turnuva
    app.debugComp(1); run(0.4f); shot("turnuva");
    Competition& c = app.debugCompRef();
    for (int k = 0; k < 4 && !c.finished(); k++) { app.debugCompSim(); run(0.1f); }
    run(0.3f); shot("turnuva_bitti");
    LOGI("turnuva: bitti %d, tur sayısı %d, final %s - %s", c.finished(), (int)c.rounds.size(),
         c.rounds.size() == 3 ? c.teams[c.rounds[2][0].a].name.c_str() : "-", c.rounds.size() == 3 ? c.teams[c.rounds[2][0].b].name.c_str() : "-");
    // kariyer
    app.debugComp(2); run(0.3f);
    for (int k = 0; k < 5; k++) { app.debugCompSim(); run(0.05f); }
    run(0.3f); shot("kariyer");
    Competition& c2 = app.debugCompRef();
    int played = 0; for (auto& tt : c2.teams) played += tt.w + tt.d + tt.l;
    LOGI("kariyer: %d takım, %d hafta, oynanan tur %d, toplam maç kaydı %d", (int)c2.teams.size(), (int)c2.rounds.size(), c2.round, played / 2);
}


// Yayın açılışı ve maç sonu oyuncu notları
static void introFlow(Offscreen* (*makeOff)(int, int), const std::string& outDir) {
    int W = 1356, H = 610;
    Offscreen* off = makeOff(W, H);
    App app;
    if (!app.init()) return;
    app.resize(W, H);
    double t = 1.0;
    float u = H / 400.0f;
    auto run = [&](float sec) { int n = (int)(sec * 60); for (int i = 0; i < n; i++) { t += 1.0 / 60; offBind(off); app.frame(t); } };
    auto tap = [&](float x, float y) { app.pointer(1, 0, x, y); run(0.05f); app.pointer(1, 2, x, y); run(0.05f); };
    auto shot = [&](const char* n) { offSave(off, outDir + "/intro_" + n + ".png"); LOGI("ekran: %s", n); };
    run(0.5f);
    tap(30 * u + 130 * u, 160 * u + 16 * u); run(0.4f);
    float x1 = W - 22 * u;
    tap(x1 - 250 * u + 120 * u, H - 72 * u + 25 * u); run(1.0f);
    tap(W * 0.5f, H * 0.5f);   // ön ekran -> maç
    Match* m = app.debugMatch();
    LOGI("açılış süresi %.1f, faz %d", m ? m->introLen : -1.0f, m ? (int)m->phase : -1);
    run(1.5f); shot("1_tur");
    run(2.5f); shot("2_kaydirma");
    run(2.6f); shot("3_vinc");
    run(3.0f);
    m = app.debugMatch();
    LOGI("açılıştan sonra faz %d (PH_INTRO=%d)", (int)m->phase, (int)PH_INTRO);
    app.debugFastForward(600); run(0.2f);
    int g = 0, a = 0, sh = 0, sv = 0, ps = 0;
    for (auto& p : m->pl) { g += p.ps.goals; a += p.ps.assists; sh += p.ps.shots; sv += p.ps.saves; ps += p.ps.passes; }
    LOGI("oyuncu istatistikleri: gol %d (skor %d-%d), asist %d, şut %d (takım %d), kurtarış %d, pas %d (takım %d)", g, m->score[0], m->score[1], a, sh,
         m->stats[0].shots + m->stats[1].shots, sv, ps, m->stats[0].passes + m->stats[1].passes);
    m->half = 2; m->gameSec = 5400 + m->addedTime + 1; run(3.0f);
    shot("4_mac_sonu");
}


// Bülten: gerçek maç listesi, maç seçimi, oyna / izle, gerçek sonuçla karşılaştırma
static void bultenFlow(Offscreen* (*makeOff)(int, int), const std::string& outDir) {
    std::remove("/tmp/saha_store/settings.json");
    int W = 1356, H = 610;
    Offscreen* off = makeOff(W, H);
    App app;
    if (!app.init()) return;
    app.resize(W, H);
    double t = 1.0;
    float u = H / 400.0f;
    auto run = [&](float sec) { int n = (int)(sec * 60); for (int i = 0; i < n; i++) { t += 1.0 / 60; offBind(off); app.frame(t); } };
    auto tap = [&](float x, float y) { app.pointer(1, 0, x, y); run(0.05f); app.pointer(1, 2, x, y); run(0.05f); };
    auto shot = [&](const char* n) { offSave(off, outDir + "/bulten_" + n + ".png"); LOGI("ekran: %s", n); };
    run(0.6f);
    tap(30 * u + 100 * u, 160 * u + 38 * u + 16 * u);   // menü: BÜLTEN
    LOGI("menüden sonra ekran %d (SC_BULTEN=%d)", (int)app.debugScreen(), (int)SC_BULTEN);
    app.debugBulten("2026-12-15");
    run(1.0f);
    shot("liste");
    tap(W * 0.5f, 84 * u + 24 * u + 2 * 30 * u + 15 * u);   // 3. maç satırı
    run(0.4f);
    shot("detay");
    // izle (simülasyon)
    app.debugBultenPick(9903, 2);
    run(1.5f);
    LOGI("izle: ekran %d, maç %s", (int)app.debugScreen(), app.debugMatch() ? "var" : "yok");
    Match* m = app.debugMatch();
    if (m) {
        LOGI("izle: kullanıcı takımı %d, ev %s, deplasman %s", m->userTeam, m->teams[0]->name.c_str(), m->teams[1]->name.c_str());
        tap(W * 0.5f, H * 0.5f); run(0.5f);
        app.debugFastForward(1300); run(0.3f);
        if (m->half == 2 && app.debugScreen() == SC_MATCH) { m->phase = PH_PLAY; m->gameSec = 5400 + m->addedTime + 1; }
        LOGI("izle: devre %d, skor %d-%d, ekran %d", m->half, m->score[0], m->score[1], (int)app.debugScreen());
        run(3.5f);
        shot("izle_sonu");
    }
    // bitmiş gerçek maçı oyna
    app.debugBulten("2026-12-15"); run(0.5f);
    app.debugBultenPick(9901, 0);
    run(1.5f);
    m = app.debugMatch();
    LOGI("oyna: maç %s, kullanıcı takımı %d", m ? "var" : "yok", m ? m->userTeam : -9);
    if (m) {
        tap(W * 0.5f, H * 0.5f); run(0.3f);
        m->phase = PH_PLAY; m->phaseT = 0;
        m->half = 2; m->gameSec = 5400 + m->addedTime + 1; run(3.5f);
        shot("oyna_sonu");
        LOGI("oyna: ekran %d (SC_FULLTIME=%d)", (int)app.debugScreen(), (int)SC_FULLTIME);
    }
    // verisi olmayan takımlar: hata mesajı
    app.debugBulten("2026-12-15"); run(0.5f);
    app.debugBultenPick(9905, 0);
    run(3.0f);
    shot("hata");
    LOGI("hata: ekran %d, maç %s", (int)app.debugScreen(), app.debugMatch() ? "var" : "yok");
}

// Uçtan uca arayüz akışı: menü -> takım seçimi (sahte SStats) -> maç öncesi -> maç -> duraklat -> devre -> maç sonu
static void uiFlow(Offscreen* (*makeOff)(int, int), const std::string& outDir) {
    int W = 1356, H = 610;
    Offscreen* off = makeOff(W, H);
    App app;
    if (!app.init()) { LOGI("app init başarısız"); return; }
    app.resize(W, H);
    double t = 1.0;
    float u = H / 400.0f;
    auto run = [&](float sec) { int n = (int)(sec * 60); for (int i = 0; i < n; i++) { t += 1.0 / 60; offBind(off); app.frame(t); } };
    auto shot = [&](const char* n) { offSave(off, outDir + "/ui_" + n + ".png"); LOGI("ekran: %s", n); };
    auto tap = [&](float x, float y) { app.pointer(1, 0, x, y); run(0.05f); app.pointer(1, 2, x, y); run(0.05f); };
    run(1.6f); shot("menu");
    tap(30 * u + 130 * u, 160 * u + 16 * u); run(0.8f); shot("select");
    float x0 = 22 * u, x1 = W - 22 * u, cw = (x1 - x0 - 60 * u) * 0.5f;
    tap(x0 + cw - 150 * u + 64 * u, 62 * u + 168 * u - 46 * u + 15 * u); run(0.5f);
    tap(18 * u + 100 * u, 50 * u + 30 * u + 14 * u); run(1.0f); shot("picker");
    tap(18 * u + 230 * u + 12 * u + 60 * u, 50 * u + 26 * u); run(2.0f); shot("select_remote");
    tap(x1 - 250 * u + 120 * u, H - 72 * u + 25 * u); run(2.5f); shot("prematch");
    tap(W * 0.5f, H * 0.5f); run(1.5f);
    // maç: sol başparmakla sağa yürü, sonra pas
    app.pointer(2, 0, 120 * u, H - 100 * u); run(0.1f); app.pointer(2, 1, 170 * u, H - 100 * u); run(2.0f);
    app.pointer(2, 2, 170 * u, H - 100 * u); run(4.0f); shot("match");
    app.key(KEY_RIGHT, true); app.key(KEY_E, true); run(2.0f); app.key(KEY_RIGHT, false); app.key(KEY_E, false);
    app.key(KEY_S, true); run(0.2f); app.key(KEY_S, false); run(1.0f); shot("match2");
    app.key(KEY_ESC, true); run(0.1f); app.key(KEY_ESC, false); run(0.5f); shot("pause");
    app.key(KEY_ESC, true); run(0.1f); app.key(KEY_ESC, false); run(30.0f); shot("match3");
}

// Kamera açıları: gerçek uygulama akışıyla maça girip her açıdan bir kare
static void camFlow(Offscreen* (*makeOff)(int, int), const std::string& outDir) {
    int W = 1356, H = 610;
    Offscreen* off = makeOff(W, H);
    App app;
    if (!app.init()) return;
    app.resize(W, H);
    double t = 1.0;
    float u = H / 400.0f;
    auto run = [&](float sec) { int n = (int)(sec * 60); for (int i = 0; i < n; i++) { t += 1.0 / 60; offBind(off); app.frame(t); } };
    auto tap = [&](float x, float y) { app.pointer(1, 0, x, y); run(0.05f); app.pointer(1, 2, x, y); run(0.05f); };
    run(0.5f);
    tap(30 * u + 130 * u, 160 * u + 16 * u); run(0.4f);
    float x1 = W - 22 * u;
    tap(x1 - 250 * u + 120 * u, H - 72 * u + 25 * u); run(1.0f);
    tap(W * 0.5f, H * 0.5f); run(1.0f);
    app.debugFastForward(20); run(0.3f);
    for (int c = 0; c < CAM_COUNT; c++) {
        app.debugCam(c); run(0.9f);
        offSave(off, outDir + strf("/cam_%d.png", c));
        LOGI("kamera %d: %s", c, CAM_NAMES[c]);
    }
    // HUD düğmesiyle açı değiştirme
    app.debugCam(0); run(0.2f);
    tap(W - 52 * u - 75 * u, 11 * u + 13 * u); run(0.3f);
    LOGI("HUD kamera düğmesi sonrası mod: %d (beklenen 1)", app.debugCamMode());
}

// Maç akışı: gol + tekrar, kullanıcı duran topu, devre arası, maç sonu, antrenman
static void uiFlow2(Offscreen* (*makeOff)(int, int), const std::string& outDir) {
    int W = 1356, H = 610;
    Offscreen* off = makeOff(W, H);
    App app;
    if (!app.init()) return;
    app.resize(W, H);
    double t = 1.0;
    float u = H / 400.0f;
    auto run = [&](float sec) { int n = (int)(sec * 60); for (int i = 0; i < n; i++) { t += 1.0 / 60; offBind(off); app.frame(t); } };
    auto shot = [&](const char* n) { offSave(off, outDir + "/ui2_" + n + ".png"); LOGI("ekran: %s (ekran durumu %d)", n, (int)app.debugScreen()); };
    auto tap = [&](float x, float y) { app.pointer(1, 0, x, y); run(0.05f); app.pointer(1, 2, x, y); run(0.05f); };
    run(0.5f);
    tap(30 * u + 130 * u, 160 * u + 16 * u); run(0.4f);           // hızlı maç
    float x1 = W - 22 * u;
    tap(x1 - 250 * u + 120 * u, H - 72 * u + 25 * u); run(1.0f);  // maça başla
    tap(W * 0.5f, H * 0.5f); run(1.0f);                            // girişi geç
    app.debugFastForward(25); run(0.5f); shot("play");
    app.debugGoal(0); run(1.2f); shot("goal");
    run(2.6f); shot("replay");
    tap(W * 0.5f, H * 0.4f); run(0.5f);
    // kullanıcı takımının duran topu
    Match* m = app.debugMatch();
    for (int i = 0; i < 400 && m; i++) {
        app.debugFastForward(1.0f);
        if (m->phase == PH_SETPIECE && m->taker >= 0 && m->pl[m->taker].team == m->userTeam && m->restart != RS_KICKOFF) break;
    }
    run(2.0f); shot("setpiece");
    app.key(KEY_S, true); run(0.15f); app.key(KEY_S, false); run(1.5f); shot("setpiece_after");
    // devre arası
    m = app.debugMatch();
    if (m) { m->gameSec = 2700 + m->addedTime - 1; }
    for (int i = 0; i < 60 && app.debugScreen() == SC_MATCH; i++) { app.debugFastForward(1.0f); run(0.05f); }
    run(2.0f); shot("halftime");
    tap(W * 0.5f, H - 58 * u + 20 * u); run(1.0f);
    m = app.debugMatch();
    if (m) { m->gameSec = 5400 + m->addedTime - 1; }
    for (int i = 0; i < 60 && app.debugScreen() == SC_MATCH; i++) { app.debugFastForward(1.0f); run(0.05f); }
    run(2.5f); shot("fulltime");
    tap(W * 0.5f + 10 * u + 100 * u, H - 58 * u + 20 * u); run(1.0f);  // ana menü
    tap(30 * u + 130 * u, 160 * u + 2 * 38 * u + 16 * u); run(2.0f);   // antrenman (menüde 3. sıra)
    app.debugFastForward(3); run(1.0f); shot("training");
}

int runDesktopTests(int argc, char** argv, Offscreen* (*makeOff)(int, int)) {
    std::string cmd = argc > 1 ? argv[1] : "stadium";
    std::string out = argc > 2 ? argv[2] : "out";
    if (cmd == "stadium") shotStadium(makeOff, out);
    if (cmd == "players") shotPlayers(makeOff, out);
    if (cmd == "anims") shotAnims(makeOff, out);
    if (cmd == "match") matchShots(makeOff, out, argc > 3 ? atoi(argv[3]) : 1);
    if (cmd == "ui") uiFlow(makeOff, out);
    if (cmd == "modes") modesFlow(makeOff, out);
    if (cmd == "intro") introFlow(makeOff, out);
    if (cmd == "bulten") bultenFlow(makeOff, out);
    if (cmd == "gesture") gestureFlow(makeOff, out);
    if (cmd == "watch") watchFlow(makeOff, out);
    if (cmd == "pass") { passTest(false); passTest(true); }
    if (cmd == "cams") camFlow(makeOff, out);
    if (cmd == "perf") perfTest(makeOff, argc > 2 ? atoi(argv[2]) : 1280, argc > 3 ? atoi(argv[3]) : 576, argc > 4 ? atoi(argv[4]) : 10);
    if (cmd == "ui2") uiFlow2(makeOff, out);
    if (cmd == "takimguc") teamPower();
    if (cmd == "guc") strengthTest(argc > 2 ? atoi(argv[2]) : 6, argc > 3 ? (float)atof(argv[3]) : 300.0f, argc > 4 ? (float)atof(argv[4]) : 90.0f, argc > 5 ? (float)atof(argv[5]) : 62.0f);
    if (cmd == "sim") simMatches(argc > 2 ? atoi(argv[2]) : 4, argc > 3 ? (float)atof(argv[3]) : 300.0f);
    return 0;
}
