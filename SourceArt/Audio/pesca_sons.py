"""Sons da pesca, cortados de "Rock Splash" (Fission9, freesound.org/s/583348, CC0). Rode nesta pasta: python pesca_sons.py"""
import struct, wave
import numpy as np
b = open('583348__fission9__rock-splash.wav', 'rb').read(); i = 12
while i < len(b) - 8:
    k, n = b[i:i + 4], struct.unpack('<I', b[i + 4:i + 8])[0]
    if k == b'fmt ': _, ch, sr = struct.unpack('<HHI', b[i + 8:i + 16])
    if k == b'data': d = b[i + 8:i + 8 + n]
    i += 8 + n + (n & 1)
a = np.frombuffer(d[:len(d) // 3 * 3], np.uint8).reshape(-1, 3).astype(np.int32)
x = ((((a[:, 0] | a[:, 1] << 8 | a[:, 2] << 16) ^ 0x800000) - 0x800000) / 2 ** 23).reshape(-1, ch).mean(1)
OUT = 48000
def cut(name, start, end, speed, fade_in, fade_out, low_cut, peak):
    s = x[int(start * sr):int(end * sr)]; n = int(len(s) * OUT / sr / speed)
    F = np.fft.rfft(s); f = np.fft.rfftfreq(len(s), speed / sr); F *= 1 / (1 + (low_cut / np.maximum(f, 1)) ** 4) ** .5   # f after the speed-up
    m = n // 2 + 1; G = np.zeros(m, complex); k = min(m, len(F)); G[:k] = F[:k]; y = np.fft.irfft(G, n) * n / len(s)
    e = np.ones(n); p = int(fade_in * OUT); q = int(fade_out * OUT)
    e[:p] = np.sin(np.linspace(0, np.pi / 2, p)) ** 2; e[-q:] *= np.cos(np.linspace(0, np.pi / 2, q)) ** 2
    y *= e; y *= peak / abs(y).max(); w = wave.open(name + '.wav', 'wb'); w.setparams((1, 2, OUT, n, 'NONE', '')); w.writeframes((y * 32767).astype('<i2').tobytes()); w.close()
    print(name, round(n / OUT, 2), 's  rms', round(20 * np.log10((y ** 2).mean() ** .5), 1), 'dB')
cut('S_Pesca_Boia', 0.0, 0.80, 1.45, .002, .28, 180, .90)     # the hit and the plunge, sped up: something light
cut('S_Pesca_Fisgada', 0.72, 1.75, 1.12, .03, .40, 90, .80)   # the water surging
cut('S_Pesca_Recolher', 0.36, 1.95, 1.25, .10, .60, 150, .70) # out of the water, then the drops falling back
