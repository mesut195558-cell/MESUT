// Masaüstü test düzeneği: Mesa EGL (ekransız) + GLES 3, oyun kodunu çalıştırıp PNG kaydeder.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include "../gfx/gfx.h"
#include "platform.h"
#include <chrono>
#include <fstream>
#include <map>
#include <thread>
#include <sys/stat.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../../third_party/stb_image_write.h"

void logMsg(const char* fmt, ...) {
    va_list ap; va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

static std::string gAssetDir = "assets", gStorage = "/tmp/saha_store", gMockDir = "tests/mock";

namespace plat {
bool readFile(const std::string& path, std::vector<uint8_t>& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}
bool writeFile(const std::string& path, const void* data, size_t n) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f.write((const char*)data, n);
    return (bool)f;
}
bool readAsset(const std::string& name, std::vector<uint8_t>& out) { return readFile(gAssetDir + "/" + name, out); }
std::string storageDir() { mkdir(gStorage.c_str(), 0755); return gStorage; }

// Sahte HTTP: URL -> tests/mock altındaki dosya (yol ve sorgu dosya adına çevrilir)
struct Req { int status; std::vector<uint8_t> body; double readyAt; };
static std::map<int, Req> reqs;
static int nextId = 1;
int httpGet(const std::string& url, const Headers&) {
    std::string key = url;
    size_t p = key.find("://");
    if (p != std::string::npos) key = key.substr(p + 3);
    // anahtar parametresini at
    for (const char* k : {"apikey=", "ApiKey="}) {
        size_t a = key.find(k);
        if (a != std::string::npos) {
            size_t e = key.find('&', a);
            key.erase(a, e == std::string::npos ? std::string::npos : e - a + 1);
        }
    }
    while (!key.empty() && (key.back() == '&' || key.back() == '?')) key.pop_back();
    for (char& c : key) if (c == '/' || c == '?' || c == '&' || c == '=' || c == ':') c = '_';
    Req r;
    r.readyAt = timeSec() + 0.05;
    if (readFile(gMockDir + "/" + key, r.body)) r.status = 200;
    else { r.status = 404; LOGI("mock yok: %s", key.c_str()); }
    int id = nextId++;
    reqs[id] = r;
    return id;
}
bool httpPoll(int id, int& status, std::vector<uint8_t>& body) {
    auto it = reqs.find(id);
    if (it == reqs.end()) { status = -1; return true; }
    if (timeSec() < it->second.readyAt) return false;
    status = it->second.status;
    body.swap(it->second.body);
    reqs.erase(it);
    return true;
}
double timeSec() {
    using namespace std::chrono;
    static auto t0 = steady_clock::now();
    return duration<double>(steady_clock::now() - t0).count();
}
void audioStart(AudioFill, void*) {}
void audioPause(bool) {}
int audioRate() { return 48000; }
void vibrate(int) {}
void requestQuit() {}
void safeInsets(int& l, int& t, int& r, int& b) { l = 0; t = 0; r = 0; b = 0; }
}  // namespace plat

// ---- EGL ----
static EGLDisplay gDpy;
static bool initEGL() {
    auto getPD = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    gDpy = getPD ? getPD(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr) : EGL_NO_DISPLAY;
    EGLint ma, mi;
    if (!eglInitialize(gDpy, &ma, &mi)) return false;
    eglBindAPI(EGL_OPENGL_ES_API);
    EGLint xa[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 0, EGL_NONE};
    EGLContext x = eglCreateContext(gDpy, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, xa);
    if (!x) return false;
    eglMakeCurrent(gDpy, EGL_NO_SURFACE, EGL_NO_SURFACE, x);
    return true;
}

// Ekran görüntüsü: MSAA hedefini çözüp PNG'ye yazar
struct Offscreen {
    gfx::RenderTarget msaa, resolve;
    int w, h;
    void create(int w_, int h_) { w = w_; h = h_; msaa.create(w, h, 4, false); resolve.create(w, h, 0, false); }
    void bind() { glBindFramebuffer(GL_FRAMEBUFFER, msaa.fbo); }
    void save(const std::string& path) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, msaa.fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, resolve.fbo);
        glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, resolve.fbo);
        std::vector<uint8_t> px(w * h * 4), fl(w * h * 4);
        glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        for (int y = 0; y < h; y++) memcpy(&fl[y * w * 4], &px[(h - 1 - y) * w * 4], w * 4);
        stbi_write_png(path.c_str(), w, h, 4, fl.data(), w * 4);
    }
};

// Test sahneleri ayrı dosyada (tests/desktop_tests.cpp)
int runDesktopTests(int argc, char** argv, Offscreen* (*makeOff)(int, int));

static Offscreen* makeOff(int w, int h) { auto* o = new Offscreen(); o->create(w, h); return o; }
void offBind(Offscreen* o) { o->bind(); }
void offSave(Offscreen* o, const std::string& p) { o->save(p); }

int main(int argc, char** argv) {
    if (const char* a = getenv("SAHA_ASSETS")) gAssetDir = a;
    if (const char* m = getenv("SAHA_MOCK")) gMockDir = m;
    if (!initEGL()) { LOGI("EGL başlatılamadı"); return 1; }
    return runDesktopTests(argc, argv, makeOff);
}
