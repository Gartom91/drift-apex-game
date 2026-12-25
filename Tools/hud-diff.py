# Porównanie HUD-u z wzorcem: blender -b -P Tools/hud-diff.py -- <nazwa z try.sh> [stan ...]; zapisuje zestawienia i podaje przesunięcie każdego pola
import sys, os, bpy, numpy as np
K=['idle','drift','count','wrong','load']; V=sys.argv[sys.argv.index('--')+1:]; N=V[0]; W=V[1:] or K
def load(p):
    i=bpy.data.images.load(os.path.abspath(p)); i.colorspace_settings.name='Non-Color'; w,h=i.size; a=np.empty(w*h*4,np.float32); i.pixels.foreach_get(a); return np.round(a.reshape(h,w,4)[::-1,:,:3]*255)
def save(p,a):
    h,w,_=a.shape; i=bpy.data.images.new('x',w,h); i.colorspace_settings.name='Non-Color'; q=np.ones((h,w,4),np.float32); q[:,:,:3]=a[::-1]/255; i.pixels.foreach_set(q.ravel()); i.filepath_raw=os.path.abspath(p); i.file_format='PNG'; i.save()
F={'wynik':(30,30,240,92),'rekord+czas':(30,96,240,172),'mapa':(1675,30,1885,232),'postep':(1675,234,1885,272),'predkosc':(1725,995,1890,1092),'obroty':(1600,1098,1885,1122),'pedaly':(1600,1124,1885,1172),'stan auta':(1535,1064,1595,1172),'punkty':(880,28,1050,98),'mnoznik':(885,100,1050,156),'pasek':(850,158,1070,170),'premie':(36,284,380,368),'komunikat':(855,1060,1065,1116),'odliczanie':(820,340,1100,580),'kierunek':(820,440,1100,520),'opis':(100,900,1200,1180)}
S={'idle':['wynik','rekord+czas','mapa','postep','predkosc','obroty','pedaly'],'drift':list(F)[:13],'count':['odliczanie'],'wrong':['kierunek'],'load':['opis']}
for k in W:
    a=load(f'Intermediate/hud/wzor_{k}.png'); b=load(f'Saved/Bench/{N}_{K.index(k):02d}.png')
    if b.shape!=a.shape: print(k,'inny rozmiar',b.shape); continue
    A=a.mean(2); B=b.mean(2)
    for f in S[k]:
        x0,y0,x1,y1=F[f]; r=A[y0:y1,x0:x1]; best=None
        for dy in range(-6,7):
            for dx in range(-6,7):
                q=B[max(0,y0+dy):y1+dy,x0+dx:x1+dx]
                if q.shape!=r.shape: continue
                e=np.abs(q-r).mean(); best=min(best or (9e9,),(e,dx,dy))
        e0=np.abs(B[y0:y1,x0:x1]-r).mean(); print(f'{k:6}{f:13} blad {e0:5.1f}  najlepiej przy ({best[1]:+d},{best[2]:+d}) px: {best[0]:.1f}')
        im=np.zeros((y1-y0,(x1-x0)*2+6,3)); im[:,:,0]=255; im[:,:x1-x0]=a[y0:y1,x0:x1]; im[:,x1-x0+6:]=b[y0:y1,x0:x1]; save(f'Intermediate/hud/por_{k}_{f.replace(" ","_")}.png',im)
