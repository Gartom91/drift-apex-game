# Zestawienie pól z hud-diff.py w powiększeniu: blender -b -P Tools/hud-sheet.py -- <plik wyjściowy> <krotność> <pole ...>
import sys, os, bpy, numpy as np
V=sys.argv[sys.argv.index('--')+1:]; K=int(V[1]); L=[]
for n in V[2:]:
    i=bpy.data.images.load(os.path.abspath(f'Intermediate/hud/por_{n}.png')); i.colorspace_settings.name='Non-Color'; w,h=i.size; a=np.empty(w*h*4,np.float32); i.pixels.foreach_get(a); L.append(a.reshape(h,w,4)[::-1].repeat(K,0).repeat(K,1))
W=max(a.shape[1] for a in L); o=np.zeros((sum(a.shape[0]+8 for a in L),W,4),np.float32); o[:,:,3]=1; y=0
for a in L: o[y:y+a.shape[0],:a.shape[1]]=a; y+=a.shape[0]+8
i=bpy.data.images.new('x',W,o.shape[0]); i.colorspace_settings.name='Non-Color'; i.pixels.foreach_set(o[::-1].ravel()); i.filepath_raw=os.path.abspath(V[0]); i.file_format='PNG'; i.save()
