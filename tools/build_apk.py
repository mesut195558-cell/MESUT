#!/usr/bin/env python3
"""Saha 3D — tek komutla Android APK derleme.

Gerekenler: Linux x86_64, python3, java (apksigner/keytool için), curl veya internet erişimi
(dl.google.com). Resmi Android NDK, build-tools ve platform paketleri Google'ın depo listesinden
(repository2-3.xml) okunur, SHA-1 ile doğrulanarak indirilir ve önbelleğe alınır.

Kullanım:
    python3 tools/build_apk.py                 # arm64-v8a, imzalı APK -> out/Saha3D-<sürüm>.apk
    python3 tools/build_apk.py --abi arm64-v8a --abi x86_64
    python3 tools/build_apk.py --sdk ~/android-sdk --version 1.0.1 --code 2
"""
import argparse
import hashlib
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import time
import urllib.request
import xml.etree.ElementTree as ET
import zipfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
REPO = 'https://dl.google.com/android/repository/'
MIN_SDK = 26
ABI_TRIPLE = {'arm64-v8a': 'aarch64-linux-android', 'armeabi-v7a': 'armv7a-linux-androideabi', 'x86_64': 'x86_64-linux-android'}


def log(*a):
    print('[apk]', *a, flush=True)


def die(msg):
    print('[apk] HATA:', msg, file=sys.stderr, flush=True)
    sys.exit(1)


# ---------------- indirme ----------------
def fetch(url, dest):
    tmp = dest + '.part'
    if shutil.which('curl'):
        r = subprocess.run(['curl', '-fL', '--retry', '4', '--retry-delay', '3', '-o', tmp, url])
        if r.returncode != 0:
            die('indirilemedi: %s (dl.google.com bu oturumda açık mı?)' % url)
    else:
        try:
            with urllib.request.urlopen(url, timeout=60) as resp, open(tmp, 'wb') as f:
                shutil.copyfileobj(resp, f, 1 << 20)
        except Exception as e:
            die('indirilemedi: %s (%s)' % (url, e))
    os.replace(tmp, dest)


def sha1(path):
    h = hashlib.sha1()
    with open(path, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()


def local(tag):
    return tag.rsplit('}', 1)[-1]


def child(el, name):
    for c in el:
        if local(c.tag) == name:
            return c
    return None


def parse_repo(xml_bytes):
    root = ET.fromstring(xml_bytes)
    stable = set()
    for el in root.iter():
        if local(el.tag) == 'channel' and (el.text or '').strip() == 'stable':
            stable.add(el.get('id'))
    pkgs = []
    for rp in root.iter():
        if local(rp.tag) != 'remotePackage':
            continue
        path = rp.get('path', '')
        ch = child(rp, 'channelRef')
        chan = ch.get('ref') if ch is not None else 'channel-0'
        arcs = child(rp, 'archives')
        if arcs is None:
            continue
        for a in arcs:
            host = child(a, 'host-os')
            if host is not None and (host.text or '').strip() != 'linux':
                continue
            comp = child(a, 'complete')
            if comp is None:
                continue
            url = child(comp, 'url').text.strip()
            ck = child(comp, 'checksum')
            size = child(comp, 'size')
            pkgs.append({'path': path, 'stable': chan in stable or not stable, 'url': url,
                         'sha1': ck.text.strip() if ck is not None else None,
                         'size': int(size.text) if size is not None else 0})
            break
    return pkgs


def vkey(s):
    return tuple(int(x) for x in re.findall(r'\d+', s))


def pick(pkgs, prefix, accept=lambda v: True):
    cands = [p for p in pkgs if p['path'].startswith(prefix) and p['stable']]
    cands = [p for p in cands if accept(p['path'][len(prefix):])]
    if not cands:
        die('depoda uygun paket yok: ' + prefix)
    return max(cands, key=lambda p: vkey(p['path'][len(prefix):]))


def extract(zpath, dest_dir, only=None):
    """Zip'i açıp tek kök klasörünü dest_dir yapar. İzinleri ve sembolik bağları korur."""
    os.makedirs(os.path.dirname(dest_dir), exist_ok=True)
    tmp = tempfile.mkdtemp(dir=os.path.dirname(dest_dir))
    if shutil.which('unzip'):
        cmd = ['unzip', '-q', zpath, '-d', tmp]
        if only:
            cmd += only
        if subprocess.run(cmd).returncode not in (0, 11):
            die('açılamadı: ' + zpath)
    else:
        with zipfile.ZipFile(zpath) as z:
            for info in z.infolist():
                if only and not any(re.fullmatch(o.replace('*', '.*'), info.filename) for o in only):
                    continue
                mode = info.external_attr >> 16
                out = os.path.join(tmp, info.filename)
                if info.is_dir():
                    os.makedirs(out, exist_ok=True)
                    continue
                os.makedirs(os.path.dirname(out), exist_ok=True)
                if stat.S_ISLNK(mode):
                    os.symlink(z.read(info).decode(), out)
                    continue
                with z.open(info) as src, open(out, 'wb') as dst:
                    shutil.copyfileobj(src, dst, 1 << 20)
                if mode:
                    os.chmod(out, mode & 0o7777)
    tops = os.listdir(tmp)
    src = os.path.join(tmp, tops[0]) if len(tops) == 1 and os.path.isdir(os.path.join(tmp, tops[0])) else tmp
    if os.path.exists(dest_dir):
        shutil.rmtree(dest_dir)
    os.makedirs(os.path.dirname(dest_dir), exist_ok=True)
    shutil.move(src, dest_dir)
    shutil.rmtree(tmp, ignore_errors=True)


def ensure(pkg, dest_dir, cache, marker, only=None):
    if os.path.exists(os.path.join(dest_dir, marker)):
        return
    z = os.path.join(cache, os.path.basename(pkg['url']))
    if not (os.path.exists(z) and (pkg['sha1'] is None or sha1(z) == pkg['sha1'])):
        log('indiriliyor %s (%.0f MB)' % (pkg['url'], pkg['size'] / 1e6))
        fetch(REPO + pkg['url'], z)
        if pkg['sha1'] and sha1(z) != pkg['sha1']:
            os.remove(z)
            die('SHA-1 tutmadı: ' + pkg['url'])
    log('açılıyor', os.path.basename(z))
    extract(z, dest_dir, only)
    if not os.path.exists(os.path.join(dest_dir, marker)):
        die('beklenen dosya yok: %s/%s' % (dest_dir, marker))


def setup_sdk(sdk):
    os.makedirs(sdk, exist_ok=True)
    cache = os.path.join(sdk, '.indirilen')
    os.makedirs(cache, exist_ok=True)
    data = None
    for name in ('repository2-3.xml', 'repository2-1.xml'):
        dst = os.path.join(cache, name)
        try:
            fresh = os.path.exists(dst) and time.time() - os.path.getmtime(dst) < 7 * 86400
            if not fresh:
                fetch(REPO + name, dst)
            data = open(dst, 'rb').read()
            break
        except SystemExit:
            continue
    if data is None:
        die('Android depo listesi alınamadı (dl.google.com erişimi gerekli)')
    pkgs = parse_repo(data)
    ndk = pick(pkgs, 'ndk;')
    bt = pick(pkgs, 'build-tools;', lambda v: re.fullmatch(r'[\d.]+', v) is not None)
    plat = pick(pkgs, 'platforms;android-', lambda v: v.isdigit())
    ndk_v = ndk['path'].split(';')[1]
    bt_v = bt['path'].split(';')[1]
    api = int(plat['path'].split('-')[-1])
    log('NDK %s, build-tools %s, platform android-%d' % (ndk_v, bt_v, api))
    ndk_dir = os.path.join(sdk, 'ndk', ndk_v)
    ensure(ndk, ndk_dir, cache, 'source.properties',
           only=['*/source.properties', '*/toolchains/llvm/prebuilt/linux-x86_64/*', '*/sources/android/native_app_glue/*'])
    bt_dir = os.path.join(sdk, 'build-tools', bt_v)
    ensure(bt, bt_dir, cache, 'aapt2')
    plat_dir = os.path.join(sdk, 'platforms', 'android-%d' % api)
    ensure(plat, plat_dir, cache, 'android.jar')
    return ndk_dir, bt_dir, plat_dir, api


# ---------------- derleme ----------------
def run(cmd, **kw):
    r = subprocess.run(cmd, **kw)
    if r.returncode != 0:
        die('komut başarısız: ' + ' '.join(cmd[:6]) + ' ...')
    return r


def build_lib(ndk, abi, jobs):
    tc = os.path.join(ndk, 'toolchains/llvm/prebuilt/linux-x86_64/bin')
    target = '--target=%s%d' % (ABI_TRIPLE[abi], MIN_SDK)
    cxx = [os.path.join(tc, 'clang++'), target]
    cc = [os.path.join(tc, 'clang'), target]
    glue = os.path.join(ndk, 'sources/android/native_app_glue')
    objdir = os.path.join(ROOT, 'build', 'android', abi)
    os.makedirs(objdir, exist_ok=True)
    common = ['-O2', '-fPIC', '-ffunction-sections', '-fdata-sections', '-DNDEBUG', '-I' + glue,
              '-Wno-unused-function', '-Wno-unused-variable', '-Wno-unused-but-set-variable']
    srcs = []
    for d, _, fs in os.walk(os.path.join(ROOT, 'src')):
        for f in fs:
            if f.endswith('.cpp') and f != 'desktop.cpp':
                srcs.append(os.path.join(d, f))
    srcs.sort()
    headers = [os.path.join(d, f) for d, _, fs in os.walk(os.path.join(ROOT, 'src')) for f in fs if f.endswith('.h')]
    newest_h = max(os.path.getmtime(h) for h in headers)
    jobs_l = []
    objs = []
    for s in srcs + [os.path.join(glue, 'android_native_app_glue.c')]:
        o = os.path.join(objdir, os.path.relpath(s, ROOT if s.startswith(ROOT) else glue).replace('/', '_') + '.o')
        objs.append(o)
        if os.path.exists(o) and os.path.getmtime(o) > max(os.path.getmtime(s), newest_h):
            continue
        if s.endswith('.c'):
            cmd = cc + common + ['-std=c11', '-c', s, '-o', o]
        else:
            cmd = cxx + common + ['-std=c++17', '-c', s, '-o', o]
        jobs_l.append((s, cmd))
    log('%s: %d dosya derleniyor' % (abi, len(jobs_l)))
    running = []
    for s, cmd in jobs_l:
        while len(running) >= jobs:
            p, ss = running.pop(0)
            if p.wait() != 0:
                die('derleme hatası: ' + ss)
        running.append((subprocess.Popen(cmd), s))
    for p, ss in running:
        if p.wait() != 0:
            die('derleme hatası: ' + ss)
    so = os.path.join(objdir, 'libmain.so')
    run(cxx + ['-shared', '-o', so] + objs + [
        '-static-libstdc++', '-Wl,--gc-sections', '-Wl,--build-id=sha1', '-Wl,--no-undefined',
        '-Wl,-z,max-page-size=16384', '-Wl,-z,relro', '-Wl,-z,now', '-u', 'ANativeActivity_onCreate',
        '-landroid', '-llog', '-lEGL', '-lGLESv3', '-laaudio', '-lm', '-ldl'])
    run([os.path.join(tc, 'llvm-strip'), '--strip-unneeded', so])
    # denetim: yalnız sistem kitaplıklarına bağlı mı, giriş noktası dışa açık mı?
    dyn = subprocess.run([os.path.join(tc, 'llvm-readelf'), '-d', '--dyn-syms', so], capture_output=True, text=True).stdout
    needed = re.findall(r'\(NEEDED\)\s+Shared library: \[(.+?)\]', dyn)
    allowed = {'libandroid.so', 'liblog.so', 'libEGL.so', 'libGLESv3.so', 'libaaudio.so', 'libm.so', 'libdl.so', 'libc.so'}
    extra = [n for n in needed if n not in allowed]
    if extra:
        die('beklenmeyen bağımlılık: %s' % extra)
    if 'ANativeActivity_onCreate' not in dyn:
        die('ANativeActivity_onCreate dışa açık değil')
    log('%s: libmain.so %.1f MB, bağımlılıklar: %s' % (abi, os.path.getsize(so) / 1e6, ', '.join(needed)))
    return so


def package(bt, plat_jar, api, libs, version, code, out_apk):
    work = os.path.join(ROOT, 'build', 'android', 'apk')
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    aapt2 = os.path.join(bt, 'aapt2')
    res_zip = os.path.join(work, 'res.zip')
    run([aapt2, 'compile', '--dir', os.path.join(ROOT, 'android', 'res'), '-o', res_zip])
    base = os.path.join(work, 'base.apk')
    target = min(api, 35)
    run([aapt2, 'link', '-o', base, '-I', plat_jar, '--manifest', os.path.join(ROOT, 'android', 'AndroidManifest.xml'),
         '--min-sdk-version', str(MIN_SDK), '--target-sdk-version', str(target),
         '--version-code', str(code), '--version-name', version, '--replace-version', '-A', os.path.join(ROOT, 'assets'), res_zip])
    with zipfile.ZipFile(base, 'a', zipfile.ZIP_DEFLATED) as z:
        for abi, so in libs.items():
            z.write(so, 'lib/%s/libmain.so' % abi)
    aligned = os.path.join(work, 'aligned.apk')
    run([os.path.join(bt, 'zipalign'), '-f', '-p', '4', base, aligned])
    ks = os.path.join(ROOT, 'android', 'saha3d.keystore')
    if not os.path.exists(ks):
        run(['keytool', '-genkeypair', '-keystore', ks, '-storepass', 'saha3dmesut', '-keypass', 'saha3dmesut',
             '-alias', 'saha3d', '-keyalg', 'RSA', '-keysize', '2048', '-validity', '12000', '-dname', 'CN=Saha 3D, O=Mesut, C=TR'])
    if not shutil.which('java'):
        die('java bulunamadı (apksigner için gerekli)')
    os.makedirs(os.path.dirname(out_apk), exist_ok=True)
    run([os.path.join(bt, 'apksigner'), 'sign', '--ks', ks, '--ks-pass', 'pass:saha3dmesut', '--key-pass', 'pass:saha3dmesut',
         '--ks-key-alias', 'saha3d', '--out', out_apk, aligned])
    run([os.path.join(bt, 'apksigner'), 'verify', out_apk])
    badge = subprocess.run([aapt2, 'dump', 'badging', out_apk], capture_output=True, text=True).stdout
    for line in badge.splitlines():
        if line.startswith(('package:', 'sdkVersion', 'targetSdkVersion', 'application-label:', 'native-code', 'uses-permission')):
            log('  ' + line)
    with zipfile.ZipFile(out_apk) as z:
        names = z.namelist()
        need = ['AndroidManifest.xml', 'resources.arsc', 'assets/player.bin', 'assets/anims.bin', 'assets/font_ui.ttf'] + \
               ['lib/%s/libmain.so' % a for a in libs]
        miss = [n for n in need if n not in names]
        if miss:
            die('APK içinde eksik: %s' % miss)
        arsc = z.getinfo('resources.arsc')
        if arsc.compress_type != zipfile.ZIP_STORED:
            die('resources.arsc sıkıştırılmış olmamalı (Android 11+ kurulumu reddeder)')
        bad = z.testzip()
        if bad:
            die('bozuk girdi: ' + bad)
    h = hashlib.sha256(open(out_apk, 'rb').read()).hexdigest()
    log('HAZIR: %s (%.1f MB) sha256=%s' % (out_apk, os.path.getsize(out_apk) / 1e6, h[:16]))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--sdk', default=os.environ.get('ANDROID_SDK_ROOT') or os.path.expanduser('~/android-sdk-saha'))
    ap.add_argument('--abi', action='append', choices=sorted(ABI_TRIPLE))
    ap.add_argument('--version', default='1.1')
    ap.add_argument('--code', type=int, default=2)
    ap.add_argument('--jobs', type=int, default=max(1, os.cpu_count() or 2))
    ap.add_argument('--out', default=None)
    a = ap.parse_args()
    abis = a.abi or ['arm64-v8a']
    ndk, bt, plat, api = setup_sdk(os.path.abspath(a.sdk))
    libs = {abi: build_lib(ndk, abi, a.jobs) for abi in abis}
    out = a.out or os.path.join(ROOT, 'out', 'Saha3D-%s.apk' % a.version)
    package(bt, os.path.join(plat, 'android.jar'), api, libs, a.version, a.code, out)


if __name__ == '__main__':
    main()
