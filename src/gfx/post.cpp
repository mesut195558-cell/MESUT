#include "post.h"
#include <EGL/egl.h>
#include <cstring>
#include <algorithm>

using namespace gfx;

// GL_EXT_multisampled_render_to_texture
typedef void (*PFN_FBTex2DMS)(GLenum, GLenum, GLenum, GLuint, GLint, GLsizei);
typedef void (*PFN_RBStorageMS)(GLenum, GLsizei, GLenum, GLsizei, GLsizei);
static PFN_FBTex2DMS pFbTexMS = nullptr;
static PFN_RBStorageMS pRbMS = nullptr;

static const char* VS_FULL = R"(#version 300 es
layout(location=0) in vec2 aPos;
out highp vec2 vUV;
void main(){ vUV=aPos*0.5+0.5; gl_Position=vec4(aPos,0.0,1.0); }
)";

// Parlak bölgeleri çeyrek çözünürlüğe indir (4 bilinear örnek = 4x4 texel ortalaması)
static const char* FS_BRIGHT = R"(#version 300 es
precision mediump float;
in highp vec2 vUV; uniform sampler2D uTex; uniform highp vec2 uTexel; out vec4 o;
void main(){
  vec3 c=texture(uTex,vUV+uTexel*vec2(-1.0,-1.0)).rgb+texture(uTex,vUV+uTexel*vec2(1.0,-1.0)).rgb
        +texture(uTex,vUV+uTexel*vec2(-1.0,1.0)).rgb+texture(uTex,vUV+uTexel*vec2(1.0,1.0)).rgb;
  c*=0.25;
  float l=max(max(c.r,c.g),c.b);
  o=vec4(c*smoothstep(0.62,0.95,l),1.0);
}
)";

// 9 dokunuşlu Gauss (5 bilinear örnek)
static const char* FS_BLUR = R"(#version 300 es
precision mediump float;
in highp vec2 vUV; uniform sampler2D uTex; uniform highp vec2 uDir; out vec4 o;
void main(){
  vec3 c=texture(uTex,vUV).rgb*0.2270270;
  c+=(texture(uTex,vUV+uDir*1.3846154).rgb+texture(uTex,vUV-uDir*1.3846154).rgb)*0.3162162;
  c+=(texture(uTex,vUV+uDir*3.2307692).rgb+texture(uTex,vUV-uDir*3.2307692).rgb)*0.0702703;
  o=vec4(c,1.0);
}
)";

static const char* FS_COMP = R"(#version 300 es
precision mediump float;
in highp vec2 vUV; uniform sampler2D uTex; uniform sampler2D uBloom; uniform highp vec2 uTexel;
uniform float uBloomAmt, uSharp, uVig, uSat, uCon; out vec4 o;
void main(){
  vec3 c=texture(uTex,vUV).rgb;
  if(uSharp>0.0){
    vec3 n=texture(uTex,vUV+vec2(uTexel.x,0.0)).rgb+texture(uTex,vUV-vec2(uTexel.x,0.0)).rgb
          +texture(uTex,vUV+vec2(0.0,uTexel.y)).rgb+texture(uTex,vUV-vec2(0.0,uTexel.y)).rgb;
    c=clamp(c+(c-n*0.25)*uSharp,0.0,1.0);
  }
  if(uBloomAmt>0.0){ vec3 b=texture(uBloom,vUV).rgb; c=c+b*uBloomAmt*(1.0-c*0.5); }
  float l=dot(c,vec3(0.299,0.587,0.114));
  c=mix(vec3(l),c,uSat);
  c=clamp((c-0.5)*uCon+0.5,0.0,1.0);
  vec2 d=vUV-0.5; c*=1.0-uVig*smoothstep(0.18,0.75,dot(d,d)*2.2);
  o=vec4(c,1.0);
}
)";

bool ScenePipeline::init() {
    const char* ext = (const char*)glGetString(GL_EXTENSIONS);
    const char* rend = (const char*)glGetString(GL_RENDERER);
    // emülatörün GL çeviricisi bazı uzantılarda çöküyor: orada en temel yol
    safe = rend && (strstr(rend, "Emulator") || strstr(rend, "SwiftShader") || strstr(rend, "Translator"));
    if (!safe && ext && strstr(ext, "GL_EXT_multisampled_render_to_texture")) {
        pFbTexMS = (PFN_FBTex2DMS)eglGetProcAddress("glFramebufferTexture2DMultisampleEXT");
        pRbMS = (PFN_RBStorageMS)eglGetProcAddress("glRenderbufferStorageMultisampleEXT");
        msrtt = pFbTexMS && pRbMS;
    }
    bool ok = sBright.build("post_parlak", VS_FULL, FS_BRIGHT) && sBlur.build("post_bulanik", VS_FULL, FS_BLUR) && sComp.build("post_birlestir", VS_FULL, FS_COMP);
    // tam ekran üçgeni (öznitelikli: her sürücüde güvenli)
    const float tri[6] = {-1, -1, 3, -1, -1, 3};
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof tri, tri, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, nullptr);
    glBindVertexArray(0);
    LOGI("sahne hattı: %s, MSRTT %s%s", ok ? "hazır" : "HATA", msrtt ? "var" : "yok", safe ? ", güvenli kip" : "");
    failed = !ok;
    return ok;
}

void ScenePipeline::destroy() {
    GLuint fbs[] = {fbo, msFbo, bFbo[0], bFbo[1]};
    for (GLuint f : fbs) if (f) glDeleteFramebuffers(1, &f);
    GLuint texs[] = {tex, bTex[0], bTex[1]};
    for (GLuint t : texs) if (t) glDeleteTextures(1, &t);
    GLuint rbs[] = {depthRb, msColor, msDepth};
    for (GLuint r : rbs) if (r) glDeleteRenderbuffers(1, &r);
    fbo = tex = depthRb = msFbo = msColor = msDepth = 0;
    bFbo[0] = bFbo[1] = bTex[0] = bTex[1] = 0;
    ready = false;
}

static GLuint colorTex(int w, int h) {
    GLuint t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

bool ScenePipeline::build(int w, int h, int smp) {
    destroy();
    sw = w; sh = h; samples = smp;
    tex = colorTex(w, h);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    if (msrtt && smp > 0) {
        pFbTexMS(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0, smp);
        glGenRenderbuffers(1, &depthRb);
        glBindRenderbuffer(GL_RENDERBUFFER, depthRb);
        pRbMS(GL_RENDERBUFFER, smp, GL_DEPTH24_STENCIL8, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depthRb);
    } else {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
        if (smp > 0) {
            glGenFramebuffers(1, &msFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, msFbo);
            glGenRenderbuffers(1, &msColor);
            glBindRenderbuffer(GL_RENDERBUFFER, msColor);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER, smp, GL_RGBA8, w, h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, msColor);
            glGenRenderbuffers(1, &msDepth);
            glBindRenderbuffer(GL_RENDERBUFFER, msDepth);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER, smp, GL_DEPTH24_STENCIL8, w, h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, msDepth);
        } else {
            glGenRenderbuffers(1, &depthRb);
            glBindRenderbuffer(GL_RENDERBUFFER, depthRb);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depthRb);
        }
    }
    bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (msFbo) { glBindFramebuffer(GL_FRAMEBUFFER, fbo); ok = ok && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE; }
    // parlama tamponları (çeyrek çözünürlük)
    bw = std::max(1, w / 4); bh = std::max(1, h / 4);
    for (int i = 0; i < 2; i++) {
        bTex[i] = colorTex(bw, bh);
        glGenFramebuffers(1, &bFbo[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, bFbo[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bTex[i], 0);
        ok = ok && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    if (!ok) { LOGI("sahne hedefi kurulamadı %dx%d", w, h); destroy(); failed = true; return false; }
    ready = true;
    LOGI("sahne hedefi %dx%d MSAA %d (%s)", w, h, smp, msrtt ? "MSRTT" : (smp > 0 ? "çözümleme" : "yok"));
    return true;
}

bool ScenePipeline::begin(int w, int h, int smp) {
    // emülatörün GL çeviricisi maçta ara tampon + şablon (stencil) kullanımında çöküyor: orada doğrudan ekrana çiz
    if (failed || safe) return false;
    if (!ready || w != sw || h != sh || smp != samples) {
        if (!build(w, h, smp) && smp > 0) { failed = false; if (!build(w, h, 0)) return false; }
        if (!ready) return false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo ? msFbo : fbo);
    glViewport(0, 0, sw, sh);
    return true;
}

void ScenePipeline::end(GLuint target, int W, int H, const PostParams& p) {
    const GLenum dsAtt[] = {GL_DEPTH_STENCIL_ATTACHMENT};
    if (msFbo) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
        glBlitFramebuffer(0, 0, sw, sh, 0, 0, sw, sh, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo);
        const GLenum all[] = {GL_COLOR_ATTACHMENT0, GL_DEPTH_STENCIL_ATTACHMENT};
        if (!safe) glInvalidateFramebuffer(GL_READ_FRAMEBUFFER, 2, all);
    } else if (!safe) {
        glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, dsAtt);
    }
    glDisable(GL_DEPTH_TEST); glDisable(GL_STENCIL_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
    glBindVertexArray(vao);
    glActiveTexture(GL_TEXTURE0);
    bool bloom = p.bloom > 0.001f;
    if (bloom) {
        glViewport(0, 0, bw, bh);
        glBindFramebuffer(GL_FRAMEBUFFER, bFbo[0]);
        sBright.use(); sBright.set("uTex", 0); sBright.set("uTexel", vec2(1.0f / sw, 1.0f / sh));
        glBindTexture(GL_TEXTURE_2D, tex);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        sBlur.use(); sBlur.set("uTex", 0);
        for (int pass = 0; pass < 2; pass++) {
            glBindFramebuffer(GL_FRAMEBUFFER, bFbo[1]);
            sBlur.set("uDir", vec2((1.5f + pass) / bw, 0));
            glBindTexture(GL_TEXTURE_2D, bTex[0]);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glBindFramebuffer(GL_FRAMEBUFFER, bFbo[0]);
            sBlur.set("uDir", vec2(0, (1.5f + pass) / bh));
            glBindTexture(GL_TEXTURE_2D, bTex[1]);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, target);
    glViewport(0, 0, W, H);
    sComp.use();
    sComp.set("uTex", 0); sComp.set("uBloom", 1);
    sComp.set("uTexel", vec2(1.0f / sw, 1.0f / sh));
    sComp.set("uBloomAmt", bloom ? p.bloom : 0.0f);
    sComp.set("uSharp", p.sharpen); sComp.set("uVig", p.vignette);
    sComp.set("uSat", p.saturation); sComp.set("uCon", p.contrast);
    glBindTexture(GL_TEXTURE_2D, tex);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bTex[0]);
    glActiveTexture(GL_TEXTURE0);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}
