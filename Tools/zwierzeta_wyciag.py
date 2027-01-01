# Modele zwierząt (GLB) → Intermediate/Rocketbox/npz/z_<nazwa>.npz: siatka, wagi i macierze kości klatka po klatce dla każdego ruchu, 30 klatek/s.
# blender -b --factory-startup -P Tools/zwierzeta_wyciag.py -- <nazwa> ...   Układ: x przód, y prawo, z góra; jednostki jak w pliku, skalę nadaje Tools/zwierzeta.py
import bpy, sys, os, numpy as np
D = os.path.abspath(os.path.join(os.path.dirname(__file__), '../Intermediate/Rocketbox')).replace('\\', '/') + '/'; C = np.array([[0, -1, 0], [-1, 0, 0], [0, 0, 1.]])
for n in sys.argv[sys.argv.index('--') + 1:]:
    bpy.ops.wm.read_factory_settings(use_empty=True); s = bpy.context.scene; s.render.fps = 30; bpy.ops.import_scene.gltf(filepath=f'{D}Zwierzeta/{n}.glb'); o = next(q for q in bpy.data.objects if q.type == 'ARMATURE'); ms = [q for q in bpy.data.objects if q.type == 'MESH' and q.find_armature() == o]; B = o.data.bones; names = [b.name for b in B]
    nt = o.animation_data.nla_tracks if o.animation_data else []; [setattr(t, 'mute', True) for t in nt]; W = np.array(o.matrix_world); rest = np.array([W @ np.array(b.matrix_local) for b in B]); pos = rest[:, :3, 3]
    low = lambda k: [i for i, x in enumerate(names) if k in x.lower()]; h, p = pos[low('head')[0]], pos[(low('pelvis') or low('hip') or low('body'))[0]]; d = h - p; a = np.arctan2(d[1], d[0]); q = -np.pi / 2 - a; Rz = np.array([[np.cos(q), -np.sin(q), 0], [np.sin(q), np.cos(q), 0], [0, 0, 1]]); K = C @ Rz; K4 = np.eye(4); K4[:3, :3] = K; Ki = np.linalg.inv(K4); inv = np.linalg.inv(rest)
    out = dict(names=np.array(names), par=np.array([B.find(b.parent.name) if b.parent else -1 for b in B]), rest=K4 @ rest); acts = [x for x in bpy.data.actions if '|' not in x.name or n in ('lis', 'kruk')]; L = []
    for x in acts:
        o.animation_data.action = x
        if hasattr(o.animation_data, 'action_slot') and x.slots: o.animation_data.action_slot = x.slots[0]
        r = x.frame_range; F = []
        for f in range(int(np.floor(r[0])), int(np.ceil(r[1])) + 1): s.frame_set(f); F.append(K4 @ np.array([W @ np.array(b.matrix) for b in o.pose.bones]) @ inv @ Ki)
        k = x.name.split('|')[-1].replace(' ', '_'); L.append(k); out['a_' + k] = np.array(F, np.float32)
    V, N, T, Tv, Uv, Mt, Wt, at = [], [], [], [], [], [], [], [0, 0]
    for m in ms:
        me = m.data; M = np.array(m.matrix_world); me.calc_loop_triangles(); v = np.array([x.co[:] for x in me.vertices]); v = (np.c_[v, np.ones(len(v))] @ M.T)[:, :3] @ K.T; nm = np.array([l.vector[:] for l in me.corner_normals]) @ np.linalg.inv(M[:3, :3]) @ K.T; nm /= np.linalg.norm(nm, axis=1, keepdims=True) + 1e-9; w = np.zeros((len(v), len(names)), np.float32); G = {g.index: B.find(g.name) for g in m.vertex_groups}
        for x in me.vertices:
            for g in x.groups:
                if G.get(g.group, -1) >= 0: w[x.index, G[g.group]] += g.weight
        V.append(v); N.append(nm); T.append(np.array([t.loops[:] for t in me.loop_triangles]) + at[1]); Tv.append(np.array([l.vertex_index for l in me.loops]) + at[0]); Uv.append(np.array([l.uv[:] for l in me.uv_layers[0].data]) if me.uv_layers else np.zeros((len(me.loops), 2))); Mt.append(np.full(len(me.loop_triangles), ms.index(m))); Wt.append(w); at[0] += len(v); at[1] += len(me.loops)
    mats = [m.data.materials[0].name for m in ms]; tex = []
    for m in ms:
        for nd in m.data.materials[0].node_tree.nodes:
            if nd.type == 'TEX_IMAGE' and nd.image: tex.append((m.data.materials[0].name, nd.image.name, [l.to_socket.name + '/' + l.to_node.type for l in nd.outputs[0].links]))
    for i in bpy.data.images:
        if i.size[0]: i.filepath_raw = f'{D}Zwierzeta/{n}_{i.name}.png'; i.file_format = 'PNG'; i.save()
    V = np.concatenate(V); W_ = np.concatenate(Wt); np.savez_compressed(f'{D}npz/z_{n}.npz', V=V, N=np.concatenate(N), T=np.concatenate(T), Tv=np.concatenate(Tv), Uv=np.concatenate(Uv), Mt=np.concatenate(Mt), W=W_, mats=np.array(mats), acts=np.array(L), **out)
    used = [i for i in range(len(names)) if W_[:, i].max() > .01]; print('##', n, 'kości z wagą', len(used), 'rozmiar', np.ptp(V, 0).round(2), 'ruchy', [(k, len(out['a_' + k])) for k in L], 'tekstury', tex)
    P = (K4 @ rest)[:, :3, 3]; zl = V[:, 2].min(); sz = np.ptp(V[:, 2]); print('   ', ' '.join(f'{names[i]}{"" if i in used else "*"}({(P[i, 0] / sz):.2f},{(P[i, 1] / sz):.2f},{((P[i, 2] - zl) / sz):.2f})' for i in range(len(names)) if '_end' not in names[i]))
