"""Sons da arma acertando um animal, cortados dos MP3 da ElevenLabs em Golpe/ (eleven_text_to_sound_v3, plano gratuito).
blender -b --factory-startup -P SourceArt/Audio/golpe_sons.py   (o Blender traz o leitor de MP3)"""
import os, wave, aud
import numpy as np
D = os.path.dirname(os.path.abspath(__file__)); Y = []
for i in range(1, 5):
    s = aud.Sound(os.path.join(D, 'Golpe', 'Golpe_%d.mp3' % i)); sr = int(s.specs[0]); x = np.array(s.data(), float); x = x.mean(1) if x.ndim > 1 else x
    h = int(.02 * sr); print('INFO', i, 'dB a cada 20 ms', [round(20 * np.log10(np.sqrt((x[k:k + h] ** 2).mean()) + 1e-6)) for k in range(0, len(x) - h, h)])
    c = int(.01 * sr); r = np.array([np.sqrt((x[k:k + c] ** 2).mean()) for k in range(0, len(x) - c, c)])
    hit = np.argmax(r > .5 * r.max()) * c; a = max(0, hit - int(.006 * sr)); y = x[a:a + int(.50 * sr)].copy()           # comeca na pancada, sem o vento do movimento
    print('INFO', i, 'pancada em', round(hit / sr, 2), 's')
    p, q = int(.003 * sr), int(.22 * sr); y[:p] *= np.linspace(0, 1, p); y[-q:] *= np.cos(np.linspace(0, np.pi / 2, q)) ** 2
    Y.append(y)
forca = lambda y: np.sqrt((y[:int(.12 * sr)] ** 2).mean())
alvo = min([.89 / abs(y).max() * forca(y) for y in Y] + [10 ** (-19 / 20)])                                             # mesma forca nos quatro, sem estourar
for i, y in enumerate(Y, 1):
    y = y * alvo / forca(y); n = 'S_Golpe_%02d.wav' % i; w = wave.open(os.path.join(D, n), 'wb'); w.setparams((1, 2, sr, len(y), 'NONE', '')); w.writeframes((y * 32767).astype('<i2').tobytes()); w.close()
    print('INFO', n, round(len(y) / sr, 2), 's pico', round(abs(y).max(), 2), 'forca', round(20 * np.log10(forca(y)), 1), 'dB')
