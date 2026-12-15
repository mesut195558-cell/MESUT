// Platform arayüzü: Android ve masaüstü test düzeneği aynı oyun kodunu bu fonksiyonlarla çalıştırır.
#pragma once
#include <string>
#include <vector>
#include <utility>
#include <cstdint>

namespace plat {
// Paket içi varlık dosyası (salt okunur)
bool readAsset(const std::string& name, std::vector<uint8_t>& out);
// Yazılabilir kalıcı klasör (önbellek, ayarlar, kayıtlar)
std::string storageDir();
bool readFile(const std::string& path, std::vector<uint8_t>& out);
bool writeFile(const std::string& path, const void* data, size_t n);

// Eşzamansız HTTP GET. Dönen kimlikle httpPoll çağrılır.
using Headers = std::vector<std::pair<std::string, std::string>>;
int httpGet(const std::string& url, const Headers& headers);
// true dönerse istek bitti; status<=0 ağ hatası anlamına gelir
bool httpPoll(int id, int& status, std::vector<uint8_t>& body);

double timeSec();

// Ses: platform, örnekleri bu geri çağrıyla doldurur (stereo int16, 48 kHz)
using AudioFill = void (*)(int16_t* out, int frames, void* user);
void audioStart(AudioFill fill, void* user);
void audioPause(bool paused);
int audioRate();
// test bayrağı: Android'de debug.saha.<ad> özelliği, masaüstünde SAHA_<AD> ortam değişkeni
bool debugFlag(const char* name);   // gerçek örnekleme hızı

void vibrate(int ms);
void requestQuit();
// Ekran kenar boşlukları (çentik/kamera deliği) piksel cinsinden
void safeInsets(int& left, int& top, int& right, int& bottom);
}  // namespace plat
