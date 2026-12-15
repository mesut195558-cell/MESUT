// SStats.net veri katmanı: ligler, takımlar, son maç kadrosu/diziliş, Glicko gücü, logolar; disk önbelleği
#pragma once
#include "../sim/types.h"
#include <utility>
#include <map>
#include <functional>

struct LeagueRef { int64_t id = 0; std::string name, country; int year = 0; int prio = 99; };
struct TeamRef { int64_t id = 0; std::string name, logoUrl, country; };

enum LoadState { LS_IDLE, LS_LOADING, LS_READY, LS_ERROR };

// Bültendeki bir maç (SStats /Games/list?Date=...)
struct GameRef {
    int64_t id = 0, dateUtc = 0, leagueId = 0;
    int status = 0, elapsed = 0, year = 0, prio = 99;
    int hg = -1, ag = -1;                 // skor (yoksa -1)
    float o1 = 0, ox = 0, o2 = 0;         // maç sonucu oranları (varsa)
    std::string statusName, round, league, country;
    TeamRef home, away;
    bool finished() const { return status >= 8 && status <= 10; }
    bool live() const { return status >= 3 && status <= 7; }
    bool upcoming() const { return status <= 2; }
};

std::string countryTR(const std::string& c);   // ülke adının Türkçesi

class DataManager {
public:
    void init(const std::string& apiKey);
    void update();   // her karede: HTTP yanıtlarını işle

    LoadState leaguesState = LS_IDLE;
    std::vector<LeagueRef> leagues;
    void loadLeagues(bool force = false);

    std::map<int64_t, LoadState> leagueState;
    std::map<int64_t, std::vector<TeamRef>> leagueTeams;
    void loadLeagueTeams(const LeagueRef& l, bool force = false);

    // günlük bülten: tarih "YYYY-AA-GG" (cihazın saat diliminde)
    std::map<std::string, LoadState> dayState;
    std::map<std::string, std::vector<GameRef>> dayGames;
    std::map<std::string, double> dayLoadedAt;
    void loadDay(const std::string& date, bool force = false);
    static int tzHours();   // cihazın UTC farkı (saat)

    std::map<int64_t, LoadState> teamState;
    std::map<int64_t, TeamInfo> teams;
    void loadTeam(const TeamRef& t, bool force = false);

    // logo dokusu (yoksa indirmeyi başlatır, 0 döner)
    unsigned logo(int64_t teamId, const std::string& url);
    // logodan çıkarılan renkler hazırsa true
    bool logoColors(int64_t teamId, vec3& a, vec3& b);
    std::string lastError;
    int pending() const { return (int)reqs.size(); }
private:
    std::string key, base = "https://api.sstats.net";
    struct Req { int httpId; int kind; int64_t key; int step; std::string url; int tries; };
    std::vector<Req> reqs;
    std::map<int64_t, unsigned> logos;
    std::map<int64_t, std::pair<vec3, vec3>> logoCols;
    std::map<int64_t, int> logoState;   // 0 yok, 1 iniyor, 2 hazır, 3 hata
    std::map<int64_t, std::string> logoUrls;
    std::map<int64_t, std::vector<uint8_t>> logoParts;   // parça parça inen logolar
    // takım yükleme ara durumu
    struct TeamJob { TeamRef ref; std::vector<int64_t> games; std::string gameJson; double glicko = 0; std::string playersJson; float level = 0; std::string league; };
    std::map<int64_t, TeamJob> jobs;
    std::map<int64_t, std::vector<GameRef>> dayAcc;   // sayfa sayfa gelen bülten
    void send(int kind, int64_t key, int step, const std::string& path);
    void onResponse(Req& r, int status, const std::string& body);
    void finishTeam(int64_t id);
    bool readCache(const std::string& name, std::string& out, double maxAgeSec);
    void writeCache(const std::string& name, const std::string& data);
    void decodeLogo(int64_t id, const std::vector<uint8_t>& png);
};
