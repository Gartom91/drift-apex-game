# Ile miejsc na różnice między pikselami potrzebuje w promieniach każdy materiał: T odczyty obrazów, S różnice, H wysokości (górna granica, bez pomijania rozgałęzień).
import re,glob,os
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'))
def funcs(src):
    src=re.sub(r'//[^\n]*','',src); out={}
    for m in re.finditer(r'(?:^|[;}\n])\s*(?:static |inline )?(?:float\d?|void|bool|int|half\d?|uint)\s+(\w+)\s*\([^;{]*?\)\s*\{',src,re.S):
        i=m.end(); d=1
        while d and i<len(src): d+={'{':1,'}':-1}.get(src[i],0); i+=1
        out.setdefault(m.group(1),src[m.end():i])
    return out
F={}
for f in glob.glob('Shaders/*.ush'):
    if 'Engine' in f: continue
    for k,v in funcs(open(f,encoding='utf-8').read()).items(): F.setdefault(k,v)
base={'TX':(1,0,0),'dFdx':(0,1,0),'dFdy':(0,1,0),'fwidth':(0,2,0),'DAX_DX':(0,1,0),'DAX_DY':(0,1,0),'nUV':(0,4,0),'bumpN':(0,2,2)}
def cost(src,L,memo,seen):
    t=[0,0,0]
    for m in re.finditer(r'\b(\w+)\s*\(',src):
        k=m.group(1); c=None
        if k in base: c=base[k]
        elif k in seen: continue
        elif k in L or k in F:
            if k not in memo: memo[k]=cost(L.get(k) or F[k],L,memo,seen|{k})
            c=memo[k]
        if c: t=[a+b for a,b in zip(t,c)]
    return tuple(t)
r=[]
for p in glob.glob('Shaders/Mat/**/*.ush',recursive=True):
    L=funcs(open(p,encoding='utf-8').read()); memo={}; c=[cost(v,L,memo,{k}) for k,v in L.items()] or [(0,0,0)]; r.append((max(x[0] for x in c),max(x[1] for x in c),max(x[2] for x in c),p.replace('\\','/')[12:]))
for a in sorted(r,reverse=True): print('T %3d  S %3d  H %2d  %s'%a)
