"""Sons de coleta a mao, cortados dos MP3 da ElevenLabs em Coleta/ (eleven_text_to_sound_v3, plano gratuito).
Arbusto_A: sacudida de folhas (frutinhas). Arbusto_B: arrancar fibra; a gravacao tem duas vezes, que viram duas versoes.
blender -b --factory-startup -P SourceArt/Audio/coleta_sons.py"""
import os, wave, aud
import numpy as np
D = os.path.dirname(os.path.abspath(__file__))
def le(n):
    s = aud.Sound(os.path.join(D, 'Coleta', n + '.mp3')); x = np.array(s.data(), float); return (x.mean(1) if x.ndim > 1 else x), int(s.specs[0])
A, sr = le('Arbusto_A'); B, sr2 = le('Arbusto_B')
P = [('S_Coleta_Folhas_01', A, sr, 0, .48), ('S_Coleta_Fibra_01', B, sr2, .40, .92), ('S_Coleta_Fibra_02', B, sr2, 1.46, 2.0)]
forca = lambda y, r: max(np.sqrt((y[k:k + int(.1 * r)] ** 2).mean()) for k in range(0, len(y) - int(.1 * r), int(.02 * r)))
for n, x, r, a, b in P:
    y = x[int(a * r):int(b * r)].copy(); p, q = int(.006 * r), int(.14 * r); y[:p] *= np.linspace(0, 1, p); y[-q:] *= np.cos(np.linspace(0, np.pi / 2, q)) ** 2
    y *= min(10 ** (-22 / 20) / forca(y, r), .89 / abs(y).max())
    w = wave.open(os.path.join(D, n + '.wav'), 'wb'); w.setparams((1, 2, r, len(y), 'NONE', '')); w.writeframes((y * 32767).astype('<i2').tobytes()); w.close()
    print('INFO', n, round(len(y) / r, 2), 's pico', round(abs(y).max(), 2), 'forca', round(20 * np.log10(forca(y, r)), 1), 'dB')
