"""Som continuo da fogueira, do MP3 da ElevenLabs em Fogueira/ (eleven_text_to_sound_v3 em loop, plano gratuito).
blender -b --factory-startup -P SourceArt/Audio/fogueira_sons.py   (o Blender traz o leitor de MP3)"""
import os, wave, aud
import numpy as np
D = os.path.dirname(os.path.abspath(__file__))
s = aud.Sound(os.path.join(D, 'Fogueira', 'Fogueira_1.mp3')); sr = int(s.specs[0]); x = np.array(s.data(), float).mean(1)
x *= 10 ** (22 / 20); L = .35; y = np.where(abs(x) > L, np.sign(x) * (L + (.89 - L) * np.tanh((abs(x) - L) / (.89 - L))), x)   # gravado baixo: sobe o fogo e segura os estalos
db = lambda v: round(20 * np.log10(np.sqrt((v ** 2).mean())), 1)
w = wave.open(os.path.join(D, 'S_Fogueira_Loop.wav'), 'wb'); w.setparams((1, 2, sr, len(y), 'NONE', '')); w.writeframes((y * 32767).astype('<i2').tobytes()); w.close()
j = np.diff(np.r_[y[-2000:], y[:2000]]); print('INFO', round(len(y) / sr, 2), 's pico', round(abs(y).max(), 2), 'media', db(y), 'dB; salto na emenda', round(abs(y[0] - y[-1]), 4), 'salto normal', round(float(np.percentile(abs(j), 99)), 4), '; antes/depois', db(y[-sr // 2:]), db(y[:sr // 2]))
