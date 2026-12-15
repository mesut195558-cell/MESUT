#include "data.h"
#include "teams.h"
#include "../core/json.h"
#include "../platform/platform.h"
#include "../gfx/gfx.h"
#include "../../third_party/stb_image.h"
#include <cctype>
#include <ctime>
#include <algorithm>

enum { K_LEAGUES, K_LEAGUE_GAMES, K_TEAM_GAMES, K_TEAM_GAME, K_TEAM_GLICKO, K_TEAM_PLAYERS, K_LOGO, K_DAY };
static const int DAY_LIMIT = 500, DAY_PAGES = 6;

void DataManager::init(const std::string& k) { key = k; }

static const int LOGO_CHUNK = 15000;

void DataManager::send(int kind, int64_t k, int step, const std::string& path) {
    std::string url = path.rfind("http", 0) == 0 ? path : base + path;
    if (kind != K_LOGO) url += (url.find('?') == std::string::npos ? "?" : "&") + std::string("apikey=") + key;
    plat::Headers h;
    if (kind != K_LOGO) h.push_back({"Authorization", "ApiKey " + key});
    h.push_back({"Accept", kind == K_LOGO ? "image/*" : "application/json"});
    // logo sunucusu bazı ağlarda ilk ~16 KB'den sonra takılıyor: logolar küçük parçalar hâlinde istenir
    if (kind == K_LOGO) h.push_back({"Range", strf("bytes=%d-%d", step * LOGO_CHUNK, step * LOGO_CHUNK + LOGO_CHUNK - 1)});
    if (kind == K_LOGO) h.push_back({"Connection", "close"});   // her parça yeni bağlantıyla
    Req r{plat::httpGet(url, h), kind, k, step, url, 0};
    reqs.push_back(r);
}

bool DataManager::readCache(const std::string& name, std::string& out, double maxAge) {
    std::vector<uint8_t> d;
    if (!plat::readFile(plat::storageDir() + "/" + name, d) || d.size() < 12) return false;
    std::string s(d.begin(), d.end());
    size_t nl = s.find('\n');
    if (nl == std::string::npos) return false;
    double ts = atof(s.substr(0, nl).c_str());
    if (maxAge > 0 && (double)time(nullptr) - ts > maxAge) return false;
    out = s.substr(nl + 1);
    return true;
}

void DataManager::writeCache(const std::string& name, const std::string& data) {
    std::string s = strf("%lld\n", (long long)time(nullptr)) + data;
    plat::writeFile(plat::storageDir() + "/" + name, s.data(), s.size());
}

// ---------------- Ligler ----------------
std::string countryTR(const std::string& c) {
    static const char* tr[][2] = {
        {"Turkey", "Türkiye"}, {"England", "İngiltere"}, {"Spain", "İspanya"}, {"Italy", "İtalya"}, {"Germany", "Almanya"}, {"France", "Fransa"},
        {"Netherlands", "Hollanda"}, {"Portugal", "Portekiz"}, {"Belgium", "Belçika"}, {"Scotland", "İskoçya"}, {"Brazil", "Brezilya"},
        {"Argentina", "Arjantin"}, {"USA", "ABD"}, {"Saudi-Arabia", "Suudi Arabistan"}, {"Saudi Arabia", "Suudi Arabistan"}, {"Greece", "Yunanistan"},
        {"World", "Dünya"}, {"Europe", "Avrupa"}, {"Austria", "Avusturya"}, {"Switzerland", "İsviçre"}, {"Denmark", "Danimarka"},
        {"Norway", "Norveç"}, {"Sweden", "İsveç"}, {"Russia", "Rusya"}, {"Ukraine", "Ukrayna"}, {"Poland", "Polonya"}, {"Czech-Republic", "Çekya"},
        {"Czech Republic", "Çekya"}, {"Croatia", "Hırvatistan"}, {"Serbia", "Sırbistan"}, {"Japan", "Japonya"}, {"South-Korea", "Güney Kore"},
        {"South Korea", "Güney Kore"}, {"Mexico", "Meksika"}, {"Colombia", "Kolombiya"}, {"Chile", "Şili"}, {"Romania", "Romanya"},
        {"Bulgaria", "Bulgaristan"}, {"Hungary", "Macaristan"}, {"Ireland", "İrlanda"}, {"Wales", "Galler"}, {"Cyprus", "Kıbrıs"},
        {"Azerbaijan", "Azerbaycan"}, {"Georgia", "Gürcistan"}, {"Egypt", "Mısır"}, {"Morocco", "Fas"}, {"China", "Çin"}, {"Australia", "Avustralya"},
        {"Uruguay", "Uruguay"}, {"Paraguay", "Paraguay"}, {"Peru", "Peru"}, {"Ecuador", "Ekvador"}, {"Qatar", "Katar"}, {"Iran", "İran"},
        {"Israel", "İsrail"}, {"Finland", "Finlandiya"}, {"Iceland", "İzlanda"}, {"Slovakia", "Slovakya"}, {"Slovenia", "Slovenya"},
    };
    for (auto& p : tr) if (c == p[0]) return p[1];
    return c;
}

static int leaguePriority(const std::string& country, const std::string& name) {
    struct P { const char* c; const char* n; int p; };
    static const P pr[] = {
        {"Turkey", "Super Lig", 1}, {"Turkey", "Süper Lig", 1}, {"England", "Premier League", 2}, {"Spain", "La Liga", 3}, {"Spain", "LaLiga", 3},
        {"Italy", "Serie A", 4}, {"Germany", "Bundesliga", 5}, {"France", "Ligue 1", 6}, {"Netherlands", "Eredivisie", 7}, {"Portugal", "Primeira", 8},
        {"Portugal", "Liga Portugal", 8}, {"Turkey", "1. Lig", 9}, {"Belgium", "Pro League", 10}, {"Scotland", "Premiership", 11}, {"Brazil", "Serie A", 12},
        {"Argentina", "Liga Profesional", 13}, {"USA", "MLS", 14}, {"Saudi", "Pro League", 15}, {"England", "Championship", 16}, {"Greece", "Super League", 17},
        {"World", "Champions League", 2}, {"Europe", "Champions League", 2}, {"World", "Europa League", 3}, {"Europe", "Europa League", 3},
        {"World", "Conference League", 4}, {"Europe", "Conference League", 4}, {"Turkey", "Cup", 18}, {"Spain", "Segunda", 19}, {"Italy", "Serie B", 20},
        {"Germany", "2. Bundesliga", 21}, {"France", "Ligue 2", 22}, {"Austria", "Bundesliga", 23}, {"Switzerland", "Super League", 24},
        {"Denmark", "Superliga", 25}, {"Norway", "Eliteserien", 26}, {"Sweden", "Allsvenskan", 27}, {"Russia", "Premier League", 28},
        {"Ukraine", "Premier League", 29}, {"Poland", "Ekstraklasa", 30}, {"Czech", "Liga", 31}, {"Croatia", "HNL", 32}, {"Serbia", "Super Liga", 33},
        {"Japan", "J1", 34}, {"South-Korea", "K League 1", 35}, {"Mexico", "Liga MX", 36}, {"Colombia", "Primera A", 37}, {"Chile", "Primera", 38},
        {"England", "League One", 39}, {"England", "FA Cup", 40}, {"Spain", "Copa del Rey", 41},
    };
    for (auto& p : pr)
        if (country.find(p.c) != std::string::npos && name.find(p.n) != std::string::npos) return p.p;
    return 99;
}

// Ligin ortalama takım gücü (reyting ölçeği). Takım gücü = lig düzeyi + Glicko farkı.
static bool cupName(const std::string& n) {
    static const char* c[] = {"Cup", "Copa", "Coupe", "Pokal", "Coppa", "Kupa", "Taça", "Taca", "Beker", "Champions", "Europa", "Conference", "Libertadores",
                              "Sudamericana", "Friendl", "Super Cup", "Supercopa", "Supercoppa", "Shield", "Trophy", "Play-off", "Playoff"};
    for (auto s : c) if (n.find(s) != std::string::npos) return true;
    return false;
}
static float leagueLevel(const std::string& country, const std::string& name) {
    struct L { const char* c; const char* n; float v; };
    static const L ls[] = {
        {"England", "Premier League", 82}, {"Spain", "La Liga", 80}, {"Spain", "LaLiga", 80}, {"Spain", "Primera Divisi", 80}, {"Germany", "2. Bundesliga", 69},
        {"Germany", "Bundesliga", 79}, {"Italy", "Serie A", 79}, {"France", "Ligue 1", 77}, {"Portugal", "Primeira", 74}, {"Portugal", "Liga Portugal 2", 63},
        {"Portugal", "Liga Portugal", 74}, {"Netherlands", "Eredivisie", 73}, {"Belgium", "Pro League", 71}, {"Turkey", "Süper Lig", 72}, {"Turkey", "Super Lig", 72},
        {"Brazil", "Serie A", 74}, {"Argentina", "Liga Profesional", 72}, {"England", "Championship", 71}, {"Saudi", "Pro League", 70}, {"USA", "MLS", 69},
        {"Mexico", "Liga MX", 70}, {"Scotland", "Premiership", 67}, {"Austria", "Bundesliga", 68}, {"Switzerland", "Super League", 67}, {"Greece", "Super League", 68},
        {"Denmark", "Superliga", 67}, {"Czech", "Liga", 66}, {"Croatia", "HNL", 66}, {"Serbia", "Super Liga", 65}, {"Ukraine", "Premier League", 66},
        {"Russia", "Premier League", 69}, {"Poland", "Ekstraklasa", 65}, {"Norway", "Eliteserien", 65}, {"Sweden", "Allsvenskan", 65}, {"Japan", "J1", 68},
        {"South-Korea", "K League 1", 66}, {"Colombia", "Primera A", 66}, {"Chile", "Primera", 64}, {"Spain", "Segunda", 69}, {"Italy", "Serie B", 68},
        {"France", "Ligue 2", 67}, {"Turkey", "1. Lig", 64}, {"England", "League One", 65}, {"England", "League Two", 61}, {"Netherlands", "Eerste", 62},
        {"China", "Super League", 65}, {"Egypt", "Premier League", 63}, {"Morocco", "Botola", 63}, {"Qatar", "Stars League", 62}, {"United-Arab-Emirates", "Pro League", 62},
        {"Australia", "A-League", 64}, {"Brazil", "Serie B", 66}, {"Argentina", "Primera Nacional", 63}, {"USA", "USL Championship", 60}, {"Israel", "Ligat", 63},
        {"Cyprus", "1. Division", 63}, {"Romania", "Liga I", 64}, {"Hungary", "NB I", 63}, {"Slovakia", "Super Liga", 62}, {"Slovenia", "PrvaLiga", 61},
        {"Bulgaria", "First League", 62}, {"World", "Champions League", 78}, {"Europe", "Champions League", 78}, {"World", "Europa League", 74},
        {"Europe", "Europa League", 74}, {"World", "Conference League", 70}, {"Europe", "Conference League", 70},
    };
    for (auto& l : ls)
        if (country.find(l.c) != std::string::npos && name.find(l.n) != std::string::npos) return l.v;
    // bilinmeyen lig: alt lig işaretleri düzeyi düşürür
    bool lower = name.find("2") != std::string::npos || name.find("Second") != std::string::npos || name.find("3") != std::string::npos ||
                 name.find("Regional") != std::string::npos || name.find("Division") != std::string::npos;
    return lower ? 57.0f : 61.0f;
}

// Gençlik, kadın, yedek, hazırlık vb. ligleri takım seçiminden çıkar
static bool minorLeague(const std::string& n) {
    static const char* bad[] = {"U17", "U18", "U19", "U20", "U21", "U22", "U23", "Women", "Youth", "Reserve", "Summer", "Premier League 2",
                                "Friendl", "Junior", "Amateur", "Futsal", "Beach", "eSoccer", "Esports", "Virtual", "Play-off", "Playoff",
                                "Frauen", "Femin", "Femen", "Kvinn", "Dames", "NWSL", "Liga F", "Premier League Cup"};
    for (const char* b : bad) if (n.find(b) != std::string::npos) return true;
    return false;
}

// ---------------- Günlük bülten ----------------
int DataManager::tzHours() {
    time_t now = time(nullptr);
    struct tm lt;
    localtime_r(&now, &lt);
    return std::max(-12, std::min(14, (int)std::lround(lt.tm_gmtoff / 3600.0)));
}

static int64_t dayKey(const std::string& d) {   // "2026-12-15" -> 20261215
    int y = 0, m = 0, dd = 0;
    sscanf(d.c_str(), "%d-%d-%d", &y, &m, &dd);
    return (int64_t)y * 10000 + m * 100 + dd;
}
static std::string dayStr(int64_t k) { return strf("%04d-%02d-%02d", (int)(k / 10000), (int)(k / 100 % 100), (int)(k % 100)); }

static GameRef parseGame(const Json& j) {
    GameRef g;
    g.id = j["id"].i64();
    g.dateUtc = j["dateUtc"].i64();
    g.status = (int)j["status"].num();
    g.elapsed = (int)j["elapsed"].num();
    g.statusName = j["statusName"].str();
    g.round = j["roundName"].str();
    TeamRef* sides[2] = {&g.home, &g.away};
    const char* keys[2] = {"homeTeam", "awayTeam"};
    for (int s = 0; s < 2; s++) {
        const Json& t = j[keys[s]];
        TeamRef& tr = *sides[s];
        tr.id = t["id"].i64(); tr.name = t["name"].str(); tr.logoUrl = t["logoUrl"].str();
        if (tr.logoUrl.empty() && tr.id) tr.logoUrl = strf("https://sstats.net/assets/logos/%lld.png", (long long)tr.id);
        const Json& c = t["country"]; tr.country = c.type == Json::OBJ ? c["name"].str() : c.str();
    }
    const Json& se = j["season"];
    g.year = (int)se["year"].num();
    const Json& L = se["league"];
    g.leagueId = L["id"].i64(); g.league = L["name"].str();
    const Json& c = L["country"]; g.country = c.type == Json::OBJ ? c["name"].str() : c.str();
    if (j["homeResult"].type == Json::NUM && j["awayResult"].type == Json::NUM) { g.hg = (int)j["homeResult"].num(); g.ag = (int)j["awayResult"].num(); }
    for (auto& m : j["odds"].arr)
        if ((int)m["marketId"].num() == 1)
            for (auto& o : m["odds"].arr) {
                std::string n = o["name"].str();
                float v = (float)o["value"].num();
                if (n == "Home" || n == "1") g.o1 = v; else if (n == "Draw" || n == "X") g.ox = v; else if (n == "Away" || n == "2") g.o2 = v;
            }
    g.prio = leaguePriority(g.country, g.league);
    return g;
}

void DataManager::loadDay(const std::string& date, bool force) {
    if (dayState[date] == LS_LOADING) return;
    if (!force && dayState[date] == LS_READY && plat::timeSec() - dayLoadedAt[date] < 300) return;
    dayState[date] = LS_LOADING;
    int64_t k = dayKey(date);
    dayAcc[k].clear();
    send(K_DAY, k, 0, strf("/Games/list?Date=%s&TimeZone=%d&Limit=%d&Offset=0", date.c_str(), tzHours(), DAY_LIMIT));
}

void DataManager::loadLeagues(bool force) {
    if (leaguesState == LS_LOADING) return;
    std::string c;
    if (!force && readCache("leagues.json", c, 7 * 86400.0)) {
        Req r{0, K_LEAGUES, 0, 0, "", 0};
        onResponse(r, 200, c);
        if (leaguesState == LS_READY) return;
    }
    leaguesState = LS_LOADING;
    send(K_LEAGUES, 0, 0, "/Leagues");
}

void DataManager::loadLeagueTeams(const LeagueRef& l, bool force) {
    if (leagueState[l.id] == LS_LOADING || (leagueState[l.id] == LS_READY && !force)) return;
    std::string c;
    if (!force && readCache(strf("league_%lld_%d.json", (long long)l.id, l.year), c, 5 * 86400.0)) {
        Req r{0, K_LEAGUE_GAMES, l.id, 0, "", 0};
        onResponse(r, 200, c);
        if (leagueState[l.id] == LS_READY) return;
    }
    leagueState[l.id] = LS_LOADING;
    send(K_LEAGUE_GAMES, l.id, 0, strf("/Games/list?LeagueId=%lld&Year=%d&Limit=500", (long long)l.id, l.year));
}

// ---------------- Takım ----------------
static Json teamToJson(const TeamInfo& t) {
    Json j = Json::object();
    j.set("name", Json::of(t.name)).set("short", Json::of(t.shortName)).set("country", Json::of(t.country)).set("logo", Json::of(t.logoUrl))
        .set("formation", Json::of(t.formation)).set("id", Json::of((double)t.sourceId));
    Json sq = Json::array();
    for (auto& p : t.squad) {
        Json q = Json::object();
        q.set("name", Json::of(p.name)).set("short", Json::of(p.shortName)).set("num", Json::of(p.number)).set("pos", Json::of(std::string(1, p.pos)))
            .set("rating", Json::of(p.rating)).set("h", Json::of(p.heightM)).set("age", Json::of(p.age)).set("id", Json::of((double)p.sourceId));
        sq.push(q);
    }
    j.set("squad", sq);
    return j;
}

static bool teamFromJson(const Json& j, TeamInfo& t) {
    if (!j.has("squad")) return false;
    t.name = j["name"].str(); t.shortName = j["short"].str(); t.country = j["country"].str(); t.logoUrl = j["logo"].str();
    t.formation = j["formation"].str("4-3-3"); t.sourceId = j["id"].i64();
    t.squad.clear();
    for (auto& q : j["squad"].arr) {
        PlayerInfo p;
        p.name = q["name"].str(); p.shortName = q["short"].str(); p.number = (int)q["num"].num(); p.pos = q["pos"].str("M")[0];
        p.rating = (float)q["rating"].num(65); p.heightM = (float)q["h"].num(1.8); p.age = (int)q["age"].num(26); p.sourceId = q["id"].i64();
        t.squad.push_back(p);
    }
    if (t.squad.size() < 11) return false;
    // önbellekten gelen oyuncuların rol ve niteliklerini yeniden türet (ilk yüklemeyle aynı tohum)
    Slot slots[11];
    formationSlots(t.formation, slots);
    for (size_t i = 0; i < t.squad.size(); i++) {
        PlayerInfo& p = t.squad[i];
        if (i < 11) p.role = i == 0 ? R_GK : slots[i].role;
        else p.role = p.pos == 'G' ? R_GK : p.pos == 'D' ? R_CB : p.pos == 'F' ? R_ST : R_CM;
        if (p.shortName.empty()) { size_t sp = p.name.rfind(' '); p.shortName = sp == std::string::npos ? p.name : p.name.substr(sp + 1); }
        derivePlayer(p, (uint32_t)(p.sourceId ? p.sourceId : (int64_t)std::hash<std::string>()(p.name)));
    }
    return true;
}

void DataManager::loadTeam(const TeamRef& t, bool force) {
    if (teamState[t.id] == LS_LOADING || (teamState[t.id] == LS_READY && !force)) return;
    logoUrls[t.id] = t.logoUrl;
    std::string c;
    if (!force && readCache(strf("team3_%lld.json", (long long)t.id), c, 2 * 86400.0)) {
        TeamInfo ti;
        if (teamFromJson(Json::parse(c), ti)) {
            teams[t.id] = ti;
            teamState[t.id] = LS_READY;
            return;
        }
    }
    teamState[t.id] = LS_LOADING;
    jobs[t.id] = TeamJob();
    jobs[t.id].ref = t;
    send(K_TEAM_GAMES, t.id, 0, strf("/Games/list?Team=%lld&Ended=true&Order=-1&Limit=4", (long long)t.id));
}

static std::string firstNonEmpty(const Json& j, std::initializer_list<const char*> keys) {
    for (auto k : keys) { std::string s = j[k].str(); if (!s.empty()) return s; }
    return "";
}

void DataManager::finishTeam(int64_t id) {
    TeamJob& job = jobs[id];
    TeamInfo t;
    t.name = job.ref.name; t.shortName = makeShort(job.ref.name); t.logoUrl = job.ref.logoUrl; t.country = job.ref.country; t.sourceId = id;
    Json g = Json::parse(job.gameJson);
    const Json& data = g.has("data") ? g["data"] : g;
    const Json& game = data["game"];
    bool home = game["homeTeam"]["id"].i64() == id;
    std::string form = data["lineups"][home ? "homeFormation" : "awayFormation"].str();
    if (form.size() >= 3) t.formation = form;
    std::map<int64_t, float> ratings;
    for (auto& s : data["playerStats"].arr) {
        float r = (float)s["rating"].num(0);
        if (r > 0) ratings[s["playerId"].i64()] = r;
    }
    // Glicko -> takım gücü (40..92)
    // takım gücü: lig düzeyi + ligdeki Glicko konumu (SStats); lig bilinmezse 66
    float level = job.level > 0 ? job.level : 66.0f;
    float teamBase = level;
    if (job.glicko > 100) teamBase = level + clampf(((float)job.glicko - 1500.0f) / 18.0f, -14.0f, 14.0f);
    teamBase = clampf(teamBase, 45.0f, 93.0f);
    LOGI("takım gücü %s: lig %s (düzey %.0f), glicko %.0f -> %.1f", job.ref.name.c_str(), job.league.c_str(), level, job.glicko, teamBase);
    std::map<int64_t, std::pair<float, int>> heights;  // boy (m), yaş
    if (!job.playersJson.empty()) {
        Json pj = Json::parse(job.playersJson);
        const Json& arr = pj.has("data") ? pj["data"] : pj;
        time_t now = time(nullptr); int yearNow = 1900 + localtime(&now)->tm_year;
        for (auto& p : arr.arr) {
            float h = (float)atof(p["height"].str().c_str());
            if (h > 100) h /= 100.0f;
            int age = 26;
            std::string bd = p["birthDate"].str();
            if (bd.size() >= 4) age = yearNow - atoi(bd.substr(0, 4).c_str());
            heights[p["id"].i64()] = {h > 1.4f && h < 2.2f ? h : 0.0f, age};
        }
    }
    struct LP { PlayerInfo p; int row, col; bool start; };
    std::vector<LP> lps;
    for (auto& lp : data["lineupPlayers"].arr) {
        if (lp["teamId"].i64() != id) continue;
        LP x;
        x.p.name = lp["playerName"].str("?");
        x.p.number = (int)lp["number"].num(0);
        std::string pos = lp["position"].str("M");
        x.p.pos = pos.empty() ? 'M' : (char)toupper(pos[0]);
        if (x.p.pos != 'G' && x.p.pos != 'D' && x.p.pos != 'M' && x.p.pos != 'F') x.p.pos = 'M';
        x.p.sourceId = lp["playerId"].i64();
        float r = ratings.count(x.p.sourceId) ? ratings[x.p.sourceId] : 6.7f;
        x.p.rating = clampf(teamBase + (r - 6.8f) * 4.0f, 42.0f, 95.0f);
        auto hi = heights.find(x.p.sourceId);
        if (hi != heights.end()) { if (hi->second.first > 0) x.p.heightM = hi->second.first; x.p.age = hi->second.second; }
        std::string grid = lp["grid"].str();
        x.row = 0; x.col = 0;
        size_t c = grid.find(':');
        if (c != std::string::npos) { x.row = atoi(grid.substr(0, c).c_str()); x.col = atoi(grid.substr(c + 1).c_str()); }
        x.start = lp["startXI"].type == Json::BOOL ? lp["startXI"].b : (lps.size() < 11);
        lps.push_back(x);
    }
    // İlk 11 dizilişe göre (satır = hat, sütun = hat içi sıra)
    std::vector<LP> xi, subs;
    for (auto& x : lps) (x.start ? xi : subs).push_back(x);
    std::sort(xi.begin(), xi.end(), [](const LP& a, const LP& b) { return a.row != b.row ? a.row < b.row : a.col < b.col; });
    for (auto& x : xi) t.squad.push_back(x.p);
    for (auto& x : subs) t.squad.push_back(x.p);
    bool gridOK = xi.size() == 11 && xi[0].p.pos == 'G' && xi[1].row > 0;
    if (!gridOK || t.squad.size() < 11) {
        // dizilişsiz: role uygunlukla yerleştir
        if (t.squad.size() < 11) {
            for (int i = (int)t.squad.size(); i < 16; i++) {
                PlayerInfo p; p.name = strf("%s %d", t.shortName.c_str(), i + 1); p.pos = i == 0 ? 'G' : (i < 5 ? 'D' : (i < 9 ? 'M' : 'F')); p.rating = teamBase - 4;
                p.number = i + 1; t.squad.push_back(p);
            }
        }
        arrangeSquad(t);
    } else {
        // hat içi sırayı formasyon yuvalarına bağla (soldan sağa)
        Slot slots[11];
        formationSlots(t.formation, slots);
        for (size_t i = 0; i < t.squad.size(); i++) {
            PlayerInfo& p = t.squad[i];
            if (i < 11) p.role = slots[i].role;
            else p.role = p.pos == 'G' ? R_GK : p.pos == 'D' ? R_CB : p.pos == 'F' ? R_ST : R_CM;
            size_t sp = p.name.rfind(' ');
            p.shortName = sp == std::string::npos ? p.name : p.name.substr(sp + 1);
            derivePlayer(p, (uint32_t)p.sourceId);
        }
    }
    teams[id] = t;
    teamState[id] = LS_READY;
    writeCache(strf("team3_%lld.json", (long long)id), teamToJson(t).dump());
    jobs.erase(id);
}

void DataManager::onResponse(Req& r, int status, const std::string& body) {
    bool ok = status >= 200 && status < 300;
    Json j;
    if (ok && r.kind != K_LOGO) {
        bool pok;
        j = Json::parse(body, &pok);
        if (!pok) ok = false;
    }
    const Json& data = j.has("data") ? j["data"] : j;
    switch (r.kind) {
    case K_LEAGUES: {
        if (!ok || data.type != Json::ARR) { leaguesState = LS_ERROR; lastError = strf("Ligler alınamadı (HTTP %d)", status); return; }
        leagues.clear();
        for (auto& l : data.arr) {
            LeagueRef lr;
            lr.id = l["id"].i64();
            lr.name = l["name"].str();
            const Json& c = l["country"];
            lr.country = c.type == Json::OBJ ? c["name"].str() : c.str();
            for (auto& s : l["seasons"].arr) lr.year = std::max(lr.year, (int)s["year"].num(0));
            if (lr.year == 0) { time_t now = time(nullptr); lr.year = 1900 + localtime(&now)->tm_year; }
            lr.prio = leaguePriority(lr.country, lr.name);
            if (lr.id && !minorLeague(lr.name)) leagues.push_back(lr);
        }
        std::sort(leagues.begin(), leagues.end(), [](const LeagueRef& a, const LeagueRef& b) {
            return a.prio != b.prio ? a.prio < b.prio : (a.country != b.country ? a.country < b.country : a.name < b.name);
        });
        leaguesState = leagues.empty() ? LS_ERROR : LS_READY;
        if (r.httpId) writeCache("leagues.json", body);
        break;
    }
    case K_DAY: {
        std::string d = dayStr(r.key);
        auto& acc = dayAcc[r.key];
        if (!ok || data.type != Json::ARR) {
            if (r.step == 0) { dayState[d] = LS_ERROR; lastError = strf("Bülten alınamadı (HTTP %d)", status); LOGI("bülten %s: HTTP %d", d.c_str(), status); dayAcc.erase(r.key); return; }
        } else {
            for (auto& g : data.arr) acc.push_back(parseGame(g));
            if ((int)data.arr.size() >= DAY_LIMIT && r.step + 1 < DAY_PAGES) {
                send(K_DAY, r.key, r.step + 1, strf("/Games/list?Date=%s&TimeZone=%d&Limit=%d&Offset=%d", d.c_str(), tzHours(), DAY_LIMIT, (r.step + 1) * DAY_LIMIT));
                return;
            }
        }
        std::vector<GameRef> v;
        for (auto& g : acc)
            if (g.id && g.home.id && g.away.id && !minorLeague(g.league) && !minorLeague(g.home.name) && !minorLeague(g.away.name)) {
                v.push_back(g);
                logoUrls[g.home.id] = g.home.logoUrl; logoUrls[g.away.id] = g.away.logoUrl;
            }
        std::sort(v.begin(), v.end(), [](const GameRef& a, const GameRef& b) {
            if (a.prio != b.prio) return a.prio < b.prio;
            if (a.country != b.country) return a.country < b.country;
            if (a.leagueId != b.leagueId) return a.league < b.league;
            return a.dateUtc != b.dateUtc ? a.dateUtc < b.dateUtc : a.id < b.id;
        });
        LOGI("bülten %s: %d maç (ham %d, sayfa %d)", d.c_str(), (int)v.size(), (int)acc.size(), r.step + 1);
        dayGames[d] = v;
        dayState[d] = LS_READY;
        dayLoadedAt[d] = plat::timeSec();
        dayAcc.erase(r.key);
        break;
    }
    case K_LEAGUE_GAMES: {
        if (!ok || data.type != Json::ARR) { leagueState[r.key] = LS_ERROR; lastError = strf("Takımlar alınamadı (HTTP %d)", status); return; }
        std::map<int64_t, TeamRef> m;
        for (auto& g : data.arr)
            for (const char* side : {"homeTeam", "awayTeam"}) {
                const Json& t = g[side];
                int64_t id = t["id"].i64();
                if (!id || m.count(id)) continue;
                TeamRef tr; tr.id = id; tr.name = t["name"].str(); tr.logoUrl = t["logoUrl"].str();
                if (tr.logoUrl.empty()) tr.logoUrl = strf("https://sstats.net/assets/logos/%lld.png", (long long)id);
                const Json& c = t["country"]; tr.country = c.type == Json::OBJ ? c["name"].str() : c.str();
                m[id] = tr;
            }
        if (m.size() < 4 && r.httpId && r.step == 0) {   // bu sezon boşsa bir önceki sezon
            for (auto& l : leagues) if (l.id == r.key && l.year > 2000) {
                l.year--;
                send(K_LEAGUE_GAMES, l.id, 1, strf("/Games/list?LeagueId=%lld&Year=%d&Limit=500", (long long)l.id, l.year));
                return;
            }
        }
        auto& v = leagueTeams[r.key];
        v.clear();
        for (auto& kv : m) { v.push_back(kv.second); logoUrls[kv.first] = kv.second.logoUrl; }
        std::sort(v.begin(), v.end(), [](const TeamRef& a, const TeamRef& b) { return a.name < b.name; });
        leagueState[r.key] = v.empty() ? LS_ERROR : LS_READY;
        if (r.httpId && !v.empty()) {
            // önbelleğe yalnız takım listesi
            Json o = Json::object(); Json arr = Json::array();
            for (auto& t : v) {
                Json tj = Json::object(), ht = Json::object(), c = Json::object();
                c.set("name", Json::of(t.country));
                ht.set("id", Json::of((double)t.id)).set("name", Json::of(t.name)).set("logoUrl", Json::of(t.logoUrl)).set("country", c);
                tj.set("homeTeam", ht);
                arr.push(tj);
            }
            o.set("data", arr);
            for (auto& l : leagues) if (l.id == r.key) writeCache(strf("league_%lld_%d.json", (long long)l.id, l.year), o.dump());
        }
        break;
    }
    case K_TEAM_GAMES: {
        auto it = jobs.find(r.key);
        if (it == jobs.end()) return;
        if (!ok || data.type != Json::ARR || data.arr.empty()) { teamState[r.key] = LS_ERROR; lastError = "Takımın maçı bulunamadı"; jobs.erase(it); return; }
        {   // takımın kendi ligi: son maçlardaki en sık kupa dışı lig
            std::map<std::string, int> cnt; std::map<std::string, std::pair<std::string, std::string>> nm;
            std::string firstAny; std::pair<std::string, std::string> firstNm;
            for (auto& g : data.arr) {
                const Json& L = g["season"]["league"];
                std::string ln = L["name"].str(), lc = L["country"].type == Json::OBJ ? L["country"]["name"].str() : L["country"].str();
                if (firstAny.empty()) { firstAny = lc + "|" + ln; firstNm = {lc, ln}; }
                if (ln.empty() || cupName(ln)) continue;
                cnt[lc + "|" + ln]++; nm[lc + "|" + ln] = {lc, ln};
            }
            std::string best; int bc = 0;
            for (auto& kv : cnt) if (kv.second > bc) { bc = kv.second; best = kv.first; }
            auto L = best.empty() ? firstNm : nm[best];
            it->second.level = leagueLevel(L.first, L.second);
            it->second.league = L.second;
        }
        for (auto& g : data.arr) it->second.games.push_back(g["id"].i64());
        send(K_TEAM_GAME, r.key, 0, strf("/Games/%lld", (long long)it->second.games[0]));
        break;
    }
    case K_TEAM_GAME: {
        auto it = jobs.find(r.key);
        if (it == jobs.end()) return;
        bool hasLineup = ok && data["lineupPlayers"].type == Json::ARR && data["lineupPlayers"].size() >= 11;
        if (!hasLineup) {
            // kadrosu olmayan maç: bir öncekini dene
            r.step++;
            if (r.step < (int)it->second.games.size()) { send(K_TEAM_GAME, r.key, r.step, strf("/Games/%lld", (long long)it->second.games[r.step])); return; }
            if (!ok) { teamState[r.key] = LS_ERROR; lastError = "Kadro alınamadı"; jobs.erase(it); return; }
        }
        it->second.gameJson = body;
        int64_t gid = it->second.games[std::min(r.step, (int)it->second.games.size() - 1)];
        send(K_TEAM_GLICKO, r.key, 0, strf("/Games/glicko/%lld", (long long)gid));
        break;
    }
    case K_TEAM_GLICKO: {
        auto it = jobs.find(r.key);
        if (it == jobs.end()) return;
        if (ok) {
            const Json& gl = data["glicko"];
            Json gg = Json::parse(it->second.gameJson);
            const Json& gd = gg.has("data") ? gg["data"] : gg;
            bool home = gd["game"]["homeTeam"]["id"].i64() == r.key;
            it->second.glicko = gl[home ? "homeRating" : "awayRating"].num(0);
        }
        send(K_TEAM_PLAYERS, r.key, 0, strf("/Players/list?teamId=%lld&limit=60", (long long)r.key));
        break;
    }
    case K_TEAM_PLAYERS: {
        auto it = jobs.find(r.key);
        if (it == jobs.end()) return;
        if (ok) it->second.playersJson = body;
        finishTeam(r.key);
        break;
    }
    case K_LOGO: {
        // 206: parça; 200: sunucu aralığı yok saydı (tam dosya); 416: dosya tam parça sınırında bitti
        std::vector<uint8_t>& acc = logoParts[r.key];
        bool full = status == 200;
        if (status == 206 || status == 200) {
            if (full) acc.assign(body.begin(), body.end());
            else acc.insert(acc.end(), body.begin(), body.end());
        } else if (!(status == 416 && !acc.empty())) {
            if (r.tries < 2 && (status <= 0 || status >= 500)) {   // takılan parçayı bir kez daha dene
                plat::Headers h{{"Accept", "image/*"}, {"Range", strf("bytes=%d-%d", r.step * LOGO_CHUNK, r.step * LOGO_CHUNK + LOGO_CHUNK - 1)}, {"Connection", "close"}};
                Req q = r; q.tries++; q.httpId = plat::httpGet(r.url, h); reqs.push_back(q);
                return;
            }
            logoParts.erase(r.key); logoState[r.key] = 3; return;
        }
        if (status == 206 && (int)body.size() >= LOGO_CHUNK && r.step < 40) { send(K_LOGO, r.key, r.step + 1, r.url); return; }
        std::vector<uint8_t> png;
        png.swap(acc);
        logoParts.erase(r.key);
        plat::writeFile(plat::storageDir() + strf("/logo_%lld.img", (long long)r.key), png.data(), png.size());
        decodeLogo(r.key, png);
        break;
    }
    }
}

void DataManager::decodeLogo(int64_t id, const std::vector<uint8_t>& png) {
    int w, h, n;
    unsigned char* px = stbi_load_from_memory(png.data(), (int)png.size(), &w, &h, &n, 4);
    if (!px) { logoState[id] = 3; return; }
    // en fazla 256 piksele küçült
    int tw = w, th = h;
    while (tw > 256 || th > 256) { tw /= 2; th /= 2; }
    std::vector<uint8_t> small(tw * th * 4);
    for (int y = 0; y < th; y++)
        for (int x = 0; x < tw; x++) {
            int sx = x * w / tw, sy = y * h / th;
            memcpy(&small[(y * tw + x) * 4], &px[(sy * w + sx) * 4], 4);
        }
    // baskın renkler: doygun ve opak piksellerin kaba histogramı
    std::map<int, std::pair<int, vec3>> bins;
    for (int i = 0; i < tw * th; i++) {
        uint8_t* p = &small[i * 4];
        if (p[3] < 200) continue;
        vec3 c(p[0] / 255.0f, p[1] / 255.0f, p[2] / 255.0f);
        float mx = std::max(c.x, std::max(c.y, c.z)), mn = std::min(c.x, std::min(c.y, c.z));
        int key = ((int)(c.x * 5.99f)) * 36 + ((int)(c.y * 5.99f)) * 6 + (int)(c.z * 5.99f);
        auto& b = bins[key];
        float wgt = (mx - mn) > 0.25f ? 3 : 1;
        b.first += (int)wgt; b.second += c * wgt;
    }
    std::vector<std::pair<int, vec3>> v;
    for (auto& kv : bins) v.push_back({kv.second.first, kv.second.second / (float)kv.second.first});
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; });
    if (!v.empty()) {
        vec3 a = v[0].second, b(1, 1, 1);
        for (auto& e : v) if (colorDist(e.second, a) > 0.45f) { b = e.second; break; }
        // ana renk doygun olsun: beyaz/siyah ise ikinciyle yer değiştir
        float sa = std::max(a.x, std::max(a.y, a.z)) - std::min(a.x, std::min(a.y, a.z));
        float sb = std::max(b.x, std::max(b.y, b.z)) - std::min(b.x, std::min(b.y, b.z));
        if (sa < 0.15f && sb > 0.3f) std::swap(a, b);
        logoCols[id] = {a, b};
    }
    stbi_image_free(px);
    logos[id] = gfx::makeTexture(tw, th, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, small.data(), true, GL_CLAMP_TO_EDGE);
    logoState[id] = 2;
}

unsigned DataManager::logo(int64_t id, const std::string& url) {
    if (plat::debugFlag("nologo")) return 0;
    auto it = logos.find(id);
    if (it != logos.end()) return it->second;
    int st = logoState[id];
    if (st == 0) {
        std::vector<uint8_t> d;
        if (plat::readFile(plat::storageDir() + strf("/logo_%lld.img", (long long)id), d) && !d.empty()) {
            decodeLogo(id, d);
            if (logoState[id] == 2) return logos[id];
        }
        std::string u = url.empty() ? logoUrls[id] : url;
        // SStats logoları: takım kimliğiyle sabit adres
        if (u.empty() && id > 0) u = strf("https://sstats.net/assets/logos/%lld.png", (long long)id);
        if (u.empty()) { logoState[id] = 3; return 0; }
        logoState[id] = 1;
        send(K_LOGO, id, 0, u);
    }
    return 0;
}

bool DataManager::logoColors(int64_t id, vec3& a, vec3& b) {
    auto it = logoCols.find(id);
    if (it == logoCols.end()) return false;
    a = it->second.first; b = it->second.second;
    return true;
}

void DataManager::update() {
    for (size_t i = 0; i < reqs.size();) {
        int status; std::vector<uint8_t> body;
        if (plat::httpPoll(reqs[i].httpId, status, body)) {
            Req r = reqs[i];
            reqs.erase(reqs.begin() + i);
            // geçici hata: bir kez yedek sunucuyu dene
            if ((status <= 0 || status >= 500 || status == 429) && r.tries < 2 && r.kind != K_LOGO) {
                std::string u = r.url;
                if (r.tries == 0 && u.find("://api.sstats.net") != std::string::npos) u.replace(u.find("://api.sstats.net"), 17, "://eu.api.sstats.net");
                plat::Headers h{{"Authorization", "ApiKey " + key}, {"Accept", "application/json"}};
                r.httpId = plat::httpGet(u, h);
                r.url = u; r.tries++;
                reqs.push_back(r);
                continue;
            }
            onResponse(r, status, std::string(body.begin(), body.end()));
        } else i++;
    }
}
