#!/usr/bin/env python3
"""MakeHuman (CC0) taban örgüsünden futbolcu modeli üretir.
Çıktı: assets/player.bin (iskelet + 3 LOD), tools/skeleton.json (animasyon dönüştürücü için)."""
import numpy as np, json, struct, heapq, collections, sys, os
from qmath import frame_quat

MH = '/home/claude/ext/makehuman/makehuman/data'
OUT = os.path.join(os.path.dirname(__file__), '..', 'assets')

# ---------------- OBJ ve hedefler ----------------
V, F, G = [], [], []
cur = None
for line in open(MH + '/3dobjs/base.obj'):
    if line.startswith('v '):
        V.append([float(x) for x in line.split()[1:4]])
    elif line.startswith('g '):
        cur = line.split()[1]
    elif line.startswith('f '):
        F.append([int(t.split('/')[0]) - 1 for t in line.split()[1:]]); G.append(cur)
V = np.array(V)
body = np.array([f for f, g in zip(F, G) if g == 'body'])
NB = 13380

def target(name, w):
    global V
    if w == 0: return
    p = MH + '/targets/' + name + '.target'
    idx, d = [], []
    for line in open(p):
        if line.startswith('#') or not line.strip(): continue
        a = line.split(); idx.append(int(a[0])); d.append([float(a[1]), float(a[2]), float(a[3])])
    if not idx: return
    V[np.array(idx, dtype=int)] += np.array(d) * w

def build_shape(muscle=0.72, weight=0.45, height=0.68, prop=0.8, race=(0.34, 0.33, 0.33)):
    mw = {'averagemuscle': 1 - (muscle - 0.5) / 0.5, 'maxmuscle': (muscle - 0.5) / 0.5}
    ww = {'averageweight': 1 - abs(weight - 0.5) / 0.5, ('minweight' if weight < 0.5 else 'maxweight'): abs(weight - 0.5) / 0.5}
    for m, a in mw.items():
        for w, b in ww.items():
            target('macrodetails/universal-male-young-%s-%s' % (m, w), a * b)
            target('macrodetails/height/male-young-%s-%s-maxheight' % (m, w), a * b * max(0, (height - 0.5) * 2))
            target('macrodetails/proportions/male-young-%s-%s-idealproportions' % (m, w), a * b * prop)
    for r, w in zip(['caucasian', 'african', 'asian'], race):
        target('macrodetails/%s-male-young' % r, w)

build_shape()
skel = json.load(open(MH + '/rigs/default.mhskel'))
J = {k: V[v].mean(0) for k, v in skel['joints'].items()}
# dm -> m, zemin y=0
groundY = V[:NB, 1].min()
V = (V - np.array([0, groundY, 0])) * 0.1
J = {k: (v - np.array([0, groundY, 0])) * 0.1 for k, v in J.items()}
TARGET_H = 1.82
sc = TARGET_H / V[:NB, 1].max()
V *= sc
J = {k: v * sc for k, v in J.items()}
P = V[:NB].copy()
print('boy: %.3f m (ölçek %.3f)' % (P[:, 1].max(), sc))

# ---------------- Oyun iskeleti (22 kemik) ----------------
def toeJ(s): return (J['toe1-1.%s____head' % s] + J['toe3-1.%s____head' % s] + J['toe5-1.%s____head' % s]) / 3
BONES = [
    ('hips', -1, J['spine05____head'] * [1, 1, 0] + [0, 0, J['spine05____head'][2]]),
    ('spine1', 0, J['spine04____head']),
    ('spine2', 1, J['spine02____head']),
    ('chest', 2, J['spine01____head']),
    ('neck', 3, J['neck01____head']),
    ('head', 4, J['neck03____head'] * 0.3 + J['head____head'] * 0.7),
]
for s, sg in (('L', 1), ('R', -1)):
    base = len(BONES)
    BONES += [('clav.' + s, 3, J['clavicle.%s____head' % s]),
              ('uarm.' + s, base, J['upperarm01.%s____head' % s]),
              ('farm.' + s, base + 1, J['lowerarm01.%s____head' % s]),
              ('hand.' + s, base + 2, J['wrist.%s____head' % s])]
for s in ('L', 'R'):
    base = len(BONES)
    BONES += [('thigh.' + s, 0, J['upperleg01.%s____head' % s]),
              ('shin.' + s, base, J['lowerleg01.%s____head' % s]),
              ('foot.' + s, base + 1, J['foot.%s____head' % s]),
              ('toe.' + s, base + 2, toeJ(s))]
BI = {b[0]: i for i, b in enumerate(BONES)}
REST = np.array([b[2] for b in BONES])
# kalça pivotu: kalça eklemlerinin ortası, omurga hizasında
REST[0] = np.array([0, (J['upperleg01.L____head'][1] + J['spine05____head'][1]) * 0.5, J['spine05____head'][2]])
# kemik uç noktaları (hedefleme yönleri)
TIP = {}
for i, (n, p, _) in enumerate(BONES):
    kids = [j for j, b in enumerate(BONES) if b[1] == i]
    pref = {'hips': 'spine1', 'chest': 'neck'}
    if n in pref: TIP[n] = REST[BI[pref[n]]]
    elif kids: TIP[n] = REST[kids[0]]
TIP['head'] = J['head____tail']
TIP['hand.L'] = J['finger3-1.L____head']; TIP['hand.R'] = J['finger3-1.R____head']
for s in ('L', 'R'):
    tt = (J['toe3-1.%s____tail' % s] if 'toe3-1.%s____tail' % s in J else toeJ(s) + np.array([0, 0, 0.04]))
    TIP['toe.' + s] = tt

# ---------------- Ağırlıklar ----------------
def map_bone(n):
    side = n[-1] if n[-2:] in ('.L', '.R') else None
    b = n.split('.')[0]
    if b == 'root' or b.startswith('pelvis'): return 'hips'
    if b in ('spine05', 'spine04'): return 'spine1'
    if b in ('spine03', 'spine02'): return 'spine2'
    if b == 'spine01' or b.startswith('breast'): return 'chest'
    if b.startswith('neck'): return 'neck'
    if b.startswith('clavicle') or b.startswith('shoulder'): return 'clav.' + side
    if b.startswith('upperarm'): return 'uarm.' + side
    if b.startswith('lowerarm'): return 'farm.' + side
    if b.startswith('wrist') or b.startswith('metacarpal') or b.startswith('finger'): return 'hand.' + side
    if b.startswith('upperleg'): return 'thigh.' + side
    if b.startswith('lowerleg'): return 'shin.' + side
    if b.startswith('foot'): return 'foot.' + side
    if b.startswith('toe'): return 'toe.' + side
    return 'head'
W = np.zeros((NB, len(BONES)))
for bn, lst in json.load(open(MH + '/rigs/default_weights.mhw'))['weights'].items():
    k = BI[map_bone(bn)]
    for v, w in lst:
        if v < NB: W[v, k] += w
s = W.sum(1)
print('ağırlıksız köşe:', int((s < 1e-6).sum()))
W[s < 1e-6, BI['hips']] = 1
W /= W.sum(1, keepdims=True)

# ---------------- Normaller ----------------
def vnormals(P, tris):
    n = np.zeros_like(P)
    fn = np.cross(P[tris[:, 1]] - P[tris[:, 0]], P[tris[:, 2]] - P[tris[:, 0]])
    for k in range(3): np.add.at(n, tris[:, k], fn)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
quads = body
TRI = np.concatenate([quads[:, [0, 1, 2]], quads[:, [0, 2, 3]]])
N = vnormals(P, TRI)

# ---------------- Bölgeler (yüz başına) ----------------
SKIN, SHIRT, SHORTS, SOCKS, BOOTS, HAIR = 0, 1, 2, 3, 4, 5
def seg_t(p, a, b):
    ab = b - a
    return np.clip(((p - a) @ ab) / (ab @ ab), -1, 2)
fc = P[quads].mean(1)
fdom = np.argmax(W[quads].sum(1), axis=1)
fname = [BONES[i][0] for i in fdom]
waistY = REST[0][1] + 0.075
neckBaseY = J['neck01____head'][1] * 0.1 if False else REST[BI['neck']][1]
eyeY = J['eye.L____head'][1]
headC = (REST[BI['head']] + J['head____tail']) * 0.5
region = np.zeros(len(quads), int)
for i, (c, n) in enumerate(zip(fc, fname)):
    b = n.split('.')[0]; sd = n[-1] if '.' in n else None
    r = SKIN
    if b in ('hips', 'spine1', 'spine2', 'chest', 'clav'):
        r = SHIRT if c[1] > waistY else SHORTS
    elif b == 'neck':
        r = SHIRT if c[1] < neckBaseY + 0.025 else SKIN
    elif b == 'uarm':
        r = SHIRT if seg_t(c, REST[BI['uarm.' + sd]], REST[BI['farm.' + sd]]) < 0.50 else SKIN
    elif b == 'thigh':
        r = SHORTS if seg_t(c, REST[BI['thigh.' + sd]], REST[BI['shin.' + sd]]) < 0.52 else SKIN
    elif b == 'shin':
        t = seg_t(c, REST[BI['shin.' + sd]], REST[BI['foot.' + sd]])
        r = SOCKS if t > 0.16 else SKIN
        if t > 0.94: r = BOOTS
    elif b in ('foot', 'toe'):
        r = BOOTS
    elif b == 'head':
        rel = c - headC
        back = c[2] < headC[2] - 0.005
        top = c[1] > eyeY + 0.042
        sideTop = c[1] > eyeY - 0.005 and abs(c[0]) > 0.062 and c[2] < J['eye.L____head'][2] - 0.035
        if (top or (back and c[1] > REST[BI['head']][1] + 0.02) or sideTop):
            r = HAIR
        # kulaklar ten
        if abs(c[0]) > 0.072 and c[1] < eyeY + 0.01 and c[1] > eyeY - 0.06 and abs(c[2] - (J['eye.L____head'][2] - 0.085)) < 0.03:
            r = SKIN
    region[i] = r
# kenar düzeltme: tek başına kalan yüzleri komşu çoğunluğuna ata
ef = collections.defaultdict(list)
for fi, q in enumerate(quads):
    for k in range(4):
        a, b = q[k], q[(k + 1) % 4]
        ef[(min(a, b), max(a, b))].append(fi)
for _ in range(2):
    nr = region.copy()
    for fi, q in enumerate(quads):
        nb = []
        for k in range(4):
            a, b = q[k], q[(k + 1) % 4]
            nb += [x for x in ef[(min(a, b), max(a, b))] if x != fi]
        cnt = collections.Counter(region[nb])
        top, c = cnt.most_common(1)[0]
        if c >= 3 and top != region[fi]: nr[fi] = top
    region = nr
print('bölge yüz sayıları:', collections.Counter(region.tolist()))

# ---------------- Bölge dikişlerinde köşe çoğaltma ----------------
newP, newN, newW, newR, src = [], [], [], [], []
key = {}
tris, triReg = [], []
for fi, q in enumerate(quads):
    r = region[fi]
    ids = []
    for v in q:
        k = (v, r)
        if k not in key:
            key[k] = len(newP)
            newP.append(P[v]); newN.append(N[v]); newW.append(W[v]); newR.append(r); src.append(v)
        ids.append(key[k])
    tris.append([ids[0], ids[1], ids[2]]); tris.append([ids[0], ids[2], ids[3]])
newP = np.array(newP); newN = np.array(newN); newW = np.array(newW); newR = np.array(newR); src = np.array(src)
tris = np.array(tris)
seamV = np.zeros(len(newP), bool)
cnt = collections.Counter(src.tolist())
for i, s0 in enumerate(src):
    if cnt[s0] > 1: seamV[i] = True
# kıyafet hacmi
infl = {SHIRT: 0.011, SHORTS: 0.014, SOCKS: 0.004, BOOTS: 0.007, HAIR: 0.004}
for r, d in infl.items():
    m = newR == r
    newP[m] += newN[m] * d
print('köşe (dikişli): %d, dikiş: %d' % (len(newP), seamV.sum()))

# ---------------- Yüz detay renkleri ----------------
DET = np.zeros((len(newP), 4))
for s in ('L', 'R'):
    e = J['eye.%s____head' % s]
    d = newP - e
    rxy = np.sqrt(d[:, 0] ** 2 + (d[:, 1] * 1.25) ** 2)
    front = (newN[:, 2] > 0.25) & (newP[:, 2] > e[2] - 0.006)
    m = front & (rxy < 0.0145) & (newR == SKIN)
    DET[m] = [0.82, 0.80, 0.76, 1.0]
    m2 = front & (rxy < 0.0072) & (newR == SKIN)
    DET[m2] = [0.10, 0.07, 0.05, 1.0]
    # kaş
    b = (np.abs(newP[:, 0] - e[0] - (0.004 if s == 'L' else -0.004)) < 0.021) & (newP[:, 1] > e[1] + 0.012) & (newP[:, 1] < e[1] + 0.022) & (newN[:, 2] > 0.3) & (newR != HAIR)
    DET[b] = [0.07, 0.05, 0.04, 0.85]
# dudaklar
mouth = (J['oris03.L____head'] + J['oris03.R____head'] + J['oris07.L____head'] + J['oris07.R____head']) / 4
d = newP - mouth
lm = (np.abs(d[:, 0]) < 0.026) & (np.abs(d[:, 1]) < 0.0095) & (d[:, 2] > -0.012) & (newN[:, 2] > 0.2) & (newR == SKIN)
DET[lm] = [0.62, 0.36, 0.33, 0.55]

# ---------------- QEM sadeleştirme (yarım kenar çökertme) ----------------
def simplify(P, tris, locked, weightScale, targets):
    n = len(P)
    tris = tris.copy()
    alive = np.ones(len(tris), bool)
    vf = [set() for _ in range(n)]
    for ti, t in enumerate(tris):
        for v in t: vf[v].add(ti)
    Q = np.zeros((n, 4, 4))
    fn = np.cross(P[tris[:, 1]] - P[tris[:, 0]], P[tris[:, 2]] - P[tris[:, 0]])
    area = np.linalg.norm(fn, axis=1)
    nn = fn / np.maximum(area[:, None], 1e-12)
    for ti, t in enumerate(tris):
        p = np.append(nn[ti], -nn[ti] @ P[t[0]])
        K = np.outer(p, p) * area[ti]
        for v in t: Q[v] += K * weightScale[v]
    # sınır kenarları (dikişler) için dik düzlem cezası
    ec = collections.Counter()
    for t in tris:
        for k in range(3):
            a, b = t[k], t[(k + 1) % 3]; ec[(min(a, b), max(a, b))] += 1
    for t_i, t in enumerate(tris):
        for k in range(3):
            a, b = t[k], t[(k + 1) % 3]
            if ec[(min(a, b), max(a, b))] == 1:
                e = P[b] - P[a]
                pn = np.cross(e, nn[t_i]); l = np.linalg.norm(pn)
                if l < 1e-12: continue
                pn /= l
                p = np.append(pn, -pn @ P[a])
                K = np.outer(p, p) * 50.0
                Q[a] += K; Q[b] += K
    def cost(u, v):
        if locked[u]: return np.inf
        x = np.append(P[v], 1.0)
        return x @ (Q[u] + Q[v]) @ x
    ver = np.zeros(n, int)
    heap = []
    def push_edges(v):
        nb = set()
        for ti in vf[v]:
            nb.update(tris[ti])
        nb.discard(v)
        for u in nb:
            c1 = cost(v, u)
            if np.isfinite(c1): heapq.heappush(heap, (c1, v, u, ver[v], ver[u]))
            c2 = cost(u, v)
            if np.isfinite(c2): heapq.heappush(heap, (c2, u, v, ver[u], ver[v]))
    for v in range(n): push_edges(v)
    live = int(alive.sum())
    results = {}
    targets = sorted(targets, reverse=True)
    removed = np.zeros(n, bool)
    while targets and heap:
        while targets and live <= targets[0]:
            results[targets[0]] = tris[alive].copy(); targets.pop(0)
        if not targets: break
        c, u, v, vu, vv = heapq.heappop(heap)
        if removed[u] or removed[v] or ver[u] != vu or ver[v] != vv: continue
        # u -> v; ters dönen yüz kontrolü
        ok = True
        for ti in vf[u]:
            t = tris[ti]
            if v in t: continue
            old = np.cross(P[t[1]] - P[t[0]], P[t[2]] - P[t[0]])
            tt = [v if x == u else x for x in t]
            new = np.cross(P[tt[1]] - P[tt[0]], P[tt[2]] - P[tt[0]])
            if old @ new <= 1e-12 or np.linalg.norm(new) < 1e-10: ok = False; break
            if (old @ new) / (np.linalg.norm(old) * np.linalg.norm(new) + 1e-20) < 0.2: ok = False; break
        if not ok:
            continue
        for ti in list(vf[u]):
            t = tris[ti]
            if v in t:
                alive[ti] = False; live -= 1
                for x in t: vf[x].discard(ti)
            else:
                tris[ti] = [v if x == u else x for x in t]
                vf[v].add(ti)
        vf[u] = set()
        removed[u] = True
        Q[v] += Q[u]
        ver[v] += 1
        push_edges(v)
    while targets:
        results[targets[0]] = tris[alive].copy(); targets.pop(0)
    return results

headMask = np.array([BONES[np.argmax(w)][0] in ('head', 'neck') for w in newW])
ws = np.where(headMask, 5.0, 1.0)
lods = simplify(newP, tris, seamV, ws, [7200, 2800, 1300])

# ---------------- Dışa aktarım ----------------
def top4(w):
    idx = np.argsort(-w)[:4]
    ww = w[idx]; ww = ww / ww.sum()
    q = np.round(ww * 255).astype(int); q[0] += 255 - q.sum()
    return idx, q
out = bytearray()
out += b'SPLY' + struct.pack('<II', 1, len(BONES))
for n, p, _ in BONES:
    i = BI[n]
    out += n.encode().ljust(16, b'\0') + struct.pack('<i3f', p, *REST[i])
out += struct.pack('<I', 3)
for tcount in (7200, 2800, 1300):
    t = lods[tcount]
    used = np.unique(t)
    remap = -np.ones(len(newP), int); remap[used] = np.arange(len(used))
    out += struct.pack('<II', len(used), t.size)
    for v in used:
        bi, bw = top4(newW[v])
        det = np.clip(np.round(DET[v] * 255), 0, 255).astype(int)
        out += struct.pack('<3f3f4B4B4B4B', *newP[v], *newN[v], *bi, *bw, int(newR[v]), 0, 0, 0, *det)
    out += struct.pack('<%dH' % t.size, *remap[t.flatten()])
    print('LOD: %d üçgen, %d köşe' % (len(t), len(used)))
open(os.path.join(OUT, 'player.bin'), 'wb').write(out)
# animasyon dönüştürücü için iskelet
sk = {'bones': [{'name': n, 'parent': p, 'rest': REST[BI[n]].tolist(), 'tip': TIP[n].tolist()} for n, p, _ in BONES]}
json.dump(sk, open(os.path.join(os.path.dirname(__file__), 'skeleton.json'), 'w'), indent=1)
print('yazıldı: player.bin %d bayt' % len(out))
