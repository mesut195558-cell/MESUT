#pragma once
// Turnuva (8 takımlı eleme) ve kariyer (çift devreli lig sezonu) veri modeli ve maç simülasyonu.
#include <string>
#include <vector>
#include "../core/json.h"
#include "../core/math.h"
#include "data.h"

struct CompTeam {
    TeamRef ref;              // SStats takımı (remote)
    bool remote = false;
    int builtinIdx = 0;       // hazır takım indeksi (remote değilse)
    std::string name;
    float str = 70;           // güç (yüklenince gerçek değer)
    int p = 0, w = 0, d = 0, l = 0, gf = 0, ga = 0;
};

struct Fixture {
    int a = 0, b = 0;          // ev sahibi, deplasman (takım indeksi)
    int ga = -1, gb = -1;      // skor (-1: oynanmadı)
    int pa = -1, pb = -1;      // eleme beraberliğinde penaltılar
    bool played() const { return ga >= 0; }
    int winner() const { return ga > gb || (ga == gb && pa > pb) ? a : b; }
};

struct Competition {
    int type = 0;              // 0 yok, 1 turnuva, 2 kariyer
    int user = 0;              // kullanıcının takımı
    int round = 0;             // sıradaki tur
    int season = 1;
    std::string title;
    std::vector<CompTeam> teams;
    std::vector<std::vector<Fixture>> rounds;

    bool active() const { return type != 0; }
    bool finished() const;
    int userFixture() const;                       // bu turda kullanıcının maçı (-1: yok / elendi)
    void setupKnockout(Rng& rng);
    void setupLeague();
    void record(Fixture& f, int ga, int gb, Rng& rng);
    void simulate(Fixture& f, Rng& rng);
    void finishRound(Rng& rng);                     // kalan maçları oynat, sonraki tura geç
    std::vector<int> table() const;                 // puan sırası
    const char* roundName() const;
    Json toJson() const;
    bool fromJson(const Json& j);
};
