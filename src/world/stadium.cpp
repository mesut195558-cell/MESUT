#include "stadium.h"
#include <utility>
#include "../sim/pitch.h"

using namespace gfx;

namespace {
// Tribün iç kenarı: yuvarlatılmış dikdörtgen
constexpr float AX = 63.5f, AZ = 43.5f, RC = 16.0f;

struct PathPt { vec2 p, n; };

std::vector<PathPt> standPath() {
    std::vector<PathPt> out;
    auto straight = [&](vec2 a, vec2 b, vec2 n, int segs) {
        for (int i = 0; i < segs; i++) out.push_back({lerp(a, b, (float)i / segs), n});
    };
    auto corner = [&](vec2 c, float a0, int segs) {
        for (int i = 0; i < segs; i++) {
            float a = a0 + (PI * 0.5f) * i / segs;
            vec2 n(std::cos(a), std::sin(a));
            out.push_back({c + n * RC, n});
        }
    };
    float sx = AX - RC, sz = AZ - RC;
    straight({AX, -sz}, {AX, sz}, {1, 0}, 14);
    corner({sx, sz}, 0, 10);
    straight({sx, AZ}, {-sx, AZ}, {0, 1}, 24);
    corner({-sx, sz}, PI * 0.5f, 10);
    straight({-AX, sz}, {-AX, -sz}, {-1, 0}, 14);
    corner({-sx, -sz}, PI, 10);
    straight({-sx, -AZ}, {sx, -AZ}, {0, -1}, 24);
    corner({sx, -sz}, PI * 1.5f, 10);
    out.push_back(out.front());  // kapat
    return out;
}

// Value noise (sarmalı, tekrarlanabilir)
float vnoise(float x, float y, int period, uint32_t seed) {
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float fx = x - xi, fy = y - yi;
    auto h = [&](int a, int b) {
        a = ((a % period) + period) % period; b = ((b % period) + period) % period;
        return hashf((uint32_t)(a * 73856093) ^ (uint32_t)(b * 19349663) ^ seed);
    };
    float u = fx * fx * (3 - 2 * fx), v = fy * fy * (3 - 2 * fy);
    return lerpf(lerpf(h(xi, yi), h(xi + 1, yi), u), lerpf(h(xi, yi + 1), h(xi + 1, yi + 1), u), v);
}
}  // namespace

void StadiumGeo::build(uint32_t seed) {
    Rng rng(seed * 2654435761u + 17);
    // ---------- Zemin: tek ızgara, çim shader'ı konuma göre boyar ----------
    {
        MeshBuilder mb;
        const int NX = 32, NZ = 24;
        const float X0 = -64.5f, X1 = 64.5f, Z0 = -44.5f, Z1 = 44.5f;
        for (int j = 0; j <= NZ; j++)
            for (int i = 0; i <= NX; i++)
                mb.add({lerpf(X0, X1, (float)i / NX), 0, lerpf(Z0, Z1, (float)j / NZ)}, {0, 1, 0}, 0xFFFFFF00);
        for (int j = 0; j < NZ; j++)
            for (int i = 0; i < NX; i++) {
                uint32_t a = j * (NX + 1) + i;
                mb.quad(a, a + NX + 1, a + NX + 2, a + 1);
            }
        ground = mb.build();
    }
    // ---------- Tribünler ----------
    auto path = standPath();
    struct Prof { float d, h; uint32_t col; int kind; };  // kind: 0 normal, 1 basamak(oturma), 2 led
    std::vector<std::vector<Prof>> strips;  // her şerit ayrı düz gölgelenir
    auto seg = [&](float d0, float h0, float d1, float h1, uint32_t c, int kind = 0) {
        strips.push_back({{d0, h0, c, kind}, {d1, h1, c, kind}});
    };
    const uint32_t concrete = rgba(0.30f, 0.31f, 0.33f), dark = rgba(0.07f, 0.075f, 0.09f), seatA = rgba(0.12f, 0.13f, 0.16f),
                   seatB = rgba(0.16f, 0.17f, 0.20f), roofUnder = rgba(0.09f, 0.095f, 0.11f), roofTop = rgba(0.46f, 0.48f, 0.5f),
                   facade = rgba(0.20f, 0.21f, 0.24f);
    // Alt kat ön duvar
    seg(0, 0, 0, 1.35f, rgba(0.10f, 0.11f, 0.13f));
    std::vector<std::pair<float, float>> lowerRows, upperRows;
    float d = 0, h = 1.35f;
    seg(0, h, 0.4f, h, concrete); d = 0.4f;
    for (int i = 0; i < 20; i++) {
        seg(d, h, d + 0.85f, h, (i & 1) ? seatA : seatB, 1);
        lowerRows.push_back({d + 0.5f, h});
        seg(d + 0.85f, h, d + 0.85f, h + 0.40f, dark);
        d += 0.85f; h += 0.40f;
    }
    // Arka geçit ve üst katın altı (gölgede)
    seg(d, h, 19.0f, h, concrete);
    seg(19.0f, h, 19.0f, 11.4f, dark);
    seg(19.0f, 11.4f, 15.6f, 11.4f, dark);
    // Üst kat balkon önü (LED şerit ayrı mesh)
    seg(15.6f, 11.4f, 15.6f, 12.7f, dark, 2);
    d = 15.6f; h = 12.7f;
    seg(d, h, d + 0.3f, h, concrete); d += 0.3f;
    for (int i = 0; i < 24; i++) {
        seg(d, h, d + 0.80f, h, (i & 1) ? seatA : seatB, 1);
        upperRows.push_back({d + 0.45f, h});
        seg(d + 0.80f, h, d + 0.80f, h + 0.62f, dark);
        d += 0.80f; h += 0.62f;
    }
    seg(d, h, d, h + 3.0f, facade);
    seg(d, h + 3.0f, d + 1.2f, h + 3.0f, concrete);
    float backD = d + 1.2f;
    // Çatı: ön kenar, alt yüz, üst yüz
    const float rf = 7.0f, rb = backD + 2.0f, rh0 = 30.6f, rh1 = 33.2f;
    seg(rf, rh0, rf, rh0 + 1.4f, rgba(0.16f, 0.17f, 0.2f));
    seg(rb, rh1, rf, rh0, roofUnder);
    seg(rf, rh0 + 1.4f, rb, rh1 + 1.6f, roofTop);
    // Dış cephe (uzak kameralar için)
    seg(backD, h + 3.0f, backD, rh1, facade);

    MeshBuilder mb;
    for (auto& s : strips) {
        vec2 t(s[1].d - s[0].d, s[1].h - s[0].h);
        vec2 n2 = normalize(vec2(-t.y, t.x));
        for (size_t i = 0; i + 1 < path.size(); i++) {
            auto& A = path[i]; auto& B = path[i + 1];
            auto P = [&](const PathPt& pp, const Prof& pr) { return vec3(pp.p.x + pp.n.x * pr.d, pr.h, pp.p.y + pp.n.y * pr.d); };
            auto N = [&](const PathPt& pp) { return normalize(vec3(pp.n.x * n2.x, n2.y, pp.n.y * n2.x)); };
            uint32_t col = s[0].col;
            if (s[0].kind == 2) col = rgba(0.02f, 0.02f, 0.03f);
            uint32_t a = mb.add(P(A, s[0]), N(A), col), b = mb.add(P(A, s[1]), N(A), col);
            uint32_t c = mb.add(P(B, s[1]), N(B), col), e = mb.add(P(B, s[0]), N(B), col);
            mb.quad(a, b, c, e);
        }
    }
    // Çatı direkleri (arka)
    for (size_t i = 0; i + 1 < path.size(); i += 4) {
        auto& A = path[i];
        vec3 base(A.p.x + A.n.x * (backD + 1.0f), 0, A.p.y + A.n.y * (backD + 1.0f));
        mb.cylinder(base + vec3(0, h + 3.0f, 0), base + vec3(0, rh1 + 0.5f, 0), 0.35f, 6, rgba(0.25f, 0.26f, 0.28f), false);
    }
    // Yedek kulübeleri (ana tribün tarafı, z>0; TV kamerasının altında)
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        float cx = sgn * 7.5f, cz = pitch::HW + 5.2f;
        mb.box({cx - 3.2f, 0, cz - 0.6f}, {cx + 3.2f, 0.45f, cz + 1.2f}, rgba(0.15f, 0.15f, 0.17f));
        mb.box({cx - 3.3f, 0, cz + 1.15f}, {cx + 3.3f, 2.2f, cz + 1.3f}, rgba(0.18f, 0.18f, 0.2f));
        mb.box({cx - 3.3f, 2.1f, cz - 0.9f}, {cx + 3.3f, 2.25f, cz + 1.3f}, rgba(0.75f, 0.78f, 0.82f, 0.05f));
        for (int k = -6; k <= 6; k += 2) mb.box({cx + k * 0.45f - 0.2f, 0.45f, cz + 0.6f}, {cx + k * 0.45f + 0.2f, 0.95f, cz + 1.0f}, rgba(0.55f, 0.08f, 0.06f));
    }
    stands = mb.build();

    // ---------- LED şeritleri: balkon önü + alt kat ön duvar üstü ----------
    {
        MeshBuilder lb;
        float u = 0;
        for (size_t i = 0; i + 1 < path.size(); i++) {
            auto& A = path[i]; auto& B = path[i + 1];
            float len = length(B.p - A.p);
            for (int k = 0; k < 2; k++) {
                float dd = k == 0 ? 15.58f : -0.02f, h0 = k == 0 ? 11.45f : 0.35f, h1 = k == 0 ? 12.65f : 1.30f;
                vec3 a(A.p.x + A.n.x * dd, h0, A.p.y + A.n.y * dd), b(A.p.x + A.n.x * dd, h1, A.p.y + A.n.y * dd);
                vec3 c(B.p.x + B.n.x * dd, h1, B.p.y + B.n.y * dd), e(B.p.x + B.n.x * dd, h0, B.p.y + B.n.y * dd);
                vec3 n = normalize(vec3(-A.n.x, 0, -A.n.y));
                float v0 = (float)k;  // v: hangi şerit
                uint32_t i0 = lb.add(a, n, 0xFFFFFFFF, {u, v0}), i1 = lb.add(b, n, 0xFFFFFFFF, {u, v0 + 0.999f});
                uint32_t i2 = lb.add(c, n, 0xFFFFFFFF, {u + len, v0 + 0.999f}), i3 = lb.add(e, n, 0xFFFFFFFF, {u + len, v0});
                lb.quad(i0, i3, i2, i1);
            }
            u += len;
        }
        ledBands = lb.build();
    }
    // ---------- Işıklar: çatı ön kenarı boyunca ----------
    lights.clear();
    for (size_t i = 0; i + 1 < path.size(); i++) {
        auto& A = path[i]; auto& B = path[i + 1];
        float len = length(B.p - A.p);
        int n = std::max(1, (int)(len / 3.2f));
        for (int k = 0; k < n; k++) {
            vec2 p = lerp(A.p, B.p, (k + 0.5f) / n), nn = normalize(lerp(A.n, B.n, (k + 0.5f) / n));
            lights.push_back({vec3(p.x + nn.x * (rf + 0.4f), rh0 - 0.15f, p.y + nn.y * (rf + 0.4f)), 2.6f});
        }
    }
    // ---------- Seyirci yerleşimi ----------
    crowd.clear();
    auto place = [&](const std::vector<std::pair<float, float>>& rows, float spacing, bool upper) {
        for (size_t ri = 0; ri < rows.size(); ri++) {
            float dd = rows[ri].first, hh = rows[ri].second;
            for (size_t i = 0; i + 1 < path.size(); i++) {
                auto& A = path[i]; auto& B = path[i + 1];
                vec2 a = A.p + A.n * dd, b = B.p + B.n * dd;
                float len = length(b - a);
                int n = (int)(len / spacing);
                for (int k = 0; k < n; k++) {
                    float t = (k + 0.5f + rng.range(-0.15f, 0.15f)) / n;
                    vec2 p = lerp(a, b, t), nn = normalize(lerp(A.n, B.n, t));
                    // Doluluk: köşe üst bloklarda biraz boşluk
                    float occ = upper ? 0.86f : 0.92f;
                    if (rng.uniform() > occ) continue;
                    CrowdInst ci;
                    ci.x = p.x; ci.y = hh; ci.z = p.y;
                    float yaw = std::atan2(-nn.y, -nn.x);
                    ci.yaw = (uint8_t)((wrapAngle(yaw) + PI) / TAU * 255.0f);
                    ci.variant = (uint8_t)rng.irange(0, 15);
                    // Taraftar bölgeleri: x<0 kale arkası ev sahibi kale arkası, x>0 köşesi deplasman
                    float r = rng.uniform();
                    uint8_t tint = r < 0.5f ? 0 : 2;
                    if (p.x > AX - 6 && p.y < 5 && p.y > -AZ) tint = r < 0.85f ? 1 : 2;
                    else if (p.x < -(AX - 6)) tint = r < 0.9f ? 0 : 2;
                    ci.tint = tint;
                    ci.phase = (uint8_t)rng.irange(0, 255);
                    crowd.push_back(ci);
                }
            }
        }
    };
    place(lowerRows, 0.56f, false);
    place(upperRows, 0.58f, true);

    // ---------- Reklam panoları ----------
    {
        MeshBuilder bb;
        float u = 0;
        auto board = [&](vec3 a, vec3 b, vec3 n) {
            vec3 up(0, 0.92f, 0), back = -n * 0.08f;
            vec3 tilt = -n * 0.12f;
            float len = length(b - a);
            uint32_t i0 = bb.add(a, n, 0xFFFFFFFF, {u, 0}), i1 = bb.add(b, n, 0xFFFFFFFF, {u + len, 0});
            uint32_t i2 = bb.add(b + up + tilt, n, 0xFFFFFFFF, {u + len, 1}), i3 = bb.add(a + up + tilt, n, 0xFFFFFFFF, {u, 1});
            bb.quad(i0, i1, i2, i3);
            // arka ve üst (koyu, u<0 ile işaretli)
            uint32_t j0 = bb.add(a + back, -n, 0xFFFFFFFF, {-1, 0}), j1 = bb.add(b + back, -n, 0xFFFFFFFF, {-1, 0});
            uint32_t j2 = bb.add(b + back + up + tilt, -n, 0xFFFFFFFF, {-1, 0}), j3 = bb.add(a + back + up + tilt, -n, 0xFFFFFFFF, {-1, 0});
            bb.quad(j1, j0, j3, j2);
            uint32_t k0 = bb.add(a + up + tilt, vec3(0, 1, 0), 0xFFFFFFFF, {-1, 0}), k1 = bb.add(b + up + tilt, vec3(0, 1, 0), 0xFFFFFFFF, {-1, 0});
            uint32_t k2 = bb.add(b + up + tilt + back, vec3(0, 1, 0), 0xFFFFFFFF, {-1, 0}), k3 = bb.add(a + up + tilt + back, vec3(0, 1, 0), 0xFFFFFFFF, {-1, 0});
            bb.quad(k0, k1, k2, k3);
            u += len + 0.3f;
        };
        float zb = pitch::HW + 4.2f, xb = pitch::HL + 4.6f;
        // Metin, panoya bakan kişiye göre soldan sağa okunsun: a->b = cross(yukarı, normal)
        // karşı tribün (z<0, normal +z): +x yönünde
        board({-50, 0, -zb}, {50, 0, -zb}, {0, 0, 1});
        // ana tribün (z>0, normal -z, yedek kulübeleri arası boşluk): -x yönünde
        board({50, 0, zb}, {12, 0, zb}, {0, 0, -1});
        board({-12, 0, zb}, {-50, 0, zb}, {0, 0, -1});
        // kale arkaları
        board({xb, 0, -30}, {xb, 0, 30}, {-1, 0, 0});
        board({-xb, 0, 30}, {-xb, 0, -30}, {1, 0, 0});
        boards = bb.build();
    }
    // ---------- Kale çerçeveleri ve ağlar ----------
    {
        MeshBuilder gb;
        const uint32_t white = rgba(0.95f, 0.95f, 0.95f), grey = rgba(0.75f, 0.76f, 0.78f);
        const float pz = pitch::GOAL_HW + pitch::POST_R, top = pitch::GOAL_H + pitch::POST_R;
        for (int s = -1; s <= 1; s += 2) {
            float x = s * pitch::HL, xd = s * (pitch::HL + 1.6f), xg = s * (pitch::HL + 2.0f);
            gb.cylinder({x, 0, -pz}, {x, top + pitch::POST_R, -pz}, pitch::POST_R, 12, white);
            gb.cylinder({x, 0, pz}, {x, top + pitch::POST_R, pz}, pitch::POST_R, 12, white);
            gb.cylinder({x, top, -pz - pitch::POST_R}, {x, top, pz + pitch::POST_R}, pitch::POST_R, 12, white);
            // arka çerçeve
            gb.cylinder({xd, 2.25f, -pz}, {xd, 2.25f, pz}, 0.025f, 6, grey, false);
            for (int k = -1; k <= 1; k += 2) {
                gb.cylinder({xd, 2.25f, k * pz}, {xg, 0.02f, k * pz}, 0.025f, 6, grey, false);
                gb.cylinder({x, top, k * pz}, {xd, 2.25f, k * pz}, 0.02f, 6, grey, false);
                gb.cylinder({x, 0.02f, k * pz}, {xg, 0.02f, k * pz}, 0.025f, 6, grey, false);
            }
            gb.cylinder({xg, 0.02f, -pz}, {xg, 0.02f, pz}, 0.025f, 6, grey, false);
        }
        // korner direkleri
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2)
                gb.cylinder({sx * pitch::HL, 0, sz * pitch::HW}, {sx * pitch::HL, 1.55f, sz * pitch::HW}, 0.018f, 6, rgba(0.9f, 0.9f, 0.9f));
        goalFrames = gb.build();

        for (int gi = 0; gi < 2; gi++) {
            float s = gi == 0 ? -1.0f : 1.0f;
            MeshBuilder nb;
            float x0 = s * pitch::HL, xd = s * (pitch::HL + 1.6f), xg = s * (pitch::HL + 2.0f);
            // yüzey ızgarası: (konum, ağ normali)
            auto surface = [&](vec3 o, vec3 du, vec3 dv, int nu, int nv, vec3 n) {
                uint32_t base = (uint32_t)nb.v.size();
                float lu = length(du), lv = length(dv);
                for (int j = 0; j <= nv; j++)
                    for (int i = 0; i <= nu; i++) {
                        float fu = (float)i / nu, fv = (float)j / nv;
                        // kenarlardan uzaklık -> dalgalanma ağırlığı (renk alfa)
                        float edge = std::min(std::min(fu, 1 - fu), std::min(fv, 1 - fv)) * 2.0f;
                        nb.add(o + du * fu + dv * fv, n, rgba(1, 1, 1, saturate(edge)), {fu * lu / 0.24f, fv * lv / 0.24f});
                    }
                for (int j = 0; j < nv; j++)
                    for (int i = 0; i < nu; i++) {
                        uint32_t a = base + j * (nu + 1) + i;
                        nb.quad(a, a + 1, a + nu + 2, a + nu + 1);
                    }
            };
            float pz = pitch::GOAL_HW + pitch::POST_R, top = pitch::GOAL_H + pitch::POST_R;
            // üst
            surface({x0, top, -pz}, {0, 0, 2 * pz}, {xd - x0, 2.25f - top, 0}, 16, 4, {0, 1, 0});
            // arka (eğimli)
            surface({xd, 2.25f, -pz}, {0, 0, 2 * pz}, {xg - xd, -2.23f, 0}, 16, 6, {s, 0.2f, 0});
            // yanlar (dörtgen yaklaşık)
            for (int k = -1; k <= 1; k += 2) {
                MeshBuilder& b = nb;
                uint32_t base = (uint32_t)b.v.size();
                const int NU = 6, NV = 6;
                for (int j = 0; j <= NV; j++)
                    for (int i = 0; i <= NU; i++) {
                        float fu = (float)i / NU, fv = (float)j / NV;
                        // alt kenar: x0..xg, üst kenar: x0..xd
                        float xb = lerpf(x0, xg, fu), xt = lerpf(x0, xd, fu);
                        float yb = 0.02f, yt = lerpf(top, 2.25f, fu);
                        vec3 p(lerpf(xb, xt, fv), lerpf(yb, yt, fv), k * pz);
                        float edge = std::min(std::min(fu, 1 - fu), std::min(fv, 1 - fv)) * 2.0f;
                        b.add(p, {0, 0, (float)k}, rgba(1, 1, 1, saturate(edge)), {p.x / 0.24f, p.y / 0.24f});
                    }
                for (int j = 0; j < NV; j++)
                    for (int i = 0; i < NU; i++) {
                        uint32_t a = base + j * (NU + 1) + i;
                        b.quad(a, a + 1, a + NU + 2, a + NU + 1);
                    }
            }
            nets[gi] = nb.build();
        }
    }
    // ---------- Korner bayrakları ----------
    {
        MeshBuilder fb;
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sz = -1; sz <= 1; sz += 2) {
                vec3 p(sx * pitch::HL, 1.12f, sz * pitch::HW);
                vec3 dir = normalize(vec3(-sx * 0.2f, 0, -sz * 1.0f));
                const int N = 6;
                uint32_t base = (uint32_t)fb.v.size();
                for (int i = 0; i <= N; i++) {
                    float f = (float)i / N;
                    vec3 q = p + dir * (0.42f * f);
                    uint32_t col = ((sx + sz) == 0) ? rgba(1.0f, 0.85f, 0.05f) : rgba(0.95f, 0.15f, 0.12f);
                    fb.add(q, vec3(dir.z, 0, -dir.x), col, {f, 0});
                    fb.add(q + vec3(0, 0.40f, 0), vec3(dir.z, 0, -dir.x), col, {f, 1});
                }
                for (int i = 0; i < N; i++) {
                    uint32_t k = base + i * 2;
                    fb.quad(k, k + 2, k + 3, k + 1);
                }
            }
        flags = fb.build();
    }
}

void makeGrassTextures(GLuint& detail, GLuint& variation, uint32_t seed) {
    // Detay dokusu: 256x256, sarmalı
    const int N = 256;
    std::vector<uint8_t> px(N * N * 3);
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            float fx = (float)x, fy = (float)y;
            float n1 = vnoise(fx / 32.0f, fy / 32.0f, N / 32, seed) * 0.5f + vnoise(fx / 16.0f, fy / 16.0f, N / 16, seed + 1) * 0.3f +
                       vnoise(fx / 4.0f, fy / 4.0f, N / 4, seed + 2) * 0.2f;
            // çim yaprakları: bir eksende uzamış ince gürültü
            float blade = vnoise(fx / 1.2f, fy / 5.0f, 0x7fffffff, seed + 3);
            blade = vnoise(fx / 1.0f, fy / 4.0f, N, seed + 3) * 0.6f + vnoise(fx / 0.7f, fy / 2.5f, (int)(N / 0.7f + 0.5f), seed + 4) * 0.4f;
            float speck = hashf((uint32_t)(x * 92837111) ^ (uint32_t)(y * 689287499) ^ seed);
            float v = 0.78f + 0.22f * n1 + 0.20f * (blade - 0.5f);
            if (speck > 0.985f) v *= 0.72f;
            float r = 0.165f * v * (0.92f + 0.2f * (1 - n1)), g = 0.335f * v, b = 0.10f * v * (0.95f + 0.1f * n1);
            uint8_t* o = &px[(y * N + x) * 3];
            o[0] = (uint8_t)(clampf(r, 0, 1) * 255); o[1] = (uint8_t)(clampf(g, 0, 1) * 255); o[2] = (uint8_t)(clampf(b, 0, 1) * 255);
        }
    detail = makeTexture(N, N, GL_RGB8, GL_RGB, GL_UNSIGNED_BYTE, px.data(), true, GL_REPEAT);
    // Varyasyon/yıpranma haritası: x[-64.5,64.5], z[-44.5,44.5], ~0.5 m/piksel
    const int W = 258, H = 178;
    std::vector<uint8_t> vp(W * H * 4);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            float wx = -64.5f + 129.0f * (x + 0.5f) / W, wz = -44.5f + 89.0f * (y + 0.5f) / H;
            float n = vnoise(wx / 9.0f, wz / 9.0f, 1 << 20, seed + 10) * 0.6f + vnoise(wx / 3.0f, wz / 3.0f, 1 << 20, seed + 11) * 0.4f;
            float wear = 0;
            for (int s = -1; s <= 1; s += 2) {
                // kale ağzı ve penaltı noktası çevresi
                float dx = std::fabs(wx - s * (pitch::HL - 3.0f)), dz = std::fabs(wz);
                wear = std::max(wear, saturate(1.0f - std::sqrt(dx * dx / 20.0f + dz * dz / 18.0f)));
                float px = std::fabs(wx - s * (pitch::HL - 11.0f));
                wear = std::max(wear, 0.6f * saturate(1.0f - std::sqrt(px * px + wz * wz) / 1.6f));
                // yan hakem koridoru
                float lz = std::fabs(wz + s * (pitch::HW + 0.9f));
                if (lz < 0.6f && s * wx < 0) wear = std::max(wear, 0.35f * (1 - lz / 0.6f));
            }
            float cc = std::fabs(std::sqrt(wx * wx + wz * wz));
            wear = std::max(wear, 0.25f * saturate(1.0f - cc / 2.0f));
            wear *= 0.55f + 0.45f * vnoise(wx / 1.3f, wz / 1.3f, 1 << 20, seed + 12);
            uint8_t* o = &vp[(y * W + x) * 4];
            o[0] = (uint8_t)(saturate(n) * 255); o[1] = (uint8_t)(saturate(wear) * 255); o[2] = 0; o[3] = 255;
        }
    variation = makeTexture(W, H, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, vp.data(), false, GL_CLAMP_TO_EDGE);
}

GLuint makeCrowdAtlas(uint32_t seed) {
    // Her figür 32x64; kanallar: R forma, G ten, B koyu (saç/pantolon), A alfa
    const int FW = 32, FH = 64, COLS = 16, ROWS = 2, W = FW * COLS, H = FH * ROWS;
    std::vector<float> acc(W * H * 4, 0.0f);
    const int SS = 3;  // alt örnekleme ile kenar yumuşatma
    for (int row = 0; row < ROWS; row++)
        for (int v = 0; v < COLS; v++) {
            Rng r(seed * 31 + v * 7 + 1);
            float bodyW = r.range(6.5f, 9.0f), headR = r.range(4.0f, 4.8f);
            int hair = r.irange(0, 3);  // 0 kel, 1 kısa, 2 uzun, 3 şapka
            bool scarf = r.chance(0.35f);
            float headY = 12.0f, shoulderY = 20.0f, waistY = 44.0f;
            float sway = r.range(-1.5f, 1.5f);
            for (int py = 0; py < FH; py++)
                for (int pxx = 0; pxx < FW; pxx++) {
                    float cov[4] = {0, 0, 0, 0};
                    for (int sy = 0; sy < SS; sy++)
                        for (int sx = 0; sx < SS; sx++) {
                            float x = pxx + (sx + 0.5f) / SS - FW * 0.5f, y = py + (sy + 0.5f) / SS;
                            int ch = -1; float shade = 1.0f;
                            // kafa
                            float hx = x - sway * 0.3f, hy = y - headY;
                            if (hx * hx + hy * hy < headR * headR) {
                                ch = 1; shade = 0.85f + 0.15f * (-hx / headR);
                                bool top = hy < -headR * 0.25f || (hair == 2 && hy < headR * 0.6f && std::fabs(hx) > headR * 0.55f);
                                if (hair == 1 && hy < -headR * 0.35f) ch = 2;
                                if (hair == 2 && top) ch = 2;
                                if (hair == 3 && hy < -headR * 0.15f) { ch = 0; shade = 0.7f; }
                            }
                            // gövde (yuvarlatılmış)
                            float bx = x - sway * 0.15f;
                            float halfW = bodyW * (y < shoulderY + 3 ? 0.75f + 0.25f * saturate((y - shoulderY + 2) / 5) : 1.0f);
                            if (y > shoulderY - 1 && y < waistY && std::fabs(bx) < halfW) {
                                ch = 0; shade = 0.75f + 0.3f * (1 - std::fabs(bx) / halfW) - 0.15f * ((y - shoulderY) / (waistY - shoulderY));
                                if (scarf && y < shoulderY + 4) shade *= 0.55f;
                            }
                            // boyun
                            if (y > headY + headR - 1 && y < shoulderY + 1 && std::fabs(x) < 2.2f) { ch = 1; shade = 0.7f; }
                            // kollar
                            if (row == 0) {
                                for (int sgn = -1; sgn <= 1; sgn += 2) {
                                    float ax = x - sgn * (bodyW + 1.2f);
                                    if (std::fabs(ax) < 2.0f && y > shoulderY + 1 && y < waistY - 2) { ch = 0; shade = 0.62f; }
                                    if (std::fabs(ax) < 1.8f && y >= waistY - 2 && y < waistY + 2) { ch = 1; shade = 0.75f; }
                                }
                            } else {
                                for (int sgn = -1; sgn <= 1; sgn += 2) {
                                    // yukarı kalkmış kol: omuzdan yukarı-dışa çizgi
                                    vec2 a(sgn * (bodyW - 0.5f), shoulderY + 1), b(sgn * (bodyW + 5.0f), 1.0f);
                                    vec2 p(x, y), ab = b - a;
                                    float t = clampf(dot(p - a, ab) / dot(ab, ab), 0, 1);
                                    float dd = length(p - (a + ab * t));
                                    if (dd < 1.9f) { ch = t > 0.82f ? 1 : 0; shade = 0.7f + 0.2f * t; }
                                }
                            }
                            // bacaklar/pantolon (oturak önünde kısmen görünür)
                            if (y >= waistY && y < FH - 1 && std::fabs(bx) < bodyW * 0.92f) { ch = 2; shade = 0.55f - 0.2f * ((y - waistY) / (FH - waistY)); }
                            if (ch >= 0) { cov[ch] += shade; cov[3] += 1.0f; }
                        }
                    float k = 1.0f / (SS * SS);
                    float* o = &acc[((row * FH + py) * W + v * FW + pxx) * 4];
                    for (int c = 0; c < 4; c++) o[c] = cov[c] * k;
                }
        }
    std::vector<uint8_t> px(W * H * 4);
    for (int i = 0; i < W * H; i++) {
        float a = acc[i * 4 + 3];
        for (int c = 0; c < 3; c++) px[i * 4 + c] = (uint8_t)(saturate(a > 0 ? acc[i * 4 + c] / a : 0) * 255);
        px[i * 4 + 3] = (uint8_t)(saturate(a) * 255);
    }
    return makeTexture(W, H, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, px.data(), true, GL_CLAMP_TO_EDGE);
}

GLuint makeNetTexture() {
    // 64x64'te 2x2 kare göz (eşkenar dörtgen örgü), ip ~2.5 px
    const int N = 64;
    std::vector<uint8_t> px(N * N * 4);
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            float u = (x + 0.5f) / N * 2.0f, v = (y + 0.5f) / N * 2.0f;
            float a = u + v, b = u - v;
            float da = std::fabs(a - std::round(a)), db = std::fabs(b - std::round(b));
            float d = std::min(da, db) * N / 2.0f / 1.41421f;
            float al = saturate(1.6f - d);
            uint8_t* o = &px[(y * N + x) * 4];
            o[0] = o[1] = o[2] = 245;
            o[3] = (uint8_t)(al * 255);
        }
    return makeTexture(N, N, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, px.data(), true, GL_REPEAT);
}
