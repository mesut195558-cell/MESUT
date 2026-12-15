#!/bin/bash
# Emülatör duman testi: kur, aç, menü -> hızlı maç -> maç öncesi -> maç -> duraklat.
# Her adımda ekran görüntüsü alır, sürecin yaşadığını denetler, sonunda logcat toplar.
OUT=${1:-emu_sonuc}
APK=${2:-out/Saha3D-test.apk}
PKG=com.mesut.saha3d
mkdir -p "$OUT"
log() { echo "[emu] $*" | tee -a "$OUT/adim.txt"; }
shot() { timeout 60 adb exec-out screencap -p > "$OUT/$1.png"; log "görüntü $1 ($(wc -c < "$OUT/$1.png") bayt)"; timeout 30 adb logcat -d -v time -s Saha:* > "$OUT/saha_$1.txt"; }
alive() { if timeout 20 adb shell pidof $PKG > /dev/null 2>&1; then log "süreç çalışıyor ($1)"; else log "SÜREÇ YOK ($1)"; fi; }
pngsize() { python3 -c "import struct,sys; d=open(sys.argv[1],'rb').read(24); print(*struct.unpack('>II', d[16:24]))" "$1"; }

log "Android $(adb shell getprop ro.build.version.release | tr -d '\r'), ABI $(adb shell getprop ro.product.cpu.abi | tr -d '\r')"
# emülatöre özgü: tam ekran bilgilendirmesini ve sistem "yanıt vermiyor" pencerelerini kapat,
# yazılım GL yükünü azaltmak için çizim yüzeyini 540 satıra indir (yalnız test)
adb shell settings put secure immersive_mode_confirmations confirmed
adb shell settings put global hide_error_dialogs 1
adb shell setprop debug.saha.maxh 540
timeout 180 adb install -r -g "$APK" > "$OUT/install.txt" 2>&1
log "kurulum: $(tail -1 "$OUT/install.txt")"
# Bölme: önce özellikler kapalı açılış, sonra tek tek açılarak (emülatör çökerse hangi adımda olduğu görülür)
bisect() {   # $1 ad, $2 nopost, $3 nologo
  timeout 20 adb shell am force-stop $PKG
  timeout 10 adb shell setprop debug.saha.nopost $2
  timeout 10 adb shell setprop debug.saha.nologo $3
  timeout 20 adb logcat -c
  timeout 60 adb shell am start -n $PKG/android.app.NativeActivity > /dev/null 2>&1
  sleep 25
  shot "b_$1"; alive "bölme $1 (nopost=$2 nologo=$3)"
}
bisect 1_ikisi_kapali 1 1
bisect 2_logo_acik 1 0
bisect 3_ara_tampon_acik 0 1
timeout 20 adb shell am force-stop $PKG
timeout 10 adb shell setprop debug.saha.nopost 0
timeout 10 adb shell setprop debug.saha.nologo 0
adb logcat -c
timeout 60 adb shell am start -n $PKG/android.app.NativeActivity > "$OUT/start.txt" 2>&1
sleep 30
shot 01_menu; alive menu
read W H < <(pngsize "$OUT/01_menu.png")
log "ekran ${W}x${H}"
tap() { local x=$(( $1 * W / 1356 )); local y=$(( $2 * H / 610 )); timeout 30 adb shell input tap $x $y; log "dokun $1,$2 -> $x,$y"; }
tap 250 282; sleep 12; shot 02_secim; alive secim
tap 1135 538; sleep 25; shot 03_mac_oncesi; alive mac_oncesi
tap 678 400; sleep 30; shot 04_mac; alive mac
tap 1133 538; sleep 4; tap 1258 500; sleep 10; shot 05_mac2; alive mac2
timeout 30 adb shell input keyevent KEYCODE_BACK; sleep 3; shot 06_duraklat; alive duraklat
timeout 60 adb logcat -d -v time > "$OUT/logcat_tam.txt"
grep -E "Saha|ANR|not responding|AndroidRuntime|FATAL|DEBUG|libc|NativeActivity|saha3d|EGL|GLES" "$OUT/logcat_tam.txt" | head -600 > "$OUT/logcat_ozet.txt"
timeout 30 adb shell dumpsys meminfo $PKG > "$OUT/bellek.txt" 2>&1
exit 0
