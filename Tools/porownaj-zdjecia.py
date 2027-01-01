"""Zestawienie zdjęć i liczby różnic: porownaj-zdjecia.py <wynik.jpg> <kolumny> <zdjęcie>... Potrzebuje ffmpeg i numpy (może być Python z Blendera)."""
import subprocess, sys, numpy as np
out, cols, f = sys.argv[1], int(sys.argv[2]), sys.argv[3:]; W, H = 960, 600
def raw(p, w, h): return np.frombuffer(subprocess.run(['ffmpeg', '-v', 'error', '-i', p, '-vf', f'scale={w}:{h}:flags=area', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], capture_output=True, check=True).stdout, np.uint8).reshape(h, w, 3)
im = [raw(p, W, H) for p in f]; rows = -(-len(im) // cols); S = np.zeros((rows * H, cols * W, 3), np.uint8)
for i, a in enumerate(im): S[i // cols * H:(i // cols + 1) * H, i % cols * W:(i % cols + 1) * W] = a
subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{cols * W}x{rows * H}', '-i', '-', '-q:v', '3', out], input=S.tobytes(), check=True)
sm = [a.reshape(H // 4, 4, W // 4, 4, 3).mean((1, 3)) for a in im]; n = [p.replace('\\', '/').split('/')[-1][:-4] for p in f]
for i in range(len(sm)): print(f'{n[i]}: jasność {sm[i].mean():.1f};', ' '.join(f'różnica z {j + 1}: {np.abs(sm[i] - sm[j]).mean():.1f}' for j in range(i)))
