# numpy kuaterniyon yardımcıları (x, y, z, w)
import numpy as np

def qmul(a, b):
    ax, ay, az, aw = np.moveaxis(a, -1, 0)
    bx, by, bz, bw = np.moveaxis(b, -1, 0)
    return np.stack([aw*bx + ax*bw + ay*bz - az*by,
                     aw*by - ax*bz + ay*bw + az*bx,
                     aw*bz + ax*by - ay*bx + az*bw,
                     aw*bw - ax*bx - ay*by - az*bz], -1)

def qconj(q):
    return q * np.array([-1, -1, -1, 1.0])

def qrot(q, v):
    u = q[..., :3]
    w = q[..., 3:4]
    t = 2.0 * np.cross(u, v)
    return v + w * t + np.cross(u, t)

def qaxis(axis, ang):
    axis = np.asarray(axis, float)
    axis = axis / np.linalg.norm(axis)
    s = np.sin(ang / 2.0)
    return np.array([axis[0]*s, axis[1]*s, axis[2]*s, np.cos(ang / 2.0)])

def qnorm(q):
    return q / np.linalg.norm(q, axis=-1, keepdims=True)

def qfrom_mat(m):
    # 3x3 dönüş matrisinden kuaterniyon
    t = m[0, 0] + m[1, 1] + m[2, 2]
    if t > 0:
        s = np.sqrt(t + 1.0) * 2
        return qnorm(np.array([(m[2, 1]-m[1, 2])/s, (m[0, 2]-m[2, 0])/s, (m[1, 0]-m[0, 1])/s, 0.25*s]))
    if m[0, 0] > m[1, 1] and m[0, 0] > m[2, 2]:
        s = np.sqrt(1.0 + m[0, 0] - m[1, 1] - m[2, 2]) * 2
        return qnorm(np.array([0.25*s, (m[0, 1]+m[1, 0])/s, (m[0, 2]+m[2, 0])/s, (m[2, 1]-m[1, 2])/s]))
    if m[1, 1] > m[2, 2]:
        s = np.sqrt(1.0 + m[1, 1] - m[0, 0] - m[2, 2]) * 2
        return qnorm(np.array([(m[0, 1]+m[1, 0])/s, 0.25*s, (m[1, 2]+m[2, 1])/s, (m[0, 2]-m[2, 0])/s]))
    s = np.sqrt(1.0 + m[2, 2] - m[0, 0] - m[1, 1]) * 2
    return qnorm(np.array([(m[0, 2]+m[2, 0])/s, (m[1, 2]+m[2, 1])/s, 0.25*s, (m[1, 0]-m[0, 1])/s]))

def frame_quat(primary, secondary):
    """Birincil eksen +Y'ye, ikincil eksen +Z'ye karşılık gelen çerçevenin dünya dönüşü."""
    y = primary / np.linalg.norm(primary)
    z = secondary - y * np.dot(secondary, y)
    z = z / np.linalg.norm(z)
    x = np.cross(y, z)
    m = np.stack([x, y, z], 1)  # sütunlar
    return qfrom_mat(m)

def qslerp(a, b, t):
    d = np.sum(a * b, -1, keepdims=True)
    b = np.where(d < 0, -b, b)
    d = np.abs(d)
    out = np.where(d > 0.9995, qnorm(a + (b - a) * t), 0)
    th = np.arccos(np.clip(d, -1, 1))
    s = np.sin(th)
    s = np.where(s < 1e-6, 1e-6, s)
    sl = (np.sin((1 - t) * th) * a + np.sin(t * th) * b) / s
    return np.where(d > 0.9995, qnorm(a + (b - a) * t), sl)

def euler_to_quat(order, angles_deg):
    """BVH: kanallar listelendiği sırayla çarpılır (R = R1 * R2 * R3)."""
    q = np.zeros(angles_deg.shape[:-1] + (4,))
    q[..., 3] = 1
    axes = {'X': [1, 0, 0], 'Y': [0, 1, 0], 'Z': [0, 0, 1]}
    for i, ax in enumerate(order):
        a = np.radians(angles_deg[..., i])
        s, c = np.sin(a / 2), np.cos(a / 2)
        r = np.zeros(q.shape)
        r[..., 3] = c
        k = 'XYZ'.index(ax)
        r[..., k] = s
        q = qmul(q, r)
    return q

def yaw_of(q):
    # +Z'nin XZ düzlemindeki yönü (açı, atan2(x, z))
    f = qrot(q, np.array([0, 0, 1.0]))
    return np.arctan2(f[..., 0], f[..., 2])
