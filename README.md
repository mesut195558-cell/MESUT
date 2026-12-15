# Saha 3D — Android futbol oyunu (yerel C++ / OpenGL ES 3)

Telefon için yazılmış, tarayıcı veya WebView kullanmayan yerel bir futbol oyunu. Kendi motoru var:
C++17, OpenGL ES 3.0, Android NativeActivity (Java kodu yok), AAudio ses, JNI üzerinden HTTPS.

## Durum (kilometre taşı 2 — sürüm 1.6)

Çalışan ve masaüstü test aracında denenmiş olanlar:

- 11'e 11 Hızlı Maç, **Bülten**, Antrenman, **Turnuva** ve **Kariyer** modları
- Bülten: SStats'taki günün gerçek maçları (dün, bugün, yarın, iki gün sonra), lige göre gruplu,
  saat / canlı dakika / skor ve 1-X-2 oranlarıyla; Oynanacak / Canlı / Biten süzgeci, 5 dakikada bir
  tazelenir (gençlik ve kadın ligleri hariç). Maça dokun: ev sahibini ya da deplasmanı oyna veya
  simülasyon olarak izle. Maç sonunda gerçek sonuçla karşılaştırma gösterilir.
- Turnuva: seçilen ligden 8 takımlı eleme kupası (çeyrek final, yarı final, final; beraberlikte penaltı).
  Maçı oynayabilir ya da simüle edebilirsin; diğer maçlar takım güçlerine göre simüle edilir.
- Kariyer: takımınla tam lig sezonu (en çok 20 takım, iç saha + deplasman), puan tablosu, şampiyonluk,
  yeni sezon. Turnuva ve kariyer telefonda kaydedilir, kaldığın yerden sürer.
- Kadro ekranı ve oyuncu kartları: genel reyting, mevki, HIZ/ŞUT/PAS/DRİ/DEF/FİZ (kalecide
  REF/ÇEV/PAS/KON/POZ/FİZ), altın/gümüş/bronz kartlar. İki karta dokunarak ilk 11'i değiştirirsin;
  dizilişin kaydedilir ve maçta kullanılır.
- Yayın açılışı: stadyum üstü tur, oyuncuların önünden alçak çekim, kale arkasından vinç (dokun: atla).
- Maç sonu oyuncu notları (3.0–10.0) ve maçın oyuncusu; oyuncu başına gol, asist, şut, pas,
  top kapma, kurtarış sayılır.
- Projektörlü gece stadyumu: iki katlı tribün, çatı, LED reklam panoları, hareketli seyirci,
  biçilmiş çim deseni, saha çizgileri, file dalgalanması, 4 ışıktan gölge
- Gerçekçi oyuncular: MakeHuman (CC0) gövdesi, formalar (düz, çubuklu, yatay, yarım, kuşak),
  sırt ve şort numaraları, 3 ayrıntı düzeyi
- Hareket yakalama animasyonları (CMU): yürüme, koşu, depar, geri geri koşu, şut, pas, çalım
- Fizik: hava direnci, falso (Magnus), sekme, direk ve üst direk, ağ
- Kurallar: taç, korner, aut, serbest vuruş (baraj), penaltı, endirekt, ofsayt, faul,
  sarı ve kırmızı kart, uzatma dakikaları, devre arası
- Yapay zekâ: diziliş, alan savunması, pres, boşa koşu, pas seçenekleri, kaleci (çıkış,
  plonjon, yakalama, çelme), duran top organizasyonu
- Kontroller: ekran joystick'i ve tuşları, oyun kolu, klavye; oyuncu değiştirme
- SStats verisi: lig ve takım listesi, son maç kadrosu ve dizilişi, Glicko güç puanı,
  oyuncu boy ve yaşları, takım logoları (sstats.net, parça parça indirilir ve önbelleğe alınır).
  Açılışta gerçek takımlar seçili gelir (son seçim ya da Galatasaray–Fenerbahçe); bilinen kulüpler
  gerçek forma renk ve desenleriyle çıkar. İnternet yoksa yerleşik 8 kurgusal takım.
- Kamera açıları: Yayın, Tele, Yakın, Dinamik, Kale arkası, Kuş bakışı (maç içi düğme, duraklatma ve ayarlar).
- Grafik: 3D sahne ayrı bir MSAA hedefine çizilir, parlama (bloom), keskinleştirme, vinyet ve renk
  düzeltmesiyle ekrana aktarılır. Kalite: Otomatik (kare süresine göre çözünürlük, gölge ve seyirci
  yoğunluğu ayarlanır), Düşük, Orta, Yüksek. Ekranda FPS göstergesi (ayarlardan kapatılabilir).
- Oyun hızı: Normal, Hızlı (varsayılan), Çok hızlı. Görüntü yavaşlasa da oyun ağır çekime düşmez.
- Yardımlı oynanış (Ayarlar > YARDIM, varsayılan açık): pas atılan oyuncu çubuk bırakılınca topu
  karşılamaya kendisi koşar, ilk dokunuşu daha temizdir; pas yönü daha geniş açıda takım arkadaşı arar.
  Geri paslarda kontrol kaleciye geçmez; kaleci topu kendisi karşılar, kaleye giden topu kurtarır.
- İzleme modu (Hızlı Maç > MOD > İZLE): iki takım da yapay zekâ; maç içinde HIZ 1x/2x/4x.
- Kontrol türü (Ayarlar > KONTROL): DOKUN-İTTİR (varsayılan) ya da KLASİK tuşlar.
  Dokun ve İttir: sol taraf sürükle = hareket (uzağa sürükle = depar), sol çift dokunuş = ani duruş /
  kaleye dön (rakipte top varken omuz müdahalesi), sağ kaydır = o yöne pas, sağ dokun = şut,
  sol dokun + sağ kaydır = plase şut, pastan hemen sonra sol itiş = pas ver koş, sağ dokun + sol itiş =
  çift dokunuş çalımı, sağ basılı + sol çift dokunuş = top koruma. Savunma: sağ basılı = pres,
  pres sırasında sağ kaydır = takım presi, hareket ederken sağ basılı = depar ve yakın takip.
- Santra kurallara uygun: yalnız iki oyuncu orta yuvarlakta, rakipler dışarıda; saat başlama vuruşuyla başlar.
- Lig listesi: SStats'taki tüm ligler (gençlik/kadın ligleri hariç), ülke adları Türkçe, büyük ligler ve
  Avrupa kupaları üstte; bu sezonu boş olan lig bir önceki sezondan yüklenir.
- Maç öncesi stadyum girişi, skor tabelası ve saat, gol tekrarı (iki sinematik açı),
  maç sonu istatistikleri, ayarlar (zorluk, devre süresi, kamera, ses, titreşim)

Takım gücü: takımın kendi liginin düzeyi (ör. Premier League 82, La Liga 80, Süper Lig 72, bilinmeyen alt lig 57–61)
+ SStats Glicko puanının o ligdeki yeri. Oyuncu reytingi bundan ve son maç notundan çıkar; nitelikler reytinge göre
geniş aralıkta dağılır. Güç farkı maçı belirler: pas, şut ve ilk dokunuş hatası, kaleci, karar kalitesi, oyun anlayışı
(güçlü takım önde baskı ve ileri oyun, zayıf takım geride blok).

Güç testi (yapay zekâ–yapay zekâ, 60 maç, 2×5 dk): 93'e 63 → ort. 2.5–0.2, %90 galibiyet; 88'e 70 → 2.4–0.2;
75'e 75 → 1.3–1.2 (dengeli). Varsayılan kamera (YAYIN) tribünde sabit TV kamerası gibi topu döndürerek izler.

Bilinen sınırlar:

- APK, GitHub'da Android 14 emülatöründe her gönderimde test edilir (menü, seçim, maç, duraklatma).
  Emülatörün GL çeviricisi ara tamponda çöktüğü için orada sahne doğrudan ekrana çizilir;
  gerçek cihazlarda ara tampon hattı (MSAA + parlama) kullanılır.
- Yapay zekâ maçlarında ofsayt seyrek çıkıyor (maç başına ~0.1–0.2). Kural doğru işliyor;
  oyuncu çizgideki forvete pas atarsa ofsayt çalınır.

## APK nasıl derlenir

Bu oturumda Android araçlarının adresi (dl.google.com) kapalıydı, bu yüzden APK burada üretilemedi.
Derleme betiği hazır ve resmi Google paketlerini kullanıyor.

1. Claude ayarlarındaki ağ erişimi bölümünde `dl.google.com` alan adına izin ver.
   (Ayarın yeri web ve mobil uygulamada farklı olabilir.)
2. Yeni bir sohbet aç, `saha3d-kaynak.zip` dosyasını yükle ve şunu yaz:
   "Saha 3D APK'yı derle ve bana gönder."
3. Claude'un çalıştıracağı komut:

```
unzip saha3d-kaynak.zip && cd saha3d && python3 tools/build_apk.py
```

Betik şunları yapar: Google'ın paket listesinden en yeni kararlı NDK, build-tools ve platform
paketini seçer, SHA-1 ile doğrulayarak indirir, `libmain.so`'yu arm64-v8a için derler,
bağımlılıkları denetler, aapt2 ile paketler, hizalar ve imzalar. Çıktı: `out/Saha3D-1.4.apk`.

GitHub ile: `saha3d` dalına yapılan her gönderimde GitHub Actions APK'yı derler; sonuç
(APK, `build.log`, `DURUM.txt`) `saha3d-apk` dalına konur.

İmza anahtarı `android/saha3d.keystore` içinde (şifre: `saha3dmesut`). Sonraki sürümlerin
telefona güncelleme olarak kurulabilmesi için bu dosyayı saklayın.

## Telefona kurulum (Poco X7 Pro)

1. APK dosyasını indir.
2. Dosya yöneticisinden aç; istenirse "bilinmeyen kaynaklardan yükleme" iznini ver.
3. Saha 3D'yi aç. İlk açılışta lig ve takım verisi SStats'tan indirilir ve önbelleğe alınır.

## Kontroller

| Eylem | Dokunmatik | Oyun kolu | Klavye |
|---|---|---|---|
| Hareket | Sol yarıda serbest joystick | Sol çubuk / yön tuşları | Ok tuşları |
| Pas / pres | PAS | A | S |
| Ara pas / 2. oyuncu pres | ARA PAS | Y | W |
| Orta / havadan | ORTA | X | A |
| Şut / kayarak müdahale | ŞUT | B | D |
| Depar | DEPAR | RT | E veya Shift |
| Çalım / oyuncu değiştir | ÇALIM | RB / LB | Z / Q |
| Duraklat | II | Start | Esc veya P |

Tuşa basılı tutma süresi pas ve şut gücünü belirler.

## Klasörler

```
src/core      matematik, JSON, ortak yardımcılar
src/gfx       OpenGL ES çizim: gölgelendiriciler, stadyum, oyuncular, arayüz, yazı tipleri
src/world     stadyum geometrisi, iskelet ve animasyon
src/sim       maç simülasyonu (fizik, kurallar, yapay zekâ)
src/game      uygulama akışı, ekranlar, kamera, ses, SStats veri yöneticisi, takımlar
src/platform  android_main.cpp (telefon), desktop.cpp (test aracı)
assets        oyuncu modeli, animasyonlar, sesler, yazı tipleri
android       manifest, simgeler, tema, imza anahtarı
tools         build_apk.py (APK), make_icon.py, model/animasyon/ses üretim betikleri
tests         masaüstü testleri, sahte SStats verisi, NDK sözdizimi denetim başlıkları
```

## Geliştirici notları

Masaüstü test aracı (Linux, Mesa EGL, ekransız):

```
./build_desktop.sh
SAHA_MOCK=tests/mock ./build/saha_desktop ui2 out/ui      # ekran akışı görüntüleri
./build/saha_desktop sim 10 300                            # 10 YZ maçı, istatistik özeti
./build/saha_desktop match out/mac.png 1                   # tek maç karesi
```

- Simülasyon sabit 60 Hz; Android'de ekran 60 Hz'e çekilir, çizim yüzeyi en fazla 1080 satır.
- SStats: `https://api.sstats.net` (yedek `eu.api.sstats.net`), anahtar `src/game/app.cpp` içinde.
- `tools/mh_body.py` ve `tools/bvh_clips.py` MakeHuman ve CMU verisinden `assets/*.bin`
  üretir; çıktılar pakette hazır olduğu için APK için gerekmez.

## Lisanslar

- Oyuncu modeli: MakeHuman temel ağı ve hedefleri (CC0)
- Animasyonlar: CMU Graphics Lab Motion Capture Database (serbest kullanım)
- Yazı tipleri: Barlow Condensed (SIL Open Font License, `assets/FONT_LICENSE_OFL.txt`)
- stb_image, stb_truetype, stb_image_write (kamu malı / MIT)
- Takım logoları ve verileri oyun sırasında SStats'tan indirilir, pakete konmaz; hakları sahiplerine aittir.
