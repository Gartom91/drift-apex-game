# Arkusz zdjęć: blender -b --factory-startup -P Tools/sheet.py -- wynik.png kolumny szerokość zdjęcie...
import sys, bpy, numpy as np
a = sys.argv[sys.argv.index('--') + 1:]; out, cols, w = a[0], int(a[1]), int(a[2]); T = []
for f in a[3:]:
    i = bpy.data.images.load(f); i.colorspace_settings.name = 'Non-Color'; h = int(w * i.size[1] / i.size[0]); i.scale(w, h); p = np.empty(w * h * 4, np.float32); i.pixels.foreach_get(p); T.append(p.reshape(h, w, 4)[::-1]); bpy.data.images.remove(i)
h = max(t.shape[0] for t in T); R = -(-len(T) // cols); S = np.ones((R * (h + 6), cols * (w + 6), 4), np.float32)
for n, t in enumerate(T): y, x = n // cols * (h + 6), n % cols * (w + 6); S[y:y + t.shape[0], x:x + w] = t
o = bpy.data.images.new('o', S.shape[1], S.shape[0]); o.colorspace_settings.name = 'Non-Color'; o.pixels.foreach_set(S[::-1].ravel()); o.filepath_raw = out; o.file_format = 'PNG'; o.save()
