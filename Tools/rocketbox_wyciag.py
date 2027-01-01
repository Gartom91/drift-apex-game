# Wyciąga z plików Rocketboxa (MIT) i bazy CMU macierze kości klatka po klatce oraz siatki, raz, do Intermediate/Rocketbox/npz.
# blender -b --factory-startup -P Tools/rocketbox_wyciag.py -- <część> <ile części>
# Układ wyniku: x do przodu, y w prawo, z w górę, cm (jak w silniku). Kość: obrót 3×3 i położenie początku.
import bpy, sys, glob, os, numpy as np
D = os.path.abspath(os.path.join(os.path.dirname(__file__), '../Intermediate/Rocketbox')).replace('\\', '/') + '/'; O = D + 'npz/'; os.makedirs(O, exist_ok=True)
a = sys.argv[sys.argv.index('--') + 1:]; part, parts = int(a[0]), int(a[1])
C = np.array([[0, -1, 0], [-1, 0, 0], [0, 0, 1.]])  # postać patrzy w Blenderze w stronę -Y, a jej lewa ręka to +X
def mats(o, pose):
    W = np.array(o.matrix_world); B = o.pose.bones if pose else o.data.bones
    M = np.array([np.array(b.matrix if pose else b.matrix_local) for b in B]); M = W @ M
    R = M[:, :3, :3]; R = R / np.linalg.norm(R, axis=1, keepdims=True); return C @ R @ C.T, (M[:, :3, 3] * 100) @ C.T
def start(f):
    bpy.ops.wm.read_factory_settings(use_empty=True); (bpy.ops.import_anim.bvh if f.endswith('.bvh') else bpy.ops.import_scene.fbx)(filepath=f)
    return next(o for o in bpy.data.objects if o.type == 'ARMATURE'), [o for o in bpy.data.objects if o.type == 'MESH']
F = sorted(glob.glob(D + 'Animations/*/*.fbx') + glob.glob(D + 'CMU/*.bvh') + glob.glob(D + 'Avatars/*/*/Export/*.fbx') + glob.glob(D + 'Animals/*/Export/*.fbx'), key=os.path.getsize)[part::parts]
for f in F:
    n = os.path.basename(f).split('.')[0]; out = O + n + '.npz'
    if os.path.exists(out): continue
    o, ms = start(f); names = np.array([b.name for b in o.data.bones]); par = np.array([o.data.bones.find(b.parent.name) if b.parent else -1 for b in o.data.bones]); R0, P0 = mats(o, False)
    if ms:
        m = ms[0]; me = m.data; W = np.array(m.matrix_world); me.calc_loop_triangles(); V = np.array([v.co[:] for v in me.vertices]); V = (np.c_[V, np.ones(len(V))] @ W.T)[:, :3] * 100 @ C.T
        nm = np.array([l.vector[:] for l in me.corner_normals]) @ np.linalg.inv(W[:3, :3]) @ C.T; nm /= np.linalg.norm(nm, axis=1, keepdims=True) + 1e-9
        T = np.array([t.loops[:] for t in me.loop_triangles]); Tv = np.array([l.vertex_index for l in me.loops]); Mt = np.array([t.material_index for t in me.loop_triangles]); Uv = np.array([l.uv[:] for l in me.uv_layers[0].data])
        G = {g.index: o.data.bones.find(g.name) for g in m.vertex_groups}; Wt = np.zeros((len(V), len(names)), np.float32)
        for v in me.vertices:
            for g in v.groups:
                if G.get(g.group, -1) >= 0: Wt[v.index, G[g.group]] += g.weight
        np.savez_compressed(out, names=names, par=par, R0=R0, P0=P0, V=V, N=nm, T=T, Tv=Tv, Mt=Mt, Uv=Uv, W=Wt, mats=np.array([x.name for x in me.materials])); print('##', n, len(V), len(T), 'suma wag', Wt.sum(1).min().round(3), 'wys', V[:, 2].min().round(1), V[:, 2].max().round(1), 'przód', V[:, 0].min().round(1), V[:, 0].max().round(1))
    else:
        bvh = f.endswith('.bvh'); r = o.animation_data.action.frame_range; fr = range(int(r[0]), int(r[1]) + 1, 4 if bvh else 1); R, P = [], []
        for i in fr: bpy.context.scene.frame_set(i); q = mats(o, True); R.append(q[0]); P.append(q[1])
        np.savez_compressed(out, names=names, par=par, R0=R0, P0=P0, R=np.array(R, np.float32), P=np.array(P, np.float32)); print('##', n, 'klatek', len(R), 'kości', len(names))
