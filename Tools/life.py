# Motyle i biegacze pustynne (kule suchych gałązek), policzone od zera. Ludzi i resztę zwierząt robią Tools/przechodnie.py i Tools/zwierzeta.py.
# "C:/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b --factory-startup -P Tools/life.py [-- podgląd]  →  Intermediate/Export/life.dax
# Układ silnika: x do przodu, y w prawo, z w górę, cm. Uv1.x mówi materiałowi (Shaders/Life.ush), czym porusza: skrzydło -1..1 wzdłuż rozpiętości.
import bpy, json, math, os, struct, sys, time, numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(ROOT); OUT = []
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9); sm = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((np.asarray(x, float) - a) / (b - a), 0, 1))
def normals(P, F):
    n = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); N = np.zeros_like(P); [np.add.at(N, F[:, j], n) for j in range(3)]; return unit(N)
def noise(p, seed):
    i = np.floor(p).astype(np.int64); f = p - i; f = f * f * (3 - 2 * f); h = lambda a, b, c: np.modf(np.abs(np.sin((a * 127.1 + b * 311.7 + c * 74.7 + seed * 19.19) % 6283.18) * 43758.5453))[0]; r = 0
    for a in (0, 1):
        for b in (0, 1):
            for c in (0, 1): r = r + h(i[:, 0] + a, i[:, 1] + b, i[:, 2] + c) * np.where(a, f[:, 0], 1 - f[:, 0]) * np.where(b, f[:, 1], 1 - f[:, 1]) * np.where(c, f[:, 2], 1 - f[:, 2])
    return r * 2 - 1
class Mesh:
    def __init__(s): s.P, s.N, s.U, s.V, s.C, s.F, s.n = [], [], [], [], [], [], 0
    def add(s, P, F, uv, bone, col, N=None):
        P = np.asarray(P, float); F = np.asarray(F); n = len(P); s.P.append(P); s.N.append(normals(P, F) if N is None else N); s.U.append(np.broadcast_to(np.asarray(uv, float), (n, 2))); s.V.append(np.broadcast_to(np.asarray(bone, float), (n, 2))); s.C.append(np.broadcast_to(np.asarray(col, float), (n, 3))); s.F.append(F + s.n); s.n += n; return s
    def tube(s, L, bone=(0, 0), col=(.5, .5, .5), k=10, cap=True):
        """Obły kształt wzdłuż łamanej; L: (x, y, z, promień w poziomie, promień w pionie)."""
        L = np.asarray(L, float); T = unit(np.gradient(L[:, :3], axis=0)); P, U = [], []
        for i, q in enumerate(L):
            t = T[i]; a = unit(np.cross(t, [0, 0, 1.]) if abs(t[2]) < .95 else np.cross(t, [1., 0, 0])); b = np.cross(a, t)
            for j in range(k): w = 2 * math.pi * j / k; P.append(q[:3] + a * math.cos(w) * q[3] + b * math.sin(w) * q[4]); U.append([j / k, i / (len(L) - 1)])
        F = [[i * k + j, i * k + (j + 1) % k, (i + 1) * k + (j + 1) % k] for i in range(len(L) - 1) for j in range(k)] + [[i * k + j, (i + 1) * k + (j + 1) % k, (i + 1) * k + j] for i in range(len(L) - 1) for j in range(k)]
        if cap: n = len(P); P += [L[0, :3], L[-1, :3]]; U += [[.5, 0], [.5, 1]]; F += [[n, (j + 1) % k, j] for j in range(k)] + [[n + 1, (len(L) - 1) * k + j, (len(L) - 1) * k + (j + 1) % k] for j in range(k)]
        P = np.array(P); F = np.array(F); c = P[F].mean(1); d = np.cross(P[F[:, 1]] - P[F[:, 0]], P[F[:, 2]] - P[F[:, 0]]); mid = L[:, :3][np.argmin(((c[:, None] - L[None, :, :3]) ** 2).sum(-1), 1)]
        if np.sum(d * (c - mid)) < 0: F = F[:, ::-1]
        col = np.asarray(col(P) if callable(col) else col, float); bone = np.asarray(bone(P) if callable(bone) else bone, float); return s.add(P, F, np.array(U), bone, col)
    def sheet(s, G, uv, bone, col):
        """Siatka punktów (n, m, 3), widoczna z obu stron: druga strona ma własne normalne."""
        n, m = G.shape[:2]; I = np.arange(n * m).reshape(n, m); a, b, c, d = I[:-1, :-1].ravel(), I[1:, :-1].ravel(), I[1:, 1:].ravel(), I[:-1, 1:].ravel(); F = np.r_[np.c_[a, b, c], np.c_[a, c, d]]; P = G.reshape(-1, 3); R = lambda x: np.asarray(x, float).reshape(-1, np.shape(x)[-1])
        s.add(P, F, R(uv), R(bone), R(col)); return s.add(P, F[:, ::-1], R(uv), R(bone), R(col))
    def done(s, name, mat):
        P, N, U, V, C, F = [np.concatenate(x) for x in (s.P, s.N, s.U, s.V, s.C, s.F)]; OUT.append((name, mat, P, N, U, V, C, F[:, ::-1])); print(f'{name}: {len(F)} trójkątów, {np.ptp(P, 0).round(1)} cm')
def butterfly():
    M = Mesh(); M.tube([(1.5, 0, 0, .10, .10), (1.2, 0, 0, .22, .22), (.5, 0, 0, .30, .30), (-.5, 0, 0, .22, .22), (-1.8, 0, 0, .06, .06)], (0, 0), (.03, .025, .02), 6)
    for sg in (-1, 1):
        for sh, (cx, cy, rx, ry, rot, z) in enumerate(((.9, 1.75, 1.15, 1.85, -.42, .04), (-.75, 1.30, 1.05, 1.35, .45, 0))): # przednie i tylne skrzydło
            r, a = np.meshgrid(np.linspace(0, 1, 5), np.linspace(0, 2 * math.pi, 25), indexing='ij'); wob = 1 + .05 * np.cos(a * 7); x, y = r * rx * np.cos(a) * wob, r * ry * np.sin(a) * wob * (1 + .12 * np.cos(a)); G = np.stack([cx + x * math.cos(rot) - y * math.sin(rot), sg * np.maximum(.05, cy + x * math.sin(rot) + y * math.cos(rot)), np.full_like(x, z)], -1); M.sheet(G, np.stack([r, a / 6.2832], -1), np.stack([np.full_like(r, sg), np.ones_like(r)], -1), np.broadcast_to([1., 1, 1], G.shape) * np.where(r > .84, .06, 1)[..., None])
    M.done('butterfly', 'life_wing')
def weed():
    """Biegacz pustynny: luźna kula z powyginanych suchych gałązek."""
    M = Mesh(); g = np.random.default_rng(5)
    for i in range(150):
        d = unit(g.normal(0, 1, 3)); s = unit(np.cross(d, g.normal(0, 1, 3))); R = 34 * g.uniform(.72, 1.05); p = d * g.uniform(2, 16); L = []; n = 9
        for j in range(n): q = j / (n - 1); a = q * g.uniform(1.3, 2.4) if j == 0 else a0 * q; a0 = g.uniform(1.4, 2.5) if j == 0 else a0; v = d * math.cos(a0 * q) + s * math.sin(a0 * q); L.append((*(p * (1 - q) + v * R * sm(0, .55, q) + g.normal(0, .9, 3)), (.42 - .30 * q), (.42 - .30 * q)))
        M.tube(L, (0, 0), np.array([.36, .26, .15]) * g.uniform(.65, 1.25), 4)
    M.done('weed', 'life_twig')
def main():
    t0 = time.time(); bpy.ops.wm.read_factory_settings(use_empty=True); butterfly(); weed()
    blob, head, at = [], {'meshes': []}, 0
    def put(a): nonlocal at; b = a.tobytes(); b += b'\0' * (-len(b) % 4); o = at; blob.append(b); at += len(b); return o
    g = lambda x: np.asarray(x).astype(np.float32)
    for name, mat, P, N, U, V, C, F in OUT: head['meshes'].append({'name': name, 'mat': mat, 'v': len(P), 'i': int(F.size), 'pos': put(g(P)), 'nor': put(g(N)), 'uv': [put(g(U)), put(g(V))], 'col': put(np.c_[np.round(np.sqrt(np.clip(C, 0, 1)) * 255), np.full(len(C), 255)].astype(np.uint8)), 'idx': put(F.astype(np.uint32).ravel())})
    os.makedirs('Intermediate/Export', exist_ok=True); j = json.dumps(head).encode(); j += b' ' * (-(8 + len(j)) % 16); open('Intermediate/Export/life.dax', 'wb').write(b'DAX1' + struct.pack('<I', len(j)) + j + b''.join(blob)); print(f'{at / 1e6:.2f} MB, {time.time() - t0:.1f} s')
    if 'podglad' in sys.argv: view()
def view():
    """Podgląd wszystkich siatek na jednym zdjęciu."""
    x = 0; S = bpy.context.scene; mat = bpy.data.materials.new('v'); mat.use_nodes = True; nt = mat.node_tree; a = nt.nodes.new('ShaderNodeVertexColor'); a.layer_name = 'c'; nt.links.new(a.outputs[0], nt.nodes['Principled BSDF'].inputs[0]); nt.nodes['Principled BSDF'].inputs['Roughness'].default_value = .7
    for name, _, P, N, U, V, C, F in OUT:
        k = 100 / np.ptp(P, 0).max(); me = bpy.data.meshes.new(name); me.from_pydata([tuple(v) for v in P * k * [1, -1, 1]], [], [tuple(int(q) for q in f) for f in F]); c = me.color_attributes.new('c', 'FLOAT_COLOR', 'POINT'); c.data.foreach_set('color', np.c_[C, np.ones(len(C))].astype(np.float32).ravel()); me.materials.append(mat); o = bpy.data.objects.new(name, me); S.collection.objects.link(o); i = len([1 for q in S.objects if q.type == 'MESH']) - 1; o.location = ((i % 5) * 125, -(i // 5) * 40, -(i // 5) * 120); o.rotation_euler = (0 if name == 'butterfly' else 0, 0, math.radians(60)); 
        if name == 'butterfly': o.rotation_euler = (math.radians(50), 0, math.radians(60))
    s = bpy.data.lights.new('s', 'SUN'); s.energy = 4; o = bpy.data.objects.new('s', s); o.rotation_euler = (.6, .3, .4); S.collection.objects.link(o); S.world = bpy.data.worlds.new('w'); S.world.use_nodes = True; S.world.node_tree.nodes['Background'].inputs[0].default_value = (.55, .62, .7, 1); c = bpy.data.cameras.new('c'); c.type = 'ORTHO'; c.ortho_scale = 640; c.clip_end = 5000; o = bpy.data.objects.new('c', c); o.location = (250, -900, 20); o.rotation_euler = (math.radians(88), 0, 0); S.collection.objects.link(o); S.camera = o; S.render.engine = 'BLENDER_EEVEE' if 'BLENDER_EEVEE' in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items] else 'BLENDER_EEVEE_NEXT'; S.render.resolution_x, S.render.resolution_y = 2200, 1000; S.view_settings.view_transform = 'Standard'; S.render.filepath = ROOT.replace('\\', '/') + '/Saved/Bench/zycie.png'; bpy.ops.render.render(write_still=True)
if __name__ == '__main__': main()
