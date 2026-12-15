// Uygulama: ekranlar (menü, takım seçimi, maç öncesi, maç, devre arası, maç sonu, ayarlar, antrenman), giriş, ses, veri
#pragma once
#include "../gfx/ui.h"
#include "scene.h"
#include "audio.h"
#include "data.h"
#include "comp.h"
#include "../gfx/post.h"
#include <memory>

enum Key {
    KEY_NONE, KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN, KEY_W, KEY_A, KEY_S, KEY_D, KEY_Q, KEY_E, KEY_Z, KEY_X, KEY_SPACE, KEY_SHIFT,
    KEY_ENTER, KEY_ESC, KEY_P, PAD_A, PAD_B, PAD_X, PAD_Y, PAD_LB, PAD_RB, PAD_LT, PAD_RT, PAD_START, PAD_SELECT, KEY_COUNT
};

enum Screen { SC_MENU, SC_SELECT, SC_PREMATCH, SC_MATCH, SC_HALFTIME, SC_FULLTIME, SC_SETTINGS, SC_SQUAD, SC_COMP, SC_BULTEN };

struct Settings {
    int camZoom = 1;        // eski
    int camMode = 0;        // CAM_* kamera açısı
    int quality = 3;        // 0 düşük, 1 orta, 2 yüksek, 3 otomatik
    int gameSpeed = 1;      // 0 normal, 1 hızlı, 2 çok hızlı
    bool showFps = true;
    bool assist = true;     // yardımlı oynanış
    int controlType = 1;    // 0 klasik tuşlar, 1 Dokun ve İttir (kaydırma hareketleri)
    long long lastHome = 0, lastAway = 0, lastLeague = 0;   // son seçilen gerçek takımlar
    int difficulty = 1;     // 0..3
    int halfMin = 3;        // devre süresi (dk)
    bool sound = true, vibrate = true, hints = true;
    int userSide = 0;       // 0 ev sahibi, 1 deplasman
};

struct TouchBtn { const char* label; const char* labelDef; vec2 c; float r; int ptr = -1; float held = 0; bool down = false, rel = false, wasDown = false; };

class App {
public:
    bool init();
    void resize(int w, int h);
    void frame(double now);
    // giriş
    void pointer(int id, int action, float x, float y);  // 0 bas, 1 sürükle, 2 bırak
    void key(Key k, bool down);
    void axes(float lx, float ly, float rx, float ry, float lt, float rt);
    bool back();   // false dönerse uygulama kapanabilir
    void pause();
    void resume();
    bool ready = false;
    // test yardımcıları (masaüstü düzeneği kullanır)
    void debugFastForward(float sec);
    void debugGoal(int team);
    Match* debugMatch() { return match.get(); }
    Screen debugScreen() const { return screen; }
    void debugCam(int m) { set.camMode = m; cam.mode = m; }
    void debugSquad(int side) { squadSide = side; squadSel = -1; squadBack = SC_SELECT; squadLoaded = false; goTo(SC_SQUAD); }
    void debugComp(int type) { startComp(type); goTo(SC_COMP); }
    void debugCompSim() { compPlay(true); }
    Competition& debugCompRef() { return comp; }
    TeamInfo* debugTeam(int side) { return const_cast<TeamInfo*>(teamFor(side)); }
    void debugBulten(const std::string& date) { bDebugDate = date; bDay = 1; bSelId = 0; goTo(SC_BULTEN); }
    void debugBultenPick(int64_t id, int mode) { for (auto& g : data.dayGames[bDate(bDay)]) if (g.id == id) { bSelId = id; bultenStart(g, mode); } }
    int debugCamMode() const { return set.camMode; }
private:
    Renderer r;
    ActorRenderer ar;
    UI ui;
    MatchView mv;
    AnimLib anim;
    Audio audio;
    DataManager data;
    Settings set;
    std::unique_ptr<Match> match;
    CamCtl cam;
    Screen screen = SC_MENU, prevScreen = SC_MENU;
    float screenT = 0, time = 0;
    double lastNow = 0, simAcc = 0;
    int W = 1280, H = 720;
    int RW = 1280, RH = 720;          // 3D sahnenin çizildiği çözünürlük
    ScenePipeline post; PostParams postP; bool postOn = false;
    float perfEma = 1.0f / 60, perfScale = 1.0f, perfT = 0, perfGood = 0, fpsVal = 60;
    void updatePerf(double realDt);
    bool autoPicked = false;
    int watchMul = 1;       // izleme modunda maç hızı (1, 2, 4)
    // Dokun ve İttir: sol taraf hareket, sağ taraf kaydırma = pas, dokunma = şut, basılı = pres
    struct Gest { int id = -1; vec2 start, cur; double t0 = 0; float maxD = 0; };
    Gest gL, gR;
    double lastLeftTap = -10, lastLeftTapUp = -10, lastRightTapUp = -10, lastPassT = -10;
    bool shieldOn = false;
    struct GestEv { bool shoot = false, finesse = false, pass = false, faceGoal = false, shoulder = false, skill = false, passGo = false, teamPress = false; vec2 dir, goDir; float power = 0; } gev;
    vec2 screenToWorld(vec2 d) const { vec2 fw = cam.fwd, rt(-fw.y, fw.x); return rt * d.x + fw * (-d.y); }
    void gesturePointer(int id, int action, vec2 p);
    void autoPickDefaults();
    float speedMul() const { return set.gameSpeed == 0 ? 1.0f : (set.gameSpeed == 1 ? 1.2f : 1.4f); }
    int insetL = 0, insetR = 0;
    bool paused = false;
    // takımlar
    std::vector<TeamInfo> builtin;
    struct Sel { int builtinIdx = 0; bool remote = false; TeamRef ref; int64_t leagueId = 0; } sel[2];
    TeamInfo teamA, teamB;   // maçta kullanılan kopyalar
    int pickerSide = -1, pickerLeague = -1;
    float pickerScrollL = 0, pickerScrollT = 0;
    vec2 dragStart; float dragScroll0 = 0; int dragWhich = 0; int dragPtr = -1;
    // maç içi
    TouchBtn btn[7];
    int joyPtr = -1; vec2 joyBase, joyCur;
    bool keys[KEY_COUNT] = {};
    bool keysPrev[KEY_COUNT] = {};
    float keyHeld[KEY_COUNT] = {};
    vec2 padL; float padRT = 0, padLT = 0;
    bool training = false;
    // olay afişleri
    struct Banner { std::string text, sub; vec4 col; float t, dur; };
    std::vector<Banner> banners;
    // tekrar
    bool replaying = false; float replayT = 0; int replayStart = 0, replayEnd = 0; float goalWait = -1; int replayAngle = 0;
    float introT = 0;
    float shake = 0;
    // ekranlar
    void drawMenu();
    void drawSelect();
    void drawPicker();
    void drawPrematch();
    void drawMatchHUD();
    void drawControls();
    void drawStats(bool final);
    void drawSettings();
    void drawBackground3D(float t);
    // yardımcılar
    bool button(Rect r, const std::string& label, int style = 0, bool enabled = true);
    void teamCard(Rect r, int side);
    void crest(Rect r, const TeamInfo* t, int64_t id, const std::string& name, const std::string& url, vec3 col);
    bool teamReady(int side);
    const TeamInfo* teamFor(int side);
    // kadro ve oyuncu kartları
    int squadSide = 0, squadSel = -1; Screen squadBack = SC_SELECT; float squadScroll = 0, squadScroll0 = 0; int squadDragId = -1; bool squadLoaded = false;
    void drawSquad();
    void playerCard(Rect rc, const PlayerInfo& p, bool selected, bool starter);
    // turnuva / kariyer
    Competition comp; Rng compRng{12345}; bool compMatch = false; int compFix = -1;
    void startComp(int type);
    void saveComp();
    bool loadComp(int type);
    void drawComp();
    void compPlay(bool simulateOnly);
    void compAfterMatch();
    // kadro kalıcılığı, açılış, notlar
    std::string lineupKey(int side);
    void saveLineup(int side);
    void applyLineup(int side);
    bool inIntro() const { return match && match->phase == PH_INTRO && match->introLen > 1.0f; }
    void drawIntro();
    void drawRatings(float x, float y, float w, bool fin);
    // bülten: SStats'taki gerçek maçlar
    int bDay = 1, bFilter = 0, bDragId = -1, bPlayMode = -1;
    float bScroll = 0, bScroll0 = 0, bDragDist = 0;
    int64_t bSelId = 0;
    bool bultenMatch = false;
    GameRef bGame;
    std::string bDebugDate, bMsg;
    std::string bDate(int day);
    void drawBulten();
    void bultenDetail(const GameRef& g);
    void bultenStart(const GameRef& g, int mode);
    void startMatch(bool trainingMode);
    void stepMatch(float dt);
    void handleEvents();
    UserInput buildInput(float dt);
    void layoutButtons();
    void banner(const std::string& t, const std::string& sub, vec4 c, float dur = 1.6f);
    void loadSettings();
    void saveSettings();
    void goTo(Screen s);
    void prepareTeamColors(TeamInfo& t, int64_t id);
};
