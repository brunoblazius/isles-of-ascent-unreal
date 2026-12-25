"""Texturas da vela e da corda do veleiro pequeno (cores tiradas de REF_Barcos_Evolucao.png). Rode com o Python do sistema."""
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
R = sys.argv[1] + '/'; N = 2048; rng = np.random.default_rng(4)
OUT = R + 'blender/Itens/Export/'
# cantos da vela na textura (px): amura (junto ao mastro, embaixo), topo, punho (popa)
T, H, C = (1900, 1880), (1500, 130), (130, 1690)
ref = Image.open(R + 'SourceArt/Items/Reference/REF_Barcos_Evolucao.png').convert('RGB').crop((1440, 0, 1690, 260)).resize((1000, 1040), Image.LANCZOS)
src = np.array([(172, 890), (290, 185), (770, 668)], float)
A = np.linalg.solve(np.c_[np.array([T, H, C], float), np.ones(3)], src)
base = ref.transform((N, N), Image.AFFINE, tuple(np.r_[A[:, 0], A[:, 1]]), Image.BICUBIC)
def noise(cells, blur=0):
    n = Image.fromarray((rng.random((cells, cells)) * 255).astype('uint8')).resize((N, N), Image.BICUBIC)
    return np.asarray(n, float) / 127.5 - 1
lum = np.asarray(base.convert('L').filter(ImageFilter.GaussianBlur(26)), float)
y, x = np.mgrid[0:N, 0:N].astype(float)
inside = Image.new('L', (N, N), 0); ImageDraw.Draw(inside).polygon([T, H, C], fill=255); ins = np.asarray(inside) > 0
tone = np.clip((lum - np.median(lum[ins])) / 80, -.45, .35) * np.asarray(inside.filter(ImageFilter.GaussianBlur(40)), float) / 255
# pregas que saem dos cantos
fold = np.zeros((N, N))
for (cx, cy), k, reach in ((T, 17, 620), (H, 15, 700), (C, 19, 800)):
    d = np.hypot(x - cx, y - cy); a = np.arctan2(y - cy, x - cx)
    fold += np.sin(a * k + noise(9) * 1.1) * np.exp(-(d / reach) ** 2) * np.clip(d / 90, 0, 1)
weave = (np.sin(x * 2 * np.pi / 7) + np.sin(y * 2 * np.pi / 7)) * .5
height = fold * .55 + weave * .05 + noise(14) * .16
shade = 1 + tone * .55 + fold * .085 + noise(12) * .05 + noise(90) * .035 + weave * .022 + noise(700) * .03
col = np.array([238, 194, 148])[None, None] * shade[..., None]
img = Image.fromarray(np.clip(col, 0, 255).astype('uint8')); hi = Image.new('F', (N, N), 0)
P = lambda a, b, c: tuple(a * np.array(T) + b * np.array(H) + c * np.array(C))
def patch(center, w, h, ang, rgb):
    c, s = np.cos(ang), np.sin(ang); q = [(center[0] + c * u - s * v, center[1] + s * u + c * v) for u, v in ((-w, -h), (w, -h * .9), (w * .94, h), (-w * 1.05, h * .95))]
    lay = Image.new('L', (N, N), 0); ImageDraw.Draw(lay).polygon(q, fill=255)
    grain = Image.fromarray(np.clip(np.array(rgb)[None, None] * (shade * .5 + .5 + noise(300) * .05)[..., None], 0, 255).astype('uint8'))
    shadow = lay.filter(ImageFilter.GaussianBlur(9)); img.paste(Image.new('RGB', (N, N), (120, 84, 50)), (5, 9), shadow.point(lambda v: int(v * .55)))
    img.paste(grain, mask=lay); ImageDraw.Draw(hi).polygon(q, fill=.35); stitch(q + [q[0]], 15, inset=13, center=center, cross=True)
def stitch(pts, step, inset=0, center=None, cross=False, dark=(92, 58, 32)):
    d, dh = ImageDraw.Draw(img), ImageDraw.Draw(hi)
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        L = np.hypot(x1 - x0, y1 - y0); ux, uy = (x1 - x0) / L, (y1 - y0) / L; nx, ny = -uy, ux
        if center is not None and (center[0] - x0) * nx + (center[1] - y0) * ny < 0: nx, ny = -nx, -ny
        for t in np.arange(step, L - step * .5, step * 2.6):
            j = rng.normal(0, 2); px, py = x0 + ux * t + nx * (inset * .2 + j * .4), y0 + uy * t + ny * (inset * .2 + j * .4)
            e = (px + (nx * 24 if cross else ux * step * 1.35), py + (ny * 24 if cross else uy * step * 1.35)); b = (px - (nx * 8 if cross else 0), py - (ny * 8 if cross else 0))
            d.line([(b[0] + 2, b[1] + 4), (e[0] + 2, e[1] + 4)], fill=(138, 100, 64), width=9); d.line([b, e], fill=dark, width=6); dh.line([b, e], fill=.6, width=7)
def seam(a, b, bend):
    a, b = np.array(a), np.array(b); n = np.array([-(b - a)[1], (b - a)[0]]) / np.hypot(*(b - a))
    pts = [tuple(a + (b - a) * t + n * bend * np.sin(np.pi * t)) for t in np.linspace(0, 1, 14)]
    ImageDraw.Draw(hi).line(pts, fill=-.45, width=8); ImageDraw.Draw(img).line(pts, fill=(168, 128, 84), width=7)
    ImageDraw.Draw(img).line([(p + 7, q) for p, q in pts], fill=(228, 196, 150), width=5); stitch(pts, 13, inset=60)
# panos costurados, da valuma (borda da popa) ate a esteira
for t, u, bend in ((.24, .27, 22), (.50, .53, -18), (.75, .76, 14)): seam(P(0, 1 - t, t), P(1 - u, 0, u), bend)
patch(P(.42, .22, .36), 150, 118, .22, (188, 141, 92)); patch(P(.30, .55, .15), 88, 108, -.3, (150, 128, 108)); patch(P(.18, .16, .66), 96, 74, .5, (198, 152, 104))
# borda mais escura e gasta
edge = np.asarray(inside.filter(ImageFilter.GaussianBlur(34)), float) / 255; col = np.asarray(img, float) * (1 - np.clip(1.02 - edge, 0, .5) * .42)[..., None]
Image.fromarray(np.clip(col, 0, 255).astype('uint8')).save(OUT + 'T_Veleiro_Vela_BaseColor.png')
h = height + np.asarray(hi.filter(ImageFilter.BoxBlur(2)) if False else hi, float) * .5; h = np.asarray(Image.fromarray(h.astype('float32')).resize((N, N)), float)
gx, gy = np.gradient(h, axis=1) * 5, np.gradient(h, axis=0) * 5; n = np.dstack([-gx, gy, np.ones_like(h)]); n /= np.linalg.norm(n, axis=2, keepdims=True)
Image.fromarray(((n * .5 + .5) * 255).astype('uint8')).save(OUT + 'T_Veleiro_Vela_Normal.png')
# corda torcida, repete nas duas direcoes
M = 256; v, u = np.mgrid[0:M, 0:M] / M; ph = (u * 3 + v) % 1; h = np.sqrt(np.clip(1 - (ph * 2 - 1) ** 2, 0, 1)); f = np.sin((u * 3 * 7 - v * 7) * 2 * np.pi) * .5
c = np.array([214, 164, 116])[None, None] * (.42 + .62 * h + f * .09 * h)[..., None]; Image.fromarray(np.clip(c, 0, 255).astype('uint8')).save(OUT + 'T_Corda_BaseColor.png')
h = h * 9 + f * .6; gx, gy = [(np.roll(h, -1, a) - np.roll(h, 1, a)) * .5 for a in (1, 0)]; n = np.dstack([-gx, gy, np.ones_like(h)]); n /= np.linalg.norm(n, axis=2, keepdims=True)
Image.fromarray(((n * .5 + .5) * 255).astype('uint8')).save(OUT + 'T_Corda_Normal.png')
