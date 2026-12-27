"""Passos na areia, na madeira e na pedra, cortados das caminhadas da ElevenLabs em Passos/ (eleven_text_to_sound_v3, plano gratuito: so teste).
Uma batida so por passo (some antes da ponta do pe) e tudo acabando antes da pisada seguinte. Monta tambem Passos/Previa_<superficie>.wav.
blender -b --factory-startup -P SourceArt/Audio/passos_superficies.py"""
import os, wave, aud
import numpy as np
D = os.path.dirname(os.path.abspath(__file__)); R = 44100
#          inicio de cada pisada (s)                               segura  some   corte grave
S = {'Areia': ((.22, .94, 1.64, 2.44, 3.13, 3.85, 4.45, 5.12), .080, .110, 70),
     'Madeira': ((.04, 1.26, 2.49, 3.61, 4.75), .040, .050, 45),
     'Pedra': ((.10, .82, 1.52, 2.27, 3.03, 3.77, 4.52, 5.30), .045, .055, 60)}
def grava(n, y):
    w = wave.open(os.path.join(D, n + '.wav'), 'wb'); w.setparams((1 if y.ndim == 1 else y.shape[1], 2, R, len(y), 'NONE', '')); w.writeframes((np.clip(y, -1, 1) * 32767).astype('<i2').tobytes()); w.close()
def env(y, h=353):
    m = len(y) // h; return np.convolve(np.sqrt((y[:m * h].reshape(m, h) ** 2).mean(1)), [.25, .5, .25], 'same')
def batidas(y):
    e = env(np.concatenate([np.zeros(1500), y, np.zeros(1500)])); o = []
    for i in range(1, len(e) - 1):
        if e[i] >= e[i - 1] and e[i] > e[i + 1] and e[i] > .4 * e.max() and (not o or (i - o[-1]) * .008 > .04 and e[o[-1]:i].min() < .7 * min(e[i], e[o[-1]])): o.append(i)
    return len(o)
for nome, (ini, segura, some, grave) in S.items():
    x = np.array(aud.Sound(os.path.join(D, 'Passos', nome + '.mp3')).data(), float); x = x.mean(1) if x.ndim > 1 else x
    f = np.fft.rfftfreq(len(x), 1 / R); f[0] = 1e-3; x = np.fft.irfft(np.fft.rfft(x) / np.sqrt(1 + (grave / f) ** 8), len(x)); L = []
    for c in ini:
        a = max(0, int((c - .03) * R)); w = x[a:a + int(.12 * R)]; e = np.convolve(w ** 2, np.ones(130) / 130, 'same'); p = a + int(np.argmax(e > .25 * e.max()))
        y = np.concatenate([np.zeros(900), x])[p + 900 - int(.012 * R):p + 900 + int((segura + some) * R)].copy(); t = np.arange(len(y)) / R - .012
        y *= np.where(t < segura, 1., np.cos(np.clip((t - segura) / some, 0, 1) * np.pi / 2) ** 2); q = int(.005 * R); y[:q] *= np.linspace(0, 1, q); k = int(.05 * R)
        L.append(y / max(np.sqrt((y[i:i + k] ** 2).mean()) for i in range(0, max(1, len(y) - k), 441)))
    n = .9 / max(abs(y).max() for y in L); L = [y * min(n, .08) for y in L]
    for i, y in enumerate(L, 1): grava('S_Passo_%s_%02d' % (nome, i), y)
    print('INFO', nome, len(L), 'dura', round(len(L[0]) / R, 3), 'batidas', [batidas(y) for y in L], 'pico', round(max(abs(y).max() for y in L), 2), 'nivel', round(min(n, .08), 3))
    g = np.random.default_rng(4); O = np.zeros((int(16.5 * R), 2)); lado = 1
    for t0, t1, passo, v in ((.3, 4.6, .37, .5), (5.4, 10.6, .30, 1.), (11.4, 16., .255, 1.35)):    # devagar, correndo, com Shift
        t = t0; ant = -1
        while t < t1:
            i = int(g.integers(len(L) - 1)) if ant >= 0 else int(g.integers(len(L))); i += ant >= 0 and i >= ant; ant = i; r = g.uniform(.94, 1.06); y = L[i]
            y = np.interp(np.arange(0, len(y) - 1, r), np.arange(len(y)), y) * v * g.uniform(.85, 1.1); a = int(t * R); O[a:a + len(y), 0] += y * (1 - .12 * lado); O[a:a + len(y), 1] += y * (1 + .12 * lado); lado = -lado; t += passo * g.uniform(.95, 1.05)
    grava('Passos/Previa_' + nome, O * .7 / abs(O).max())
