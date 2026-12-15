#include "teams.h"

float colorDist(vec3 a, vec3 b) {
    // algısal ağırlıklı fark
    vec3 d = a - b;
    return std::sqrt(d.x * d.x * 0.3f + d.y * d.y * 0.59f + d.z * d.z * 0.11f) * 1.7f + std::fabs((a.x + a.y + a.z) - (b.x + b.y + b.z)) * 0.15f;
}

std::string makeShort(const std::string& name) {
    std::string up = upperTR(name);
    // ilk kelimenin ilk 3 harfi (UTF-8 güvenli)
    std::string out;
    const char* p = up.c_str();
    int n = 0;
    while (*p && n < 3) {
        const char* s = p;
        uint32_t cp = utf8Next(p);
        if (cp == ' ' || cp == '.' || cp == '-') { if (n > 0) break; else continue; }
        out.append(s, p - s);
        n++;
    }
    return out;
}

void derivePlayer(PlayerInfo& p, uint32_t seed) {
    Rng r(seed * 2654435761u + 1);
    float k = clampf((p.rating - 40.0f) / 55.0f, 0.05f, 1.0f);  // 40..95 -> 0..1
    auto v = [&](float base, float spread = 0.12f) { return clampf(base * (0.55f + 0.45f * k) + r.normal() * spread * 0.6f, 0.15f, 0.99f); };
    Attr& a = p.a;
    switch (p.role) {
    case R_GK:
        a = Attr(); a.gk = v(0.95f, 0.06f); a.pace = v(0.45f); a.pass = v(0.55f); a.control = v(0.5f); a.shoot = 0.2f; a.dribble = 0.25f;
        a.tackle = 0.2f; a.strength = v(0.7f); a.head = v(0.5f); a.composure = v(0.75f); break;
    case R_CB:
        a.pace = v(0.62f); a.tackle = v(0.9f); a.marking = v(0.88f); a.head = v(0.88f); a.strength = v(0.88f); a.pass = v(0.66f);
        a.shoot = v(0.38f); a.dribble = v(0.45f); a.control = v(0.62f); a.vision = v(0.55f); break;
    case R_FB:
        a.pace = v(0.85f); a.tackle = v(0.78f); a.marking = v(0.74f); a.pass = v(0.72f); a.dribble = v(0.66f); a.control = v(0.7f);
        a.shoot = v(0.48f); a.head = v(0.6f); a.strength = v(0.68f); a.stamina = v(0.86f); break;
    case R_DM:
        a.pace = v(0.66f); a.tackle = v(0.84f); a.marking = v(0.8f); a.pass = v(0.82f); a.vision = v(0.78f); a.control = v(0.8f);
        a.shoot = v(0.58f); a.dribble = v(0.65f); a.strength = v(0.8f); a.stamina = v(0.85f); break;
    case R_CM:
        a.pace = v(0.7f); a.tackle = v(0.68f); a.pass = v(0.86f); a.vision = v(0.84f); a.control = v(0.84f); a.dribble = v(0.76f);
        a.shoot = v(0.7f); a.stamina = v(0.88f); break;
    case R_AM:
        a.pace = v(0.76f); a.pass = v(0.88f); a.vision = v(0.9f); a.control = v(0.9f); a.dribble = v(0.88f); a.shoot = v(0.8f);
        a.tackle = v(0.42f); a.agility = v(0.85f); a.composure = v(0.82f); break;
    case R_WG:
        a.pace = v(0.92f); a.accel = v(0.92f); a.dribble = v(0.88f); a.control = v(0.84f); a.pass = v(0.76f); a.shoot = v(0.76f);
        a.agility = v(0.9f); a.tackle = v(0.38f); a.stamina = v(0.82f); break;
    case R_ST:
        a.pace = v(0.84f); a.shoot = v(0.92f); a.power = v(0.85f); a.head = v(0.82f); a.composure = v(0.86f); a.control = v(0.82f);
        a.dribble = v(0.76f); a.pass = v(0.68f); a.strength = v(0.8f); a.tackle = v(0.3f); break;
    }
    if (p.role != R_GK) a.gk = 0.05f;
    a.accel = std::max(a.accel, a.pace * 0.9f);
    if (p.heightM > 1.88f) { a.head = std::min(0.99f, a.head + 0.06f); a.pace -= 0.03f; a.agility -= 0.04f; }
    if (p.heightM < 1.73f) { a.agility = std::min(0.99f, a.agility + 0.06f); a.head -= 0.08f; }
    if (p.age > 31) { a.pace -= 0.04f * (p.age - 31) * 0.5f; a.stamina -= 0.03f; a.composure += 0.04f; }
}

static vec3 skinTone(Rng& r) {
    float t = r.uniform();
    if (t < 0.45f) return vec3(0.86f, 0.66f, 0.54f) * r.range(0.92f, 1.04f);
    if (t < 0.70f) return vec3(0.72f, 0.52f, 0.38f) * r.range(0.92f, 1.05f);
    if (t < 0.88f) return vec3(0.50f, 0.34f, 0.24f) * r.range(0.9f, 1.05f);
    return vec3(0.32f, 0.21f, 0.15f) * r.range(0.9f, 1.1f);
}

void applyKits(TeamInfo& t, bool away, const TeamInfo* opp) {
    vec3 a = away ? t.awayA : t.colA, b = away ? t.awayB : t.colB;
    // rakiple çakışma: deplasman forması ya da ters renk
    if (opp && colorDist(a, opp->colA) < 0.35f) { a = t.awayA; b = t.awayB; if (colorDist(a, opp->colA) < 0.35f) { a = vec3(0.12f, 0.12f, 0.14f); b = vec3(0.95f, 0.8f, 0.2f); } }
    float lum = a.x * 0.3f + a.y * 0.59f + a.z * 0.11f;
    vec3 shorts = (t.style == 0 && colorDist(a, b) > 0.5f) ? b : (lum > 0.6f ? vec3(0.1f, 0.12f, 0.2f) : vec3(0.95f, 0.95f, 0.95f));
    for (size_t i = 0; i < t.squad.size(); i++) {
        PlayerInfo& p = t.squad[i];
        Rng r((uint32_t)(p.sourceId ? p.sourceId : (int64_t)(i * 7919 + std::hash<std::string>()(p.name))));
        Appearance& l = p.look;
        bool gk = p.role == R_GK;
        l.shirt = gk ? t.gkCol : a;
        l.shirt2 = gk ? t.gkCol * 0.6f : b;
        l.shorts = gk ? t.gkCol * 0.5f : shorts;
        l.socks = gk ? t.gkCol * 0.7f : a;
        l.style = gk ? 0 : t.style;
        l.number = p.number > 0 ? p.number : (int)i + 1;
        float sl = l.shirt.x * 0.3f + l.shirt.y * 0.59f + l.shirt.z * 0.11f;
        l.numberCol = sl > 0.55f ? vec3(0.08f, 0.08f, 0.1f) : vec3(0.97f, 0.97f, 0.97f);
        if (t.style == 1 || t.style == 2) l.numberCol = vec3(0.97f, 0.97f, 0.97f);
        l.skin = skinTone(r);
        float h = r.uniform();
        l.hair = h < 0.55f ? vec3(0.06f, 0.05f, 0.04f) : h < 0.8f ? vec3(0.22f, 0.14f, 0.08f) : h < 0.93f ? vec3(0.5f, 0.36f, 0.2f) : vec3(0.75f, 0.62f, 0.38f);
        l.hairVolume = r.range(0.0f, 0.016f);
        float bt = r.uniform();
        l.boots = bt < 0.35f ? vec3(0.06f, 0.06f, 0.07f) : bt < 0.55f ? vec3(0.95f, 0.95f, 0.95f) : bt < 0.7f ? vec3(1.0f, 0.42f, 0.05f) :
                  bt < 0.85f ? vec3(0.2f, 0.85f, 0.35f) : vec3(0.15f, 0.35f, 0.95f);
        l.height = clampf(p.heightM / 1.82f, 0.92f, 1.08f);
        l.build = r.range(0.95f, 1.05f) * (p.role == R_CB || p.role == R_GK ? 1.03f : 1.0f);
    }
}

void arrangeSquad(TeamInfo& t) {
    Slot slots[11];
    formationSlots(t.formation, slots);
    std::vector<PlayerInfo> pool = t.squad, out;
    std::vector<bool> used(pool.size(), false);
    auto fit = [](const PlayerInfo& p, Role r) {
        char want = r == R_GK ? 'G' : (r == R_CB || r == R_FB) ? 'D' : (r == R_ST || r == R_WG) ? 'F' : 'M';
        float s = p.rating;
        if (p.pos != want) s -= (r == R_GK || p.pos == 'G') ? 100 : 18;
        if (r == R_WG && p.pos == 'M') s += 8;
        if (r == R_DM && p.pos == 'D') s += 6;
        return s;
    };
    for (int i = 0; i < 11; i++) {
        int best = -1; float bs = -1e9f;
        for (size_t k = 0; k < pool.size(); k++) {
            if (used[k]) continue;
            float s = fit(pool[k], slots[i].role);
            if (s > bs) { bs = s; best = (int)k; }
        }
        if (best < 0) break;
        used[best] = true;
        PlayerInfo p = pool[best];
        p.role = slots[i].role;
        out.push_back(p);
    }
    for (size_t k = 0; k < pool.size(); k++) if (!used[k]) out.push_back(pool[k]);
    // eksikse sanal oyuncu
    while (out.size() < 11) {
        PlayerInfo p; p.name = strf("Oyuncu %d", (int)out.size() + 1); p.shortName = p.name; p.rating = 55; p.role = slots[out.size()].role; p.pos = 'M';
        out.push_back(p);
    }
    t.squad = out;
    for (size_t i = 0; i < t.squad.size(); i++) {
        PlayerInfo& p = t.squad[i];
        if (i < 11) p.role = slots[i].role;
        else p.role = p.pos == 'G' ? R_GK : p.pos == 'D' ? R_CB : p.pos == 'F' ? R_ST : R_CM;
        if (p.shortName.empty()) {
            size_t sp = p.name.rfind(' ');
            p.shortName = sp == std::string::npos ? p.name : p.name.substr(sp + 1);
        }
        derivePlayer(p, (uint32_t)(p.sourceId ? p.sourceId : (int64_t)std::hash<std::string>()(p.name)));
    }
}

std::vector<TeamInfo> builtinTeams() {
    struct T { const char* name; vec3 a, b; int style; const char* form; float str; };
    T defs[] = {
        {"Anadolu Kartalları", {0.85f, 0.08f, 0.1f}, {0.97f, 0.97f, 0.97f}, 0, "4-3-3", 80},
        {"Boğaziçi Yıldızları", {0.95f, 0.82f, 0.12f}, {0.08f, 0.15f, 0.45f}, 1, "4-2-3-1", 78},
        {"Ege Martıları", {0.1f, 0.35f, 0.8f}, {0.97f, 0.97f, 0.97f}, 2, "4-4-2", 74},
        {"Karadeniz Fırtınası", {0.5f, 0.1f, 0.25f}, {0.3f, 0.65f, 0.95f}, 3, "4-3-3", 72},
        {"Kapadokya Atlıları", {0.95f, 0.55f, 0.1f}, {0.1f, 0.1f, 0.12f}, 0, "3-5-2", 68},
        {"Toros Kaplanları", {0.1f, 0.55f, 0.25f}, {0.97f, 0.97f, 0.97f}, 1, "4-2-3-1", 70},
        {"Fırat Şimşekleri", {0.12f, 0.12f, 0.14f}, {0.95f, 0.85f, 0.15f}, 4, "4-4-2", 66},
        {"Marmara Dalgası", {0.97f, 0.97f, 0.97f}, {0.1f, 0.25f, 0.65f}, 4, "4-3-3", 75},
    };
    const char* first[] = {"Emre", "Burak", "Kerem", "Arda", "Mert", "Ozan", "Can", "Deniz", "Yusuf", "Efe", "Barış", "Serkan", "Hakan",
                           "Onur", "Tolga", "Umut", "Kaan", "Selim", "Volkan", "Cenk", "Batu", "Alp", "Eren", "Furkan", "Mustafa", "Halil"};
    const char* last[] = {"Yılmaz", "Kaya", "Demir", "Şahin", "Çelik", "Yıldız", "Aydın", "Öztürk", "Arslan", "Doğan", "Kılıç", "Aslan",
                          "Çetin", "Kara", "Koç", "Kurt", "Özdemir", "Polat", "Erdem", "Tekin", "Güneş", "Aksoy", "Bulut", "Ateş"};
    std::vector<TeamInfo> out;
    int ti = 0;
    for (auto& d : defs) {
        TeamInfo t;
        t.name = d.name; t.shortName = makeShort(d.name);
        t.colA = d.a; t.colB = d.b; t.style = d.style; t.formation = d.form;
        t.awayA = d.b; t.awayB = d.a;
        t.gkCol = ti % 2 ? vec3(0.55f, 0.85f, 0.1f) : vec3(0.95f, 0.45f, 0.75f);
        t.country = "Kurgusal";
        Rng r(1000 + ti * 77);
        const char posOrder[] = "GDDDDDMMMMMFFFGDMMF";
        for (int i = 0; i < 18; i++) {
            PlayerInfo p;
            p.name = std::string(first[r.irange(0, 25)]) + " " + last[r.irange(0, 23)];
            p.pos = posOrder[i];
            p.rating = clampf(d.str + r.normal() * 5.0f - (i >= 11 ? 5 : 0), 45, 92);
            p.number = i == 0 ? 1 : (i == 14 ? 12 : i + 1);
            p.heightM = r.range(1.70f, 1.94f) + (p.pos == 'G' ? 0.06f : 0);
            p.age = r.irange(19, 34);
            p.sourceId = 50000 + ti * 100 + i;
            t.squad.push_back(p);
        }
        arrangeSquad(t);
        // ilk 11 numaralarını rollere göre klasikleştir
        int classic[11] = {1, 3, 4, 5, 2, 6, 8, 10, 11, 9, 7};
        for (int i = 0; i < 11; i++) t.squad[i].number = classic[i];
        out.push_back(t);
        ti++;
    }
    return out;
}
