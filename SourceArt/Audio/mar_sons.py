"""Sons continuos do mar, dos MP3 da ElevenLabs em Mar/ (eleven_text_to_sound_v3 em loop, plano gratuito).
blender -b --factory-startup -P SourceArt/Audio/mar_sons.py   (o Blender traz o leitor de MP3)"""
import os, wave, aud
import numpy as np
D = os.path.dirname(os.path.abspath(__file__)); ALVO, TETO = -24., .89   # media em dB, pico
db = lambda v: round(20 * np.log10(np.sqrt((v ** 2).mean()) + 1e-9), 1)
for mp3, wav in (('Praia_1', 'S_Praia_Loop'), ('AltoMar_2', 'S_AltoMar_Loop'), ('VentoMar_1', 'S_VentoMar_Loop')):
    s = aud.Sound(os.path.join(D, 'Mar', mp3 + '.mp3')); sr = int(s.specs[0]); x = np.array(s.data(), float)
    print('INFO', mp3, x.shape, sr, 'media', db(x), 'pico', round(abs(x).max(), 3), 'por segundo', [db(q) for q in np.array_split(x, 20)])
    y = x * 10 ** ((ALVO - db(x)) / 20); L = .5; y = np.where(abs(y) > L, np.sign(y) * (L + (TETO - L) * np.tanh((abs(y) - L) / (TETO - L))), y)
    w = wave.open(os.path.join(D, wav + '.wav'), 'wb'); w.setparams((y.shape[1], 2, sr, len(y), 'NONE', '')); w.writeframes((y * 32767).astype('<i2').tobytes()); w.close()
    print('INFO final', wav, round(len(y) / sr, 2), 's media', db(y), 'pico', round(abs(y).max(), 2), 'salto na emenda', abs(y[0] - y[-1]).round(4), 'salto normal', round(float(np.percentile(abs(np.diff(y, axis=0)), 99)), 4))
