"""Textura das velas e da flamula do veleiro grande (Reference/Veleiro_Grande). Rode com o Python do sistema, na raiz do projeto.
u 0..0.8 = vela grande (0 popa, 0.8 mastro; v 0 retranca, 1 carangueja). u 0.82..1 = pano liso: azul embaixo (v < .45), creme em cima."""
import numpy as np, cv2
E = 'blender/Itens/Export/'; N = 4096; rng = np.random.default_rng(7); US = .8
CREAM, BLUE, WHITE = (np.array(c, float) for c in ((190, 212, 236), (104, 78, 44), (206, 222, 240)))      # BGR
yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
def noise(sig):
    s = max(1, int(sig // 3)); g = cv2.GaussianBlur(rng.normal(0, 1, (N // s + 1, N // s + 1)).astype(np.float32), (0, 0), sig / s); g = cv2.resize(g, (N, N), interpolation=cv2.INTER_CUBIC); return g / g.std()
# contorno da vela na referencia, em pixels de REF_Boreste
LE = np.array(((133, 115), (160, 142), (185, 153), (225, 156), (262, 150), (300, 133), (330, 108), (348, 88)), float); FT = np.array(((88, 348), (150, 346), (200, 347), (260, 357), (330, 374), (409, 388)), float); HD = np.array(((115, 133), (400, 185)), float)
luff = lambda y: 400 + (y - 185) / 203 * 9
def uv(p):
    x, y = p; f = np.interp(x, FT[:, 0], FT[:, 1]); h = np.interp(x, HD[:, 0], HD[:, 1]); l = np.interp(y, LE[:, 0], LE[:, 1]); return np.array(((x - l) / (luff(y) - l) * US * N, (1 - (f - y) / (f - h)) * N * 0 + (1 - (f - y) / (f - h)) * N))
px = lambda P: np.int32([uv(p) for p in P])
weave = (np.sin(xx * 2 * np.pi / 9) + np.sin(yy * 2 * np.pi / 9)) * .5
fold = np.sin(yy / N * 2 * np.pi * 3.2 + noise(420) * .8) * .5 + noise(260) * .5
shade = 1 + fold * .022 + noise(70) * .012 + weave * .014 + noise(1.6) * .010
col = np.full((N, N, 3), CREAM); h = fold * 6 + weave * .4
def fill(P, c, raw=False):
    global col, h
    m = np.zeros((N, N), np.uint8); cv2.fillPoly(m, [np.int32(P) if raw else px(P)], 255, cv2.LINE_AA); a = m[..., None] / 255.; col = col * (1 - a) + c * a; h = h + cv2.GaussianBlur(m, (0, 0), 4) / 255. * 5
B = [uv((x, np.interp(x, (150, 200, 270, 340, 405), (262, 264, 275, 295, 312)))) for x in np.linspace(152, 405, 30)]; B[0][0] = 0; B[-1][0] = US * N
fill(B + [(US * N, N), (0, N)], BLUE, True); m = np.zeros((N, N), np.uint8); cv2.polylines(m, [np.int32(B)], False, 255, 20, cv2.LINE_AA); a = m[..., None] / 255.; col = col * (1 - a) + WHITE * a
col[N - 34:, :int(US * N)] = WHITE
for P in ([(169, 276.5), (180, 291), (222.5, 296), (260, 338.5), (305, 316), (351, 321), (365, 314), (300, 302.5), (260, 326.5), (230, 287.5)], [(185, 298), (219, 302.5), (231, 310.5), (193, 308.5)], [(202, 313), (232, 314), (240, 320.5), (209, 319.5)],
          [(300, 321), (342.5, 326), (331.5, 333.5), (295, 326.5)], [(286, 327.5), (319, 334.5), (308.5, 339), (281, 330.5)], [(262.5, 295), (273.5, 306), (262.5, 316), (252.5, 305)]): fill(P, WHITE)
col[int(.55 * N):, int(.82 * N):] = BLUE; col[:int(.55 * N), int(.82 * N):] = CREAM
for v in np.linspace(.125, .875, 7):                                                         # costuras dos panos
    y = int((1 - v) * N); cv2.line(q := np.zeros((N, N), np.uint8), (0, y), (int(US * N), y), 255, 5, cv2.LINE_AA); a = cv2.GaussianBlur(q, (0, 0), 1.5)[..., None] / 255.; col = col * (1 - a * .12); h = h - a[..., 0] * 5
s = int(US * N); e = np.minimum(np.minimum(xx, s - xx), np.minimum(yy, N - yy)); edge = np.where(xx < s, np.exp(-np.clip(e, 0, None) / 70) * .16, 0)
img = col * (shade * (1 - edge))[..., None]
dx, dy = cv2.Sobel(h.astype(np.float32), cv2.CV_32F, 1, 0), cv2.Sobel(h.astype(np.float32), cv2.CV_32F, 0, 1); n = np.dstack([-dx, dy, np.full_like(dx, 7)]); n /= np.linalg.norm(n, axis=2, keepdims=True)
cv2.imwrite(E + 'T_VeleiroG_Vela_BaseColor.png', np.clip(img, 0, 255).astype(np.uint8)); cv2.imwrite(E + 'T_VeleiroG_Vela_Normal.png', cv2.resize(((n[..., ::-1] * .5 + .5) * 255).astype(np.uint8), (2048, 2048), interpolation=cv2.INTER_AREA))
cv2.imwrite('C:/Users/Bruno Blazius/AppData/Local/Temp/claude/s/655987477378/scratchpad/vela_tex.png', cv2.resize(np.clip(img, 0, 255).astype(np.uint8), (900, 900), interpolation=cv2.INTER_AREA))
