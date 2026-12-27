"""Passos na grama em camadas, tirados das caminhadas da ElevenLabs em Passos/ (eleven_text_to_sound_v3, plano gratuito).
Pe = peso da pisada (Caminhada_A, ate 1,6 kHz). Capim = grama rocando (Caminhada_B, acima de 1,2 kHz).
Tambem monta as previas em Passos/Previa_*.wav, no ritmo medido no jogo.
blender -b --factory-startup -P SourceArt/Audio/passos_camadas.py"""
import os, wave, aud
import numpy as np
D = os.path.dirname(os.path.abspath(__file__)); R = 44100
def le(n):
    s = aud.Sound(os.path.join(D, 'Passos', n + '.mp3')); assert int(s.specs[0]) == R; x = np.array(s.data(), float); return x.mean(1) if x.ndim > 1 else x
def grava(n, y):
    y = np.atleast_2d(y.T).T; w = wave.open(os.path.join(D, n + '.wav'), 'wb'); w.setparams((y.shape[1], 2, R, len(y), 'NONE', '')); w.writeframes((np.clip(y, -1, 1) * 32767).astype('<i2').tobytes()); w.close()
def filtro(x, lo, hi):                                                                 # corte suave (24 dB por oitava)
    f = np.fft.rfftfreq(len(x), 1 / R); f[0] = 1e-3; g = 1 / np.sqrt(1 + (lo / f) ** 8) / np.sqrt(1 + (f / hi) ** 8); return np.fft.irfft(np.fft.rfft(x) * g, len(x))
def rms(y, s=.08):
    k = int(s * R); return max(np.sqrt((y[i:i + k] ** 2).mean()) for i in range(0, max(1, len(y) - k), k // 4))
def corta(x, guia, centros, antes, dura, some, alvo):
    out = []
    for c in centros:                                                                  # o instante da pancada, no grave
        j = int((c - .12) * R); w = guia[j:j + int(.24 * R)]; e = np.convolve(w ** 2, np.ones(220) / 220, 'same'); p = j + int(np.argmax(e > .5 * e.max()))
        y = x[max(0, p - int(antes * R)):p + int(dura * R)].copy(); a, q = int(antes * .8 * R), int(some * R)
        y[:a] *= np.sin(np.linspace(0, np.pi / 2, a)) ** 2; y[-q:] *= np.cos(np.linspace(0, np.pi / 2, q)) ** 2; out.append(y * 10 ** (alvo / 20) / rms(y))
    return out
A, B = le('Caminhada_A'), le('Caminhada_B'); GA, GB = filtro(A, 40, 1500), filtro(B, 40, 1500)
CA = [.33, .97, 1.65, 2.32, 3.03, 3.79, 4.47, 5.16, 5.86, 6.60, 7.29]; CB = [.33, .91, 1.61, 2.38, 3.13, 3.80, 4.61, 5.24, 5.88, 6.53, 7.23]
PE = corta(filtro(A, 45, 1600), GA, CA, .02, .24, .14, -20); CAPIM = corta(filtro(B, 1200, 12000), GB, CB, .06, .36, .22, -24)
for i, y in enumerate(PE, 1): grava('S_Passo_Pe_%02d' % i, y)
# no jogo as duas camadas comecam no mesmo instante, entao a grama entra tao perto da pancada quanto o pe
CAPIM_JOGO = corta(filtro(B, 1200, 12000), GB, CB, .02, .36, .22, -24)
for i, y in enumerate(CAPIM_JOGO, 1): grava('S_Passo_Capim_%02d' % i, y)
# Descalco: caminhada Passos/Descalco, mais leve que a bota
X = le('Descalco'); CD = [.31, .97, 1.60, 2.22, 2.85, 3.50, 4.15, 4.80, 5.46]
DESC = corta(filtro(X, 45, 3000), filtro(X, 300, 3000), CD, .02, .28, .14, -23)
for i, y in enumerate(DESC, 1): grava('S_Passo_Descalco_%02d' % i, y)
print('INFO descalco', len(DESC), 'pico', round(max(abs(y).max() for y in DESC), 2))
print('INFO camadas', len(PE), len(CAPIM), 'pico', round(max(abs(y).max() for y in PE), 2), round(max(abs(y).max() for y in CAPIM), 2))

ATRASO = .04
def previa(nome, pe, capim, seed=4, PE=PE, ganho=None):
    g = np.random.default_rng(seed); S = np.zeros((int(13.2 * R), 2)); ant = [-1, -1]; lado = 1
    def poe(L, k, t, v, pan):
        i = int(g.integers(len(L) - 1)); i += i >= ant[k]; ant[k] = i; r = g.uniform(.94, 1.06); y = L[i]; y = np.interp(np.arange(0, len(y) - 1, r), np.arange(len(y)), y) * v * g.uniform(.85, 1.1)
        a = int(t * R); S[a:a + len(y), 0] += y * (1 - pan); S[a:a + len(y), 1] += y * (1 + pan)
    for t0, t1, passo, vp, vc in ((.3, 6.3, .30, 1., 1.), (7.3, 12.6, .255, 1.35, 1.5)):  # correndo normal, depois com Shift
        t = t0
        while t < t1: poe(PE, 0, t, pe * vp, .12 * lado); poe(CAPIM, 1, max(0, t - ATRASO), capim * vc, .12 * lado); lado = -lado; t += passo * g.uniform(.95, 1.05)
    S *= ganho or .7 / abs(S).max(); grava('Passos/' + nome, S); print('INFO', nome, 'pronta')
previa('Previa_1_Equilibrada', 1., 1.); previa('Previa_2_Mais_Peso', 1.5, .6); previa('Previa_3_Mais_Grama', .7, 1.5)
previa('Previa_4_Bota', 1., 1., ganho=.62); previa('Previa_5_Descalco', 1., 1., PE=DESC, ganho=.62)          # mesmo volume, para comparar

# --- Versao seca: uma batida so por passo, e tudo acaba antes da pisada seguinte (0,30 s correndo, 0,255 s com Shift) ---
def env(y, ms):
    k = int(ms * R / 1000); w = np.hanning(k + 2)[1:-1]; return np.sqrt(np.convolve(y ** 2, w / w.sum(), 'same')) + 1e-6
def seco(x, guia, centros, alvo, segura=.022, some=.045):
    """So a primeira batida (calcanhar): segura e some antes da ponta do pe."""
    out = []
    for y in corta(x, guia, centros, .012, segura + some, .005, alvo):
        n = np.arange(len(y)) / R - .012; g = np.where(n < segura, 1., np.cos(np.clip((n - segura) / some, 0, 1) * np.pi / 2) ** 2); y = y * g; out.append(y * 10 ** (alvo / 20) / rms(y))
    return out
def rocar(x, guia, centros, alvo, dura=.19):
    """Grama sem batida: tira o sobe e desce do trecho e poe uma curva macia no lugar."""
    out = []
    for y in corta(x, guia, centros, .02, dura - .02, .01, alvo):
        y = y / env(y, 14); n = np.linspace(0, 1, len(y)); g = np.clip(n / .22, 0, 1) ** 1.5 * np.cos(np.clip((n - .22) / .78, 0, 1) * np.pi / 2) ** 2; y = y * g; out.append(y * 10 ** (alvo / 20) / rms(y))
    return out
ROCA = rocar(filtro(B, 1500, 7500), GB, CB, -27)
LEVE = seco(filtro(X, 60, 2200), filtro(X, 300, 3000), CD, -21); BOTA = seco(filtro(A, 60, 1600), GA, CA, -20)
def batidas(y):
    h = int(.008 * R); m = len(y) // h; e = np.convolve(np.sqrt((y[:m * h].reshape(m, h) ** 2).mean(1)), [.25, .5, .25], 'same'); o = []
    for i in range(1, m - 1):
        if e[i] >= e[i - 1] and e[i] > e[i + 1] and e[i] > .4 * e.max() and (not o or (i - o[-1]) * .008 > .04 and e[o[-1]:i].min() < .75 * min(e[i], e[o[-1]])): o.append(i)
    return len(o)
for nome, L in (('leve', LEVE), ('bota', BOTA)):
    c = []
    for a in L:
        for b in ROCA: y = np.zeros(max(len(a), len(b))); y[:len(a)] += a; y[:len(b)] += b; c.append(batidas(y))
    print('INFO seco', nome, 'batidas por passo', {k: c.count(k) for k in sorted(set(c))}, 'dura', round(max(len(L[0]), len(ROCA[0])) / R, 3))
CAPIM = ROCA; ATRASO = 0.                                                            # como no jogo: as camadas comecam juntas
previa('Previa_6_Seco_Leve', 1., 1., PE=LEVE, ganho=.7); previa('Previa_7_Seco_Bota', 1., 1., PE=BOTA, ganho=.7)
