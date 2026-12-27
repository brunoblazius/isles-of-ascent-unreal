"""Passos na grama, cortados dos MP3 da ElevenLabs em Passos/ (eleven_text_to_sound_v3, plano gratuito).
As gravacoes 2 e 4 tem mais de um passo: cada um vira uma versao.
blender -b --factory-startup -P SourceArt/Audio/passos_sons.py"""
import os, wave, aud
import numpy as np
D = os.path.dirname(os.path.abspath(__file__))
def le(n):
    s = aud.Sound(os.path.join(D, 'Passos', 'Grama_%d.mp3' % n)); x = np.array(s.data(), float); return (x.mean(1) if x.ndim > 1 else x), int(s.specs[0])
X = {n: le(n) for n in (2, 3, 4)}
P = [(2, .29, .55), (2, .90, 1.16), (2, 1.57, 1.80), (3, .17, .45), (4, .47, .76), (4, 1.06, 1.33)]                       # gravacao, inicio e fim (s)
forca = lambda y, r: max(np.sqrt((y[k:k + int(.08 * r)] ** 2).mean()) for k in range(0, len(y) - int(.08 * r), int(.01 * r)))
for i, (n, a, b) in enumerate(P, 1):
    x, r = X[n]; pico = int(a * r) + np.argmax(abs(x[int(a * r):int(b * r)])); y = x[max(int(a * r), pico - int(.035 * r)):int(b * r)].copy();  # a pancada logo no comeco, junto com o pe
    p, q = int(.008 * r), int(.09 * r); y[:p] *= np.linspace(0, 1, p); y[-q:] *= np.cos(np.linspace(0, np.pi / 2, q)) ** 2
    g = min(10 ** (-25 / 20) / forca(y, r), .89 / abs(y).max()); y *= g; f = 'S_Passo_Grama_%02d' % i
    w = wave.open(os.path.join(D, f + '.wav'), 'wb'); w.setparams((1, 2, r, len(y), 'NONE', '')); w.writeframes((y * 32767).astype('<i2').tobytes()); w.close()
    print('INFO', f, 'da', n, round(len(y) / r, 2), 's ganho', round(20 * np.log10(g)), 'dB pico', round(abs(y).max(), 2), 'forca', round(20 * np.log10(forca(y, r)), 1), 'pancada em', round(np.argmax(abs(y)) / r, 2))
