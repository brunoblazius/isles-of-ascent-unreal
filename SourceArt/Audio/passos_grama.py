"""Passos na grama do pacote gratis "Character Footsteps (Dirt & Grass)", de nebula audio (Passos/Nebula: versoes "Short" com uma batida so).
https://nebula-audio.itch.io/character-footsteps-rock-grass-pack-1 - uso em jogo comercial liberado pelo autor nos comentarios ("Yes! it's royalty free").
Corta com a pancada a 0,02 s do inicio e tudo acabando antes da pisada seguinte; mesmo volume em todos.
blender -b --factory-startup -P SourceArt/Audio/passos_grama.py"""
import os, wave, aud
import numpy as np
D = os.path.dirname(os.path.abspath(__file__)); R = 48000
def corta(n, dura, some):
    s = aud.Sound(os.path.join(D, 'Passos', 'Nebula', n + '.wav')); assert int(s.specs[0]) == R; x = np.array(s.data(), float); x = x.mean(1) if x.ndim > 1 else x
    e = np.convolve(x ** 2, np.ones(240) / 240, 'same'); p = int(np.argmax(e > .4 * e.max())); y = x[max(0, p - int(.02 * R)):p + int(dura * R)].copy(); q, a, k = int(some * R), int(.008 * R), int(.08 * R)
    y[:a] *= np.linspace(0, 1, a); y[-q:] *= np.cos(np.linspace(0, np.pi / 2, q)) ** 2
    return y * .065 / max(np.sqrt((y[i:i + k] ** 2).mean()) for i in range(0, max(1, len(y) - k), 960))
for nome, fontes, dura, some in (('Andar', (1, 2, 4, 5, 6, 7), .30, .12), ('Correr', (1, 2, 4, 5, 6, 7, 8), .20, .08)):
    L = [corta('%s_%d' % (nome, i), dura, some) for i in fontes]; print('INFO', nome, len(L), 'pico', round(max(abs(y).max() for y in L), 2))
    for i, y in enumerate(L, 1):
        w = wave.open(os.path.join(D, 'S_Passo_%s_%02d.wav' % (nome, i)), 'wb'); w.setparams((1, 2, R, len(y), 'NONE', '')); w.writeframes((np.clip(y, -1, 1) * 32767).astype('<i2').tobytes()); w.close()
