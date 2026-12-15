// Takım verisi: oyuncu nitelikleri, görünüm, çevrimdışı takımlar, SStats'tan gelen veriyi oyun modeline çevirme
#pragma once
#include "../sim/types.h"

// Oyuncu nitelikleri: rol + genel güç + kimliğe bağlı tutarlı rastgelelik
void derivePlayer(PlayerInfo& p, uint32_t seed);
// Takım renklerinden forma; oyuncuların ten/saç/numara görünümü
void applyKits(TeamInfo& t, bool away, const TeamInfo* opponent);
// Bilinen kulüplerin gerçek forma renkleri ve deseni (ad eşleşirse true)
bool knownKit(TeamInfo& t);
// Çevrimdışı örnek takımlar (kurgusal)
std::vector<TeamInfo> builtinTeams();
// Kadroyu formasyona göre ilk 11 + yedek olarak sırala
void arrangeSquad(TeamInfo& t);
// Kısa ad (3 harf)
std::string makeShort(const std::string& name);
// Renk benzerliği (0 aynı .. ~1.7 çok farklı)
float colorDist(vec3 a, vec3 b);
