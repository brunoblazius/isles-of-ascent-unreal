"""Som continuo do vento, do MP3 da ElevenLabs em Vento/ (eleven_text_to_sound_v3 em loop, plano gratuito).
blender -b --factory-startup -P SourceArt/Audio/vento_sons.py   (o Blender traz o leitor de MP3)"""
import os, wave, aud
import numpy as np
D = os.path.dirname(os.path.abspath(__file__)); ALVO, TETO = -24., .89   # media em dB, pico
s = aud.Sound(os.path.join(D, 'Vento', 'Vento_2.mp3')); sr = int(s.specs[0]); x = np.array(s.data(), float)
db = lambda v: round(20 * np.log10(np.sqrt((v ** 2).mean()) + 1e-9), 1)
print('INFO original', x.shape, sr, 'media', db(x), 'pico', round(abs(x).max(), 3), 'por segundo', [db(q) for q in np.array_split(x, 20)])
y = x * 10 ** ((ALVO - db(x)) / 20); L = .5; y = np.where(abs(y) > L, np.sign(y) * (L + (TETO - L) * np.tanh((abs(y) - L) / (TETO - L))), y)
w = wave.open(os.path.join(D, 'S_Vento_Loop.wav'), 'wb'); w.setparams((y.shape[1], 2, sr, len(y), 'NONE', '')); w.writeframes((y * 32767).astype('<i2').tobytes()); w.close()
print('INFO final', round(len(y) / sr, 2), 's media', db(y), 'pico', round(abs(y).max(), 2), 'salto na emenda', abs(y[0] - y[-1]).round(4), 'salto normal', round(float(np.percentile(abs(np.diff(y, axis=0)), 99)), 4))
