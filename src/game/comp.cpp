#include "comp.h"
#include <algorithm>
#include <cmath>

static int poisson(float lam, Rng& rng) {
    float L = std::exp(-lam), p = 1.0f;
    int k = 0;
    do { k++; p *= rng.uniform(); } while (p > L && k < 12);
    return k - 1;
}

bool Competition::finished() const {
    if (type == 1) return rounds.size() == 3 && !rounds[2].empty() && rounds[2][0].played();
    if (type == 2) return round >= (int)rounds.size();
    return false;
}

int Competition::userFixture() const {
    if (round >= (int)rounds.size()) return -1;
    const auto& r = rounds[round];
    for (size_t i = 0; i < r.size(); i++) if ((r[i].a == user || r[i].b == user) && !r[i].played()) return (int)i;
    return -1;
}

void Competition::setupKnockout(Rng& rng) {
    std::vector<int> idx;
    for (int i = 0; i < (int)teams.size(); i++) idx.push_back(i);
    for (int i = (int)idx.size() - 1; i > 0; i--) std::swap(idx[i], idx[rng.irange(0, i)]);
    rounds.assign(1, {});
    for (size_t i = 0; i + 1 < idx.size(); i += 2) { Fixture f; f.a = idx[i]; f.b = idx[i + 1]; rounds[0].push_back(f); }
    round = 0;
}

void Competition::setupLeague() {
    int n = (int)teams.size();
    std::vector<int> ids;
    for (int i = 0; i < n; i++) ids.push_back(i);
    if (n % 2) { ids.push_back(-1); n++; }   // bay
    rounds.clear();
    for (int r = 0; r < n - 1; r++) {
        std::vector<Fixture> rr;
        for (int i = 0; i < n / 2; i++) {
            int a = ids[i], b = ids[n - 1 - i];
            if (a < 0 || b < 0) continue;
            Fixture f; f.a = (r + i) % 2 ? a : b; f.b = (r + i) % 2 ? b : a;
            rr.push_back(f);
        }
        rounds.push_back(rr);
        int last = ids.back();   // daire yöntemi: ilk sabit, diğerleri döner
        for (int i = n - 1; i > 1; i--) ids[i] = ids[i - 1];
        ids[1] = last;
    }
    size_t half = rounds.size();
    for (size_t r = 0; r < half; r++) {   // ikinci yarı: ev-deplasman ters
        std::vector<Fixture> rr;
        for (auto f : rounds[r]) { std::swap(f.a, f.b); rr.push_back(f); }
        rounds.push_back(rr);
    }
    round = 0;
}

void Competition::record(Fixture& f, int ga, int gb, Rng& rng) {
    f.ga = ga; f.gb = gb;
    if (type == 1 && ga == gb) {   // eleme: penaltılar
        float pa = 0.74f + (teams[f.a].str - teams[f.b].str) * 0.002f, pb = 0.74f - (teams[f.a].str - teams[f.b].str) * 0.002f;
        int sa = 0, sb = 0;
        for (int k = 0; k < 5; k++) { sa += rng.chance(pa); sb += rng.chance(pb); }
        while (sa == sb) { sa += rng.chance(pa); sb += rng.chance(pb); }
        f.pa = sa; f.pb = sb;
    }
    if (type == 2) {
        CompTeam &A = teams[f.a], &B = teams[f.b];
        A.gf += ga; A.ga += gb; B.gf += gb; B.ga += ga;
        if (ga > gb) { A.w++; A.p += 3; B.l++; }
        else if (ga < gb) { B.w++; B.p += 3; A.l++; }
        else { A.d++; B.d++; A.p++; B.p++; }
    }
}

void Competition::simulate(Fixture& f, Rng& rng) {
    float sa = teams[f.a].str, sb = teams[f.b].str;
    float la = 1.30f * std::exp((sa - sb) / 16.0f) * 1.08f;
    float lb = 1.10f * std::exp((sb - sa) / 16.0f);
    record(f, poisson(clampf(la, 0.15f, 4.5f), rng), poisson(clampf(lb, 0.15f, 4.5f), rng), rng);
}

void Competition::finishRound(Rng& rng) {
    if (round >= (int)rounds.size()) return;
    for (auto& f : rounds[round]) if (!f.played()) simulate(f, rng);
    if (type == 1 && rounds[round].size() > 1) {   // kazananlarla sonraki tur
        std::vector<Fixture> next;
        auto& r = rounds[round];
        for (size_t i = 0; i + 1 < r.size(); i += 2) { Fixture f; f.a = r[i].winner(); f.b = r[i + 1].winner(); next.push_back(f); }
        rounds.push_back(next);
    }
    round++;
    if (type == 1 && round >= (int)rounds.size()) round = (int)rounds.size() - 1;
}

std::vector<int> Competition::table() const {
    std::vector<int> o;
    for (int i = 0; i < (int)teams.size(); i++) o.push_back(i);
    std::sort(o.begin(), o.end(), [&](int x, int y) {
        const CompTeam &a = teams[x], &b = teams[y];
        if (a.p != b.p) return a.p > b.p;
        if (a.gf - a.ga != b.gf - b.ga) return a.gf - a.ga > b.gf - b.ga;
        if (a.gf != b.gf) return a.gf > b.gf;
        return a.name < b.name;
    });
    return o;
}

const char* Competition::roundName() const {
    if (type == 1) { static const char* n[3] = {"ÇEYREK FİNAL", "YARI FİNAL", "FİNAL"}; return n[std::min(round, 2)]; }
    return "HAFTA";
}

Json Competition::toJson() const {
    Json j = Json::object();
    j.set("type", Json::of(type)).set("user", Json::of(user)).set("round", Json::of(round)).set("season", Json::of(season)).set("title", Json::of(title));
    Json ts = Json::array();
    for (auto& t : teams) {
        Json o = Json::object();
        o.set("name", Json::of(t.name)).set("remote", Json::of(t.remote ? 1 : 0)).set("id", Json::of((double)t.ref.id)).set("logo", Json::of(t.ref.logoUrl))
         .set("bi", Json::of(t.builtinIdx)).set("str", Json::of(t.str)).set("p", Json::of(t.p)).set("w", Json::of(t.w)).set("d", Json::of(t.d))
         .set("l", Json::of(t.l)).set("gf", Json::of(t.gf)).set("ga", Json::of(t.ga));
        ts.push(o);
    }
    j.set("teams", ts);
    Json rs = Json::array();
    for (auto& r : rounds) {
        Json ra = Json::array();
        for (auto& f : r) { Json a = Json::array(); for (int v : {f.a, f.b, f.ga, f.gb, f.pa, f.pb}) a.push(Json::of(v)); ra.push(a); }
        rs.push(ra);
    }
    j.set("rounds", rs);
    return j;
}

bool Competition::fromJson(const Json& j) {
    type = (int)j["type"].num(0); user = (int)j["user"].num(0); round = (int)j["round"].num(0); season = (int)j["season"].num(1); title = j["title"].str();
    teams.clear(); rounds.clear();
    const Json& ts = j["teams"];
    for (size_t i = 0; i < ts.size(); i++) {
        const Json& o = ts[i];
        CompTeam t; t.name = o["name"].str(); t.remote = o["remote"].num(0) != 0; t.ref.id = (int64_t)o["id"].num(0); t.ref.name = t.name;
        t.ref.logoUrl = o["logo"].str(); t.builtinIdx = (int)o["bi"].num(0); t.str = (float)o["str"].num(70);
        t.p = (int)o["p"].num(0); t.w = (int)o["w"].num(0); t.d = (int)o["d"].num(0); t.l = (int)o["l"].num(0); t.gf = (int)o["gf"].num(0); t.ga = (int)o["ga"].num(0);
        teams.push_back(t);
    }
    const Json& rs = j["rounds"];
    for (size_t r = 0; r < rs.size(); r++) {
        std::vector<Fixture> rr;
        for (size_t i = 0; i < rs[r].size(); i++) {
            const Json& a = rs[r][i];
            Fixture f; f.a = (int)a[(size_t)0].num(0); f.b = (int)a[(size_t)1].num(0); f.ga = (int)a[(size_t)2].num(-1); f.gb = (int)a[(size_t)3].num(-1); f.pa = (int)a[(size_t)4].num(-1); f.pb = (int)a[(size_t)5].num(-1);
            rr.push_back(f);
        }
        rounds.push_back(rr);
    }
    return type != 0 && !teams.empty() && !rounds.empty();
}
