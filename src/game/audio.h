// Ses karıştırıcı: seyirci uğultusu (yoğunluğa göre), düdük, vuruş, ağ, direk
#pragma once
#include "../core/common.h"
#include <mutex>

enum Snd { SND_CROWD, SND_ROAR, SND_OOH, SND_APPLAUSE, SND_WHISTLE_S, SND_WHISTLE_L, SND_WHISTLE_END, SND_KICK_S, SND_KICK_H,
           SND_BOUNCE, SND_NET, SND_POST, SND_COUNT };

class Audio {
public:
    bool init();
    void play(Snd s, float vol = 1.0f, float pitch = 1.0f, float pan = 0.0f);
    void setCrowd(float level, float excite);   // 0..1
    void stopAll();
    bool enabled = true;
    float master = 0.9f;
    static void fill(int16_t* out, int frames, void* user);
private:
    struct Voice { int snd; double pos; float rate, vol, pan; bool loop; bool active; };
    std::vector<int16_t> data[SND_COUNT];
    Voice voices[24];
    std::mutex mtx;
    float crowdVol = 0.0f, crowdTarget = 0.0f, crowdRate = 1.0f;
    void mix(int16_t* out, int frames);
};
