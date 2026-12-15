// Maç simülasyonu: top fiziği, oyuncu hareketi, kurallar, hakem, istatistik, tekrar kaydı
#pragma once
#include "types.h"
#include "../world/anim.h"
#include <utility>
#include <deque>

constexpr int NPL = 11, NALL = 22;
constexpr float SIM_DT = 1.0f / 60.0f;

enum KickType { K_PASS, K_THROUGH, K_LOB, K_CROSS, K_SHOT, K_CLEAR, K_HEADER, K_THROW, K_GKTHROW, K_GKKICK, K_PENALTY };

struct KickReq {
    KickType type = K_PASS;
    vec3 target;          // hedef nokta (şutta kale içi nokta)
    float power = 0.5f;   // 0..1
    float curl = 0;       // + sola falso
    int receiver = -1;
    float windup = 0.2f;
};

enum PState { S_MOVE, S_KICK, S_TACKLE, S_SLIDE, S_FALLEN, S_DIVE, S_GKHOLD, S_JUMP, S_CELEBRATE, S_THROWIN, S_SKILL, S_RECOVER };

struct Player {
    int id = 0, team = 0, idx = 0;
    PlayerInfo* info = nullptr;
    Role role = R_CM;
    vec2 pos, vel, prevPos;
    float facing = 0, prevFacing = 0;   // açı (x ekseninden)
    float stamina = 1.0f;
    float y = 0;                         // zıplama/dalış yüksekliği
    PState state = S_MOVE;
    float stT = 0, stDur = 0;
    KickReq kick;
    bool kickDone = false;
    // hareket hedefi (YZ veya kullanıcı)
    vec2 moveTarget; float moveSpeed = 0; bool useTarget = false;
    vec2 wishVel;                        // kullanıcı girişi
    vec2 faceTarget; bool hasFaceTarget = false;
    bool sprint = false;
    float touchCooldown = 0;             // topa yeniden dokunamama süresi
    float skillT = 0;                    // çalım sonrası kısa kaçış avantajı
    float decisionT = 0;                 // YZ karar zamanlayıcısı
    float runT = 0;                      // savunma arkasına koşu süresi (s)
    float shieldT = 0;                   // top koruma (kalan süre)
    int yellow = 0; bool sentOff = false;
    struct PStat { int goals = 0, assists = 0, shots = 0, passes = 0, passOk = 0, tackles = 0, saves = 0, fouls = 0; } ps;
    // kaleci
    vec3 diveTarget; float diveSide = 0, diveHeight = 0; bool saveDone = false;
    // animasyon
    AnimState anim; Pose pose; ProcKind proc = P_NONE; float procT = 0; float throwPhase = 0;
    float distance = 0;                  // koşulan mesafe (m)
    float maxSpeed() const;
};

struct Ball {
    vec3 pos{0, pitch::BALL_R, 0}, vel, spin;
    vec3 prevPos;
    quat rot;
    int owner = -1;           // top sahibi oyuncu (sürüyor)
    int lastTouch = -1, lastTeam = -1;
    bool inGoal = false;      // kale ağzından girdi
    int goalSide = 0;
    float ownerTime = 0;
};

enum Phase { PH_KICKOFF, PH_PLAY, PH_STOPPED, PH_SETPIECE, PH_GOAL, PH_HALFTIME, PH_FULLTIME, PH_INTRO };
enum Restart { RS_KICKOFF, RS_THROWIN, RS_CORNER, RS_GOALKICK, RS_FREEKICK, RS_PENALTY, RS_INDIRECT };

struct TeamStats {
    int goals = 0, shots = 0, onTarget = 0, passes = 0, passesOk = 0, tackles = 0, fouls = 0, corners = 0, offsides = 0,
        yellows = 0, reds = 0, saves = 0;
    float possession = 0;
};

struct MatchEvent { enum Kind { GOAL, OFFSIDE, FOUL, YELLOW, RED, PENALTY, CORNER, THROWIN, GOALKICK, HALFTIME, FULLTIME, KICKOFF, POST, SAVE, WHISTLE, KICK, NET, BOUNCE } kind; int team = -1, player = -1; float strength = 0; float minute = 0; };

// Kullanıcı girişi (soyut): kamera yönüne çevrilmiş hareket ve düğmeler
struct UserInput {
    vec2 move;                 // dünya uzayı birim (x, z)
    bool sprint = false;
    // basılı tutma süreleri ve bırakma olayları
    bool shootDown = false, passDown = false, throughDown = false, lobDown = false;
    bool shootRel = false, passRel = false, throughRel = false, lobRel = false;
    float shootHeld = 0, passHeld = 0, throughHeld = 0, lobHeld = 0;
    bool skill = false, switchP = false;
    // Dokun ve İttir: kaydırma yönü (dünya), plase şut, dur-kaleye dön, top koruma, pas ver-koş, omuz
    bool hasAim = false; vec2 aim;
    bool finesse = false, faceGoal = false, shield = false, passGo = false, shoulder = false;
    vec2 goDir;
};

struct ReplayFrame {
    vec2 pos[NALL]; float facing[NALL]; float y[NALL];
    int16_t q[NALL][NBONES][4]; vec3 root[NALL];
    vec3 ball; quat ballRot;
    vec4 ripple[2]; float rippleT[2];
};

class Match {
public:
    TeamInfo* teams[2] = {nullptr, nullptr};
    Player pl[NALL];
    Ball ball;
    Phase phase = PH_INTRO;
    Restart restart = RS_KICKOFF;
    int restartTeam = 0; vec2 restartPos; int taker = -1;
    float phaseT = 0;
    int half = 1;
    float gameSec = 0;          // oyun saati (saniye, 0..5400+)
    float simTime = 0;          // toplam simülasyon süresi (s)
    float halfLenReal = 240;    // bir devre gerçek süre (s)
    float addedTime = 0;
    int score[2] = {0, 0};
    int dir[2] = {1, -1};       // takımın hücum yönü (x işareti)
    int possTeam = 0;           // son kontrol eden takım
    TeamStats stats[2];
    std::vector<MatchEvent> events;   // bu adımda oluşan olaylar (çağıran tüketir)
    std::vector<std::pair<float, std::string>> timeline;  // gol/kart dakikaları
    int userTeam = 0;           // -1: iki takım da YZ
    int controlled = -1;
    float difficulty = 0.5f;
    float quality[2] = {75, 75}, mentality[2] = {0, 0};   // ilk 11 ortalama reyting; güç farkından oyun anlayışı (+ önde baskı, - geride blok)    // 0 kolay .. 1 efsane
    Rng rng{12345};
    const AnimLib* anim = nullptr;
    const Skeleton* skel = nullptr;
    // ağ dalgalanması
    vec4 ripple[2]; float rippleT[2] = {10, 10};
    float excitement = 0;
    // ofsayt anlık görüntüsü
    bool offsideFlag[NALL] = {}; int offsideTeam = -1;
    int lastKicker = -1;
    int assistFrom = -1, assistTo = -1;
    float introLen = 0.1f;   // yayın açılışı süresi (sn)
    int lastGoalScorer = -1; int lastGoalTeam = -1;
    // tekrar arabelleği
    std::deque<ReplayFrame> replay; float replayAcc = 0; int goalReplayFrames = 0;
    bool trainingMode = false;

    void init(TeamInfo* home, TeamInfo* away, int userTeam, float halfLenRealSec, uint32_t seed);
    void step(const UserInput* in);           // SIM_DT ilerletir
    int minute() const;
    vec2 goalCenter(int team) const { return vec2(-dir[team] * pitch::HL, 0); }   // takımın KENDİ kalesi
    vec2 attackGoal(int team) const { return vec2(dir[team] * pitch::HL, 0); }
    float attX(int team, vec2 p) const { return p.x * dir[team]; }                 // takıma göre ileri koordinat
    int teamOf(int id) const { return id / NPL; }
    Player& P(int id) { return pl[id]; }
    bool playing() const { return phase == PH_PLAY; }
    int nearestToBall(int team, bool excludeGK = false) const;
    float secondLastDefenderX(int defTeam) const;  // savunan takımın son ikinci oyuncusunun hücum yönüne göre konumu
    float lineReadErr(const Player& p) const;
    float trainIdle = 0;
    void resetTraining();      // oyuncunun ofsayt çizgisini okuma hatası (m; + = çizgiyi daha ileride sanır)
    void beginRestart(Restart r, int team, vec2 at, bool whistle = true);
    void doKick(Player& p);
    void requestKick(Player& p, const KickReq& k);
    float groundPassSpeed(float dist, float vEnd) const;
    float lobSpeed(float dist, float angleRad) const;
    // YZ (ai.cpp)
    void aiTeam(int team);
    void aiPlayer(Player& p);
    void aiCarrier(Player& p);
    void aiGoalkeeper(Player& p);
    void aiSetPiece();
    bool userControls(int id) const { return id == controlled && userTeam >= 0; }
private:
    float passTable[4][141];
    void buildTables();
    void resetPositions(int kickoffTeam);
    void stepBall(float dt);
    void stepPlayers(const UserInput* in);
    void movePlayer(Player& p, float dt);
    void handleUser(const UserInput* in);
    void ballControl();
    void airBalls();
    void checkRules();
    void resolveTackle(Player& p, bool slide);
    void foul(Player& offender, Player& victim, float severity, vec2 at);
    void goalScored(int team);
    void recordReplay();
    void updateAnimation(Player& p, float dt);
    void stepGK(Player& gk);
    bool predictCross(float gx, float& tt, float& zc, float& yc) const;   // topun x = gx düzlemini geçişi (sürtünme, falso dahil)
    void setPiecePositions();
    void endHalf();
    float teamShapeX[2] = {0, 0};
    float stopT = 0;
    Slot slots[2][NPL];
public:
    vec2 shapeTarget(const Player& p) const;
    int passTarget(const Player& p, vec2 dir, bool through) const;
    float autoSwitchCooldown = 0;
    int passReceiver = -1;
    bool assist = true;          // yardımlı oynanış (kullanıcı takımı)
    vec2 receivePoint(const Player& p) const;   // pası en erken karşılayabileceği nokta
    float possTime[2] = {0, 0};
    int dbgKicks[12] = {}; float dbgSetT[8] = {}; int dbgSetN[8] = {}; int dbgFoulSrc[4] = {}; int dbgPossChanges = 0; float dbgPhaseT[8] = {};
    int dbgThroughRel[6] = {}; int dbgRuns = 0, dbgRunCand = 0, dbgRunTry = 0;   // ara pasta alıcının çizgiye göre konumu: <-6,<-3,<-1,<0,<0.15,>=0.15 (m)
};
