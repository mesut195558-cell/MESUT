#include "app.h"
#include "teams.h"
#include "../core/json.h"
#include "../platform/platform.h"
#include <algorithm>

static const vec4 INK = rgbaHex(0x0A0D12), INK2 = rgbaHex(0x141A23), LINE = rgbaHex(0x29344A), ACC = rgbaHex(0xD4FF3A),
                  TXT = rgbaHex(0xF2F4EE), MUT = rgbaHex(0x8D98A8), RED = rgbaHex(0xFF4B3A), GOLD = rgbaHex(0xFFC83D);
static const char* API_KEY = "s5fatd4r9wf8f0rv";
static vec4 withA(vec4 c, float a) { return vec4(c.x, c.y, c.z, c.w * a); }
static vec4 col3(vec3 c, float a = 1) { return vec4(c.x, c.y, c.z, a); }

// ======================= Kurulum =======================
bool App::init() {
    std::vector<uint8_t> fUI, fDisp;
    plat::readAsset("font_ui.ttf", fUI);
    plat::readAsset("font_display.ttf", fDisp);
    if (!r.init(11, fDisp)) { LOGI("renderer başlatılamadı"); return false; }
    if (!ar.init(fUI)) { LOGI("karakter yüklenemedi"); return false; }
    if (!anim.load(ar.asset.skel)) { LOGI("animasyon yüklenemedi"); return false; }
    if (!ui.init(fUI, fDisp)) { LOGI("arayüz başlatılamadı"); return false; }
    mv.init(&r, &ar);
    if (!plat::debugFlag("nopost")) post.init(); else post.disable();
    if (const char* q = getenv("SAHA_QUALITY")) set.quality = atoi(q);
    loadSettings();
    audio.enabled = set.sound;
    audio.init();
    data.init(API_KEY);
    builtin = builtinTeams();
    sel[0].builtinIdx = 0; sel[1].builtinIdx = 1;
    data.loadLeagues();
    ready = true;
    return true;
}

void App::resize(int w, int h) {
    W = w; H = h;
    int t, b;
    plat::safeInsets(insetL, t, insetR, b);
    layoutButtons();
}

void App::loadSettings() {
    std::vector<uint8_t> d;
    if (!plat::readFile(plat::storageDir() + "/settings.json", d)) return;
    Json j = Json::parse(std::string(d.begin(), d.end()));
    set.camMode = (int)clampf((float)j["camMode"].num(0), 0, CAM_COUNT - 1);
    set.quality = (int)clampf((float)j["quality"].num(3), 0, 3);
    set.gameSpeed = (int)clampf((float)j["speed"].num(1), 0, 2);
    set.showFps = j["fps"].num(1) != 0;
    set.assist = j["assist"].num(1) != 0;
    set.controlType = (int)clampf((float)j["ctrl"].num(1), 0, 1);
    set.lastHome = (long long)j["lastHome"].num(0); set.lastAway = (long long)j["lastAway"].num(0); set.lastLeague = (long long)j["lastLeague"].num(0);
    set.camZoom = (int)j["cam"].num(1); set.difficulty = (int)j["diff"].num(1); set.halfMin = (int)j["half"].num(3);
    set.sound = j["sound"].num(1) != 0; set.vibrate = j["vib"].num(1) != 0; set.hints = j["hints"].num(1) != 0; set.userSide = (int)j["side"].num(0);
}

void App::saveSettings() {
    Json j = Json::object();
    j.set("cam", Json::of(set.camZoom)).set("diff", Json::of(set.difficulty)).set("half", Json::of(set.halfMin))
        .set("sound", Json::of(set.sound ? 1 : 0)).set("vib", Json::of(set.vibrate ? 1 : 0)).set("hints", Json::of(set.hints ? 1 : 0)).set("side", Json::of(set.userSide))
        .set("camMode", Json::of(set.camMode)).set("quality", Json::of(set.quality)).set("speed", Json::of(set.gameSpeed)).set("fps", Json::of(set.showFps ? 1 : 0)).set("assist", Json::of(set.assist ? 1 : 0)).set("ctrl", Json::of(set.controlType))
        .set("lastHome", Json::of((double)set.lastHome)).set("lastAway", Json::of((double)set.lastAway)).set("lastLeague", Json::of((double)set.lastLeague));
    std::string s = j.dump();
    plat::writeFile(plat::storageDir() + "/settings.json", s.data(), s.size());
}

void App::goTo(Screen s) {
    prevScreen = screen; screen = s; screenT = 0;
    if (s == SC_MENU || s == SC_SELECT) audio.setCrowd(0.25f, 0);
}

// ======================= Takımlar =======================
const TeamInfo* App::teamFor(int side) {
    if (!sel[side].remote) return &builtin[sel[side].builtinIdx];
    auto it = data.teams.find(sel[side].ref.id);
    return it != data.teams.end() ? &it->second : nullptr;
}

bool App::teamReady(int side) { return teamFor(side) != nullptr; }

void App::prepareTeamColors(TeamInfo& t, int64_t id) {
    vec3 a, b;
    if (id && knownKit(t)) {   // tanınan kulüp: gerçek forma renkleri
        if (t.gkCol.x < 0) t.gkCol = vec3(0.2f, 0.85f, 0.4f);
        return;
    }
    if (id && data.logoColors(id, a, b)) {
        t.colA = a; t.colB = b;
    } else if (id) {
        Rng rr((uint32_t)id);
        static const vec3 pal[] = {{0.8f, 0.1f, 0.12f}, {0.1f, 0.3f, 0.75f}, {0.95f, 0.8f, 0.1f}, {0.1f, 0.55f, 0.25f}, {0.5f, 0.1f, 0.25f}, {0.95f, 0.5f, 0.1f}, {0.1f, 0.1f, 0.12f}, {0.4f, 0.65f, 0.95f}};
        t.colA = pal[rr.irange(0, 7)]; t.colB = vec3(0.97f, 0.97f, 0.97f);
    }
    t.awayA = colorDist(t.colA, vec3(1, 1, 1)) > 0.5f ? vec3(0.97f, 0.97f, 0.97f) : vec3(0.1f, 0.12f, 0.18f);
    t.awayB = t.colA;
    if (t.gkCol.x < 0) t.gkCol = vec3(0.2f, 0.85f, 0.4f);
}

// ======================= Maç =======================
void App::startMatch(bool tr) {
    training = tr;
    const TeamInfo* h = teamFor(0);
    const TeamInfo* a = teamFor(1);
    if (!h || !a) return;
    applyLineup(0); applyLineup(1);
    teamA = *h; teamB = *a;
    if (sel[0].remote && sel[1].remote) { set.lastHome = sel[0].ref.id; set.lastAway = sel[1].ref.id; set.lastLeague = sel[0].leagueId; saveSettings(); }
    prepareTeamColors(teamA, sel[0].remote ? sel[0].ref.id : 0);
    prepareTeamColors(teamB, sel[1].remote ? sel[1].ref.id : 0);
    if (sel[0].remote) teamA.logoTex = data.logo(sel[0].ref.id, sel[0].ref.logoUrl);
    if (sel[1].remote) teamB.logoTex = data.logo(sel[1].ref.id, sel[1].ref.logoUrl);
    if (sel[0].remote && sel[1].remote && sel[0].ref.id == sel[1].ref.id) teamB.name += " (B)";
    teamB.gkCol = colorDist(teamA.gkCol, teamB.gkCol) < 0.3f ? vec3(0.95f, 0.45f, 0.75f) : teamB.gkCol;
    applyKits(teamA, false, nullptr);
    applyKits(teamB, true, &teamA);
    match.reset(new Match());
    match->anim = &anim;
    match->skel = &ar.asset.skel;
    static const float diffs[4] = {0.15f, 0.45f, 0.72f, 0.95f};
    match->difficulty = diffs[std::max(0, std::min(3, set.difficulty))];
    int ut = tr ? 0 : (set.userSide == 2 ? -1 : set.userSide);   // 2: iki takım da yapay zekâ (izleme)
    watchMul = 1;
    // oyun hızı simülasyonu hızlandırır; devrenin gerçek süresi seçilen dakika kalır
    match->init(&teamA, &teamB, ut, set.halfMin * 60.0f * speedMul(), (uint32_t)(plat::timeSec() * 1000));
    match->assist = set.assist;
    match->introLen = (tr || plat::debugFlag("nointro")) ? 0.1f : 9.0f;
    if (tr) {
        match->trainingMode = true;
        for (int i = 1; i < NPL; i++) { match->pl[NPL + i].sentOff = true; match->pl[NPL + i].pos = vec2(-30 + i * 3.0f, pitch::HW + 9); }
        // antrenman doğrudan oyunda başlar: top kontrol edilen oyuncunun önünde
        Match& m = *match;
        int c = 10;
        m.controlled = c;
        m.pl[c].pos = vec2(m.dir[0] * 22.0f, 0); m.pl[c].facing = angleOf(vec2((float)m.dir[0], 0));
        m.ball = Ball(); m.ball.pos = vec3(m.pl[c].pos.x + m.dir[0] * 0.8f, pitch::BALL_R, 0);
        m.phase = PH_PLAY; m.phaseT = 0;
    }
    mv.setTeams(teamA, teamB);
    cam = CamCtl(); cam.mode = set.camMode;
    simAcc = 0; replaying = false; goalWait = -1; banners.clear();
    for (auto& b : btn) { b.ptr = -1; b.down = b.rel = false; b.held = 0; }
    joyPtr = -1;
    introT = 0;
    goTo(tr ? SC_MATCH : SC_PREMATCH);
    audio.setCrowd(0.55f, 0.2f);
}

void App::layoutButtons() {
    float u = H / 400.0f;
    float R = W - std::max(insetR, 0) - 6 * u;
    btn[0] = {"ŞUT", "KAY", {R - 58 * u, H - 70 * u}, 38 * u};
    btn[1] = {"PAS", "PRES", {R - 140 * u, H - 46 * u}, 32 * u};
    btn[2] = {"ARA PAS", "2. PRES", {R - 128 * u, H - 126 * u}, 27 * u};
    btn[3] = {"ORTA", "—", {R - 46 * u, H - 156 * u}, 27 * u};
    btn[4] = {"DEPAR", "DEPAR", {R - 218 * u, H - 38 * u}, 28 * u};
    btn[5] = {"ÇALIM", "DEĞİŞ", {R - 205 * u, H - 108 * u}, 24 * u};
    btn[6] = {"II", "II", {W - std::max(insetR, 0) - 26 * u, 24 * u}, 17 * u};
}

void App::banner(const std::string& t, const std::string& sub, vec4 c, float dur) {
    banners.push_back({t, sub, c, 0, dur});
    if (banners.size() > 3) banners.erase(banners.begin());
}

UserInput App::buildInput(float dt) {
    UserInput in;
    float u = H / 400.0f;
    vec2 mv(0, 0);
    if (joyPtr >= 0) {
        vec2 d = (joyCur - joyBase) / (52 * u);
        if (length(d) > 1) d = normalize(d);
        if (length(d) > 0.16f) mv = d;
    }
    bool gesture = set.controlType == 1 && match && match->userTeam >= 0;
    bool gFar = false;
    if (gesture && gL.id >= 0) {
        vec2 d = (gL.cur - gL.start) / (52 * u);
        float l = length(d);
        if (l > 1) d = d / l;
        mv = l > 0.16f ? d : vec2();
        gFar = l > 0.85f;   // uzağa sürükleme = depar
    }
    // klavye / oyun kolu
    vec2 km((keys[KEY_RIGHT] ? 1.0f : 0.0f) - (keys[KEY_LEFT] ? 1.0f : 0.0f), (keys[KEY_DOWN] ? 1.0f : 0.0f) - (keys[KEY_UP] ? 1.0f : 0.0f));
    if (length(km) > 0) mv = normalize(km);
    if (length(padL) > 0.2f) mv = clampLen(padL, 1.0f);
    // ekran yönünü kameranın yer düzlemindeki yönüne çevir (sağ, yukarı)
    vec2 fw = cam.fwd, rt(-fw.y, fw.x);
    in.move = rt * mv.x + fw * (-mv.y);
    in.sprint = btn[4].down || keys[KEY_E] || keys[KEY_SHIFT] || padRT > 0.4f;
    auto combine = [&](int b, Key k1, Key k2, bool& down, bool& rel, float& held) {
        bool d = btn[b].down || keys[k1] || keys[k2];
        bool r = btn[b].rel || (!keys[k1] && keysPrev[k1]) || (!keys[k2] && keysPrev[k2]);
        float h = std::max(btn[b].held, std::max(keyHeld[k1], keyHeld[k2]));
        down = d; rel = r; held = h;
    };
    combine(0, KEY_D, PAD_B, in.shootDown, in.shootRel, in.shootHeld);
    combine(1, KEY_S, PAD_A, in.passDown, in.passRel, in.passHeld);
    combine(2, KEY_W, PAD_Y, in.throughDown, in.throughRel, in.throughHeld);
    combine(3, KEY_A, PAD_X, in.lobDown, in.lobRel, in.lobHeld);
    bool hasBall = match && match->ball.owner == match->controlled && match->controlled >= 0;
    bool skillBtn = btn[5].rel || (keys[KEY_Z] && !keysPrev[KEY_Z]) || (keys[PAD_RB] && !keysPrev[PAD_RB]);
    bool switchBtn = (!hasBall && btn[5].rel) || (keys[KEY_Q] && !keysPrev[KEY_Q]) || (keys[PAD_LB] && !keysPrev[PAD_LB]);
    in.skill = hasBall && skillBtn;
    in.switchP = switchBtn;
    if (gesture) {
        Match& m = *match;
        bool defense = m.ball.owner >= 0 && m.pl[m.ball.owner].team != m.userTeam;
        bool rHold = gR.id >= 0 && lastNow - gR.t0 > 0.12 && gR.maxD < 22 * u;
        in.sprint = in.sprint || gFar || (defense && gR.id >= 0);
        if (defense && rHold) in.passDown = true;                       // basılı tut: pres
        if (gev.teamPress) in.throughDown = true;                        // takım presi
        if (gev.shoot) { in.shootRel = true; in.shootHeld = gev.power; in.finesse = gev.finesse; if (gev.finesse) { in.hasAim = true; in.aim = gev.dir; } }
        if (gev.pass) { in.passRel = true; in.passHeld = gev.power; in.hasAim = true; in.aim = gev.dir; }
        if (gev.skill) { in.skill = hasBall; in.hasAim = true; in.aim = gev.dir; }
        if (gev.passGo) { in.passGo = true; in.goDir = gev.goDir; }
        in.faceGoal = gev.faceGoal;
        in.shoulder = gev.shoulder;
        in.shield = shieldOn && gR.id >= 0;
        gev = GestEv();
    }
    (void)dt;
    return in;
}

void App::handleEvents() {
    Match& m = *match;
    for (auto& e : m.events) {
        switch (e.kind) {
        case MatchEvent::GOAL: {
            TeamInfo* t = m.teams[e.team];
            std::string who = e.player >= 0 ? m.pl[e.player].info->shortName : "";
            banner("GOL!", upperTR(t->name) + (who.empty() ? "" : "  •  " + upperTR(who)), col3(t->colA), 3.2f);
            audio.play(SND_ROAR, 1.0f); audio.play(SND_NET, 0.8f);
            if (set.vibrate) plat::vibrate(120);
            goalWait = 2.6f;
            break;
        }
        case MatchEvent::OFFSIDE: banner("OFSAYT", upperTR(m.teams[e.team]->shortName), GOLD); audio.play(SND_WHISTLE_S, 0.8f); break;
        case MatchEvent::FOUL: banner("FAUL", "", RED, 1.2f); audio.play(SND_WHISTLE_S, 0.9f); break;
        case MatchEvent::YELLOW: banner("SARI KART", upperTR(m.pl[e.player].info->shortName), GOLD, 2.0f); break;
        case MatchEvent::RED: banner("KIRMIZI KART", upperTR(m.pl[e.player].info->shortName), RED, 2.4f); audio.play(SND_OOH, 0.8f); break;
        case MatchEvent::PENALTY: banner("PENALTI!", upperTR(m.teams[e.team]->name), RED, 2.2f); audio.play(SND_OOH, 0.9f); break;
        case MatchEvent::CORNER: banner("KORNER", "", TXT, 1.0f); break;
        case MatchEvent::THROWIN: break;
        case MatchEvent::GOALKICK: banner("AUT", "", TXT, 0.9f); break;
        case MatchEvent::HALFTIME: audio.play(SND_WHISTLE_END, 1.0f); break;
        case MatchEvent::FULLTIME: audio.play(SND_WHISTLE_END, 1.0f); break;
        case MatchEvent::KICKOFF: audio.play(SND_WHISTLE_S, 0.9f); break;
        case MatchEvent::POST: audio.play(SND_POST, 0.9f); audio.play(SND_OOH, 0.9f); break;
        case MatchEvent::SAVE: audio.play(SND_APPLAUSE, 0.6f); if (e.strength > 0) audio.play(SND_OOH, 0.6f); break;
        case MatchEvent::KICK: {
            float s = e.strength;
            audio.play(s > 18 ? SND_KICK_H : SND_KICK_S, clampf(0.35f + s / 30.0f, 0.3f, 1.0f), 1.0f + (rand() % 100 - 50) * 0.002f, clampf(m.ball.pos.x / 60.0f, -0.6f, 0.6f));
            break;
        }
        case MatchEvent::NET: if (e.strength > 2) audio.play(SND_NET, clampf(e.strength / 20.0f, 0.2f, 0.8f)); break;
        case MatchEvent::BOUNCE: audio.play(SND_BOUNCE, clampf(e.strength / 10.0f, 0.1f, 0.5f)); break;
        default: break;
        }
    }
}

void App::stepMatch(float dt) {
    Match& m = *match;
    // tekrar: simülasyon donar
    if (replaying) {
        replayT += dt * 0.65f;
        float total = (replayEnd - replayStart) / 30.0f;
        bool skip = false;
        for (auto& p : ui.pointers) if (p.released && !p.consumed) { skip = true; p.consumed = true; }
        if (keys[KEY_ENTER] || keys[PAD_A] || keys[KEY_SPACE]) skip = true;
        if (replayT >= total || skip) { replaying = false; }
        return;
    }
    if (goalWait > 0) {
        goalWait -= dt;
        if (goalWait <= 0 && m.goalReplayFrames > 60) {
            replaying = true; replayT = 0;
            replayEnd = std::min((int)m.replay.size(), m.goalReplayFrames + 30);
            replayStart = std::max(0, replayEnd - 30 * 7);
            replayAngle = rand() % 2;
        }
    }
    simAcc += dt * speedMul() * (m.userTeam < 0 ? (float)watchMul : 1.0f);
    int n = 0;
    UserInput in = buildInput(dt);
    while (simAcc >= SIM_DT && n < 9) {
        m.step(&in);
        handleEvents();
        // tek seferlik düğme olaylarını tüket
        in.shootRel = in.passRel = in.throughRel = in.lobRel = false; in.skill = false; in.switchP = false;
        simAcc -= SIM_DT;
        n++;
    }
    if (n == 9) simAcc = 0;
    for (auto& b : btn) b.rel = false;
    for (int k = 0; k < KEY_COUNT; k++) keysPrev[k] = keys[k];
    cam.broadcast(m, dt);
    // seyirci sesi: topun kaleye yakınlığına göre
    float danger = 0;
    if (m.phase == PH_PLAY) {
        float bx = std::fabs(m.ball.pos.x);
        danger = saturate((bx - 30) / 22.0f) * (std::fabs(m.ball.pos.z) < 20 ? 1.0f : 0.5f);
    }
    audio.setCrowd(0.45f + 0.35f * danger + 0.2f * m.excitement, danger + m.excitement);
    if (m.phase == PH_HALFTIME && screen == SC_MATCH && m.phaseT > 1.5f) goTo(SC_HALFTIME);
    if (m.phase == PH_FULLTIME && screen == SC_MATCH && m.phaseT > 2.0f) goTo(SC_FULLTIME);
}

// ======================= Ana döngü =======================
void App::updatePerf(double realDt) {
    float d = (float)std::min(realDt, 0.25);
    perfEma = perfEma * 0.92f + d * 0.08f;
    fpsVal = 1.0f / std::max(perfEma, 1e-3f);
    if (set.quality != 3 || paused) return;
    perfT += d;
    if (perfT < 1.0f) return;
    perfT = 0;
    // kare süresine göre çözünürlük: yavaşsa hemen düş, uzun süre akıcıysa yavaşça yüksel
    if (perfEma > 1.0f / 50.0f && perfScale > 0.5f) { perfScale = std::max(0.5f, perfScale * 0.86f); perfGood = 0; }
    else if (perfEma < 1.0f / 57.0f) { if (++perfGood >= 6 && perfScale < 1.0f) { perfScale = std::min(1.0f, perfScale * 1.08f); perfGood = 0; } }
    else perfGood = 0;
}

// Açılışta gerçek takımlar: son seçilenler ya da Süper Lig'den Galatasaray - Fenerbahçe (logolarıyla)
void App::autoPickDefaults() {
    if (autoPicked || sel[0].remote || sel[1].remote) return;
    if (data.leaguesState == LS_ERROR) { autoPicked = true; return; }   // internet yok: kurgusal takımlar kalır
    if (data.leaguesState != LS_READY || data.leagues.empty()) return;
    const LeagueRef* L = nullptr;
    for (auto& l : data.leagues) if (set.lastLeague && l.id == set.lastLeague) { L = &l; break; }
    if (!L) L = &data.leagues[0];
    auto st = data.leagueState.find(L->id);
    if (st == data.leagueState.end() || st->second == LS_IDLE) { data.loadLeagueTeams(*L); return; }
    if (st->second == LS_LOADING) return;
    auto& teams = data.leagueTeams[L->id];
    if (st->second == LS_ERROR || teams.size() < 2) { autoPicked = true; return; }
    auto find = [&](long long id, const char* name) -> int {
        for (size_t i = 0; i < teams.size(); i++)
            if ((id && teams[i].id == id) || (!id && name && teams[i].name.find(name) != std::string::npos)) return (int)i;
        return -1;
    };
    int a = set.lastHome ? find(set.lastHome, nullptr) : -1, b = set.lastAway ? find(set.lastAway, nullptr) : -1;
    if (a < 0) a = find(0, "Galatasaray");
    if (b < 0 || b == a) b = find(0, "Fenerbah");
    if (a < 0) a = 0;
    if (b < 0 || b == a) b = a == 0 ? 1 : 0;
    for (int s = 0; s < 2; s++) {
        const TeamRef& r = teams[s == 0 ? a : b];
        sel[s].remote = true; sel[s].ref = r; sel[s].leagueId = L->id;
        data.loadTeam(r); data.logo(r.id, r.logoUrl);
    }
    autoPicked = true;
}

static void introCamera(const Match& m, Camera& c, float aspect);
void App::frame(double now) {
    updatePerf(lastNow > 0 ? now - lastNow : 1.0 / 60.0);
    autoPickDefaults();
    float dt = lastNow > 0 ? (float)std::min(0.1, now - lastNow) : 1.0f / 60.0f;
    lastNow = now;
    // 3D sahne hedefi: kaliteye göre çözünürlük, MSAA, gölge ve seyirci yoğunluğu
    GLint target = 0;   // Android: pencere yüzeyi her zaman 0 (emülatörde sorgulanan değer bağlanınca çöküyor)
#ifndef __ANDROID__
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &target);   // masaüstü test aracı: ekran dışı hedef
#endif
    {
        int q = set.quality;
        int maxH = q == 0 ? 600 : (q == 1 ? 810 : 1080);
        float sc = q == 3 ? perfScale : 1.0f;
        int sh = std::max(std::min(H, 240), std::min(H, (int)(maxH * sc)));
        int sw = std::max(1, (int)((float)W * sh / std::max(1, H) + 0.5f));
        // Düşük kalite: ara tampon yok, doğrudan ekrana (en sade ve her cihazda güvenli yol)
        bool ok = q != 0 && post.begin(sw, sh, 4);
        RW = ok ? sw : W; RH = ok ? sh : H; postOn = ok;
        if (!ok) { glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)target); glViewport(0, 0, W, H); }
        static const int lightsQ[3] = {1, 2, 4};
        static const float crowdQ[3] = {0.45f, 0.7f, 1.0f}, bloomQ[3] = {0.0f, 0.2f, 0.24f};
        if (q == 3) {
            ar.shadowLights = perfScale > 0.82f ? 4 : (perfScale > 0.64f ? 2 : 1);
            r.crowdFrac = perfScale > 0.82f ? 1.0f : (perfScale > 0.64f ? 0.75f : 0.5f);
            postP.bloom = perfScale > 0.55f ? 0.24f : 0.0f;
        } else { ar.shadowLights = lightsQ[q]; r.crowdFrac = crowdQ[q]; postP.bloom = bloomQ[q]; }
        postP.sharpen = RH < H ? 0.12f + 0.45f * (1.0f - (float)RH / H) : 0.0f;
    }
    if (paused) dt = 0;
    time += dt;
    screenT += dt;
    data.update();
    for (int k = 0; k < KEY_COUNT; k++) keyHeld[k] = keys[k] ? keyHeld[k] + dt : 0;
    for (auto& b : btn) if (b.down) b.held += dt;
    float aspect = (float)W / std::max(1, H);
    switch (screen) {
    case SC_MENU:
    case SC_SELECT:
    case SC_SETTINGS:
        drawBackground3D(time);
        break;
    case SC_PREMATCH: {
        introT += dt;
        Match& m = *match;
        // giriş: köşeden yayın kamerasına süzülme
        float k = smooth01(introT / 6.0f);
        // köşe bayrağı üstünden süzülüp orta sahaya bakan yayın açısına iner
        float ang = lerpf(0.55f, 1.5708f, k);
        float rad = lerpf(46.0f, 37.0f, k);
        Camera c;
        c.eye = vec3(std::cos(ang) * rad * 1.15f, lerpf(26.0f, 15.5f, k), std::sin(ang) * rad);
        c.target = vec3(lerpf(-14.0f, 0.0f, k), lerpf(1.5f, 0.6f, k), 0);
        c.fovy = lerpf(52.0f, 31.0f, k) * DEG;
        c.update(aspect);
        for (auto& p : m.pl) { p.anim.update(anim, AnimInput(), dt, p.pose); }
        mv.draw(m, c, time, RW, RH, false);
        audio.setCrowd(0.6f, 0.3f);
        break;
    }
    case SC_MATCH:
    case SC_HALFTIME:
    case SC_FULLTIME: {
        Match& m = *match;
        if (screen == SC_MATCH && !paused) stepMatch(dt);
        Camera c;
        if (replaying && !m.replay.empty()) {
            float fi = replayStart + replayT * 30.0f;
            int i0 = (int)clampf(fi, 0, (float)m.replay.size() - 1);
            const ReplayFrame& f = m.replay[i0];
            vec3 b = f.ball;
            int gs = m.lastGoalTeam >= 0 ? m.dir[m.lastGoalTeam] : 1;
            if (replayAngle == 0) { c.eye = vec3(gs * (pitch::HL + 9.0f), 2.6f, b.z * 0.4f + 6.0f); c.target = b; c.fovy = 40 * DEG; }
            else { c.eye = vec3(b.x - gs * 8.0f, 4.0f, b.z + 16.0f); c.target = b + vec3(0, 0.5f, 0); c.fovy = 38 * DEG; }
            c.update(aspect);
            mv.drawReplay(m, f, c, time, RW, RH);
        } else if (inIntro()) {
            introCamera(m, c, aspect);
            mv.draw(m, c, time, RW, RH, false);
        } else {
            cam.apply(c, aspect);
            if (shake > 0) { c.eye += vec3(std::sin(time * 70) * shake, std::cos(time * 63) * shake, 0); c.update(aspect); shake -= dt; }
            mv.draw(m, c, time, RW, RH, screen == SC_MATCH);
        }
        break;
    }
    }
    if (postOn) post.end((GLuint)target, W, H, postP);
    // ---------------- Arayüz ----------------
    ui.begin(W, H, time);
    switch (screen) {
    case SC_MENU: drawMenu(); break;
    case SC_SELECT: drawSelect(); break;
    case SC_SETTINGS: drawSettings(); break;
    case SC_SQUAD: drawSquad(); break;
    case SC_COMP: drawComp(); break;
    case SC_BULTEN: drawBulten(); break;
    case SC_PREMATCH: drawPrematch(); break;
    case SC_MATCH: drawMatchHUD(); if (!replaying && !inIntro()) drawControls(); break;
    case SC_HALFTIME: drawStats(false); break;
    case SC_FULLTIME: drawStats(true); break;
    }
    if (set.showFps) {
        float u = ui.u;
        ui.text(0, W - std::max(insetR, 0) - 8 * u, H - 16 * u, 11 * u, strf("%d FPS · %dp", (int)(fpsVal + 0.5f), RH), withA(TXT, 0.75f), AL_RIGHT);
    }
    ui.end();
}

// Yayın açılışı: stadyum üstü tur, oyuncuların önünden alçak kaydırma, kale arkasından vinç
static void introCamera(const Match& m, Camera& c, float aspect) {
    float t = m.phaseT, L = m.introLen, s1 = L * 0.36f, s2 = L * 0.70f;
    if (t < s1) {
        float k = t / s1, ang = 2.1f + k * 0.85f;
        c.eye = vec3(std::cos(ang) * 84.0f, lerpf(44.0f, 34.0f, k), std::sin(ang) * 62.0f);
        c.target = vec3(0, 0, 0); c.fovy = 50 * DEG;
    } else if (t < s2) {
        float k = (t - s1) / (s2 - s1); k = k * k * (3 - 2 * k);
        vec2 cen(0, 0);   // ev sahibi saha oyuncularının ortası: önlerinden alçak kaydırma
        for (int i = 1; i < NPL; i++) cen += m.pl[i].pos * (1.0f / (NPL - 1));
        float z = lerpf(-22.0f, 22.0f, k);
        c.eye = vec3(cen.x + m.dir[0] * 10.0f, 1.8f, z);
        c.target = vec3(cen.x - m.dir[0] * 4.0f, 1.2f, z * 0.6f);
        c.fovy = 46 * DEG;
    } else {
        float k = (t - s2) / (L - s2); k = k * k * (3 - 2 * k);
        c.eye = vec3(m.dir[0] * (pitch::HL + 8.0f), lerpf(2.8f, 18.0f, k), lerpf(7.0f, 0.0f, k));
        c.target = vec3(0, lerpf(1.6f, 0.0f, k), 0);
        c.fovy = lerpf(34.0f, 48.0f, k) * DEG;
    }
    c.update(aspect);
}

static std::string weekOf(const std::string& round);
void App::drawIntro() {
    float u = ui.u;
    Match& m = *match;
    for (auto& p : ui.pointers) if (p.pressed) m.phaseT = std::max(m.phaseT, m.introLen);   // dokun: atla
    float t = m.phaseT, L = m.introLen;
    float a = clampf(t / 0.6f, 0, 1) * clampf((L - t) / 0.5f, 0, 1);
    static const char* cap[3] = {"CANLI YAYIN", "TAKIMLAR SAHADA", "BAŞLAMA VURUŞU BİRAZDAN"};
    int shotI = t < L * 0.36f ? 0 : t < L * 0.70f ? 1 : 2;
    float bw = std::min((float)W - 60 * u, 640 * u), bx = W * 0.5f - bw * 0.5f, by = H - 104 * u;
    ui.para(Rect(bx, by, bw, 64 * u), 12 * u, withA(INK, 0.9f * a));
    ui.rect(Rect(bx + 12 * u, by - 22 * u, 190 * u, 22 * u), withA(ACC, 0.95f * a));
    ui.text(1, bx + 22 * u, by - 21 * u, 16 * u, cap[shotI], withA(INK, a));
    for (int s = 0; s < 2; s++) {
        TeamInfo* tm = m.teams[s];
        int64_t id = sel[s].remote ? sel[s].ref.id : 0;
        float cxr = s == 0 ? bx + 14 * u : bx + bw - 62 * u;
        if (a > 0.05f) crest(Rect(cxr, by + 8 * u, 48 * u, 48 * u), tm, id, tm->name, tm->logoUrl, tm->colA);
        ui.text(1, s == 0 ? bx + 72 * u : bx + bw - 72 * u, by + 16 * u, 26 * u, upperTR(tm->name), withA(TXT, a), s == 0 ? AL_LEFT : AL_RIGHT, bw * 0.5f - 110 * u);
    }
    ui.text(1, W * 0.5f, by + 18 * u, 22 * u, "–", withA(ACC, a), AL_CENTER);
    std::string tag = compMatch && comp.active() ? (comp.type == 1 ? std::string("KUPA • ") + comp.roundName() : strf("LİG • %d. HAFTA", comp.round + 1))
                    : bultenMatch ? upperTR(bGame.league) + (bGame.round.empty() ? std::string() : "  •  " + weekOf(bGame.round)) : std::string("HAZIRLIK MAÇI");
    ui.text(0, W * 0.5f, by + 46 * u, 11 * u, tag, withA(MUT, a), AL_CENTER);
    ui.text(0, W - std::max(14 * u, insetR + 8 * u), 14 * u, 12 * u, "Atlamak için dokun ›", withA(TXT, 0.8f), AL_RIGHT);
}

// Maç notu (3.0-10.0): gol, asist, şut, pas isabeti, top kapma, kurtarış, sonuç
static float matchRating(const Match& m, const Player& p) {
    const auto& s = p.ps;
    int gf = m.score[p.team], ga = m.score[1 - p.team];
    float r = 6.0f + 1.05f * s.goals + 0.65f * s.assists + 0.08f * s.shots + 0.22f * s.tackles + 0.035f * s.passOk;
    if (s.passes >= 6) r += (s.passOk / (float)s.passes - 0.78f) * 2.5f;
    if (p.role == R_GK) r += 0.45f * s.saves - 0.35f * ga + (ga == 0 ? 0.6f : 0.0f);
    else if (p.role == R_CB || p.role == R_FB) r += ga == 0 ? 0.5f : -0.12f * ga;
    r += gf > ga ? 0.3f : (gf < ga ? -0.25f : 0.0f);
    r -= 0.1f * s.fouls + 0.5f * p.yellow + (p.sentOff ? 1.5f : 0.0f);
    return clampf(r, 3.0f, 10.0f);
}

void App::drawRatings(float x, float y, float w, bool fin) {
    float u = ui.u;
    Match& m = *match;
    std::vector<std::pair<float, int>> rs;
    for (int i = 0; i < NALL; i++) {
        const Player& p = m.pl[i];
        if (m.trainingMode && p.team == 1) continue;
        rs.push_back({matchRating(m, p), i});
    }
    std::sort(rs.begin(), rs.end(), [](const std::pair<float, int>& a, const std::pair<float, int>& b) { return a.first > b.first; });
    if (rs.empty()) return;
    const Player& best = m.pl[rs[0].second];
    ui.text(0, x, y, 11 * u, fin ? "MAÇIN OYUNCUSU" : "İLK YARININ EN İYİSİ", ACC);
    ui.text(1, x, y + 12 * u, 20 * u, upperTR(best.info->name), TXT, AL_LEFT, w - 50 * u);
    ui.text(1, x + w, y + 10 * u, 24 * u, strf("%.1f", rs[0].first), GOLD, AL_RIGHT);
    ui.text(0, x, y + 42 * u, 11 * u, "OYUNCU NOTLARI", MUT);
    float yy = y + 58 * u;
    int n = std::min((int)rs.size(), (int)((H - 70 * u - yy) / (17 * u)));
    for (int k = 0; k < n; k++) {
        const Player& p = m.pl[rs[k].second];
        float r = rs[k].first;
        ui.rect(Rect(x, yy + 2 * u, 4 * u, 12 * u), col3(m.teams[p.team]->colA));
        std::string nm = upperTR(p.info->shortName.empty() ? p.info->name : p.info->shortName);
        std::string extra;
        if (p.ps.goals) extra += strf(" %dG", p.ps.goals);
        if (p.ps.assists) extra += strf(" %dA", p.ps.assists);
        if (p.role == R_GK && p.ps.saves) extra += strf(" %dK", p.ps.saves);
        ui.text(1, x + 10 * u, yy, 14 * u, nm + extra, TXT, AL_LEFT, w - 60 * u);
        vec4 rc = r >= 8.0f ? ACC : (r >= 6.5f ? TXT : rgbaHex(0xFF6B5A));
        ui.text(1, x + w, yy, 14 * u, strf("%.1f", r), rc, AL_RIGHT);
        yy += 17 * u;
    }
}

// ---------------- Kadro kalıcılığı ----------------
std::string App::lineupKey(int side) {
    return sel[side].remote ? strf("%lld", (long long)sel[side].ref.id) : strf("b%d", sel[side].builtinIdx);
}

void App::saveLineup(int side) {
    const TeamInfo* t = teamFor(side);
    if (!t) return;
    Json arr = Json::array();
    for (auto& p : t->squad) arr.push(Json::of(p.name + "#" + std::to_string(p.number)));
    std::string s = arr.dump();
    plat::writeFile(plat::storageDir() + "/lineup_" + lineupKey(side) + ".json", s.data(), s.size());
}

void App::applyLineup(int side) {
    TeamInfo* t = const_cast<TeamInfo*>(teamFor(side));
    if (!t) return;
    std::vector<uint8_t> d;
    if (!plat::readFile(plat::storageDir() + "/lineup_" + lineupKey(side) + ".json", d)) return;
    Json arr = Json::parse(std::string(d.begin(), d.end()));
    std::vector<PlayerInfo> out, rest = t->squad;
    for (size_t i = 0; i < arr.size(); i++) {
        std::string key = arr[(size_t)i].str();
        for (size_t k = 0; k < rest.size(); k++)
            if (rest[k].name + "#" + std::to_string(rest[k].number) == key) { out.push_back(rest[k]); rest.erase(rest.begin() + k); break; }
    }
    for (auto& p : rest) out.push_back(p);
    if (out.size() == t->squad.size() && !out.empty() && out[0].pos == 'G') t->squad = out;
}

void App::drawBackground3D(float t) {
    static Match* bgMatch = nullptr;
    Camera c;
    float a = t * 0.05f;
    c.eye = vec3(std::cos(a) * 70.0f, 26.0f + 6 * std::sin(t * 0.07f), std::sin(a) * 52.0f);
    c.target = vec3(0, 2, 0);
    c.fovy = 46 * DEG;
    c.update((float)RW / std::max(1, RH));
    r.begin(RW, RH, c, t);
    vec4 rip[2]; float rt[2] = {10, 10};
    r.drawWorld(0.15f, rip, rt);
    r.drawGlows();
    (void)bgMatch;
}

// ======================= Arayüz parçaları =======================
bool App::button(Rect rc, const std::string& label, int style, bool en) {
    float u = ui.u;
    bool hov = en && ui.hovered(rc);
    vec4 bg = style == 1 ? ACC : INK2;
    vec4 fg = style == 1 ? INK : TXT;
    if (!en) { bg = withA(INK2, 0.6f); fg = withA(MUT, 0.7f); }
    if (hov) bg = style == 1 ? withA(ACC, 0.8f) : LINE;
    float sk = rc.h * 0.28f;
    ui.para(rc, sk, bg);
    if (style != 1) ui.para(Rect(rc.x, rc.y + rc.h - 2 * u, rc.w, 2 * u), 0.56f * u, withA(ACC, en ? 0.9f : 0.2f));
    ui.text(1, rc.x + rc.w * 0.5f + sk * 0.5f, rc.y + rc.h * 0.5f - rc.h * 0.36f, rc.h * 0.62f, label, fg, AL_CENTER, rc.w - sk - 8 * u);
    return en && ui.clicked(rc);
}

void App::crest(Rect rc, const TeamInfo* t, int64_t id, const std::string& name, const std::string& url, vec3 col) {
    unsigned tex = id ? data.logo(id, url) : 0;
    if (tex) { ui.image(rc, tex); return; }
    // logo yoksa: kalkan biçiminde baş harf
    float w = rc.w, h = rc.h;
    vec3 c = t ? t->colA : col;
    vec3 c2 = t ? t->colB : vec3(1, 1, 1);
    ui.roundRect(Rect(rc.x + w * 0.1f, rc.y, w * 0.8f, h * 0.78f), w * 0.12f, col3(c));
    ui.roundRect(Rect(rc.x + w * 0.3f, rc.y + h * 0.55f, w * 0.4f, h * 0.4f), w * 0.2f, col3(c));
    ui.rect(Rect(rc.x + w * 0.1f, rc.y + h * 0.18f, w * 0.8f, h * 0.08f), col3(c2, 0.9f));
    std::string ini = makeShort(name).substr(0, std::min<size_t>(makeShort(name).size(), 6));
    ui.text(1, rc.x + w * 0.5f, rc.y + h * 0.3f, h * 0.36f, ini, col3(c2), AL_CENTER, w * 0.75f);
}

void App::teamCard(Rect rc, int side) {
    float u = ui.u;
    const TeamInfo* t = teamFor(side);
    bool remote = sel[side].remote;
    std::string name = remote ? sel[side].ref.name : builtin[sel[side].builtinIdx].name;
    vec3 ca = t ? t->colA : vec3(0.3f, 0.3f, 0.35f);
    if (remote) { vec3 a, b; if (data.logoColors(sel[side].ref.id, a, b)) ca = a; }
    float sk = 26 * u;
    ui.para(rc, sk, withA(INK, 0.92f));
    ui.para(Rect(rc.x, rc.y, rc.w, 6 * u), sk * 6 * u / rc.h, col3(ca));
    // kenar vurgusu
    ui.para(Rect(rc.x - 2 * u, rc.y, 4 * u, rc.h), sk, withA(col3(ca), 0.9f));
    Rect cr(rc.x + 26 * u + sk * 0.5f, rc.y + 22 * u, 74 * u, 74 * u);
    crest(cr, t, remote ? sel[side].ref.id : 0, name, remote ? sel[side].ref.logoUrl : "", ca);
    float tx = cr.x + cr.w + 16 * u;
    ui.text(0, tx, rc.y + 18 * u, 12 * u, side == 0 ? "EV SAHİBİ" : "DEPLASMAN", MUT);
    ui.text(1, tx, rc.y + 32 * u, 30 * u, upperTR(name), TXT, AL_LEFT, rc.x + rc.w - tx - 10 * u);
    std::string meta;
    if (t) meta = (t->country.empty() ? std::string("") : t->country + "  •  ") + t->formation;
    else meta = data.teamState[sel[side].ref.id] == LS_ERROR ? "Veri alınamadı" : "Kadro yükleniyor...";
    ui.text(0, tx, rc.y + 70 * u, 13 * u, meta, t ? MUT : GOLD);
    // güç çubuğu
    float str = t ? t->strength() : 0;
    float s01 = saturate((str - 55) / 33.0f);
    for (int i = 0; i < 10; i++) {
        bool on = i < (int)(s01 * 10 + 0.5f);
        ui.para(Rect(tx + i * 13 * u, rc.y + 92 * u, 10 * u, 7 * u), 2 * u, on ? ACC : withA(LINE, 0.9f));
    }
    if (t) ui.text(0, tx + 136 * u, rc.y + 88 * u, 12 * u, strf("%d", (int)str), TXT);
    // kontrol rozeti
    bool mine = set.userSide == side;
    Rect badge(rc.x + 22 * u, rc.y + rc.h - 44 * u, 96 * u, 26 * u);
    ui.para(badge, 7 * u, mine ? ACC : withA(LINE, 0.8f));
    ui.text(1, badge.x + badge.w * 0.5f + 3 * u, badge.y + 2 * u, 19 * u, mine ? "SEN" : "YZ", mine ? INK : TXT, AL_CENTER);
    if (ui.clicked(badge)) { set.userSide = side; saveSettings(); }
    if (button(Rect(rc.x + rc.w - 150 * u, rc.y + rc.h - 46 * u, 128 * u, 30 * u), "DEĞİŞTİR")) { pickerSide = side; pickerScrollT = 0; }
    // seçili ilk 11'den birkaç isim
    if (t) {
        std::string xi;
        for (int i = 0; i < 11 && i < (int)t->squad.size(); i++) { if (i) xi += ", "; xi += t->squad[i].shortName; }
        ui.text(0, tx, rc.y + 108 * u, 11 * u, xi, withA(MUT, 0.9f), AL_LEFT, rc.x + rc.w - tx - 14 * u);
    }
}

void App::drawMenu() {
    float u = ui.u;
    ui.gradV(Rect(0, 0, (float)W, (float)H), withA(INK, 0.35f), withA(INK, 0.85f));
    ui.rect(Rect(0, 0, W * 0.48f, (float)H), withA(INK, 0.55f));
    float x0 = std::max(30 * u, insetL + 14 * u);
    // başlık
    float tIn = smooth01(screenT / 0.6f);
    ui.textShadow(1, x0 - (1 - tIn) * 60 * u, 30 * u, 96 * u, "SAHA", withA(ACC, tIn));
    ui.para(Rect(x0, 128 * u, 210 * u * tIn, 5 * u), 1.6f * u, ACC);
    ui.text(0, x0, 138 * u, 14 * u, "GECE MAÇI  •  11'E 11  •  STADYUM IŞIKLARI ALTINDA", withA(MUT, tIn));
    struct Item { const char* l; const char* sub; bool en; };
    Item items[6] = {{"HIZLI MAÇ", "Takımını seç, hemen sahaya çık", true}, {"BÜLTEN", "Günün gerçek maçlarını oyna ya da izle", true},
                     {"ANTRENMAN", "Şut ve çalım çalış", true}, {"TURNUVA", "8 takımlı eleme kupası", true},
                     {"KARİYER", "Takımınla bir lig sezonu", true}, {"AYARLAR", "Kamera, ses, kontroller", true}};
    for (int i = 0; i < 6; i++) {
        float d = smooth01((screenT - 0.15f - i * 0.07f) / 0.35f);
        Rect rc(x0 - (1 - d) * 80 * u, 160 * u + i * 38 * u, 260 * u, 32 * u);
        bool hov = items[i].en && ui.hovered(rc);
        ui.para(rc, 10 * u, hov ? ACC : (items[i].en ? withA(INK2, 0.95f * d) : withA(INK2, 0.5f * d)));
        ui.text(1, rc.x + 16 * u, rc.y + 3 * u, 23 * u, items[i].l, hov ? INK : (items[i].en ? withA(TXT, d) : withA(MUT, 0.6f * d)));
        ui.text(0, rc.x + rc.w + 14 * u, rc.y + 10 * u, 12 * u, items[i].sub, withA(items[i].en ? MUT : GOLD, d * 0.9f));
        if (items[i].en && ui.clicked(rc)) {
            bultenMatch = false;
            if (i == 0) goTo(SC_SELECT);
            if (i == 1) { bSelId = 0; bPlayMode = -1; bMsg.clear(); goTo(SC_BULTEN); }
            if (i == 2) startMatch(true);
            if (i == 3) { if (!loadComp(1)) startComp(1); goTo(SC_COMP); }
            if (i == 4) { if (!loadComp(2)) startComp(2); goTo(SC_COMP); }
            if (i == 5) goTo(SC_SETTINGS);
        }
    }
    // veri durumu
    std::string ds = data.leaguesState == LS_READY ? strf("SStats bağlı  •  %d lig", (int)data.leagues.size())
                   : data.leaguesState == LS_LOADING ? "SStats'a bağlanılıyor..." : "Çevrimdışı  •  hazır takımlar kullanılabilir";
    ui.text(0, W - std::max(20 * u, insetR + 12 * u), H - 26 * u, 12 * u, ds, data.leaguesState == LS_READY ? ACC : MUT, AL_RIGHT);
}

void App::drawSelect() {
    float u = ui.u;
    ui.rect(Rect(0, 0, (float)W, (float)H), withA(INK, 0.72f));
    float x0 = std::max(22 * u, insetL + 10 * u), x1 = W - std::max(22 * u, insetR + 10 * u);
    if (button(Rect(x0, 14 * u, 84 * u, 28 * u), "‹ GERİ")) { goTo(SC_MENU); return; }
    ui.text(1, x0 + 100 * u, 10 * u, 34 * u, "HIZLI MAÇ", TXT);
    float cw = (x1 - x0 - 60 * u) * 0.5f;
    teamCard(Rect(x0, 62 * u, cw, 168 * u), 0);
    teamCard(Rect(x1 - cw, 62 * u, cw, 168 * u), 1);
    for (int s2 = 0; s2 < 2; s2++) {   // kadro ve oyuncu kartları
        Rect kb(s2 == 0 ? x0 + cw - 92 * u : x1 - cw, 234 * u, 92 * u, 24 * u);
        if (teamReady(s2) && button(kb, "KADRO")) { squadSide = s2; squadSel = -1; squadBack = SC_SELECT; squadScroll = 0; squadLoaded = false; goTo(SC_SQUAD); return; }
    }
    ui.text(1, (x0 + x1) * 0.5f, 120 * u, 36 * u, "VS", withA(ACC, 0.95f), AL_CENTER);
    // ayarlar
    const char* dn[4] = {"KOLAY", "ORTA", "ZOR", "EFSANE"};
    ui.text(0, x0, 250 * u, 12 * u, "ZORLUK", MUT);
    for (int i = 0; i < 4; i++) {
        Rect rc(x0 + i * 82 * u, 266 * u, 76 * u, 28 * u);
        bool on = set.difficulty == i;
        ui.para(rc, 7 * u, on ? ACC : withA(INK2, 0.95f));
        ui.text(1, rc.x + rc.w * 0.5f + 3 * u, rc.y + 3 * u, 19 * u, dn[i], on ? INK : TXT, AL_CENTER);
        if (ui.clicked(rc)) { set.difficulty = i; saveSettings(); }
    }
    const int halves[4] = {2, 3, 5, 8};
    ui.text(0, x0 + 350 * u, 250 * u, 12 * u, "DEVRE SÜRESİ", MUT);
    for (int i = 0; i < 4; i++) {
        Rect rc(x0 + 350 * u + i * 66 * u, 266 * u, 60 * u, 28 * u);
        bool on = set.halfMin == halves[i];
        ui.para(rc, 7 * u, on ? ACC : withA(INK2, 0.95f));
        ui.text(1, rc.x + rc.w * 0.5f + 3 * u, rc.y + 3 * u, 19 * u, strf("%d DK", halves[i]), on ? INK : TXT, AL_CENTER);
        if (ui.clicked(rc)) { set.halfMin = halves[i]; saveSettings(); }
    }
    // mod: kullanıcı oynar ya da iki yapay zekâyı izler
    ui.text(0, x0, 304 * u, 12 * u, "MOD", MUT);
    const char* mn[2] = {"OYNA", "İZLE (YZ - YZ)"};
    for (int i = 0; i < 2; i++) {
        Rect rc(x0 + i * 104 * u, 320 * u, i == 0 ? 96 * u : 150 * u, 28 * u);
        bool on = (set.userSide == 2) == (i == 1);
        ui.para(rc, 7 * u, on ? ACC : withA(INK2, 0.95f));
        ui.text(1, rc.x + rc.w * 0.5f + 3 * u, rc.y + 3 * u, 19 * u, mn[i], on ? INK : TXT, AL_CENTER);
        if (ui.clicked(rc)) { set.userSide = i == 1 ? 2 : (set.userSide == 2 ? 0 : set.userSide); saveSettings(); }
    }
    bool ok = teamReady(0) && teamReady(1);
    if (button(Rect(x1 - 250 * u, H - 72 * u, 240 * u, 50 * u), ok ? (set.userSide == 2 ? "MAÇI İZLE" : "MAÇA BAŞLA") : "YÜKLENİYOR", 1, ok)) startMatch(false);
    ui.text(0, x0, H - 52 * u, 12 * u, "Kontrol: sol başparmak yön, sağda Şut / Pas / Ara pas / Orta / Depar / Çalım. Klavye ve gamepad desteklenir.", withA(MUT, 0.8f), AL_LEFT, x1 - x0 - 270 * u);
    if (pickerSide >= 0) drawPicker();
}

void App::drawPicker() {
    float u = ui.u;
    ui.rect(Rect(0, 0, (float)W, (float)H), withA(INK, 0.9f));
    float x0 = std::max(18 * u, insetL + 8 * u), x1 = W - std::max(18 * u, insetR + 8 * u);
    ui.text(1, x0, 10 * u, 28 * u, pickerSide == 0 ? "EV SAHİBİ SEÇ" : "DEPLASMAN SEÇ", TXT);
    if (data.leaguesState == LS_READY) ui.text(0, x0 + 250 * u, 20 * u, 13 * u, strf("%d LİG  •  listeyi kaydırarak tümünü gör", (int)data.leagues.size()), withA(MUT, 0.9f));
    if (button(Rect(x1 - 96 * u, 12 * u, 90 * u, 28 * u), "KAPAT")) { pickerSide = -1; return; }
    // sol: kaynak listesi
    float lw = 230 * u, top = 50 * u, rowH = 30 * u;
    Rect listR(x0, top, lw, H - top - 10 * u);
    ui.rect(listR, withA(INK2, 0.9f));
    std::vector<std::string> rows{"HAZIR TAKIMLAR"};
    if (data.leaguesState == LS_READY) for (auto& l : data.leagues) rows.push_back(l.country.empty() ? l.name : countryTR(l.country) + " — " + l.name);
    // kaydırma
    for (auto& p : ui.pointers) {
        if (p.down && listR.contains(p.start) && std::fabs(p.pos.y - p.start.y) > 8 * u) {
            if (dragPtr != p.id) { dragPtr = p.id; dragScroll0 = pickerScrollL; }
            pickerScrollL = dragScroll0 - (p.pos.y - p.start.y);
            p.consumed = true;
        }
        if (p.released && dragPtr == p.id) dragPtr = -1;
    }
    float maxL = std::max(0.0f, rows.size() * rowH - listR.h);
    pickerScrollL = clampf(pickerScrollL, 0, maxL);
    for (size_t i = 0; i < rows.size(); i++) {
        float y = top + i * rowH - pickerScrollL;
        if (y < top - rowH || y > H) continue;
        Rect rc(x0, y, lw, rowH - 2 * u);
        if (rc.y < top) continue;
        int idx = (int)i - 1;
        bool on = pickerLeague == idx;
        if (on) ui.rect(rc, withA(ACC, 0.95f));
        ui.text(0, rc.x + 10 * u, rc.y + 6 * u, 13 * u, rows[i], on ? INK : (i == 0 ? GOLD : TXT), AL_LEFT, lw - 18 * u);
        if (ui.clicked(rc)) {
            pickerLeague = idx; pickerScrollT = 0;
            if (idx >= 0) data.loadLeagueTeams(data.leagues[idx]);
        }
    }
    if (data.leaguesState == LS_LOADING) ui.text(0, x0 + 10 * u, top + rowH + 6 * u, 12 * u, "SStats ligleri yükleniyor...", MUT);
    if (data.leaguesState == LS_ERROR) {
        ui.text(0, x0 + 10 * u, top + rowH + 6 * u, 12 * u, data.lastError, RED, AL_LEFT, lw - 20 * u);
        if (button(Rect(x0 + 10 * u, top + rowH * 2, 140 * u, 26 * u), "TEKRAR DENE")) data.loadLeagues(true);
    }
    // sağ: takımlar
    Rect grid(x0 + lw + 12 * u, top, x1 - x0 - lw - 12 * u, H - top - 10 * u);
    struct Cell { std::string name; int builtinIdx; TeamRef ref; vec3 col; };
    std::vector<Cell> cells;
    if (pickerLeague < 0) {
        for (size_t i = 0; i < builtin.size(); i++) cells.push_back({builtin[i].name, (int)i, TeamRef(), builtin[i].colA});
    } else {
        const LeagueRef& l = data.leagues[pickerLeague];
        LoadState st = data.leagueState[l.id];
        if (st == LS_LOADING || st == LS_IDLE) ui.text(0, grid.x + 10 * u, grid.y + 10 * u, 14 * u, "Takımlar yükleniyor...", MUT);
        if (st == LS_ERROR) {
            ui.text(0, grid.x + 10 * u, grid.y + 10 * u, 14 * u, data.lastError, RED);
            if (button(Rect(grid.x + 10 * u, grid.y + 36 * u, 140 * u, 26 * u), "TEKRAR DENE")) data.loadLeagueTeams(l, true);
        }
        for (auto& t : data.leagueTeams[l.id]) cells.push_back({t.name, -1, t, vec3(0.3f, 0.3f, 0.35f)});
    }
    int cols = std::max(2, (int)(grid.w / (150 * u)));
    float cwid = grid.w / cols, chei = 58 * u;
    for (auto& p : ui.pointers) {
        if (p.down && grid.contains(p.start) && std::fabs(p.pos.y - p.start.y) > 8 * u) {
            if (dragPtr != p.id + 1000) { dragPtr = p.id + 1000; dragScroll0 = pickerScrollT; }
            pickerScrollT = dragScroll0 - (p.pos.y - p.start.y);
            p.consumed = true;
        }
        if (p.released && dragPtr == p.id + 1000) dragPtr = -1;
    }
    float maxT = std::max(0.0f, ((cells.size() + cols - 1) / cols) * chei - grid.h);
    pickerScrollT = clampf(pickerScrollT, 0, maxT);
    for (size_t i = 0; i < cells.size(); i++) {
        int cx = (int)i % cols, cy = (int)i / cols;
        Rect rc(grid.x + cx * cwid, grid.y + cy * chei - pickerScrollT, cwid - 6 * u, chei - 6 * u);
        if (rc.y + rc.h < grid.y || rc.y > H) continue;
        if (rc.y < grid.y) continue;
        bool hov = ui.hovered(rc);
        ui.para(rc, 8 * u, hov ? LINE : withA(INK2, 0.95f));
        Rect cr(rc.x + 10 * u, rc.y + 6 * u, rc.h - 12 * u, rc.h - 12 * u);
        const Cell& c = cells[i];
        if (c.builtinIdx >= 0) crest(cr, &builtin[c.builtinIdx], 0, c.name, "", c.col);
        else crest(cr, nullptr, c.ref.id, c.name, c.ref.logoUrl, c.col);
        ui.text(0, cr.x + cr.w + 8 * u, rc.y + rc.h * 0.5f - 9 * u, 14 * u, c.name, TXT, AL_LEFT, rc.w - cr.w - 26 * u);
        if (ui.clicked(rc)) {
            Sel& s = sel[pickerSide];
            if (c.builtinIdx >= 0) { s.remote = false; s.builtinIdx = c.builtinIdx; }
            else { s.remote = true; s.ref = c.ref; s.leagueId = pickerLeague >= 0 && pickerLeague < (int)data.leagues.size() ? data.leagues[pickerLeague].id : 0; data.loadTeam(c.ref); data.logo(c.ref.id, c.ref.logoUrl); }
            pickerSide = -1;
            return;
        }
    }
}

void App::drawPrematch() {
    float u = ui.u;
    Match& m = *match;
    float k = smooth01(introT / 0.8f);
    ui.gradV(Rect(0, H * 0.55f, (float)W, H * 0.45f), withA(INK, 0), withA(INK, 0.85f));
    for (int s = 0; s < 2; s++) {
        TeamInfo* t = m.teams[s];
        float w = 280 * u;
        float x = s == 0 ? std::max(16 * u, insetL + 8 * u) - (1 - k) * 300 * u : W - std::max(16 * u, insetR + 8 * u) - w + (1 - k) * 300 * u;
        Rect rc(x, 40 * u, w, 300 * u);
        ui.para(rc, 0, withA(INK, 0.86f));
        ui.rect(Rect(rc.x, rc.y, rc.w, 5 * u), col3(t->colA));
        Rect cr(rc.x + 12 * u, rc.y + 14 * u, 44 * u, 44 * u);
        int64_t id = sel[s].remote ? sel[s].ref.id : 0;
        crest(cr, t, id, t->name, t->logoUrl, t->colA);
        ui.text(1, cr.x + 54 * u, rc.y + 12 * u, 24 * u, upperTR(t->name), TXT, AL_LEFT, w - 80 * u);
        ui.text(0, cr.x + 54 * u, rc.y + 40 * u, 12 * u, t->formation + (m.userTeam == s ? "  •  SEN" : ""), m.userTeam == s ? ACC : MUT);
        // mini saha dizilişi
        Rect pr(rc.x + 12 * u, rc.y + 68 * u, w - 24 * u, 92 * u);
        ui.rect(pr, rgbaHex(0x1E5A2C, 0.85f));
        ui.rect(Rect(pr.x + pr.w * 0.5f - 0.5f * u, pr.y, 1 * u, pr.h), withA(TXT, 0.4f));
        Slot sl[11]; formationSlots(t->formation, sl);
        for (int i = 0; i < 11; i++) {
            float sx = i == 0 ? 0.04f : 0.14f + sl[i].x * 0.42f;
            float sy = 0.5f + sl[i].z * 0.42f;
            vec2 c(pr.x + sx * pr.w * 2.0f * 0.5f + (s == 1 ? 0 : 0), pr.y + sy * pr.h);
            c.x = pr.x + pr.w * (sx * 0.98f);
            ui.circle(c, 6 * u, col3(t->colA));
            ui.text(0, c.x, c.y - 6 * u, 9 * u, strf("%d", t->squad[i].number), col3(t->squad[i].look.numberCol), AL_CENTER);
        }
        for (int i = 0; i < 11 && i < (int)t->squad.size(); i++) {
            const PlayerInfo& p = t->squad[i];
            float yy = rc.y + 168 * u + i * 11.5f * u;
            ui.text(0, rc.x + 14 * u, yy, 10.5f * u, strf("%2d", p.number), MUT);
            ui.text(0, rc.x + 36 * u, yy, 10.5f * u, p.name, TXT, AL_LEFT, w - 90 * u);
            ui.text(0, rc.x + w - 14 * u, yy, 10.5f * u, strf("%d", (int)p.rating), ACC, AL_RIGHT);
        }
    }
    float pulse = 0.6f + 0.4f * std::sin(time * 4);
    ui.text(1, W * 0.5f, H - 42 * u, 22 * u, "BAŞLAMAK İÇİN DOKUN", withA(TXT, pulse), AL_CENTER);
    bool go = introT > 7.5f;
    for (auto& p : ui.pointers) if (p.released && !p.consumed) { go = true; p.consumed = true; }
    if (keys[KEY_ENTER] || keys[PAD_A] || keys[PAD_START]) go = true;
    if (go && introT > 0.5f) { goTo(SC_MATCH); audio.play(SND_WHISTLE_S, 0.9f); }
}

void App::drawMatchHUD() {
    float u = ui.u;
    Match& m = *match;
    if (inIntro()) { drawIntro(); return; }
    float x0 = std::max(14 * u, insetL + 8 * u);
    // skor tabelası
    float y = 12 * u, h = 30 * u;
    TeamInfo* th = m.teams[0]; TeamInfo* ta = m.teams[1];
    float wTeam = 64 * u, wScore = 58 * u, wClock = 62 * u;
    Rect bar(x0, y, wTeam * 2 + wScore + wClock + 14 * u, h);
    ui.para(bar, 9 * u, withA(INK, 0.88f));
    ui.rect(Rect(x0 + 4 * u, y + 4 * u, 5 * u, h - 8 * u), col3(th->colA));
    ui.text(1, x0 + 14 * u, y + 2 * u, 23 * u, th->shortName, TXT);
    Rect sc(x0 + wTeam + 4 * u, y, wScore, h);
    ui.para(sc, 9 * u, ACC);
    ui.text(1, sc.x + sc.w * 0.5f + 4 * u, y + 1 * u, 25 * u, strf("%d-%d", m.score[0], m.score[1]), INK, AL_CENTER);
    ui.text(1, sc.x + sc.w + 10 * u, y + 2 * u, 23 * u, ta->shortName, TXT);
    ui.rect(Rect(sc.x + sc.w + wTeam - 2 * u, y + 4 * u, 5 * u, h - 8 * u), col3(ta->colA));
    int mm = (int)(m.gameSec / 60), ss = (int)m.gameSec % 60;
    std::string clock = training ? "ANTR." : strf("%02d:%02d", mm, ss);
    ui.text(1, bar.x + bar.w - 8 * u, y + 2 * u, 23 * u, clock, withA(TXT, 0.95f), AL_RIGHT);
    float halfEnd = (m.half == 1 ? 2700.0f : 5400.0f);
    if (m.gameSec > halfEnd && !training) {
        Rect at(bar.x + bar.w + 4 * u, y + 6 * u, 34 * u, 18 * u);
        ui.para(at, 4 * u, RED);
        ui.text(0, at.x + at.w * 0.5f + 2 * u, at.y + 1 * u, 13 * u, strf("+%d", (int)(m.addedTime / 60) + 1), TXT, AL_CENTER);
    }
    // kontrol edilen oyuncu adı
    if (m.controlled >= 0 && m.userTeam >= 0 && !replaying) {
        const Player& p = m.pl[m.controlled];
        ui.text(0, x0, y + h + 6 * u, 12 * u, strf("%d  %s", p.info->number, upperTR(p.info->shortName).c_str()), withA(ACC, 0.95f));
        // dayanıklılık
        ui.rect(Rect(x0, y + h + 22 * u, 80 * u, 3 * u), withA(LINE, 0.9f));
        ui.rect(Rect(x0, y + h + 22 * u, 80 * u * p.stamina, 3 * u), p.stamina > 0.4f ? ACC : GOLD);
    }
    // tekrar etiketi
    if (replaying) {
        Rect rt(W - std::max(20 * u, insetR + 10 * u) - 120 * u, 14 * u, 120 * u, 28 * u);
        ui.para(rt, 8 * u, withA(INK, 0.85f));
        if (std::fmod(time, 1.0f) < 0.6f) ui.circle(vec2(rt.x + 18 * u, rt.y + 14 * u), 5 * u, RED);
        ui.text(1, rt.x + 30 * u, rt.y + 1 * u, 23 * u, "TEKRAR", TXT);
        ui.text(0, W * 0.5f, H - 30 * u, 12 * u, "geçmek için dokun", withA(MUT, 0.9f), AL_CENTER);
    }
    // olay afişleri
    for (size_t i = 0; i < banners.size();) {
        Banner& b = banners[i];
        b.t += 1.0f / 60.0f;
        if (b.t > b.dur) { banners.erase(banners.begin() + i); continue; }
        float in = smooth01(b.t / 0.18f), out = 1.0f - smooth01((b.t - b.dur + 0.3f) / 0.3f);
        float a = in * out;
        bool big = b.text == "GOL!";
        float bh = big ? 70 * u : 38 * u;
        float bw = big ? 360 * u : 230 * u;
        Rect rc(W * 0.5f - bw * 0.5f + (1 - in) * 60 * u, 64 * u + i * 4 * u, bw, bh);
        ui.para(rc, 14 * u, withA(INK, 0.86f * a));
        ui.para(Rect(rc.x, rc.y + rc.h - 4 * u, rc.w, 4 * u), 0.8f * u, withA(b.col, a));
        ui.text(1, rc.x + rc.w * 0.5f + 6 * u, rc.y + (big ? 2 : 3) * u, big ? 58 * u : 28 * u, b.text, withA(big ? ACC : b.col, a), AL_CENTER);
        if (!b.sub.empty()) ui.text(0, rc.x + rc.w * 0.5f, rc.y + rc.h + 4 * u, 13 * u, b.sub, withA(TXT, a), AL_CENTER, bw);
        i++;
    }
    // duran top ipucu
    if (m.phase == PH_SETPIECE && m.taker == m.controlled && m.userTeam >= 0 && set.hints && !replaying) {
        const char* hint = m.restart == RS_PENALTY ? "Yön seç, ŞUT'a basılı tut ve bırak" : m.restart == RS_CORNER ? "ORTA ile ceza sahasına, PAS ile kısa" :
                           m.restart == RS_THROWIN ? "Yön seç ve PAS ile at" : m.restart == RS_FREEKICK ? "ŞUT, PAS ya da ORTA" : m.restart == RS_KICKOFF ? "PAS ile başlat" : "PAS ya da ORTA";
        ui.text(0, W * 0.5f, H * 0.2f, 14 * u, hint, withA(TXT, 0.85f), AL_CENTER);
    }
    // güç çubuğu
    if (m.controlled >= 0 && !replaying) {
        float held = 0;
        for (int b = 0; b < 4; b++) if (btn[b].down) held = std::max(held, btn[b].held);
        for (Key k : {KEY_D, KEY_S, KEY_W, KEY_A, PAD_A, PAD_B, PAD_X, PAD_Y}) if (keys[k]) held = std::max(held, keyHeld[k]);
        bool atk = m.ball.owner == m.controlled || m.phase == PH_SETPIECE;
        if (held > 0.05f && atk) {
            const Player& p = m.pl[m.controlled];
            Camera c; cam.apply(c, (float)W / H);
            vec2 sp;
            if (c.project(vec3(p.pos.x, 2.25f, p.pos.y), sp)) {
                float pw = clampf(held * 1.1f, 0, 1);
                Rect pb(sp.x * W - 30 * u, sp.y * H - 10 * u, 60 * u, 7 * u);
                ui.rect(pb.inset(-1.5f * u), withA(INK, 0.8f));
                vec4 pc = pw < 0.6f ? ACC : (pw < 0.85f ? GOLD : RED);
                ui.rect(Rect(pb.x, pb.y, pb.w * pw, pb.h), pc);
            }
        }
    }
    if (training) {
        Rect rb(W * 0.5f - 60 * u, 12 * u, 120 * u, 26 * u);
        if (button(rb, "SIFIRLA")) {
            int c = std::max(1, m.controlled);
            Player& p = m.pl[c];
            p.pos = vec2(m.dir[0] * 25.0f, 0); p.vel = vec2();
            m.ball = Ball(); m.ball.pos = vec3(p.pos.x + m.dir[0] * 0.8f, pitch::BALL_R, p.pos.y);
            m.ball.owner = -1; m.phase = PH_PLAY;
            m.pl[NPL].pos = m.goalCenter(1) + vec2(m.dir[1] * 1.0f, 0);
        }
    }
    // kamera açısı düğmesi (duraklat düğmesinin solunda): her dokunuşta sonraki açı
    if (!replaying && !paused) {
        float bw = 150 * u, bh = 26 * u;
        Rect cr(W - std::max(insetR, 0) - 52 * u - bw, 11 * u, bw, bh);
        if (button(cr, std::string("KAMERA: ") + CAM_NAMES[set.camMode])) { set.camMode = (set.camMode + 1) % CAM_COUNT; cam.mode = set.camMode; saveSettings(); }
        if (m.userTeam < 0) {   // izleme modu: maç hızı
            Rect sr(cr.x - 96 * u, 11 * u, 88 * u, bh);
            if (button(sr, strf("HIZ: %dx", watchMul), 1)) watchMul = watchMul == 1 ? 2 : (watchMul == 2 ? 4 : 1);
            ui.text(0, x0, 48 * u, 12 * u, "İZLEME: iki takım da yapay zekâ", withA(TXT, 0.8f));
        }
    }
    // duraklat
    if (paused) {
        ui.rect(Rect(0, 0, (float)W, (float)H), withA(INK, 0.7f));
        ui.text(1, W * 0.5f, 60 * u, 48 * u, "DURAKLATILDI", TXT, AL_CENTER);
        float bw = 230 * u;
        if (button(Rect(W * 0.5f - bw * 0.5f, 140 * u, bw, 38 * u), "DEVAM", 1)) resume();
        if (button(Rect(W * 0.5f - bw * 0.5f, 188 * u, bw, 34 * u), std::string("KAMERA: ") + CAM_NAMES[set.camMode])) { set.camMode = (set.camMode + 1) % CAM_COUNT; cam.mode = set.camMode; saveSettings(); }
        if (button(Rect(W * 0.5f - bw * 0.5f, 232 * u, bw, 34 * u), set.sound ? "SES: AÇIK" : "SES: KAPALI")) {
            set.sound = !set.sound; audio.enabled = set.sound; if (!set.sound) audio.stopAll(); saveSettings();
        }
        if (button(Rect(W * 0.5f - bw * 0.5f, 290 * u, bw, 34 * u), "MAÇTAN ÇIK")) { paused = false; match.reset(); bool cm = compMatch; compMatch = false; compFix = -1; goTo(cm ? SC_COMP : (bultenMatch ? SC_BULTEN : SC_MENU)); }
    }
}

void App::drawControls() {
    float u = ui.u;
    if (!match || paused) return;
    Match& m = *match;
    bool attack = (m.ball.owner >= 0 && m.pl[m.ball.owner].team == m.userTeam) || (m.phase == PH_SETPIECE && m.restartTeam == m.userTeam) || m.ball.owner < 0 && m.ball.lastTeam == m.userTeam;
    // joystick
    if (m.userTeam >= 0 && set.controlType == 1) {
        if (gL.id >= 0) {
            ui.circle(gL.start, 52 * u, withA(TXT, 0.16f), 3 * u);
            vec2 d = gL.cur - gL.start;
            if (length(d) > 52 * u) d = normalize(d) * 52 * u;
            ui.circle(gL.start + d, 22 * u, withA(TXT, 0.45f));
        }
        if (gR.id >= 0) {
            ui.line(gR.start, gR.cur, 5 * u, withA(ACC, 0.7f));
            ui.circle(gR.cur, 12 * u, withA(ACC, 0.55f));
        }
        if (set.hints && screenT < 10.0f) {
            float y = H - 34 * u;
            ui.text(0, W * 0.25f, y, 12 * u, "SOL: sürükle = hareket (uzak = depar) • çift dokun = dur / kaleye dön", withA(TXT, 0.75f), AL_CENTER);
            ui.text(0, W * 0.75f, y, 12 * u, "SAĞ: kaydır = pas • dokun = şut • basılı tut = pres", withA(TXT, 0.75f), AL_CENTER);
        }
    }
    if (m.userTeam < 0 || set.controlType == 1) {}
    else if (joyPtr >= 0) {
        ui.circle(joyBase, 52 * u, withA(TXT, 0.18f), 3 * u);
        vec2 d = joyCur - joyBase;
        if (length(d) > 52 * u) d = normalize(d) * 52 * u;
        ui.circle(joyBase + d, 24 * u, withA(TXT, 0.5f));
    } else if (set.hints && m.userTeam >= 0) {
        vec2 c(std::max(90 * u, insetL + 80 * u), H - 90 * u);
        ui.circle(c, 52 * u, withA(TXT, 0.08f), 2 * u);
        ui.circle(c, 22 * u, withA(TXT, 0.12f));
    }
    for (int i = 0; i < 7; i++) {
        TouchBtn& b = btn[i];
        const char* lbl = attack ? b.label : b.labelDef;
        if (i == 3 && !attack) continue;
        if ((m.userTeam < 0 || set.controlType == 1) && i != 6) continue;   // izleme / Dokun ve İttir: oyun düğmeleri yok
        bool big = i == 0;
        vec4 fill = b.down ? withA(ACC, 0.85f) : withA(INK, 0.45f);
        vec4 ring = i == 0 ? withA(ACC, 0.9f) : withA(TXT, 0.55f);
        if (i == 6) { fill = withA(INK, 0.55f); ring = withA(TXT, 0.4f); }
        ui.circle(b.c, b.r, fill);
        ui.circle(b.c, b.r, ring, (big ? 3.0f : 2.0f) * u);
        float fs = i == 6 ? 15 * u : (big ? 20 * u : 14 * u);
        ui.text(1, b.c.x + 1 * u, b.c.y - fs * 0.62f, fs, lbl, b.down ? INK : TXT, AL_CENTER, b.r * 1.8f);
    }
}

void App::drawStats(bool fin) {
    float u = ui.u;
    Match& m = *match;
    ui.rect(Rect(0, 0, (float)W, (float)H), withA(INK, 0.8f));
    float cx = W * 0.5f;
    ui.text(1, cx, 14 * u, 22 * u, fin ? "MAÇ SONU" : "DEVRE ARASI", withA(ACC, 0.95f), AL_CENTER);
    // skor
    for (int s = 0; s < 2; s++) {
        TeamInfo* t = m.teams[s];
        float x = s == 0 ? cx - 210 * u : cx + 130 * u;
        int64_t id = sel[s].remote ? sel[s].ref.id : 0;
        crest(Rect(x, 44 * u, 60 * u, 60 * u), t, id, t->name, t->logoUrl, t->colA);
        ui.text(1, s == 0 ? cx - 220 * u : cx + 200 * u, 108 * u, 18 * u, upperTR(t->name), TXT, s == 0 ? AL_LEFT : AL_RIGHT, 170 * u);
    }
    ui.text(1, cx, 44 * u, 64 * u, strf("%d - %d", m.score[0], m.score[1]), TXT, AL_CENTER);
    if (bultenMatch) {   // bültendeki gerçek maçla karşılaştırma
        const GameRef& g = bGame;
        std::string rs = g.finished() && g.hg >= 0 ? strf("GERÇEK SONUÇ  %d - %d", g.hg, g.ag)
                       : g.live() && g.hg >= 0 ? strf("GERÇEK MAÇ CANLIYDI  %d - %d  (%d')", g.hg, g.ag, g.elapsed)
                       : std::string("GERÇEK MAÇ HENÜZ OYNANMADI");
        ui.text(1, cx, 112 * u, 13 * u, rs, GOLD, AL_CENTER);
    }
    // istatistik satırları
    float tot = m.possTime[0] + m.possTime[1];
    float poss0 = tot > 0 ? m.possTime[0] / tot : 0.5f;
    struct Row { const char* n; float a, b; bool pct; };
    TeamStats& A = m.stats[0]; TeamStats& B = m.stats[1];
    Row rows[] = {{"TOPLA OYNAMA", poss0 * 100, (1 - poss0) * 100, true}, {"ŞUT", (float)A.shots, (float)B.shots, false},
                  {"İSABETLİ ŞUT", (float)A.onTarget, (float)B.onTarget, false},
                  {"PAS İSABETİ", A.passes ? 100.0f * A.passesOk / A.passes : 0, B.passes ? 100.0f * B.passesOk / B.passes : 0, true},
                  {"KORNER", (float)A.corners, (float)B.corners, false}, {"FAUL", (float)A.fouls, (float)B.fouls, false},
                  {"OFSAYT", (float)A.offsides, (float)B.offsides, false}, {"KURTARIŞ", (float)A.saves, (float)B.saves, false},
                  {"KART", (float)(A.yellows + A.reds), (float)(B.yellows + B.reds), false}};
    float y = 128 * u, rw = 300 * u;
    for (auto& rr : rows) {
        float s = rr.a + rr.b;
        float fa = s > 0 ? rr.a / s : 0.5f;
        ui.text(0, cx, y, 11 * u, rr.n, MUT, AL_CENTER);
        ui.text(1, cx - rw * 0.5f - 8 * u, y + 6 * u, 18 * u, rr.pct ? strf("%d%%", (int)(rr.a + 0.5f)) : strf("%d", (int)rr.a), TXT, AL_RIGHT);
        ui.text(1, cx + rw * 0.5f + 8 * u, y + 6 * u, 18 * u, rr.pct ? strf("%d%%", (int)(rr.b + 0.5f)) : strf("%d", (int)rr.b), TXT, AL_LEFT);
        ui.rect(Rect(cx - rw * 0.5f, y + 16 * u, rw, 5 * u), withA(LINE, 0.9f));
        ui.rect(Rect(cx - rw * 0.5f, y + 16 * u, rw * fa, 5 * u), col3(m.teams[0]->colA));
        ui.rect(Rect(cx - rw * 0.5f + rw * fa, y + 16 * u, rw * (1 - fa), 5 * u), col3(m.teams[1]->colA));
        y += 22.5f * u;
    }
    {   // oyuncu notları (sağ sütun)
        float nx = cx + rw * 0.5f + 64 * u, nw = W - std::max(20 * u, insetR + 12 * u) - nx;
        if (nw > 150 * u) drawRatings(nx, 128 * u, std::min(nw, 300 * u), fin);
    }
    // olaylar
    float ty = 140 * u;
    for (auto& e : m.timeline) {
        ui.text(0, std::max(20 * u, insetL + 10 * u), ty, 11 * u, e.second, TXT, AL_LEFT, cx - rw * 0.5f - 70 * u);
        ty += 15 * u;
        if (ty > H - 60 * u) break;
    }
    float bw = 200 * u;
    if (!fin) {
        if (button(Rect(cx - bw * 0.5f, H - 58 * u, bw, 40 * u), "2. YARI", 1)) { m.phase = PH_KICKOFF; m.phaseT = 0; goTo(SC_MATCH); }
    } else {
        if (compMatch) {
            if (button(Rect(cx - bw * 0.5f, H - 58 * u, bw, 40 * u), "DEVAM", 1)) { compAfterMatch(); return; }
        } else if (button(Rect(cx - bw - 10 * u, H - 58 * u, bw, 40 * u), "RÖVANŞ", 1)) { startMatch(false); return; }
        if (!compMatch && button(Rect(cx + 10 * u, H - 58 * u, bw, 40 * u), bultenMatch ? "BÜLTENE DÖN" : "ANA MENÜ")) { match.reset(); goTo(bultenMatch ? SC_BULTEN : SC_MENU); }
    }
}

void App::drawSettings() {
    float u = ui.u;
    ui.rect(Rect(0, 0, (float)W, (float)H), withA(INK, 0.78f));
    float x0 = std::max(30 * u, insetL + 14 * u);
    if (button(Rect(x0, 14 * u, 84 * u, 28 * u), "‹ GERİ")) { goTo(SC_MENU); return; }
    ui.text(1, x0 + 100 * u, 10 * u, 34 * u, "AYARLAR", TXT);
    struct Opt { const char* n; std::string v; };
    static const char* qn[4] = {"DÜŞÜK", "ORTA", "YÜKSEK", "OTOMATİK"};
    static const char* sp[3] = {"NORMAL", "HIZLI", "ÇOK HIZLI"};
    Opt opts[9] = {{"KONTROL", set.controlType == 1 ? "DOKUN-İTTİR" : "KLASİK"}, {"KAMERA", CAM_NAMES[set.camMode]}, {"GRAFİK", qn[set.quality]}, {"OYUN HIZI", sp[set.gameSpeed]},
                   {"FPS GÖSTER", set.showFps ? "AÇIK" : "KAPALI"}, {"YARDIM", set.assist ? "AÇIK" : "KAPALI"}, {"SES", set.sound ? "AÇIK" : "KAPALI"},
                   {"TİTREŞİM", set.vibrate ? "AÇIK" : "KAPALI"}, {"İPUÇLARI", set.hints ? "AÇIK" : "KAPALI"}};
    for (int i = 0; i < 9; i++) {
        int col = i / 5, row = i % 5;
        float x = x0 + col * 330 * u, y = 58 * u + row * 40 * u;
        ui.text(1, x, y + 5 * u, 20 * u, opts[i].n, TXT);
        if (button(Rect(x + 150 * u, y, 150 * u, 34 * u), opts[i].v)) {
            if (i == 0) set.controlType = 1 - set.controlType;
            if (i == 1) { set.camMode = (set.camMode + 1) % CAM_COUNT; cam.mode = set.camMode; }
            if (i == 2) { set.quality = (set.quality + 1) % 4; perfScale = 1.0f; }
            if (i == 3) set.gameSpeed = (set.gameSpeed + 1) % 3;
            if (i == 4) set.showFps = !set.showFps;
            if (i == 5) { set.assist = !set.assist; if (match) match->assist = set.assist; }
            if (i == 6) { set.sound = !set.sound; audio.enabled = set.sound; if (!set.sound) audio.stopAll(); else audio.setCrowd(0.25f, 0); }
            if (i == 7) set.vibrate = !set.vibrate;
            if (i == 8) set.hints = !set.hints;
            saveSettings();
        }
    }
    float y = 266 * u;
    ui.text(0, x0, y, 13 * u, "KLAVYE: Ok tuşları yön • S pas • W ara pas • A orta • D şut • E/Shift depar • Z çalım • Q oyuncu değiştir • Esc duraklat", MUT, AL_LEFT, W - 2 * x0);
    ui.text(0, x0, y + 20 * u, 13 * u, "GAMEPAD: Sol çubuk yön • A pas • Y ara pas • X orta • B şut • RT depar • RB çalım • LB değiştir • Start duraklat", MUT, AL_LEFT, W - 2 * x0);
    ui.text(0, x0, y + 40 * u, 13 * u, "SAVUNMA: PAS basılı = pres, kısa dokunuş = müdahale • ŞUT = kayarak müdahale • ARA PAS = ikinci adam presi", MUT, AL_LEFT, W - 2 * x0);
    ui.text(0, x0, H - 30 * u, 11 * u, "Veri: SStats.net  •  Modeller: MakeHuman (CC0)  •  Hareket: CMU Mocap  •  Yazı tipi: Barlow (OFL)", withA(MUT, 0.8f), AL_LEFT, W - 2 * x0);
}

// ======================= Test yardımcıları =======================
void App::debugFastForward(float sec) {
    if (!match) return;
    int n = (int)(sec / SIM_DT);
    UserInput in;
    for (int i = 0; i < n; i++) {
        if (match->phase == PH_HALFTIME || match->phase == PH_FULLTIME) break;
        match->step(&in);
    }
    match->events.clear();
    cam.initd = false;
}

void App::debugGoal(int team) {
    if (!match) return;
    Match& m = *match;
    int shooter = team * NPL + 10;
    vec2 g = m.attackGoal(team);
    m.ball.owner = -1;
    m.ball.pos = vec3(g.x - m.dir[team] * 9.0f, 0.4f, 1.5f);
    m.ball.vel = vec3(m.dir[team] * 26.0f, 1.2f, 0.9f);
    m.ball.lastTouch = shooter; m.ball.lastTeam = team;
    m.pl[shooter].pos = vec2(g.x - m.dir[team] * 10.5f, 1.2f);
    m.pl[team == 0 ? NPL : 0].pos = m.goalCenter(1 - team) + vec2(-m.dir[1 - team] * 0.0f, -3.0f);
    m.phase = PH_PLAY;
}

// ======================= Giriş =======================
void App::pointer(int id, int action, float x, float y) {
    vec2 p(x, y);
    if (action == 0) ui.pointerDown(id, p);
    else if (action == 1) ui.pointerMove(id, p);
    else ui.pointerUp(id, p);
    if (screen != SC_MATCH || paused || replaying) return;
    float u = H / 400.0f;
    if (set.controlType == 1 && match && match->userTeam >= 0) {
        if (action == 0 && length(p - btn[6].c) < btn[6].r * 1.25f) { pause(); return; }
        gesturePointer(id, action, p);
        return;
    }
    if (action == 0) {
        for (int i = 0; i < 7; i++) {
            if (length(p - btn[i].c) < btn[i].r * 1.25f) {
                if (i == 6) { pause(); return; }
                btn[i].ptr = id; btn[i].down = true; btn[i].held = 0;
                return;
            }
        }
        if (x < W * 0.5f && joyPtr < 0 && y > 60 * u) { joyPtr = id; joyBase = p; joyCur = p; }
    } else if (action == 1) {
        if (id == joyPtr) joyCur = p;
    } else {
        if (id == joyPtr) joyPtr = -1;
        for (auto& b : btn)
            if (b.ptr == id) { b.ptr = -1; b.down = false; b.rel = true; }
    }
}



// ---------------- Bülten: SStats'taki gerçek maçlar ----------------
static const char* AYLAR[12] = {"Oca", "Şub", "Mar", "Nis", "May", "Haz", "Tem", "Ağu", "Eyl", "Eki", "Kas", "Ara"};

std::string App::bDate(int day) {
    if (!bDebugDate.empty()) {   // test: sabit gün
        if (day == 1) return bDebugDate;
        int y, mo, d; sscanf(bDebugDate.c_str(), "%d-%d-%d", &y, &mo, &d);
        struct tm t = {}; t.tm_year = y - 1900; t.tm_mon = mo - 1; t.tm_mday = d + (day - 1); t.tm_hour = 12;
        mktime(&t);
        return strf("%04d-%02d-%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
    }
    time_t now = ::time(nullptr) + (time_t)(day - 1) * 86400;
    struct tm lt; localtime_r(&now, &lt);
    return strf("%04d-%02d-%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
}

static std::string hhmm(int64_t utc) {
    time_t t = (time_t)utc; struct tm lt; localtime_r(&t, &lt);
    return strf("%02d:%02d", lt.tm_hour, lt.tm_min);
}

static std::string weekOf(const std::string& round) {   // "Regular Season - 15" -> "15. HAFTA"
    size_t p = round.find_last_of("- ");
    if (round.find("Regular Season") != std::string::npos && p != std::string::npos) return round.substr(p + 1) + ". HAFTA";
    return upperTR(round);
}

void App::bultenStart(const GameRef& g, int mode) {
    const TeamRef* t[2] = {&g.home, &g.away};
    for (int s = 0; s < 2; s++) {
        sel[s].remote = true; sel[s].ref = *t[s]; sel[s].leagueId = g.leagueId;
        if (data.teamState[t[s]->id] == LS_ERROR) data.teamState[t[s]->id] = LS_IDLE;   // yeniden dene
        data.loadTeam(*t[s]);
        data.logo(t[s]->id, t[s]->logoUrl);
    }
    bGame = g; bPlayMode = mode; bMsg.clear();
}

void App::bultenDetail(const GameRef& g) {
    float u = ui.u;
    ui.rect(Rect(0, 0, (float)W, (float)H), withA(INK, 0.6f));
    float pw = std::min((float)W - 40 * u, 600 * u), ph = 290 * u, px = W * 0.5f - pw * 0.5f, py = H * 0.5f - ph * 0.5f;
    ui.para(Rect(px, py, pw, ph), 14 * u, withA(INK2, 0.98f));
    struct tm lt; time_t tt = (time_t)g.dateUtc; localtime_r(&tt, &lt);
    std::string head = upperTR(countryTR(g.country)) + "  •  " + upperTR(g.league);
    if (!g.round.empty()) head += "  •  " + weekOf(g.round);
    ui.text(0, W * 0.5f, py + 12 * u, 12 * u, head, ACC, AL_CENTER, pw - 30 * u);
    ui.text(0, W * 0.5f, py + 28 * u, 12 * u, strf("%d %s  %s", lt.tm_mday, AYLAR[lt.tm_mon], hhmm(g.dateUtc).c_str()), MUT, AL_CENTER);
    const TeamRef* t[2] = {&g.home, &g.away};
    for (int s = 0; s < 2; s++) {
        float cxr = s == 0 ? px + pw * 0.25f : px + pw * 0.75f;
        unsigned tex = data.logo(t[s]->id, t[s]->logoUrl);
        Rect lr(cxr - 30 * u, py + 50 * u, 60 * u, 60 * u);
        if (tex) ui.image(lr, tex); else ui.roundRect(lr, 30 * u, withA(TXT, 0.12f));
        ui.text(1, cxr, py + 114 * u, 19 * u, upperTR(t[s]->name), TXT, AL_CENTER, pw * 0.45f);
        LoadState ls = data.teamState[t[s]->id];
        if (bPlayMode >= 0) ui.text(0, cxr, py + 136 * u, 11 * u, ls == LS_READY ? "kadro hazır" : ls == LS_ERROR ? "kadro alınamadı" : "kadro yükleniyor…",
                                    ls == LS_READY ? ACC : ls == LS_ERROR ? rgbaHex(0xFF6B5A) : MUT, AL_CENTER);
    }
    std::string mid = g.finished() || g.live() ? (g.hg >= 0 ? strf("%d - %d", g.hg, g.ag) : "-") : hhmm(g.dateUtc);
    ui.text(1, W * 0.5f, py + 62 * u, 40 * u, mid, g.live() ? GOLD : TXT, AL_CENTER);
    ui.text(0, W * 0.5f, py + 106 * u, 11 * u, g.live() ? strf("CANLI  %d'", g.elapsed) : g.finished() ? "MAÇ BİTTİ" : g.upcoming() ? "BAŞLAMADI" : upperTR(g.statusName), g.live() ? GOLD : MUT, AL_CENTER);
    if (g.o1 > 1) ui.text(0, W * 0.5f, py + 150 * u, 12 * u, strf("ORANLAR   1: %.2f    X: %.2f    2: %.2f", g.o1, g.ox, g.o2), withA(TXT, 0.85f), AL_CENTER);
    // düğmeler
    float bw = (pw - 40 * u) / 3, by = py + ph - 92 * u;
    std::string l0 = "OYNA: " + upperTR(g.home.name), l1 = "OYNA: " + upperTR(g.away.name);
    if (l0.size() > 26) l0 = "EV SAHİBİNİ OYNA";
    if (l1.size() > 26) l1 = "DEPLASMANI OYNA";
    bool busy = bPlayMode >= 0;
    if (button(Rect(px + 10 * u, by, bw, 40 * u), l0, 1, !busy)) bultenStart(g, 0);
    if (button(Rect(px + 20 * u + bw, by, bw, 40 * u), l1, 1, !busy)) bultenStart(g, 1);
    if (button(Rect(px + 30 * u + 2 * bw, by, bw, 40 * u), "SİMÜLASYON (İZLE)", 0, !busy)) bultenStart(g, 2);
    if (button(Rect(W * 0.5f - 70 * u, py + ph - 44 * u, 140 * u, 32 * u), busy ? "İPTAL" : "KAPAT")) { if (busy) bPlayMode = -1; else bSelId = 0; }
    if (!bMsg.empty()) ui.text(0, W * 0.5f, py + 170 * u, 12 * u, bMsg, rgbaHex(0xFF6B5A), AL_CENTER);
    // takımlar hazırsa maçı başlat
    if (busy) {
        LoadState a = data.teamState[g.home.id], b = data.teamState[g.away.id];
        if (a == LS_ERROR || b == LS_ERROR) { bMsg = "Takım kadrosu SStats'tan alınamadı, başka maç dene"; bPlayMode = -1; }
        else if (teamReady(0) && teamReady(1)) {
            int keep = set.userSide;
            set.userSide = bPlayMode;
            bultenMatch = true; compMatch = false;
            bPlayMode = -1;
            startMatch(false);
            set.userSide = keep;
            saveSettings();
        }
    }
}

void App::drawBulten() {
    float u = ui.u, x0 = std::max(16 * u, (float)insetL + 8 * u), x1 = W - std::max(16 * u, (float)insetR + 8 * u);
    std::string day = bDate(bDay);
    data.loadDay(day);   // 5 dakikada bir kendiliğinden tazelenir
    ui.rect(Rect(0, 0, (float)W, (float)H), withA(INK, 0.86f));
    LoadState st = data.dayState[day];
    const std::vector<GameRef>& all = data.dayGames[day];
    // süzgeç ve satır listesi (lig başlıkları + maçlar)
    struct Item { int kind; int gi; };   // 0 başlık, 1 maç
    std::vector<Item> items;
    int64_t lastLeague = -1;
    int shown = 0;
    for (int i = 0; i < (int)all.size(); i++) {
        const GameRef& g = all[i];
        if (bFilter == 1 && !g.upcoming()) continue;
        if (bFilter == 2 && !g.live()) continue;
        if (bFilter == 3 && !g.finished()) continue;
        if (g.leagueId != lastLeague) { items.push_back({0, i}); lastLeague = g.leagueId; }
        items.push_back({1, i});
        shown++;
    }
    float listY = 84 * u, rowH = 30 * u, headH = 24 * u;
    float total = 0;
    for (auto& it : items) total += it.kind == 0 ? headH : rowH;
    float maxS = std::max(0.0f, total - (H - listY - 8 * u));
    // kaydırma ve dokunma
    vec2 tap(-1, -1);
    if (!bSelId)
        for (auto& p : ui.pointers) {
            if (p.pressed && p.pos.y > listY) { bDragId = p.id; bScroll0 = bScroll; bDragDist = 0; }
            if (p.id == bDragId && p.down) { bScroll = clampf(bScroll0 - (p.pos.y - p.start.y), 0, maxS); bDragDist = std::max(bDragDist, std::fabs(p.pos.y - p.start.y)); }
            if (p.id == bDragId && p.released) { if (bDragDist < 8 * u) tap = p.pos; bDragId = -1; }
        }
    bScroll = clampf(bScroll, 0, maxS);
    // satırlar
    float oddsW = W > 700 * u ? 132 * u : 0;
    float midX = x0 + (x1 - x0 - oddsW) * 0.5f + 28 * u;
    float y = listY - bScroll;
    for (auto& it : items) {
        float h = it.kind == 0 ? headH : rowH;
        if (y + h < listY || y > H) { y += h; continue; }
        const GameRef& g = all[it.gi];
        if (it.kind == 0) {
            ui.text(1, x0, y + 5 * u, 14 * u, upperTR(countryTR(g.country)) + "  •  " + upperTR(g.league), ACC, AL_LEFT, x1 - x0);
        } else {
            Rect rr(x0 - 4 * u, y + 1 * u, x1 - x0 + 8 * u, rowH - 2 * u);
            ui.rect(rr, withA(INK2, 0.55f));
            if (tap.x >= 0 && rr.contains(tap)) { bSelId = g.id; bPlayMode = -1; bMsg.clear(); }
            std::string tm = g.live() ? strf("%d'", g.elapsed) : g.finished() ? "MS" : g.upcoming() ? hhmm(g.dateUtc) : "ERT";
            ui.text(1, x0 + 4 * u, y + 7 * u, 14 * u, tm, g.live() ? GOLD : MUT);
            float nameW = midX - x0 - 110 * u;
            ui.text(1, midX - 52 * u, y + 6 * u, 15 * u, upperTR(g.home.name), TXT, AL_RIGHT, nameW);
            ui.text(1, midX + 52 * u, y + 6 * u, 15 * u, upperTR(g.away.name), TXT, AL_LEFT, nameW);
            unsigned th = data.logo(g.home.id, g.home.logoUrl), ta = data.logo(g.away.id, g.away.logoUrl);
            if (th) ui.image(Rect(midX - 48 * u, y + 5 * u, 20 * u, 20 * u), th);
            if (ta) ui.image(Rect(midX + 28 * u, y + 5 * u, 20 * u, 20 * u), ta);
            std::string sc = (g.finished() || g.live()) && g.hg >= 0 ? strf("%d-%d", g.hg, g.ag) : "–";
            ui.text(1, midX, y + 6 * u, 16 * u, sc, g.live() ? GOLD : TXT, AL_CENTER);
            if (oddsW > 0 && g.o1 > 1) {
                float ox = x1 - oddsW;
                float od[3] = {g.o1, g.ox, g.o2};
                for (int k = 0; k < 3; k++) ui.text(0, ox + k * 44 * u + 40 * u, y + 8 * u, 12 * u, strf("%.2f", od[k]), withA(TXT, 0.75f), AL_RIGHT);
            }
        }
        y += h;
    }
    if (st == LS_LOADING && all.empty()) ui.text(1, W * 0.5f, H * 0.5f, 20 * u, "BÜLTEN YÜKLENİYOR…", MUT, AL_CENTER);
    else if (st == LS_ERROR) {
        ui.text(1, W * 0.5f, H * 0.5f - 10 * u, 20 * u, "BÜLTEN ALINAMADI", TXT, AL_CENTER);
        ui.text(0, W * 0.5f, H * 0.5f + 16 * u, 12 * u, data.lastError + "  •  İnternet bağlantını kontrol et", MUT, AL_CENTER);
    } else if (st == LS_READY && items.empty()) ui.text(1, W * 0.5f, H * 0.5f, 18 * u, "BU SÜZGEÇTE MAÇ YOK", MUT, AL_CENTER);
    // başlık şeridi (listenin üstünde)
    ui.rect(Rect(0, 0, (float)W, listY - 2 * u), withA(INK, 0.97f));
    if (button(Rect(x0, 10 * u, 84 * u, 28 * u), "‹ MENÜ")) { goTo(SC_MENU); return; }
    ui.text(1, x0 + 98 * u, 6 * u, 30 * u, "BÜLTEN", TXT);
    std::string info = st == LS_READY ? strf("SStats  •  %d maç", (int)all.size()) : st == LS_LOADING ? "SStats  •  yükleniyor" : "SStats";
    ui.text(0, x1, 16 * u, 12 * u, info, st == LS_READY ? ACC : MUT, AL_RIGHT);
    if (button(Rect(x1 - 200 * u, 8 * u, 74 * u, 28 * u), "YENİLE")) data.loadDay(day, true);
    static const char* dn[4] = {"DÜN", "BUGÜN", "YARIN", ""};
    for (int d = 0; d < 4; d++) {
        std::string ds = bDate(d);
        int dd = atoi(ds.c_str() + 8), mo = atoi(ds.c_str() + 5);
        std::string lab = d == 3 ? strf("%d %s", dd, AYLAR[(mo + 11) % 12]) : dn[d];
        Rect r(x0 + d * 84 * u, 46 * u, 78 * u, 28 * u);
        if (button(r, lab, bDay == d ? 1 : 0)) { bDay = d; bScroll = 0; }
    }
    static const char* fn[4] = {"TÜMÜ", "OYNANACAK", "CANLI", "BİTEN"};
    float fx = x1 - 4 * 92 * u;
    for (int f = 0; f < 4; f++)
        if (button(Rect(fx + f * 92 * u, 46 * u, 86 * u, 28 * u), fn[f], bFilter == f ? 1 : 0)) { bFilter = f; bScroll = 0; }
    if (oddsW > 0) {
        float ox = x1 - oddsW;
        static const char* oh[3] = {"1", "X", "2"};
        for (int k = 0; k < 3; k++) ui.text(0, ox + k * 44 * u + 40 * u, listY - 14 * u, 10 * u, oh[k], MUT, AL_RIGHT);
    }
    // seçili maç
    if (bSelId) {
        const GameRef* sg = nullptr;
        for (auto& g : all) if (g.id == bSelId) sg = &g;
        if (sg) bultenDetail(*sg); else bSelId = 0;
    }
}

// ---------------- Kadro ve oyuncu kartları ----------------
static int stat100(float a) { return (int)(40 + a * 55 + 0.5f); }
static const char* posTR(char p) { return p == 'G' ? "KL" : p == 'D' ? "DF" : p == 'M' ? "OS" : "FV"; }

void App::playerCard(Rect rc, const PlayerInfo& p, bool selected, bool starter) {
    float u = ui.u;
    int ovr = (int)(p.rating + 0.5f);
    vec4 top = ovr >= 80 ? rgbaHex(0xF2D27A) : ovr >= 70 ? rgbaHex(0xD9DFE6) : rgbaHex(0xD69A6A);
    vec4 bot = ovr >= 80 ? rgbaHex(0x9C7420) : ovr >= 70 ? rgbaHex(0x7D8896) : rgbaHex(0x7A4A28);
    if (selected) ui.roundRect(Rect(rc.x - 3 * u, rc.y - 3 * u, rc.w + 6 * u, rc.h + 6 * u), 8 * u, ACC);
    ui.gradV(rc, top, bot);
    ui.rect(Rect(rc.x, rc.y + rc.h * 0.58f, rc.w, 1.2f * u), withA(INK, 0.35f));
    vec4 ink = withA(INK, 0.92f);
    ui.text(1, rc.x + 7 * u, rc.y + 3 * u, 26 * u, strf("%d", ovr), ink);
    ui.text(0, rc.x + 8 * u, rc.y + 30 * u, 12 * u, posTR(p.pos), ink);
    ui.text(1, rc.x + rc.w - 7 * u, rc.y + 5 * u, 18 * u, strf("%d", p.number), withA(INK, 0.55f), AL_RIGHT);
    std::string nm = upperTR(p.shortName.empty() ? p.name : p.shortName);
    ui.text(1, rc.x + rc.w * 0.5f, rc.y + rc.h * 0.40f, 15 * u, nm, ink, AL_CENTER);
    const Attr& a = p.a;
    int st[6] = {stat100((a.pace + a.accel) * 0.5f), stat100((a.shoot + a.power) * 0.5f), stat100((a.pass + a.vision) * 0.5f),
                 stat100((a.dribble + a.control + a.agility) / 3.0f), stat100((a.tackle + a.marking) * 0.5f), stat100((a.strength + a.stamina) * 0.5f)};
    if (p.pos == 'G') { st[0] = stat100(a.gk); st[1] = stat100(a.agility); st[2] = stat100(a.pass); st[3] = stat100(a.control); st[4] = stat100(a.gk * 0.9f); st[5] = stat100(a.strength); }
    static const char* sn[6] = {"HIZ", "ŞUT", "PAS", "DRİ", "DEF", "FİZ"};
    static const char* gn[6] = {"REF", "ÇEV", "PAS", "KON", "POZ", "FİZ"};
    for (int i = 0; i < 6; i++) {
        float cx = rc.x + 8 * u + (i % 2) * rc.w * 0.5f, cy = rc.y + rc.h * 0.62f + (i / 2) * 12.5f * u;
        ui.text(1, cx, cy, 12 * u, strf("%d", st[i]), ink);
        ui.text(0, cx + 18 * u, cy + 1 * u, 10 * u, p.pos == 'G' ? gn[i] : sn[i], withA(INK, 0.7f));
    }
    if (!starter) ui.rect(Rect(rc.x, rc.y + rc.h - 3 * u, rc.w, 3 * u), withA(INK, 0.5f));
}

void App::drawSquad() {
    float u = ui.u, x0 = std::max(18 * u, (float)insetL + 8 * u);
    ui.rect(Rect(0, 0, (float)W, (float)H), withA(INK, 0.86f));
    TeamInfo* t = const_cast<TeamInfo*>(teamFor(squadSide));
    if (button(Rect(x0, 10 * u, 84 * u, 28 * u), "‹ GERİ") || !t) { goTo(squadBack); return; }
    if (!squadLoaded) { applyLineup(squadSide); squadLoaded = true; }
    ui.text(1, x0 + 100 * u, 8 * u, 28 * u, "KADRO  •  " + upperTR(t->name), TXT);
    ui.text(0, x0 + 100 * u, 38 * u, 12 * u, strf("Diziliş %s  •  Takım gücü %d  •  İki karta sırayla dokun: yer değiştirir (kalecinin yerine yalnız kaleci)", t->formation.c_str(), (int)(t->strength() + 0.5f)), MUT);
    float cw = 84 * u, ch = 110 * u, gap = 8 * u;
    int n = (int)t->squad.size();
    auto cardRect = [&](int i) -> Rect {
        if (i < 6) return Rect(x0 + i * (cw + gap), 56 * u, cw, ch);
        if (i < 11) return Rect(x0 + (cw + gap) * 0.5f + (i - 6) * (cw + gap), 56 * u + ch + gap, cw, ch);
        return Rect(x0 - squadScroll + (i - 11) * (cw + gap), 56 * u + 2 * (ch + gap) + 14 * u, cw, ch);
    };
    ui.text(0, x0, 56 * u + 2 * (ch + gap) + 1 * u, 11 * u, "YEDEKLER (kaydırarak gör)", MUT);
    for (int i = 0; i < n; i++) {
        Rect rc = cardRect(i);
        if (rc.x > W || rc.x + rc.w < 0) continue;
        playerCard(rc, t->squad[i], squadSel == i, i < 11);
        if (ui.clicked(rc)) {
            if (squadSel < 0) squadSel = i;
            else if (squadSel == i) squadSel = -1;
            else {
                int a = squadSel, b = i;
                bool gkOk = (a != 0 && b != 0) || (t->squad[a].pos == 'G' && t->squad[b].pos == 'G');
                if (gkOk) { std::swap(t->squad[a], t->squad[b]); saveLineup(squadSide); }
                squadSel = -1;
            }
        }
    }
    // yedek sırası kaydırma
    float maxS = std::max(0.0f, (n - 11) * (cw + gap) - (W - 2 * x0));
    for (auto& p : ui.pointers) {
        if (p.pressed && p.pos.y > 56 * u + 2 * (ch + gap)) { squadDragId = p.id; squadScroll0 = squadScroll; }
        if (p.id == squadDragId && p.down) squadScroll = clampf(squadScroll0 - (p.pos.x - p.start.x), 0, maxS);
        if (p.id == squadDragId && p.released) squadDragId = -1;
    }
}

// ---------------- Turnuva ve kariyer ----------------
static bool bigClub(const std::string& n) {
    static const char* big[] = {"Galatasaray", "Fenerbahçe", "Beşiktaş", "Trabzonspor", "Real Madrid", "Barcelona", "Bayern", "Manchester City",
                                "Liverpool", "Arsenal", "Inter", "Juventus", "Paris Saint", "Chelsea", "Manchester United", "Atletico", "Atlético",
                                "Borussia Dortmund", "Milan", "Napoli", "Benfica", "Porto", "Sporting"};
    for (auto b : big) if (n.find(b) != std::string::npos) return true;
    return false;
}

void App::startComp(int type) {
    comp = Competition();
    comp.type = type;
    compRng = Rng((uint32_t)(plat::timeSec() * 1000) | 1);
    int us = set.userSide == 1 ? 1 : 0;
    std::vector<CompTeam> pool;
    int userIdx = 0;
    if (sel[us].remote && data.leagueTeams.count(sel[us].leagueId) && data.leagueTeams[sel[us].leagueId].size() >= 8) {
        auto& lt = data.leagueTeams[sel[us].leagueId];
        for (auto& r : lt) {
            CompTeam c; c.remote = true; c.ref = r; c.name = r.name;
            c.str = 64 + (float)(hash32((uint32_t)r.id) % 9) + (bigClub(r.name) ? 10 : 0);
            if (r.id == sel[us].ref.id) userIdx = (int)pool.size();
            pool.push_back(c);
        }
        for (auto& l : data.leagues) if (l.id == sel[us].leagueId) comp.title = countryTR(l.country) + " — " + l.name;
    } else {
        for (int i = 0; i < (int)builtin.size(); i++) {
            CompTeam c; c.builtinIdx = i; c.name = builtin[i].name; c.str = builtin[i].strength();
            pool.push_back(c);
        }
        userIdx = sel[us].remote ? 0 : sel[us].builtinIdx;
        comp.title = "Hazır takımlar";
    }
    if (type == 1) {   // 8 takım: kullanıcı + rastgele 7
        std::vector<int> others;
        for (int i = 0; i < (int)pool.size(); i++) if (i != userIdx) others.push_back(i);
        for (int i = (int)others.size() - 1; i > 0; i--) std::swap(others[i], others[compRng.irange(0, i)]);
        comp.teams.push_back(pool[userIdx]);
        for (int i = 0; i < 7 && i < (int)others.size(); i++) comp.teams.push_back(pool[others[i]]);
        comp.user = 0;
        comp.title = "KUPA  •  " + comp.title;
        comp.setupKnockout(compRng);
    } else {           // lig sezonu: en fazla 20 takım
        if (pool.size() > 20) {
            CompTeam u0 = pool[userIdx];
            pool.erase(pool.begin() + userIdx);
            pool.resize(19);
            pool.insert(pool.begin(), u0);
            userIdx = 0;
        }
        comp.teams = pool; comp.user = userIdx;
        comp.title = "KARİYER  •  " + comp.title;
        comp.setupLeague();
    }
    saveComp();
}

void App::saveComp() {
    if (!comp.active()) return;
    std::string s = comp.toJson().dump();
    plat::writeFile(plat::storageDir() + strf("/comp_%d.json", comp.type), s.data(), s.size());
}

bool App::loadComp(int type) {
    std::vector<uint8_t> d;
    if (!plat::readFile(plat::storageDir() + strf("/comp_%d.json", type), d)) return false;
    Json j = Json::parse(std::string(d.begin(), d.end()));
    Competition c;
    if (!c.fromJson(j) || c.type != type) return false;
    comp = c;
    return true;
}

void App::compPlay(bool simulateOnly) {
    int fi = comp.userFixture();
    if (fi < 0) { comp.finishRound(compRng); saveComp(); return; }
    Fixture& f = comp.rounds[comp.round][fi];
    if (simulateOnly) { comp.simulate(f, compRng); comp.finishRound(compRng); saveComp(); return; }
    for (int s2 = 0; s2 < 2; s2++) {   // maç için takımları seçime koy
        const CompTeam& ct = comp.teams[s2 == 0 ? f.a : f.b];
        sel[s2].remote = ct.remote; sel[s2].builtinIdx = ct.builtinIdx; sel[s2].ref = ct.ref;
        if (ct.remote) { data.loadTeam(ct.ref); data.logo(ct.ref.id, ct.ref.logoUrl); }
    }
    if (!teamReady(0) || !teamReady(1)) return;   // yükleniyor: düğme yeniden basılınca başlar
    int keepSide = set.userSide;
    set.userSide = f.a == comp.user ? 0 : 1;
    compMatch = true; compFix = fi; bultenMatch = false;
    startMatch(false);
    set.userSide = keepSide;
    saveSettings();
}

void App::compAfterMatch() {
    if (match && compFix >= 0 && comp.round < (int)comp.rounds.size()) {
        Fixture& f = comp.rounds[comp.round][compFix];
        comp.record(f, match->score[0], match->score[1], compRng);
        comp.finishRound(compRng);
        saveComp();
    }
    compMatch = false; compFix = -1;
    match.reset();
    goTo(SC_COMP);
}

void App::drawComp() {
    float u = ui.u, x0 = std::max(18 * u, (float)insetL + 8 * u), x1 = W - std::max(18 * u, (float)insetR + 8 * u);
    ui.rect(Rect(0, 0, (float)W, (float)H), withA(INK, 0.84f));
    if (button(Rect(x0, 10 * u, 84 * u, 28 * u), "‹ MENÜ")) { goTo(SC_MENU); return; }
    if (!comp.active()) { goTo(SC_MENU); return; }
    ui.text(1, x0 + 100 * u, 8 * u, 26 * u, upperTR(comp.title), TXT);
    // takım güçlerini yüklenen gerçek değerlerle güncelle
    for (auto& t : comp.teams)
        if (t.remote) { auto it = data.teams.find(t.ref.id); if (it != data.teams.end()) t.str = it->second.strength(); }
    const CompTeam& me = comp.teams[comp.user];
    bool done = comp.finished();
    {   // önce sıradaki maçın takımları, sonra diğerleri (aynı anda en çok 2 yükleme)
        int loading = 0;
        for (auto& t : comp.teams) if (t.remote && data.teamState[t.ref.id] == LS_LOADING) loading++;
        int nf = comp.userFixture();
        if (nf >= 0 && !done) {
            const Fixture& f = comp.rounds[comp.round][nf];
            for (int k = 0; k < 2; k++) {
                const CompTeam& t = comp.teams[k == 0 ? f.a : f.b];
                if (t.remote && data.teamState[t.ref.id] == LS_IDLE) { data.loadTeam(t.ref); data.logo(t.ref.id, t.ref.logoUrl); loading++; }
            }
        }
        for (auto& t : comp.teams)
            if (loading < 2 && t.remote && data.teamState[t.ref.id] == LS_IDLE) { data.loadTeam(t.ref); loading++; }
    }
    if (comp.type == 2) {   // puan tablosu
        auto tb = comp.table();
        ui.text(0, x0, 44 * u, 12 * u, strf("SEZON %d  •  %d / %d. HAFTA", comp.season, std::min(comp.round + 1, (int)comp.rounds.size()), (int)comp.rounds.size()), MUT);
        float ty = 62 * u, rh = 16.5f * u, tw = std::min(430 * u, x1 - x0 - 280 * u);
        static const char* hd[7] = {"O", "G", "B", "M", "AV", "P", ""};
        for (int k = 0; k < 6; k++) ui.text(0, x0 + tw - (6 - k) * 30 * u, ty, 11 * u, hd[k], MUT, AL_CENTER);
        int show = std::min((int)tb.size(), 18);
        int myPos = 0;
        for (int i = 0; i < (int)tb.size(); i++) if (tb[i] == comp.user) myPos = i;
        for (int i = 0; i < show; i++) {
            int ti = tb[i];
            if (i == show - 1 && myPos >= show) ti = comp.user;
            const CompTeam& t = comp.teams[ti];
            float y = ty + 14 * u + i * rh;
            bool mine = ti == comp.user;
            if (mine) ui.rect(Rect(x0 - 4 * u, y - 1 * u, tw + 8 * u, rh), withA(ACC, 0.22f));
            ui.text(1, x0, y, 14 * u, strf("%d", (i == show - 1 && myPos >= show ? myPos : i) + 1), mine ? ACC : MUT);
            ui.text(1, x0 + 24 * u, y, 14 * u, upperTR(t.name), mine ? ACC : TXT);
            int v[6] = {t.w + t.d + t.l, t.w, t.d, t.l, t.gf - t.ga, t.p};
            for (int k = 0; k < 6; k++) ui.text(1, x0 + tw - (6 - k) * 30 * u, y, 14 * u, strf("%d", v[k]), k == 5 ? TXT : withA(TXT, 0.8f), AL_CENTER);
        }
        if (done) {
            int pos = 0; for (int i = 0; i < (int)tb.size(); i++) if (tb[i] == comp.user) pos = i + 1;
            ui.text(1, x1, 60 * u, 24 * u, pos == 1 ? "ŞAMPİYON!" : strf("SEZON BİTTİ: %d. SIRA", pos), pos == 1 ? GOLD : TXT, AL_RIGHT);
            if (button(Rect(x1 - 220 * u, H - 64 * u, 220 * u, 44 * u), "YENİ SEZON", 1)) {
                for (auto& t : comp.teams) { t.p = t.w = t.d = t.l = t.gf = t.ga = 0; }
                comp.season++; comp.setupLeague(); saveComp();
            }
            return;
        }
    } else {                // eleme ağacı
        static const char* rn[3] = {"ÇEYREK FİNAL", "YARI FİNAL", "FİNAL"};
        float colW = std::min(200 * u, (x1 - x0 - 270 * u) / 3);
        for (int r = 0; r < 3; r++) {
            float cx = x0 + r * (colW + 10 * u);
            ui.text(0, cx, 46 * u, 12 * u, rn[r], r == comp.round && !done ? ACC : MUT);
            if (r >= (int)comp.rounds.size()) {
                int nslot = 4 >> r;
                float slotH = (H - 130 * u) / nslot;
                for (int i = 0; i < nslot; i++) {
                    float y = 64 * u + i * slotH + slotH * 0.5f - 24 * u;
                    ui.para(Rect(cx, y, colW, 46 * u), 6 * u, withA(INK2, 0.6f));
                    ui.text(1, cx + 10 * u, y + 4 * u, 14 * u, "?", withA(TXT, 0.35f));
                    ui.text(1, cx + 10 * u, y + 24 * u, 14 * u, "?", withA(TXT, 0.35f));
                }
                continue;
            }
            auto& rr = comp.rounds[r];
            float slotH = (H - 130 * u) / std::max<size_t>(1, rr.size());
            for (size_t i = 0; i < rr.size(); i++) {
                const Fixture& f = rr[i];
                float y = 64 * u + i * slotH + slotH * 0.5f - 24 * u;
                ui.para(Rect(cx, y, colW, 46 * u), 6 * u, withA(INK2, 0.95f));
                for (int k = 0; k < 2; k++) {
                    int ti = k == 0 ? f.a : f.b;
                    bool mine = ti == comp.user;
                    bool lost = f.played() && f.winner() != ti;
                    vec4 c = mine ? ACC : (lost ? withA(TXT, 0.4f) : TXT);
                    ui.text(1, cx + 10 * u, y + 4 * u + k * 20 * u, 14 * u, upperTR(comp.teams[ti].name).substr(0, 18), c);
                    if (f.played()) {
                        std::string sc = strf("%d", k == 0 ? f.ga : f.gb);
                        if (f.pa >= 0) sc += strf(" (%d)", k == 0 ? f.pa : f.pb);
                        ui.text(1, cx + colW - 10 * u, y + 4 * u + k * 20 * u, 14 * u, sc, c, AL_RIGHT);
                    }
                }
            }
        }
        if (done) {
            const Fixture& fin = comp.rounds[2][0];
            bool champ = fin.winner() == comp.user;
            ui.text(1, x1, 60 * u, 24 * u, champ ? "KUPA SENİN!" : "KUPA: " + upperTR(comp.teams[fin.winner()].name), champ ? GOLD : TXT, AL_RIGHT);
            if (button(Rect(x1 - 220 * u, H - 64 * u, 220 * u, 44 * u), "YENİ TURNUVA", 1)) { startComp(1); }
            return;
        }
    }
    // sıradaki maç
    int fi = comp.userFixture();
    Rect card(x1 - 250 * u, 60 * u, 250 * u, 150 * u);
    ui.para(card, 10 * u, withA(INK2, 0.96f));
    ui.text(0, card.x + 16 * u, card.y + 10 * u, 12 * u, comp.type == 1 ? comp.roundName() : strf("%d. HAFTA", comp.round + 1), ACC);
    if (fi >= 0) {
        const Fixture& f = comp.rounds[comp.round][fi];
        for (int k = 0; k < 2; k++) {
            const CompTeam& t = comp.teams[k == 0 ? f.a : f.b];
            float y = card.y + 34 * u + k * 34 * u;
            if (t.remote) { unsigned tex = data.logo(t.ref.id, t.ref.logoUrl); if (tex) ui.image(Rect(card.x + 16 * u, y, 26 * u, 26 * u), tex); }
            ui.text(1, card.x + 50 * u, y + 2 * u, 18 * u, upperTR(t.name).substr(0, 20), (k == 0 ? f.a : f.b) == comp.user ? ACC : TXT);
            ui.text(0, card.x + card.w - 16 * u, y + 7 * u, 11 * u, strf("güç %d", (int)(t.str + 0.5f)), MUT, AL_RIGHT);
        }
        bool ready = true;
        for (int k = 0; k < 2; k++) { const CompTeam& t = comp.teams[k == 0 ? f.a : f.b]; if (t.remote && !data.teams.count(t.ref.id)) ready = false; }
        if (button(Rect(card.x, card.y + card.h + 10 * u, 160 * u, 44 * u), ready ? "MAÇA ÇIK" : "YÜKLENİYOR…", 1, ready)) compPlay(false);
        if (button(Rect(card.x + 170 * u, card.y + card.h + 10 * u, 80 * u, 44 * u), "SİMÜLE")) compPlay(true);
        if (button(Rect(card.x, card.y + card.h + 62 * u, 250 * u, 30 * u), "KADRO VE OYUNCU KARTLARI")) {
            sel[0].remote = me.remote; sel[0].builtinIdx = me.builtinIdx; sel[0].ref = me.ref;
            if (me.remote) data.loadTeam(me.ref);
            squadSide = 0; squadSel = -1; squadBack = SC_COMP; squadScroll = 0; squadLoaded = false;
            if (teamReady(0)) goTo(SC_SQUAD);
        }
    } else {
        ui.text(1, card.x + 16 * u, card.y + 40 * u, 18 * u, comp.type == 1 ? "ELENDİN" : "BU HAFTA MAÇIN YOK", TXT);
        if (button(Rect(card.x, card.y + card.h + 10 * u, 250 * u, 44 * u), "TURU TAMAMLA", 1)) { comp.finishRound(compRng); saveComp(); }
    }
    if (button(Rect(x1 - 250 * u, H - 40 * u, 250 * u, 28 * u), comp.type == 1 ? "TURNUVAYI SIFIRLA" : "KARİYERİ SIFIRLA")) startComp(comp.type);
}

// ---------------- Dokun ve İttir ----------------
void App::gesturePointer(int id, int action, vec2 p) {
    float u = H / 400.0f;
    double now = lastNow;
    Match& m = *match;
    bool hasBall = m.controlled >= 0 && m.ball.owner == m.controlled;
    bool oppBall = m.ball.owner >= 0 && m.pl[m.ball.owner].team != m.userTeam;
    bool nearBall = m.controlled >= 0 && length(xz(m.ball.pos) - m.pl[m.controlled].pos) < 3.0f;
    if (action == 0) {
        if (p.y < 46 * u) return;   // üst şerit: skor, kamera, duraklat
        if (p.x < W * 0.5f) {
            if (gL.id >= 0) return;
            gL.id = id; gL.start = gL.cur = p; gL.t0 = now; gL.maxD = 0;
            if (now - lastLeftTap < 0.32) {          // sol çift dokunuş
                lastLeftTap = -10;
                if (gR.id >= 0 && hasBall) shieldOn = true;            // top koruma
                else if (hasBall || nearBall) gev.faceGoal = true;     // ani duruş / kaleye dön
                else if (oppBall) gev.shoulder = true;                 // omuz müdahalesi
            }
        } else {
            if (gR.id >= 0) return;
            gR.id = id; gR.start = gR.cur = p; gR.t0 = now; gR.maxD = 0;
        }
    } else if (action == 1) {
        Gest* g = id == gL.id ? &gL : (id == gR.id ? &gR : nullptr);
        if (g) { g->cur = p; g->maxD = std::max(g->maxD, length(p - g->start)); }
    } else {
        if (id == gL.id) {
            double dur = now - gL.t0;
            vec2 d = gL.cur - gL.start; float len = length(d);
            if (dur < 0.25 && gL.maxD < 14 * u) { lastLeftTap = now; lastLeftTapUp = now; }
            else if (len > 28 * u && dur < 0.4) {     // sol hızlı itiş
                vec2 wd = screenToWorld(d / len);
                if (now - lastPassT < 1.3) { gev.passGo = true; gev.goDir = wd; lastPassT = -10; }        // pas ver ve koş
                else if (now - lastRightTapUp < 0.45 && hasBall) { gev.skill = true; gev.dir = wd; }     // çift dokunuş çalımı
            }
            gL.id = -1;
        } else if (id == gR.id) {
            double dur = now - gR.t0;
            vec2 d = gR.cur - gR.start; float len = length(d);
            bool attack = hasBall || (m.ball.owner < 0 && m.ball.lastTeam == m.userTeam) || (m.phase == PH_SETPIECE && m.restartTeam == m.userTeam);
            if (len < 18 * u && gR.maxD < 22 * u) {      // sağ dokunuş: şut
                if (dur < 0.6 && attack) { gev.shoot = true; gev.finesse = false; gev.power = clampf(0.35f + (float)dur * 1.3f, 0.35f, 0.9f); }
                lastRightTapUp = now;
            } else if (len >= 18 * u) {                  // sağ kaydırma
                vec2 wd = screenToWorld(d / len);
                if (attack) {
                    if (gR.t0 - lastLeftTapUp < 0.45) { gev.shoot = true; gev.finesse = true; gev.dir = wd; gev.power = clampf(len / (90 * u), 0.3f, 0.9f); }
                    else { gev.pass = true; gev.dir = wd; gev.power = clampf(len / (130 * u), 0.0f, 0.85f); lastPassT = now; }
                } else gev.teamPress = true;             // pres sırasında kaydırma: takım presi
            }
            gR.id = -1; shieldOn = false;
        }
    }
}

void App::key(Key k, bool down) {
    if (k <= KEY_NONE || k >= KEY_COUNT) return;
    keys[k] = down;
    if (down && (k == KEY_ESC || k == KEY_P || k == PAD_START) && screen == SC_MATCH) { paused ? resume() : pause(); }
}

void App::axes(float lx, float ly, float, float, float lt, float rt) {
    padL = vec2(lx, ly);
    padLT = lt; padRT = rt;
}

bool App::back() {
    if (pickerSide >= 0) { pickerSide = -1; return true; }
    switch (screen) {
    case SC_MENU: return false;
    case SC_SELECT: case SC_SETTINGS: case SC_COMP: goTo(SC_MENU); return true;
    case SC_BULTEN: if (bSelId) { bSelId = 0; bPlayMode = -1; } else goTo(SC_MENU); return true;
    case SC_SQUAD: goTo(squadBack); return true;
    case SC_PREMATCH: goTo(SC_MATCH); return true;
    case SC_MATCH: if (replaying) replaying = false; else paused ? resume() : pause(); return true;
    case SC_HALFTIME: case SC_FULLTIME:
        if (compMatch && screen == SC_FULLTIME) { compAfterMatch(); return true; }
        match.reset(); { bool cm = compMatch; compMatch = false; compFix = -1; goTo(cm ? SC_COMP : (bultenMatch ? SC_BULTEN : SC_MENU)); } return true;
    }
    return true;
}

void App::pause() { if (screen == SC_MATCH) paused = true; audio.setCrowd(0.1f, 0); }
void App::resume() { paused = false; lastNow = 0; }
