#pragma once
#include "gfx.h"

// Sahne ara görüntüsü: 3D dünya ayarlanabilir çözünürlükte (MSAA) bir dokuya çizilir,
// sonra ekrana büyütülerek parlama (bloom), keskinleştirme, vinyet ve renk düzeltmesiyle aktarılır.
// Arayüz bunun üstüne ekranın kendi çözünürlüğünde çizilir.
struct PostParams {
    float bloom = 0.22f;      // 0 kapalı
    float sharpen = 0.0f;     // büyütmede netlik
    float vignette = 0.22f;
    float saturation = 1.08f;
    float contrast = 1.05f;
};

class ScenePipeline {
public:
    bool init();
    void disable() { failed = true; }
    // sahne hedefini hazırla ve bağla (boyut değiştiyse yeniden kurar); false: doğrudan ekrana çiz
    bool begin(int sw, int sh, int samples);
    // sahneyi çöz, parlamayı hesapla, hedef çerçeve tamponuna (W×H) birleştir
    void end(GLuint target, int W, int H, const PostParams& p);
    int sw = 0, sh = 0;
    bool msrtt = false;   // EXT_multisampled_render_to_texture (mobilde bant genişliği dostu MSAA)
private:
    bool ready = false, failed = false;
    int samples = 0;
    GLuint fbo = 0, tex = 0, depthRb = 0;          // çözülmüş sahne dokusu
    GLuint msFbo = 0, msColor = 0, msDepth = 0;     // MSRTT yoksa: MSAA tamponları
    GLuint bFbo[2] = {0, 0}, bTex[2] = {0, 0}; int bw = 0, bh = 0;
    gfx::Shader sBright, sBlur, sComp;
    GLuint vao = 0, vbo = 0;
    bool safe = false;   // emülatör: uzantı ve geçersizleştirme yok
    void destroy();
    bool build(int w, int h, int samples);
};
