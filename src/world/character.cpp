#include "character.h"
#include "../platform/platform.h"

using namespace gfx;

bool CharacterAsset::load() {
    std::vector<uint8_t> d;
    if (!plat::readAsset("player.bin", d)) { LOGI("player.bin okunamadı"); return false; }
    BinReader r(d);
    char magic[4]; r.read(magic, 4);
    if (memcmp(magic, "SPLY", 4) != 0) return false;
    r.get<uint32_t>();
    uint32_t nb = r.get<uint32_t>();
    if (nb != NBONES) { LOGI("kemik sayısı uyumsuz %u", nb); return false; }
    for (int i = 0; i < NBONES; i++) {
        r.read(skel.names[i], 16);
        skel.parent[i] = r.get<int32_t>();
        skel.rest[i].x = r.get<float>(); skel.rest[i].y = r.get<float>(); skel.rest[i].z = r.get<float>();
    }
    uint32_t nl = r.get<uint32_t>();
    for (uint32_t l = 0; l < nl && l < 3; l++) {
        uint32_t nv = r.get<uint32_t>(), ni = r.get<uint32_t>();
        const int stride = 40;
        std::vector<uint8_t> verts(nv * stride);
        r.read(verts.data(), verts.size());
        std::vector<uint16_t> idx(ni);
        r.read(idx.data(), ni * 2);
        std::vector<Attr> at = {{0, 3, GL_FLOAT, false, 0}, {1, 3, GL_FLOAT, false, 12},
                                {2, 4, GL_UNSIGNED_BYTE, false, 24, true}, {3, 4, GL_UNSIGNED_BYTE, true, 28},
                                {4, 4, GL_UNSIGNED_BYTE, false, 32, true}, {5, 4, GL_UNSIGNED_BYTE, true, 36}};
        lod[l].create(verts.data(), verts.size(), stride, at, idx.data(), (int)ni, false);
    }
    return r.ok(0);
}

bool loadSkeleton(Skeleton& sk) {
    std::vector<uint8_t> d;
    if (!plat::readAsset("player.bin", d)) return false;
    BinReader r(d);
    char magic[4]; r.read(magic, 4);
    r.get<uint32_t>();
    if (r.get<uint32_t>() != NBONES) return false;
    for (int i = 0; i < NBONES; i++) {
        r.read(sk.names[i], 16);
        sk.parent[i] = r.get<int32_t>();
        sk.rest[i].x = r.get<float>(); sk.rest[i].y = r.get<float>(); sk.rest[i].z = r.get<float>();
    }
    return true;
}

void computeSkin(const Skeleton& sk, const Pose& pose, vec3 pos, float yaw, float sh, float sw, float* out, vec3* jw) {
    quat G[NBONES];
    vec3 Ja[NBONES];
    for (int i = 0; i < NBONES; i++) {
        int p = sk.parent[i];
        if (p < 0) {
            G[i] = pose.q[i];
            Ja[i] = sk.rest[i] + pose.root;
        } else {
            G[i] = G[p] * pose.q[i];
            Ja[i] = Ja[p] + G[p].rotate(sk.rest[i] - sk.rest[p]);
        }
    }
    // Model -> dünya: ölçek (genişlik x/z, boy y), sapma (yaw), öteleme
    quat Y = yawQuat(yaw);
    mat4 W = mat4::translate(pos) * mat4::rotation(Y) * mat4::scale(vec3(sw, sh, sw));
    for (int i = 0; i < NBONES; i++) {
        mat4 R = mat4::rotation(G[i]);
        vec3 t = Ja[i] - R.point(sk.rest[i]);
        R.at(0, 3) = t.x; R.at(1, 3) = t.y; R.at(2, 3) = t.z;
        mat4 M = W * R;
        float* o = out + i * 12;
        for (int r = 0; r < 3; r++)
            for (int c = 0; c < 4; c++) o[r * 4 + c] = M.at(r, c);
        if (jw) jw[i] = W.point(Ja[i]);
    }
}
