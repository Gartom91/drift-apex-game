# Wycinek w pełnej rozdzielczości: blender -b --factory-startup -P Tools/crop.py -- wejście.png wyjście.png x y szer wys [powiększenie]
import sys, bpy, numpy as np
a = sys.argv[sys.argv.index('--') + 1:]; x, y, w, h = map(int, a[2:6]); k = int(a[6]) if len(a) > 6 else 1
i = bpy.data.images.load(a[0]); i.colorspace_settings.name = 'Non-Color'; W, H = i.size; p = np.empty(W * H * 4, np.float32); i.pixels.foreach_get(p); p = p.reshape(H, W, 4)[::-1][y:y + h, x:x + w].repeat(k, 0).repeat(k, 1)
o = bpy.data.images.new('o', p.shape[1], p.shape[0]); o.colorspace_settings.name = 'Non-Color'; o.pixels.foreach_set(p[::-1].ravel()); o.filepath_raw = a[1]; o.file_format = 'PNG'; o.save()
