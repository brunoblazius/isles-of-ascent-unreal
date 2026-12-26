"""Som da picareta na pedra, cortado do MP3 da ElevenLabs em Picareta/ (eleven_text_to_sound_v3, plano gratuito).
blender -b --factory-startup -P SourceArt/Audio/picareta_sons.py   (o Blender traz o leitor de MP3)"""
import os, wave, aud
import numpy as np
D = os.path.dirname(os.path.abspath(__file__))
s = aud.Sound(os.path.join(D, 'Picareta', 'Picareta_B1.mp3')); sr = int(s.specs[0]); x = np.array(s.data(), float); x = x.mean(1) if x.ndim > 1 else x
h = int(.02 * sr); print('INFO dB a cada 20 ms', [round(20 * np.log10(np.sqrt((x[k:k + h] ** 2).mean()) + 1e-6)) for k in range(0, len(x) - h, h)])
hit = np.argmax(abs(x) > .12 * abs(x).max()); a = max(0, hit - int(.006 * sr)); y = x[a:a + int(.90 * sr)].copy()   # comeca no impacto e guarda as lascas caindo
p, q = int(.003 * sr), int(.30 * sr); y[:p] *= np.linspace(0, 1, p); y[-q:] *= np.cos(np.linspace(0, np.pi / 2, q)) ** 2
forca = lambda y: np.sqrt((y[:int(.12 * sr)] ** 2).mean())
y *= min(.89 / abs(y).max(), 10 ** (-22.8 / 20) / forca(y))                                                         # a mesma forca do machado
w = wave.open(os.path.join(D, 'S_Picareta_01.wav'), 'wb'); w.setparams((1, 2, sr, len(y), 'NONE', '')); w.writeframes((y * 32767).astype('<i2').tobytes()); w.close()
print('INFO impacto em', round(hit / sr, 2), 's; ', round(len(y) / sr, 2), 's pico', round(abs(y).max(), 2), 'forca', round(20 * np.log10(forca(y)), 1), 'dB')
