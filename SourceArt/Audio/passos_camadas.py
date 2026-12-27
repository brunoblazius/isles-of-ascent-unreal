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
print('INFO camadas', len(PE), len(CAPIM), 'pico', round(max(abs(y).max() for y in PE), 2), round(max(abs(y).max() for y in CAPIM), 2))

def previa(nome, pe, capim, seed=4):
    g = np.random.default_rng(seed); S = np.zeros((int(13.2 * R), 2)); ant = [-1, -1]; lado = 1
    def poe(L, k, t, v, pan):
        i = int(g.integers(len(L) - 1)); i += i >= ant[k]; ant[k] = i; r = g.uniform(.94, 1.06); y = L[i]; y = np.interp(np.arange(0, len(y) - 1, r), np.arange(len(y)), y) * v * g.uniform(.85, 1.1)
        a = int(t * R); S[a:a + len(y), 0] += y * (1 - pan); S[a:a + len(y), 1] += y * (1 + pan)
    for t0, t1, passo, vp, vc in ((.3, 6.3, .30, 1., 1.), (7.3, 12.6, .255, 1.35, 1.5)):  # correndo normal, depois com Shift
        t = t0
        while t < t1: poe(PE, 0, t, pe * vp, .12 * lado); poe(CAPIM, 1, max(0, t - .04), capim * vc, .12 * lado); lado = -lado; t += passo * g.uniform(.95, 1.05)
    S *= .7 / abs(S).max(); grava('Passos/' + nome, S); print('INFO', nome, 'pronta')
previa('Previa_1_Equilibrada', 1., 1.); previa('Previa_2_Mais_Peso', 1.5, .6); previa('Previa_3_Mais_Grama', .7, 1.5)
