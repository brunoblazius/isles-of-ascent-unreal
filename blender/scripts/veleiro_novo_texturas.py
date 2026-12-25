"""Texturas das velas, da bandeira e das cordas do veleiro novo. Rode com o Python do sistema, na raiz do projeto.
A vela grande usa as coordenadas da vista de lado (REF_Veleiro_Novo_lado.png): x 316..612, y 84..300 -> textura inteira."""
import numpy as np, cv2
R = 'SourceArt/Items/Reference/Veleiro_Novo/'; E = 'blender/Itens/Export/'
N = 2048; X0, X1, Y0, Y1 = 316, 612, 84, 300
sx, sy = N / (X1 - X0), N / (Y1 - Y0)
T = lambda p: (int((p[0] - X0) * sx), int((p[1] - Y0) * sy))
rng = np.random.default_rng(7)
def noise(sig, n=N):
    g = cv2.GaussianBlur(rng.normal(0, 1, (n, n)).astype(np.float32), (0, 0), sig); return g / g.std()
def cloth(col):
    weave = (np.sin(np.arange(N) * 2 * np.pi / 6)[None] + np.sin(np.arange(N) * 2 * np.pi / 6)[:, None]) * .5
    v = noise(90) * .030 + noise(22) * .012 + weave * .006 + noise(1.2) * .006
    return np.clip(np.array(col, float)[None, None] * (1 + v[..., None]), 0, 255), weave
CREAM, TEAL, TEAL_L, ROPE = (186, 216, 238), (112, 100, 40), (134, 124, 58), (120, 160, 196)      # BGR
img, weave = cloth(CREAM); h = weave * .15 + noise(30) * .5
def paint(mask, col):
    a = (mask.astype(np.float32) / 255)[..., None]; global img
    t = np.array(col, float)[None, None] * (img / np.array(CREAM, float)); img = img * (1 - a) + np.clip(t, 0, 255) * a
def zig(pts, amp, step, w=7):
    global h
    P = np.array([T(p) for p in pts], float); d = np.r_[0, np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]; L = d[-1]; q = []; k = 0
    for s in np.arange(0, L, step):
        p = np.array([np.interp(s, d, P[:, i]) for i in (0, 1)]); p2 = np.array([np.interp(min(s + 4, L), d, P[:, i]) for i in (0, 1)]); t = (p2 - p) / (np.linalg.norm(p2 - p) + 1e-6)
        q.append(p + np.array([-t[1], t[0]]) * amp * (1 if k % 2 else -1)); k += 1
    q = np.int32(q); sh = np.zeros((N, N), np.uint8); cv2.polylines(sh, [q + 4], False, 150, w + 5, cv2.LINE_AA); paint2 = cv2.GaussianBlur(sh, (0, 0), 3)
    img[:] = img * (1 - paint2[..., None] / 255. * .35); m = np.zeros((N, N), np.uint8); cv2.polylines(m, [q], False, 255, w, cv2.LINE_AA)
    img[:] = img * (1 - m[..., None] / 255.) + np.array(ROPE) * (m[..., None] / 255.); h = h + cv2.GaussianBlur(m, (0, 0), 2) / 255. * 3
def curve(pts, n=80):
    from numpy.polynomial import polynomial as pl
    p = np.array(pts, float); c = pl.polyfit(p[:, 0], p[:, 1], 3); x = np.linspace(p[0, 0], p[-1, 0], n); return list(zip(x, pl.polyval(x, c)))
band = curve([(318, 292), (360, 262), (400, 242), (470, 217), (540, 206), (612, 214)])
m = np.zeros((N, N), np.uint8); cv2.fillPoly(m, [np.int32([T(p) for p in band] + [(N, N), (0, N)])], 255, cv2.LINE_AA); paint(m, TEAL_L)
# facetas claras e escuras de pincel, como na referencia
for x in np.linspace(326, 600, 16):
    q = np.zeros((N, N), np.uint8); w = rng.uniform(8, 20); cv2.fillPoly(q, [np.int32([T((x, 300)), T((x + w, 300)), T((x + w - 26, 180)), T((x - 26, 180))])], 255, cv2.LINE_AA)
    img *= 1 + (cv2.min(q, m)[..., None] / 255.) * rng.uniform(-.07, .08)
for _ in range(16):
    c = np.array([rng.uniform(320, 560), rng.uniform(100, 260)]); q = np.zeros((N, N), np.uint8); cv2.fillPoly(q, [np.int32([T(c + rng.uniform(-28, 28, 2)) for _ in range(4)])], 255, cv2.LINE_AA); img *= 1 + (cv2.GaussianBlur(q, (0, 0), 5)[..., None] / 255.) * rng.uniform(-.022, .022)
zig(band, 17, 26); zig([(328, 168), (345, 152), (364, 143), (392, 118)], 15, 24); zig([(332, 92), (331, 292)], 12, 40, 6)
# a montanha: contorno tirado da imagem de lado, ampliado e alisado
ref = cv2.imread(R + 'REF_Veleiro_Novo_lado.png'); c = ref[140:212, 338:456].astype(np.float32); f = c[..., 2] - c[..., 0]                    # azul tem pouco vermelho
k = 16; f = cv2.GaussianBlur(cv2.resize(f, None, fx=k, fy=k, interpolation=cv2.INTER_CUBIC), (0, 0), k * .45); lo, hi = np.percentile(f, 3), np.percentile(f, 90)
g = np.clip(((lo + hi) / 2 - f) / (hi - lo) * 14 + .5, 0, 1); n, lab, st, _ = cv2.connectedComponentsWithStats((g > .5).astype(np.uint8)); keep = np.isin(lab, [i for i in range(1, n) if st[i, 4] > 4000]).astype(np.uint8); g *= cv2.dilate(keep, np.ones((9, 9), np.uint8))
A = cv2.warpAffine((g * 255).astype(np.uint8), np.float32([[sx / k, 0, (338 - X0) * sx], [0, sy / k, (140 - Y0) * sy]]), (N, N), flags=cv2.INTER_AREA); paint(A, TEAL)
def normal(h, s=1.0):
    dx, dy = cv2.Sobel(h.astype(np.float32), cv2.CV_32F, 1, 0) * s, cv2.Sobel(h.astype(np.float32), cv2.CV_32F, 0, 1) * s
    n = np.dstack([-dx, dy, np.ones_like(dx) * 4]); n /= np.linalg.norm(n, axis=2, keepdims=True); return ((n[..., ::-1] * .5 + .5) * 255).astype(np.uint8)
cv2.imwrite(E + 'T_VeleiroN_Vela_BaseColor.png', np.clip(img, 0, 255).astype(np.uint8)); cv2.imwrite(E + 'T_VeleiroN_Vela_Normal.png', normal(h))
# vela da frente (esquerda) e bandeira azul (direita), lado a lado
img, weave = cloth(CREAM); h = weave * .15 + noise(30) * .4; X0, X1, Y0, Y1, sx, sy = 0, 100, 0, 100, N / 100, N / 100
m = np.zeros((N, N), np.uint8); m[:, N * 3 // 4:] = 255; paint(m, TEAL_L); zig([(1.5, 2), (1.5, 98)], 12, 40, 6); zig([(2, 97.5), (72, 97.5)], 12, 40, 6)
for x in range(76, 100, 5): q = np.zeros((N, N), np.uint8); q[:, int(x * sx):int((x + 2.5) * sx)] = 255; img *= 1 + cv2.GaussianBlur(q, (0, 0), 8)[..., None] / 255. * .10
cv2.imwrite(E + 'T_VeleiroN_Pano_BaseColor.png', np.clip(img, 0, 255).astype(np.uint8)); cv2.imwrite(E + 'T_VeleiroN_Pano_Normal.png', normal(h))
# madeira das vergas, do mastro e do leme: as tabuas do primeiro veleiro no tom do casco gerado
w = cv2.imread(E + 'T_Veleiro_Tabuas_BaseColor.png').astype(np.float32); c = cv2.imread(E + 'T_VeleiroN_BaseColor.png').astype(np.float32).reshape(-1, 3)
c = c[(c[:, 2] > c[:, 0] * 1.35) & (c.sum(1) > 90)]; print('madeira', w.reshape(-1, 3).mean(0).round(), '->', np.median(c, 0).round())
k = np.median(c, 0) / w[int(.02 * w.shape[0]):int(.7 * w.shape[0])].reshape(-1, 3).mean(0)
H = w.shape[0]; t = np.clip(w * k, 0, 255); y = int(H * .765)                       # faixa de baixo: ferragem dourada
g = w[y:].mean(2, keepdims=True); t[y:] = np.clip(g / g.mean() * np.array((70, 128, 188.)), 0, 255); cv2.imwrite(E + 'T_VeleiroN_Tabuas_BaseColor.png', t.astype(np.uint8))
