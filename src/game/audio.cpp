#include "audio.h"
#include "../platform/platform.h"

static bool loadWav(const std::string& name, std::vector<int16_t>& out) {
    std::vector<uint8_t> d;
    if (!plat::readAsset("snd/" + name + ".wav", d) || d.size() < 44) return false;
    // basit RIFF ayrıştırma: 'data' bölümünü bul
    size_t i = 12;
    while (i + 8 <= d.size()) {
        uint32_t sz; memcpy(&sz, &d[i + 4], 4);
        if (!memcmp(&d[i], "data", 4)) {
            size_t n = std::min((size_t)sz, d.size() - i - 8) / 2;
            out.resize(n);
            memcpy(out.data(), &d[i + 8], n * 2);
            return true;
        }
        i += 8 + sz + (sz & 1);
    }
    return false;
}

bool Audio::init() {
    const char* names[SND_COUNT] = {"crowd_loop", "crowd_roar", "crowd_ooh", "applause", "whistle_short", "whistle_long", "whistle_end",
                                    "kick_soft", "kick_hard", "bounce", "net", "post"};
    for (int i = 0; i < SND_COUNT; i++) loadWav(names[i], data[i]);
    for (auto& v : voices) v.active = false;
    // seyirci döngüsü kalıcı ses 0
    voices[0] = {SND_CROWD, 0, 1.0f, 0.0f, 0.0f, true, true};
    plat::audioStart(&Audio::fill, this);
    return true;
}

void Audio::play(Snd s, float vol, float pitch, float pan) {
    if (!enabled || data[s].empty()) return;
    std::lock_guard<std::mutex> lk(mtx);
    int best = -1;
    for (int i = 1; i < 24; i++) if (!voices[i].active) { best = i; break; }
    if (best < 0) best = 1 + (int)(plat::timeSec() * 1000) % 23;
    voices[best] = {s, 0, pitch, vol, clampf(pan, -1, 1), false, true};
}

void Audio::setCrowd(float level, float excite) {
    std::lock_guard<std::mutex> lk(mtx);
    crowdTarget = enabled ? level : 0.0f;
    crowdRate = 1.0f + 0.12f * excite;
}

void Audio::stopAll() {
    std::lock_guard<std::mutex> lk(mtx);
    for (int i = 1; i < 24; i++) voices[i].active = false;
    crowdTarget = 0;
}

void Audio::fill(int16_t* out, int frames, void* user) { ((Audio*)user)->mix(out, frames); }

void Audio::mix(int16_t* out, int frames) {
    std::unique_lock<std::mutex> lk(mtx, std::try_to_lock);
    if (!lk.owns_lock()) { memset(out, 0, frames * 4); return; }
    const float step0 = 22050.0f / (float)std::max(8000, plat::audioRate());
    std::vector<float> acc(frames * 2, 0.0f);
    for (int vi = 0; vi < 24; vi++) {
        Voice& v = voices[vi];
        if (!v.active) continue;
        const std::vector<int16_t>& d = data[v.snd];
        if (d.empty()) { v.active = false; continue; }
        float vol = v.vol * master;
        float rate = v.rate;
        if (vi == 0) {
            crowdVol += (crowdTarget - crowdVol) * std::min(1.0f, frames / 48000.0f * 1.5f);
            vol = crowdVol * master;
            rate = crowdRate;
        }
        float l = vol * std::min(1.0f, 1.0f - v.pan), r = vol * std::min(1.0f, 1.0f + v.pan);
        double step = step0 * rate;
        size_t n = d.size();
        for (int f = 0; f < frames; f++) {
            size_t i0 = (size_t)v.pos;
            if (i0 + 1 >= n) {
                if (v.loop) { v.pos = std::fmod(v.pos, (double)(n - 1)); i0 = (size_t)v.pos; }
                else { v.active = false; break; }
            }
            float a = (float)(v.pos - i0);
            float s = (d[i0] * (1 - a) + d[i0 + 1] * a) / 32768.0f;
            acc[f * 2] += s * l; acc[f * 2 + 1] += s * r;
            v.pos += step;
        }
    }
    for (int i = 0; i < frames * 2; i++) {
        float x = acc[i];
        x = x / (1.0f + std::fabs(x) * 0.35f);  // yumuşak sınırlayıcı
        out[i] = (int16_t)clampf(x * 32767.0f, -32767, 32767);
    }
}
