// Android platform katmanı: NativeActivity (Java kodu yok), EGL/GLES3, dokunma + klavye + oyun kolu,
// AAudio, JNI üzerinden HttpURLConnection, titreşim, tam ekran ve çentik boşlukları.
#include <android_native_app_glue.h>
#include <android/log.h>
#include <android/asset_manager.h>
#include <android/input.h>
#include <android/keycodes.h>
#include <android/window.h>
#include <android/native_window.h>
#include <dlfcn.h>
#include <aaudio/AAudio.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <jni.h>
#include <sys/stat.h>
#include <sys/system_properties.h>
#include <time.h>
#include <unistd.h>
#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <thread>
#include <vector>
#include "platform.h"
#include "../game/app.h"

static android_app* gApp = nullptr;
static JavaVM* gVM = nullptr;
#ifdef __ANDROID__
#define ENVPP(e) (&(e))
#define NATIVE_WIN(w) (w)
#else  // yalnız masaüstü sözdizimi denetimi için (JDK jni.h / X11 eglplatform)
#define ENVPP(e) ((void**)&(e))
#define NATIVE_WIN(w) ((EGLNativeWindowType)(w))
#endif
static std::atomic<int> gInsetL{0}, gInsetR{0};
static float gTouchScale = 1.0f;   // ekran pikseli -> çizim yüzeyi pikseli
static bool gMainAttached = false;

void logMsg(const char* fmt, ...) {
    va_list ap; va_start(ap, fmt);
    __android_log_vprint(ANDROID_LOG_INFO, "Saha", fmt, ap);
    va_end(ap);
}

// ---------------- JNI yardımcıları ----------------
// yalnız oyun (android_main) iş parçacığından çağrılır
static JNIEnv* threadEnv() {
    JNIEnv* env = nullptr;
    if (gVM->GetEnv((void**)&env, JNI_VERSION_1_6) == JNI_OK) return env;
    gVM->AttachCurrentThread(ENVPP(env), nullptr);
    gMainAttached = true;
    return env;
}
static bool jniFail(JNIEnv* env) {
    if (env->ExceptionCheck()) { env->ExceptionClear(); return true; }
    return false;
}

// ---------------- HTTP (arka plan iş parçacığı) ----------------
namespace {
struct HttpJob { int id; std::string url; plat::Headers headers; };
struct HttpRes { int status; std::vector<uint8_t> body; };
std::mutex hMtx;
std::condition_variable hCv;
std::deque<HttpJob> hQueue;
std::map<int, HttpRes> hDone;
std::atomic<int> hNext{1};
std::vector<std::thread> hThreads;   // birkaç paralel istek: yavaş bir logo veri isteklerini bekletmesin
bool hRunning = false;

HttpRes doRequest(JNIEnv* env, const HttpJob& j) {
    HttpRes r{-1, {}};
    env->PushLocalFrame(64);
    jclass cURL = env->FindClass("java/net/URL");
    jclass cConn = env->FindClass("java/net/HttpURLConnection");
    jclass cUC = env->FindClass("java/net/URLConnection");
    jclass cIS = env->FindClass("java/io/InputStream");
    if (jniFail(env) || !cURL || !cConn || !cUC || !cIS) { env->PopLocalFrame(nullptr); return r; }
    jmethodID urlInit = env->GetMethodID(cURL, "<init>", "(Ljava/lang/String;)V");
    jmethodID openConn = env->GetMethodID(cURL, "openConnection", "()Ljava/net/URLConnection;");
    jmethodID setProp = env->GetMethodID(cUC, "setRequestProperty", "(Ljava/lang/String;Ljava/lang/String;)V");
    jmethodID setCT = env->GetMethodID(cUC, "setConnectTimeout", "(I)V");
    jmethodID setRT = env->GetMethodID(cUC, "setReadTimeout", "(I)V");
    jmethodID getCode = env->GetMethodID(cConn, "getResponseCode", "()I");
    jmethodID getIn = env->GetMethodID(cUC, "getInputStream", "()Ljava/io/InputStream;");
    jmethodID getErr = env->GetMethodID(cConn, "getErrorStream", "()Ljava/io/InputStream;");
    jmethodID disc = env->GetMethodID(cConn, "disconnect", "()V");
    jmethodID rd = env->GetMethodID(cIS, "read", "([B)I");
    jmethodID cls = env->GetMethodID(cIS, "close", "()V");
    if (jniFail(env)) { env->PopLocalFrame(nullptr); return r; }
    jstring jurl = env->NewStringUTF(j.url.c_str());
    jobject url = env->NewObject(cURL, urlInit, jurl);
    if (jniFail(env) || !url) { env->PopLocalFrame(nullptr); return r; }
    jobject conn = env->CallObjectMethod(url, openConn);
    if (jniFail(env) || !conn) { env->PopLocalFrame(nullptr); return r; }
    env->CallVoidMethod(conn, setCT, 12000);
    env->CallVoidMethod(conn, setRT, 20000);
    env->CallVoidMethod(conn, setProp, env->NewStringUTF("User-Agent"), env->NewStringUTF("Saha3D/1.0 (Android)"));
    for (auto& h : j.headers) env->CallVoidMethod(conn, setProp, env->NewStringUTF(h.first.c_str()), env->NewStringUTF(h.second.c_str()));
    jniFail(env);
    int code = env->CallIntMethod(conn, getCode);
    if (jniFail(env)) { env->CallVoidMethod(conn, disc); jniFail(env); env->PopLocalFrame(nullptr); return r; }
    r.status = code;
    jobject in = env->CallObjectMethod(conn, code < 400 ? getIn : getErr);
    if (jniFail(env)) in = nullptr;
    if (in) {
        jbyteArray buf = env->NewByteArray(16384);
        while (true) {
            int n = env->CallIntMethod(in, rd, buf);
            if (jniFail(env) || n < 0) break;
            size_t old = r.body.size();
            r.body.resize(old + n);
            env->GetByteArrayRegion(buf, 0, n, (jbyte*)r.body.data() + old);
            if (r.body.size() > 12 * 1024 * 1024) break;  // güvenlik sınırı
        }
        env->CallVoidMethod(in, cls);
        jniFail(env);
    }
    env->CallVoidMethod(conn, disc);
    jniFail(env);
    env->PopLocalFrame(nullptr);
    return r;
}

void httpWorker() {
    JNIEnv* env = nullptr;
    gVM->AttachCurrentThread(ENVPP(env), nullptr);
    while (true) {
        HttpJob job;
        {
            std::unique_lock<std::mutex> lk(hMtx);
            hCv.wait(lk, [] { return !hQueue.empty() || !hRunning; });
            if (!hRunning) break;
            job = hQueue.front();
            hQueue.pop_front();
        }
        HttpRes res = doRequest(env, job);
        std::lock_guard<std::mutex> lk(hMtx);
        hDone[job.id] = std::move(res);
    }
    gVM->DetachCurrentThread();
}
}  // namespace

// ---------------- Ses (AAudio) ----------------
namespace {
AAudioStream* aStream = nullptr;
plat::AudioFill aFill = nullptr;
void* aUser = nullptr;
std::atomic<bool> aRestart{false};
std::atomic<int> aRate{48000};

aaudio_data_callback_result_t audioCb(AAudioStream*, void*, void* data, int32_t frames) {
    if (aFill) aFill((int16_t*)data, frames, aUser);
    else memset(data, 0, frames * 4);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}
void audioErr(AAudioStream*, void*, aaudio_result_t) { aRestart = true; }

void openAudio() {
    AAudioStreamBuilder* b = nullptr;
    if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setChannelCount(b, 2);
    AAudioStreamBuilder_setSampleRate(b, 48000);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setSharingMode(b, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setDataCallback(b, audioCb, nullptr);
    AAudioStreamBuilder_setErrorCallback(b, audioErr, nullptr);
    if (AAudioStreamBuilder_openStream(b, &aStream) == AAUDIO_OK) {
        aRate = AAudioStream_getSampleRate(aStream);
        if (AAudioStream_getChannelCount(aStream) != 2) LOGI("ses kanal sayısı %d", AAudioStream_getChannelCount(aStream));
        AAudioStream_requestStart(aStream);
    } else aStream = nullptr;
    AAudioStreamBuilder_delete(b);
}
void closeAudio() {
    if (aStream) { AAudioStream_requestStop(aStream); AAudioStream_close(aStream); aStream = nullptr; }
}
}  // namespace

// ---------------- plat:: ----------------
namespace plat {
bool readAsset(const std::string& name, std::vector<uint8_t>& out) {
    AAsset* a = AAssetManager_open(gApp->activity->assetManager, name.c_str(), AASSET_MODE_BUFFER);
    if (!a) return false;
    off_t n = AAsset_getLength(a);
    out.resize(n);
    int got = AAsset_read(a, out.data(), n);
    AAsset_close(a);
    return got == n;
}
std::string storageDir() {
    std::string d = gApp->activity->internalDataPath ? gApp->activity->internalDataPath : "/data/local/tmp";
    mkdir(d.c_str(), 0700);
    return d;
}
bool readFile(const std::string& path, std::vector<uint8_t>& out) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    out.resize(n > 0 ? n : 0);
    size_t got = n > 0 ? fread(out.data(), 1, n, f) : 0;
    fclose(f);
    return (long)got == n;
}
bool writeFile(const std::string& path, const void* data, size_t n) {
    std::string tmp = path + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, n, f) == n;
    fclose(f);
    return ok && rename(tmp.c_str(), path.c_str()) == 0;
}
int httpGet(const std::string& url, const Headers& headers) {
    int id = hNext++;
    std::lock_guard<std::mutex> lk(hMtx);
    hQueue.push_back({id, url, headers});
    hCv.notify_one();
    return id;
}
bool httpPoll(int id, int& status, std::vector<uint8_t>& body) {
    std::lock_guard<std::mutex> lk(hMtx);
    auto it = hDone.find(id);
    if (it == hDone.end()) return false;
    status = it->second.status;
    body.swap(it->second.body);
    hDone.erase(it);
    return true;
}
double timeSec() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}
void audioStart(AudioFill fill, void* user) { aFill = fill; aUser = user; if (!aStream) openAudio(); }
int audioRate() { return aRate; }
bool debugFlag(const char* name) {
    char v[PROP_VALUE_MAX] = {0};
    std::string k = std::string("debug.saha.") + name;
    return __system_property_get(k.c_str(), v) > 0 && v[0] == '1';
}
void audioPause(bool p) {
    if (!aStream) return;
    if (p) AAudioStream_requestPause(aStream); else AAudioStream_requestStart(aStream);
}
void vibrate(int ms) {
    JNIEnv* env = threadEnv();
    jobject act = gApp->activity->clazz;
    env->PushLocalFrame(16);
    jclass cAct = env->GetObjectClass(act);
    jmethodID gs = env->GetMethodID(cAct, "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;");
    jobject vib = gs ? env->CallObjectMethod(act, gs, env->NewStringUTF("vibrator")) : nullptr;
    if (!jniFail(env) && vib) {
        jclass cV = env->GetObjectClass(vib);
        jmethodID v = env->GetMethodID(cV, "vibrate", "(J)V");
        if (v) env->CallVoidMethod(vib, v, (jlong)ms);
        jniFail(env);
    }
    env->PopLocalFrame(nullptr);
}
void requestQuit() { ANativeActivity_finish(gApp->activity); }
void safeInsets(int& l, int& t, int& r, int& b) { l = (int)(gInsetL * gTouchScale); r = (int)(gInsetR * gTouchScale); t = 0; b = 0; }
}  // namespace plat

// ---------------- Tam ekran (UI iş parçacığında) ----------------
static void (*gOrigFocus)(ANativeActivity*, int) = nullptr;
static void applyImmersive(ANativeActivity* a) {
    JNIEnv* env = a->env;  // UI iş parçacığının ortamı
    env->PushLocalFrame(16);
    jclass cAct = env->GetObjectClass(a->clazz);
    jmethodID gw = env->GetMethodID(cAct, "getWindow", "()Landroid/view/Window;");
    jobject win = gw ? env->CallObjectMethod(a->clazz, gw) : nullptr;
    if (!jniFail(env) && win) {
        jclass cWin = env->GetObjectClass(win);
        jmethodID gd = env->GetMethodID(cWin, "getDecorView", "()Landroid/view/View;");
        jobject dv = gd ? env->CallObjectMethod(win, gd) : nullptr;
        if (!jniFail(env) && dv) {
            jclass cView = env->GetObjectClass(dv);
            jmethodID ssv = env->GetMethodID(cView, "setSystemUiVisibility", "(I)V");
            // LAYOUT_STABLE | LAYOUT_HIDE_NAVIGATION | LAYOUT_FULLSCREEN | HIDE_NAVIGATION | FULLSCREEN | IMMERSIVE_STICKY
            if (ssv) env->CallVoidMethod(dv, ssv, 0x100 | 0x200 | 0x400 | 0x2 | 0x4 | 0x1000);
            jniFail(env);
            // çentik güvenli boşlukları (API 28+)
            jmethodID gri = env->GetMethodID(cView, "getRootWindowInsets", "()Landroid/view/WindowInsets;");
            jniFail(env);
            jobject ins = gri ? env->CallObjectMethod(dv, gri) : nullptr;
            if (!jniFail(env) && ins) {
                jclass cIns = env->GetObjectClass(ins);
                jmethodID gdc = env->GetMethodID(cIns, "getDisplayCutout", "()Landroid/view/DisplayCutout;");
                jniFail(env);
                jobject dc = gdc ? env->CallObjectMethod(ins, gdc) : nullptr;
                if (!jniFail(env) && dc) {
                    jclass cDC = env->GetObjectClass(dc);
                    jmethodID gl = env->GetMethodID(cDC, "getSafeInsetLeft", "()I");
                    jmethodID gr = env->GetMethodID(cDC, "getSafeInsetRight", "()I");
                    if (gl && gr) { gInsetL = env->CallIntMethod(dc, gl); gInsetR = env->CallIntMethod(dc, gr); }
                    jniFail(env);
                }
            }
        }
    }
    env->PopLocalFrame(nullptr);
}
static void onFocus(ANativeActivity* a, int hasFocus) {
    if (gOrigFocus) gOrigFocus(a, hasFocus);
    if (hasFocus) applyImmersive(a);
}

// ---------------- EGL ----------------
namespace {
EGLDisplay eDpy = EGL_NO_DISPLAY;
EGLSurface eSurf = EGL_NO_SURFACE;
EGLContext eCtx = EGL_NO_CONTEXT;
EGLConfig eCfg = nullptr;
int sw = 0, sh = 0;
App* gGame = nullptr;
bool animating = false;

bool initDisplay() {
    if (eDpy == EGL_NO_DISPLAY) {
        eDpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        eglInitialize(eDpy, nullptr, nullptr);
        const EGLint msaa[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
                               EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_SAMPLE_BUFFERS, 1, EGL_SAMPLES, 4, EGL_NONE};
        const EGLint plain[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
                                EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_NONE};
        EGLint n = 0;
        // 3D sahne kendi MSAA hedefine çizilir; ekran tamponu tek örnekli olabilir (bant genişliği tasarrufu)
        if (!eglChooseConfig(eDpy, plain, &eCfg, 1, &n) || n == 0) {
            eglChooseConfig(eDpy, msaa, &eCfg, 1, &n);
            LOGI("düz yapılandırma yok, MSAA'lı denendi");
        }
        if (n == 0) { LOGI("EGL yapılandırması bulunamadı"); return false; }
    }
    if (eCtx == EGL_NO_CONTEXT) {
        const EGLint ca[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
        eCtx = eglCreateContext(eDpy, eCfg, EGL_NO_CONTEXT, ca);
        if (eCtx == EGL_NO_CONTEXT) { LOGI("GLES3 bağlamı oluşturulamadı"); return false; }
    }
    {
        // Yüksek çözünürlüklü ekranlarda çizim yüzeyini en fazla 1080 satıra indir (bileştirici büyütür):
        // dolum maliyeti düşer, ısınma azalır; dokunma koordinatları buna göre ölçeklenir.
        ANativeWindow* win = gApp->window;
        ANativeWindow_setBuffersGeometry(win, 0, 0, 0);
        int nw = ANativeWindow_getWidth(win), nh = ANativeWindow_getHeight(win);
        int shortSide = std::min(nw, nh);
        int maxH = 1080;   // test için: adb shell setprop debug.saha.maxh 540
        char prop[PROP_VALUE_MAX] = {0};
        if (__system_property_get("debug.saha.maxh", prop) > 0 && atoi(prop) >= 240) maxH = atoi(prop);
        float sc = shortSide > maxH ? (float)maxH / shortSide : 1.0f;
        int bw = (int)(nw * sc + 0.5f), bh = (int)(nh * sc + 0.5f);
        if (sc < 1.0f) ANativeWindow_setBuffersGeometry(win, bw, bh, 0);
        gTouchScale = nw > 0 ? (float)(sc < 1.0f ? bw : nw) / nw : 1.0f;
        // sabit 60 Hz simülasyon: 120 Hz ekranı 60 Hz'e çek (API 30+, yoksa sessizce geç)
        typedef int32_t (*SetFR)(ANativeWindow*, float, int8_t);
        static SetFR setFR = (SetFR)dlsym(RTLD_DEFAULT, "ANativeWindow_setFrameRate");
        if (setFR) setFR(win, 60.0f, 0);
        LOGI("pencere %dx%d -> yüzey %dx%d", nw, nh, bw, bh);
    }
    eSurf = eglCreateWindowSurface(eDpy, eCfg, NATIVE_WIN(gApp->window), nullptr);
    if (eSurf == EGL_NO_SURFACE) return false;
    if (!eglMakeCurrent(eDpy, eSurf, eSurf, eCtx)) {
        if (eglGetError() == EGL_CONTEXT_LOST) {
            // bağlam kaybı: oyunu baştan kur
            eglDestroyContext(eDpy, eCtx);
            eCtx = EGL_NO_CONTEXT;
            delete gGame; gGame = nullptr;
            return initDisplay();
        }
        return false;
    }
    eglSwapInterval(eDpy, 1);
    eglQuerySurface(eDpy, eSurf, EGL_WIDTH, &sw);
    eglQuerySurface(eDpy, eSurf, EGL_HEIGHT, &sh);
    if (!gGame) {
        LOGI("GL: %s / %s", (const char*)glGetString(GL_RENDERER), (const char*)glGetString(GL_VERSION));
        gGame = new App();
        if (!gGame->init()) LOGI("oyun başlatılamadı");
    }
    gGame->resize(sw, sh);
    return true;
}

void termSurface() {
    if (eDpy != EGL_NO_DISPLAY) {
        eglMakeCurrent(eDpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (eSurf != EGL_NO_SURFACE) eglDestroySurface(eDpy, eSurf);
    }
    eSurf = EGL_NO_SURFACE;
}

Key mapKey(int32_t k) {
    switch (k) {
    case AKEYCODE_DPAD_LEFT: return KEY_LEFT;
    case AKEYCODE_DPAD_RIGHT: return KEY_RIGHT;
    case AKEYCODE_DPAD_UP: return KEY_UP;
    case AKEYCODE_DPAD_DOWN: return KEY_DOWN;
    case AKEYCODE_W: return KEY_W;
    case AKEYCODE_A: return KEY_A;
    case AKEYCODE_S: return KEY_S;
    case AKEYCODE_D: return KEY_D;
    case AKEYCODE_Q: return KEY_Q;
    case AKEYCODE_E: return KEY_E;
    case AKEYCODE_Z: return KEY_Z;
    case AKEYCODE_X: return KEY_X;
    case AKEYCODE_SPACE: return KEY_SPACE;
    case AKEYCODE_SHIFT_LEFT: case AKEYCODE_SHIFT_RIGHT: return KEY_SHIFT;
    case AKEYCODE_ENTER: case AKEYCODE_NUMPAD_ENTER: case AKEYCODE_DPAD_CENTER: return KEY_ENTER;
    case AKEYCODE_ESCAPE: return KEY_ESC;
    case AKEYCODE_P: return KEY_P;
    case AKEYCODE_BUTTON_A: return PAD_A;
    case AKEYCODE_BUTTON_B: return PAD_B;
    case AKEYCODE_BUTTON_X: return PAD_X;
    case AKEYCODE_BUTTON_Y: return PAD_Y;
    case AKEYCODE_BUTTON_L1: return PAD_LB;
    case AKEYCODE_BUTTON_R1: return PAD_RB;
    case AKEYCODE_BUTTON_L2: return PAD_LT;
    case AKEYCODE_BUTTON_R2: return PAD_RT;
    case AKEYCODE_BUTTON_START: return PAD_START;
    case AKEYCODE_BUTTON_SELECT: return PAD_SELECT;
    default: return KEY_NONE;
    }
}

int32_t onInput(android_app* app, AInputEvent* e) {
    if (!gGame || !gGame->ready) return 0;
    int32_t type = AInputEvent_getType(e);
    int32_t src = AInputEvent_getSource(e);
    if (type == AINPUT_EVENT_TYPE_MOTION) {
        if ((src & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK || (src & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD) {
            float lx = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_X, 0), ly = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_Y, 0);
            float rx = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_Z, 0), ry = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_RZ, 0);
            float lt = std::max(AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_LTRIGGER, 0), AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_BRAKE, 0));
            float rt = std::max(AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_RTRIGGER, 0), AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_GAS, 0));
            float hx = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_HAT_X, 0), hy = AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_HAT_Y, 0);
            gGame->axes(lx, ly, rx, ry, lt, rt);
            gGame->key(KEY_LEFT, hx < -0.5f); gGame->key(KEY_RIGHT, hx > 0.5f);
            gGame->key(KEY_UP, hy < -0.5f); gGame->key(KEY_DOWN, hy > 0.5f);
            return 1;
        }
        int32_t action = AMotionEvent_getAction(e);
        int32_t masked = action & AMOTION_EVENT_ACTION_MASK;
        size_t pi = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
        size_t count = AMotionEvent_getPointerCount(e);
        switch (masked) {
        case AMOTION_EVENT_ACTION_DOWN:
        case AMOTION_EVENT_ACTION_POINTER_DOWN:
            gGame->pointer(AMotionEvent_getPointerId(e, pi), 0, AMotionEvent_getX(e, pi) * gTouchScale, AMotionEvent_getY(e, pi) * gTouchScale);
            break;
        case AMOTION_EVENT_ACTION_MOVE:
            for (size_t i = 0; i < count; i++) gGame->pointer(AMotionEvent_getPointerId(e, i), 1, AMotionEvent_getX(e, i) * gTouchScale, AMotionEvent_getY(e, i) * gTouchScale);
            break;
        case AMOTION_EVENT_ACTION_UP:
        case AMOTION_EVENT_ACTION_POINTER_UP:
            gGame->pointer(AMotionEvent_getPointerId(e, pi), 2, AMotionEvent_getX(e, pi) * gTouchScale, AMotionEvent_getY(e, pi) * gTouchScale);
            break;
        case AMOTION_EVENT_ACTION_CANCEL:
            for (size_t i = 0; i < count; i++) gGame->pointer(AMotionEvent_getPointerId(e, i), 2, AMotionEvent_getX(e, i) * gTouchScale, AMotionEvent_getY(e, i) * gTouchScale);
            break;
        }
        return 1;
    }
    if (type == AINPUT_EVENT_TYPE_KEY) {
        int32_t code = AKeyEvent_getKeyCode(e);
        int32_t act = AKeyEvent_getAction(e);
        if (code == AKEYCODE_BACK) {
            if (act == AKEY_EVENT_ACTION_UP && !gGame->back()) ANativeActivity_finish(app->activity);
            return 1;
        }
        if (code == AKEYCODE_VOLUME_UP || code == AKEYCODE_VOLUME_DOWN || code == AKEYCODE_VOLUME_MUTE) return 0;
        Key k = mapKey(code);
        if (k != KEY_NONE) {
            if (act == AKEY_EVENT_ACTION_DOWN) gGame->key(k, true);
            else if (act == AKEY_EVENT_ACTION_UP) gGame->key(k, false);
            return 1;
        }
    }
    return 0;
}

void onCmd(android_app* app, int32_t cmd) {
    switch (cmd) {
    case APP_CMD_INIT_WINDOW:
        if (app->window && initDisplay()) animating = true;
        break;
    case APP_CMD_TERM_WINDOW:
        animating = false;
        termSurface();
        break;
    case APP_CMD_GAINED_FOCUS:
        animating = eSurf != EGL_NO_SURFACE;
        plat::audioPause(false);
        if (gGame) gGame->resume();
        break;
    case APP_CMD_LOST_FOCUS:
    case APP_CMD_PAUSE:
        if (gGame) gGame->pause();
        plat::audioPause(true);
        break;
    case APP_CMD_RESUME:
        plat::audioPause(false);
        break;
    case APP_CMD_CONFIG_CHANGED:
    case APP_CMD_WINDOW_RESIZED:
        if (eSurf != EGL_NO_SURFACE && app->window) {
            termSurface();
            animating = initDisplay();
        }
        break;
    case APP_CMD_DESTROY:
        animating = false;
        break;
    }
}
}  // namespace

void android_main(android_app* app) {
    gApp = app;
    gVM = app->activity->vm;
    app->onAppCmd = onCmd;
    app->onInputEvent = onInput;
    ANativeActivity_setWindowFlags(app->activity, AWINDOW_FLAG_KEEP_SCREEN_ON | AWINDOW_FLAG_FULLSCREEN, 0);
    gOrigFocus = app->activity->callbacks->onWindowFocusChanged;
    app->activity->callbacks->onWindowFocusChanged = onFocus;
    hRunning = true;
    for (int i = 0; i < 4; i++) hThreads.emplace_back(httpWorker);
    while (true) {
        int events = 0;
        android_poll_source* source = nullptr;
        int ident;
        while ((ident = ALooper_pollOnce(animating ? 0 : -1, nullptr, &events, (void**)&source)) >= 0 || ident == ALOOPER_POLL_CALLBACK) {
            if (source) source->process(app, source);
            source = nullptr;
            if (app->destroyRequested) {
                {
                    std::lock_guard<std::mutex> lk(hMtx);
                    hRunning = false;
                }
                hCv.notify_all();
                for (auto& t : hThreads) if (t.joinable()) t.join();
                hThreads.clear();
                closeAudio();
                termSurface();
                if (eCtx != EGL_NO_CONTEXT) { eglDestroyContext(eDpy, eCtx); eCtx = EGL_NO_CONTEXT; }
                delete gGame; gGame = nullptr;
                if (eDpy != EGL_NO_DISPLAY) { eglTerminate(eDpy); eDpy = EGL_NO_DISPLAY; }
                if (gMainAttached) { gVM->DetachCurrentThread(); gMainAttached = false; }
                return;
            }
        }
        if (aRestart.exchange(false)) { closeAudio(); openAudio(); }
        if (animating && gGame && eSurf != EGL_NO_SURFACE) {
            EGLint w = 0, h = 0;
            eglQuerySurface(eDpy, eSurf, EGL_WIDTH, &w);
            eglQuerySurface(eDpy, eSurf, EGL_HEIGHT, &h);
            if (w != sw || h != sh) { sw = w; sh = h; gGame->resize(sw, sh); }
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            double now = plat::timeSec();
            gGame->frame(now);
            // kare hızı günlüğü (5 sn'de bir)
            static double fpsT0 = now; static int fpsN = 0;
            if (++fpsN, now - fpsT0 >= 5.0) { LOGI("fps %.1f (%dx%d)", fpsN / (now - fpsT0), sw, sh); fpsT0 = now; fpsN = 0; }
            if (!eglSwapBuffers(eDpy, eSurf)) {
                EGLint err = eglGetError();
                if (err == EGL_BAD_SURFACE || err == EGL_BAD_NATIVE_WINDOW) { termSurface(); animating = false; }
                else if (err == EGL_CONTEXT_LOST) { termSurface(); eglDestroyContext(eDpy, eCtx); eCtx = EGL_NO_CONTEXT; delete gGame; gGame = nullptr; if (app->window) initDisplay(); }
            }
        }
    }
}
