#!/usr/bin/env python3
"""CMU (cgspeed BVH) hareket yakalama verisini oyun iskeletine aktarır -> assets/anims.bin
Yöntem: kaynak eklemin dünya dönüşü x dinlenme hizalaması = hedef kemiğin dünya dönüşü."""
import numpy as np, json, struct, os, sys, re
from qmath import *

HERE = os.path.dirname(os.path.abspath(__file__))
CMU = '/home/claude/ext/cmu-mocap/data'
SK = json.load(open(os.path.join(HERE, 'skeleton.json')))['bones']
NB = len(SK)
TPAR = [b['parent'] for b in SK]
TREST = np.array([b['rest'] for b in SK])
TTIP = np.array([b['tip'] for b in SK])
MAP = {'hips': 'Hips', 'spine1': 'LowerBack', 'spine2': 'Spine', 'chest': 'Spine1', 'neck': 'Neck', 'head': 'Head',
       'clav.L': 'LeftShoulder', 'uarm.L': 'LeftArm', 'farm.L': 'LeftForeArm', 'hand.L': 'LeftHand',
       'clav.R': 'RightShoulder', 'uarm.R': 'RightArm', 'farm.R': 'RightForeArm', 'hand.R': 'RightHand',
       'thigh.L': 'LeftUpLeg', 'shin.L': 'LeftLeg', 'foot.L': 'LeftFoot', 'toe.L': 'LeftToeBase',
       'thigh.R': 'RightUpLeg', 'shin.R': 'RightLeg', 'foot.R': 'RightFoot', 'toe.R': 'RightToeBase'}
SRC_CHILD = {'Hips': 'LowerBack', 'LowerBack': 'Spine', 'Spine': 'Spine1', 'Spine1': 'Neck', 'Neck': 'Neck1',
             'Neck1': 'Head', 'LeftHand': 'LeftFingerBase', 'RightHand': 'RightFingerBase',
             'LHipJoint': 'LeftUpLeg', 'RHipJoint': 'RightUpLeg'}

def load_bvh(path):
    hier, motion = open(path).read().split('MOTION')
    toks = hier.replace('{', ' { ').replace('}', ' } ').split()
    joints, stack, pending, i = [], [], None, 0
    while i < len(toks):
        t = toks[i]
        if t in ('ROOT', 'JOINT'):
            joints.append([toks[i + 1], stack[-1][1] if stack else -1, None, [], None])
            pending = ('joint', len(joints) - 1); i += 2
        elif t == 'End':
            pending = ('end', stack[-1][1]); i += 2
        elif t == '{':
            stack.append(pending); i += 1
        elif t == '}':
            stack.pop(); i += 1
        elif t == 'OFFSET':
            off = np.array([float(x) for x in toks[i + 1:i + 4]]); kind, idx = stack[-1]
            if kind == 'joint': joints[idx][2] = off
            else: joints[idx][4] = off
            i += 4
        elif t == 'CHANNELS':
            n = int(toks[i + 1]); joints[stack[-1][1]][3] = toks[i + 2:i + 2 + n]; i += 2 + n
        else:
            i += 1
    lines = motion.strip().split('\n')
    nf = int(lines[0].split(':')[1]); ft = float(lines[1].split(':')[1])
    data = np.array([[float(x) for x in l.split()] for l in lines[2:2 + nf]])
    return joints, data, ft

def source_globals(joints, data):
    nf = len(data)
    nj = len(joints)
    G = np.zeros((nf, nj, 4)); Pos = np.zeros((nf, nj, 3))
    col = 0
    loc = []
    for j in joints:
        ch = j[3]
        rot = [c[0] for c in ch if c.endswith('rotation')]
        rc = [k for k, c in enumerate(ch) if c.endswith('rotation')]
        pc = [k for k, c in enumerate(ch) if c.endswith('position')]
        loc.append((col, rot, rc, pc))
        col += len(ch)
    for ji, j in enumerate(joints):
        c0, rot, rc, pc = loc[ji]
        ang = data[:, [c0 + k for k in rc]]
        q = euler_to_quat(''.join(rot), ang)
        p = j[1]
        if p < 0:
            G[:, ji] = q
            Pos[:, ji] = data[:, [c0 + k for k in pc]] if pc else j[2]
        else:
            G[:, ji] = qmul(G[:, p], q)
            Pos[:, ji] = Pos[:, p] + qrot(G[:, p], np.broadcast_to(j[2], (nf, 3)))
    return G, Pos

def rest_positions(joints):
    P = np.zeros((len(joints), 3))
    for i, j in enumerate(joints):
        P[i] = j[2] if j[1] < 0 else P[j[1]] + j[2]
    return P

def secondary_for(d):
    d = d / np.linalg.norm(d)
    return np.array([0, 1.0, 0]) if abs(d[2]) > 0.75 else np.array([0, 0, 1.0])

def alignment(joints):
    names = [j[0] for j in joints]
    SP = rest_positions(joints)
    A = np.zeros((NB, 4))
    for bi, b in enumerate(SK):
        s = names.index(MAP[b['name']])
        # tercih edilen çocuk zincirinde sıfır olmayan ilk ofseti bul
        sd = np.zeros(3); cur = MAP[b['name']]
        for _ in range(4):
            nxt = SRC_CHILD.get(cur)
            if nxt is None or nxt not in names:
                kids = [k for k, j in enumerate(joints) if j[1] == names.index(cur)]
                if not kids:
                    e = joints[names.index(cur)][4]
                    sd = SP[names.index(cur)] - SP[s] + (e if e is not None else np.array([0, 1.0, 0]))
                    break
                nxt = joints[kids[0]][0]
            sd = SP[names.index(nxt)] - SP[s]
            if np.linalg.norm(sd) > 1e-3: break
            cur = nxt
        td = TTIP[bi] - TREST[bi]
        Fs = frame_quat(sd, secondary_for(sd))
        Ft = frame_quat(td, secondary_for(td))
        A[bi] = qmul(Fs, qconj(Ft))
    return A, SP

def retarget(path):
    joints, data, ft = load_bvh(path)
    data = data[4:]  # ilk kare(ler) çoğunlukla T-pozu
    G, Pos = source_globals(joints, data)
    names = [j[0] for j in joints]
    A, SP = alignment(joints)
    nf = len(data)
    Gt = np.zeros((nf, NB, 4))
    for bi, b in enumerate(SK):
        s = names.index(MAP[b['name']])
        Gt[:, bi] = qnorm(qmul(G[:, s], np.broadcast_to(A[bi], (nf, 4))))
    # ölçek: bacak uzunluğu oranı
    sl = np.linalg.norm(SP[names.index('LeftFoot')] - SP[names.index('LeftUpLeg')])
    tl = np.linalg.norm(TREST[16] - TREST[14])
    scale = tl / sl
    src_mid = (Pos[:, names.index('LeftUpLeg')] + Pos[:, names.index('RightUpLeg')]) * 0.5 * scale
    off = (TREST[14] + TREST[18]) * 0.5 - TREST[0]
    root = src_mid - qrot(Gt[:, 0], np.broadcast_to(off, (nf, 3)))
    return Gt, root, ft

def fk(Gt, root):
    """Hedef iskelet dünya eklem konumları (kök = verilen kalça konumu)."""
    nf = len(Gt)
    J = np.zeros((nf, NB, 3))
    for i in range(NB):
        p = TPAR[i]
        if p < 0:
            J[:, i] = root
        else:
            J[:, i] = J[:, p] + qrot(Gt[:, p], np.broadcast_to(TREST[i] - TREST[p], (nf, 3)))
    return J

def to_local(Gt):
    L = np.zeros_like(Gt)
    for i in range(NB):
        p = TPAR[i]
        L[:, i] = Gt[:, i] if p < 0 else qnorm(qmul(qconj(Gt[:, p]), Gt[:, i]))
    return L

def resample(Gt, root, ft, fps=30.0):
    nf = len(Gt)
    T = (nf - 1) * ft
    n2 = int(T * fps) + 1
    t = np.arange(n2) / fps / ft
    i0 = np.clip(np.floor(t).astype(int), 0, nf - 1); i1 = np.clip(i0 + 1, 0, nf - 1)
    a = (t - i0)[:, None]
    Gr = np.zeros((n2, NB, 4))
    for b in range(NB):
        Gr[:, b] = qslerp(Gt[i0, b], Gt[i1, b], a)
    Rr = root[i0] * (1 - a) + root[i1] * a
    return Gr, Rr

def yaw_rotate(Gt, root, ang, center):
    center = np.array([center[0], 0.0, center[2]])  # yükseklik korunur
    q = qaxis([0, 1, 0], ang)
    Gt2 = qnorm(qmul(np.broadcast_to(q, Gt.shape), Gt))
    r = qrot(np.broadcast_to(q, root.shape[:-1] + (4,)), root - center)
    return Gt2, r

if __name__ == '__main__' and len(sys.argv) > 1 and sys.argv[1] == 'analyze':
    for f in sys.argv[2:]:
        Gt, root, ft = retarget(f)
        Gt, root = resample(Gt, root, ft)
        J = fk(Gt, root)
        v = np.linalg.norm(np.diff(root[:, [0, 2]], axis=0), axis=1) * 30
        lf, rf = J[:, 17, 1], J[:, 21, 1]
        print(os.path.basename(f), 'kare %d, süre %.1fs' % (len(Gt), len(Gt) / 30), 'hız ort %.2f maks %.2f' % (v.mean(), v.max()))
        print('  hız(0.5s): ' + ' '.join('%.1f' % x for x in v[::15]))
        print('  kök y: %.2f..%.2f  ayak min %.3f' % (root[:, 1].min(), root[:, 1].max(), min(lf.min(), rf.min())))

# ======================= Klip üretimi =======================
FPS = 30.0
B = {b['name']: i for i, b in enumerate(SK)}
MIRROR = [B[n.replace('.L', '.X').replace('.R', '.L').replace('.X', '.R')] for n in [b['name'] for b in SK]]

def hips_yaw(Gt):
    f = qrot(Gt[:, 0], np.array([0, 0, 1.0]))
    return np.arctan2(f[:, 0], f[:, 2])

def strikes(J, foot):
    h = J[:, foot, 1]
    hp = np.pad(h, 1, mode='edge'); hs = (hp[:-2] + hp[1:-1] + hp[2:]) / 3
    v = np.r_[0, np.linalg.norm(np.diff(J[:, foot, [0, 2]], axis=0), axis=1) * FPS]
    vmax = np.percentile(v, 90)
    stance = (hs < hs.min() + 0.035) & (v < 0.35 * vmax)
    out = []
    for i in range(1, len(h)):
        if stance[i] and not stance[i - 1]:
            if not out or i - out[-1] > 6: out.append(i)
    return out

def loop_fix(L, R):
    """L: (n+1, NB, 4) son kare = ilk faz. Farkı döngüye yayar, n kare döner."""
    n = len(L) - 1
    d = qnorm(qmul(L[0], qconj(L[n])))
    I = np.zeros_like(d); I[..., 3] = 1
    out = np.zeros((n, NB, 4)); Ro = np.zeros((n, 3))
    for t in range(n):
        a = t / n
        c = qslerp(I, d, np.full((NB, 1), a))
        out[t] = qnorm(qmul(c, L[t]))
        Ro[t] = R[t] + (R[0] - R[n]) * a
    return out, Ro

def clip_locomotion(path, travel_dir=(0, 0, 1), face_offset=0.0):
    Gt, root, ft = retarget(path)
    Gt, root = resample(Gt, root, ft)
    J = fk(Gt, root)
    ls, rs = strikes(J, B['foot.L']), strikes(J, B['foot.R'])
    full = [(a, b) for a, b in zip(ls, ls[1:]) if 0.45 * FPS <= b - a <= 1.5 * FPS]
    half = False
    if full:
        s0, s1 = full[len(full) // 2]
    else:
        ev = sorted([(i, 'L') for i in ls] + [(i, 'R') for i in rs])
        hp = [(a[0], b[0]) for a, b in zip(ev, ev[1:]) if a[1] != b[1] and 0.2 * FPS <= b[0] - a[0] <= 0.75 * FPS]
        if not hp: raise RuntimeError('döngü yok: ' + path)
        s0, s1 = hp[len(hp) // 2]; half = True
    disp = root[s1] - root[s0]; disp[1] = 0
    speed = np.linalg.norm(disp) / ((s1 - s0) / FPS)
    cur = np.arctan2(disp[0], disp[2]); want = np.arctan2(travel_dir[0], travel_dir[2])
    Gt2, r2 = yaw_rotate(Gt, root, want - cur + face_offset, root[s0])
    lin = np.array([r2[s0] + (r2[s1] - r2[s0]) * (t - s0) / (s1 - s0) for t in range(len(r2))])
    r3 = r2.copy(); r3[:, 0] -= lin[:, 0]; r3[:, 2] -= lin[:, 2]
    L = to_local(Gt2)[s0:s1 + 1]; R = r3[s0:s1 + 1]
    if half:
        Lm, Rm = mirror(L, R)
        L = np.concatenate([L[:-1], Lm]); R = np.concatenate([R[:-1], Rm])
        L = np.concatenate([L, L[:1]]); R = np.concatenate([R, R[:1]])
        L = L[:-1] if False else L
        # son kare = ilk faz olacak şekilde: [h0..h(n-1), m0..m(n-1)] + h0
        n = s1 - s0
        L = np.concatenate([to_local(Gt2)[s0:s1], mirror(to_local(Gt2)[s0:s1 + 1], r3[s0:s1 + 1])[0][:-1], to_local(Gt2)[s0:s0 + 1]])
        R = np.concatenate([r3[s0:s1], mirror(to_local(Gt2)[s0:s1 + 1], r3[s0:s1 + 1])[1][:-1], r3[s0:s0 + 1]])
    Lc, Rc = loop_fix(L, R)
    Rc[:, 1] -= TREST[0][1]
    return Lc, Rc, {'speed': speed}

def clip_window(path, c0, c1, face_frame=None, face_dir=(0, 0, 1), center_frame=None, inplace=False):
    Gt, root, ft = retarget(path)
    Gt, root = resample(Gt, root, ft)
    c0 = max(0, c0); c1 = min(len(Gt), c1)
    ff = c0 if face_frame is None else face_frame
    cur = hips_yaw(Gt[ff:ff + 1])[0]
    want = np.arctan2(face_dir[0], face_dir[2])
    cf = c0 if center_frame is None else center_frame
    Gt2, r2 = yaw_rotate(Gt, root, want - cur, root[cf])
    r2 = r2[c0:c1]
    if inplace:
        r2[:, 0] -= np.linspace(r2[0, 0], r2[-1, 0], len(r2)); r2[:, 2] -= np.linspace(r2[0, 2], r2[-1, 2], len(r2))
    r2[:, 1] -= TREST[0][1]
    return to_local(Gt2)[c0:c1], r2

def kick_clip(path, pre=0.72, post=0.6):
    Gt, root, ft = retarget(path)
    Gt, root = resample(Gt, root, ft)
    J = fk(Gt, root)
    vr = np.r_[0, np.linalg.norm(np.diff(J[:, B['foot.R']], axis=0), axis=1) * FPS]
    c = int(np.argmax(vr))
    a, b = c - int(pre * FPS), c + int(post * FPS)
    # tekme yönü: ayağın temas anındaki yatay hızı
    kd = J[c + 1, B['foot.R']] - J[c - 1, B['foot.R']]; kd[1] = 0
    L, R = clip_window(path, a, b, face_frame=c, center_frame=c)
    # yüzü tekme yönüne çevir
    cur = np.arctan2(kd[0], kd[2])
    hy = hips_yaw(Gt[c:c + 1])[0]
    return L, R, {'contact': (c - max(a, 0)) / FPS, 'footspeed': float(vr[c])}

def mirror(L, R):
    L2 = L[:, MIRROR] * np.array([1, -1, -1, 1.0])
    R2 = R * np.array([-1, 1, 1.0])
    return L2, R2

def write_clips(clips, path):
    out = bytearray(b'SANM') + struct.pack('<II', 1, len(clips))
    for name, L, R, loop, meta in clips:
        m = [meta.get(k, 0.0) for k in ('speed', 'contact', 'footspeed', 'apex', 'x4', 'x5')]
        out += name.encode().ljust(24, b'\0') + struct.pack('<IfI6f', len(L), FPS, 1 if loop else 0, *m)
        q = np.clip(np.round(qnorm(L) * 32767), -32767, 32767).astype('<i2')
        for t in range(len(L)):
            out += struct.pack('<3f', *R[t]) + q[t].tobytes()
        print('  %-14s %3d kare %s %s' % (name, len(L), 'döngü' if loop else '', ' '.join('%s=%.2f' % kv for kv in meta.items())))
    open(path, 'wb').write(out)

def build_all():
    D = CMU + '/'
    clips = []
    # idle: ayakta bekleme (10_01 başı)
    L, R = clip_window(D + '010/10_01.bvh', 0, 54, inplace=True)
    Lc, Rc = loop_fix(np.concatenate([L, L[:1]]), np.concatenate([R, R[:1]]))
    clips.append(('idle', Lc, Rc, True, {}))
    for name, f in (('walk', '035/35_01.bvh'), ('jog', '016/16_35.bvh'), ('run', '016/16_45.bvh'), ('sprint', '078/78_06.bvh')):
        L, R, m = clip_locomotion(D + f)
        clips.append((name, L, R, True, m))
    # geri geri yürüme: yüz +Z, hareket -Z
    try:
        L, R, m = clip_locomotion(D + '076/76_11.bvh', travel_dir=(0, 0, -1))
        clips.append(('backpedal', L, R, True, m))
    except Exception as e:
        print('backpedal atlandı', e)
    L, R, m = kick_clip(D + '010/10_03.bvh')
    clips.append(('kick_shot_R', L, R, False, m))
    L2, R2 = mirror(L, R); clips.append(('kick_shot_L', L2, R2, False, m))
    L, R, m = kick_clip(D + '010/10_01.bvh')
    clips.append(('kick_pass_R', L, R, False, m))
    L2, R2 = mirror(L, R); clips.append(('kick_pass_L', L2, R2, False, m))
    # zıplama (kafa vuruşu/sevinç): 49_02 ilk büyük zıplama
    Gt, root, ft = retarget(D + '049/49_02.bvh'); Gt, root = resample(Gt, root, ft)
    pk = int(np.argmax(root[:300, 1]))
    L, R = clip_window(D + '049/49_02.bvh', pk - 18, pk + 16, face_frame=pk, center_frame=pk - 18, inplace=True)
    clips.append(('jump', L, R, False, {'apex': 18 / FPS}))
    # çalım/fake (78_20), dönüş (78_13)
    L, R = clip_window(D + '078/78_20.bvh', 0, 58, inplace=True)
    clips.append(('feint', L, R, False, {}))
    L, R = clip_window(D + '078/78_13.bvh', 0, 44, inplace=True)
    clips.append(('spin', L, R, False, {}))
    # topu yerden alma (kaleci)
    Gt, root, ft = retarget(D + '064/64_26.bvh'); Gt, root = resample(Gt, root, ft)
    J = fk(Gt, root)
    low = int(np.argmin(J[:, B['hand.R'], 1]))
    L, R = clip_window(D + '064/64_26.bvh', low - 25, low + 25, face_frame=low, center_frame=low - 25, inplace=True)
    clips.append(('pickup', L, R, False, {'contact': 25 / FPS}))
    write_clips(clips, os.path.join(HERE, '..', 'assets', 'anims.bin'))

if __name__ == '__main__' and len(sys.argv) > 1 and sys.argv[1] == 'build':
    build_all()
