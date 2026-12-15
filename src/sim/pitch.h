// Saha ölçüleri (FIFA): 105 x 68 m. x boyuna, z enine, y yukarı.
#pragma once
#include "../core/math.h"

namespace pitch {
constexpr float HL = 52.5f;          // yarı uzunluk
constexpr float HW = 34.0f;          // yarı genişlik
constexpr float GOAL_HW = 3.66f;     // kale iç yarı genişliği
constexpr float GOAL_H = 2.44f;      // üst direk alt kenarı
constexpr float POST_R = 0.06f;      // direk yarıçapı
constexpr float GOAL_DEPTH = 2.0f;   // ağ derinliği
constexpr float BOX_D = 16.5f, BOX_HW = 20.16f;
constexpr float SIX_D = 5.5f, SIX_HW = 9.16f;
constexpr float SPOT_D = 11.0f;
constexpr float CIRCLE_R = 9.15f;
constexpr float BALL_R = 0.11f;
inline bool inPenaltyBox(vec2 p, float side) {  // side: +1 => x=+52.5 kalesi
    return side * p.x > HL - BOX_D && std::fabs(p.y) < BOX_HW && std::fabs(p.x) <= HL;
}
}  // namespace pitch
