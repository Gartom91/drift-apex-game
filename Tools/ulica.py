# Zbiera do jednego pliku auta z Tools/auta.py i figurę tanuki na ulice Neonu. Bryły powstają tutaj, bez pobieranych modeli.
# "C:/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b --factory-startup -P Tools/ulica.py -- [podglad]
# Wynik: Intermediate/Export/ulica.json (opis) i ulica.bin (liczby float32): położenie, normalna, uv, kolor, aB. Układ gry: +x w lewo, y w górę, +z do przodu.
# aB = [1 gdy barwi kolor egzemplarza, metal, rodzaj, szorstkość]; rodzaj: 23 lakier i tworzywo, 24 światło, 21 szkło
import bpy, bmesh, math, sys, json, os
import numpy as np
from array import array
from mathutils import Vector, Matrix
sys.path.insert(0, 'C:/UE5/DriftApex/Tools'); import auta  # nadwozia aut
OUT = 'C:/UE5/DriftApex/Intermediate/Export/'; ARG = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
P = {'lak': ((1, 1, 1), (1, .0, 23, .20)), 'lak2': ((.90, .62, .03), (0, .0, 23, .22)), 'bialy': ((.72, .73, .73), (0, 0, 23, .28)), 'czarny': ((.018, .018, .020), (0, 0, 23, .52)), 'guma': ((.012, .012, .013), (0, 0, 23, .78)), 'chrom': ((.62, .63, .65), (0, 1, 23, .20)), 'felga': ((.42, .43, .45), (0, .85, 23, .36)), 'szyba': ((.12, .15, .16), (0, 0, 21, .05)), 'lampa': ((.62, .66, .70), (0, .6, 23, .08)), 'tyl': ((.34, .012, .010), (0, 0, 23, .12)), 'kier': ((.55, .20, .02), (0, 0, 23, .14)), 'tabl': ((.55, .58, .52), (0, 0, 23, .45)), 'swiatlo': ((5.0, 3.9, 1.6), (0, 0, 24, 1)), 'swzol': ((1.6, .26, .05), (0, 0, 24, 1)), 'szary': ((.20, .21, .22), (0, 0, 23, .60)), 'blacha': ((.36, .38, .40), (0, .55, 23, .42)),
     'braz': ((.085, .036, .018), (0, 0, 23, .38)), 'brzuch': ((.50, .42, .30), (0, 0, 23, .42)), 'slom': ((.44, .27, .09), (0, 0, 23, .62)), 'papier': ((.62, .57, .46), (0, 0, 23, .60))}
CUR = []


def new(n, me, m):
    o = bpy.data.objects.new(n, me); bpy.context.scene.collection.objects.link(o); o['m'] = m; CUR.append(o); return o


def bev(o, w, seg=3, ang=30):
    q = o.modifiers.new('b', 'BEVEL'); q.width = w; q.segments = seg; q.limit_method = 'ANGLE'; q.angle_limit = math.radians(ang); q.harden_normals = False; return o


def loft(n, rings, m, b=.03, seg=3, cap=True):
    """Pętle punktów (x, y, z) o tej samej liczbie; kolejne pętle łączą się ścianami."""
    bm = bmesh.new(); V = [[bm.verts.new(p) for p in r] for r in rings]; k = len(rings[0])
    for a, c in zip(V, V[1:]):
        for i in range(k): bm.faces.new((a[i], a[(i + 1) % k], c[(i + 1) % k], c[i]))
    if cap: bm.faces.new(V[0][::-1]); bm.faces.new(V[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); me = bpy.data.meshes.new(n); bm.to_mesh(me); bm.free(); o = new(n, me, m)
    if b: bev(o, b, seg)
    return o


def slab(n, prof, hw, m, b=.03, seg=3, taper=None):
    """Profil boczny [(z do przodu, y w górę)] rozciągnięty na szerokość 2·hw(y, z)."""
    w = (lambda z, y: hw) if not callable(hw) else hw; return loft(n, [[(-w(z, y), y, z) for z, y in prof], [(w(z, y), y, z) for z, y in prof]], m, b, seg)


def box(at, h, m, b=.01, rot=None, seg=2):
    x, y, z = h; me = bpy.data.meshes.new('b'); v = [(sx * x, sy * y, sz * z) for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]; me.from_pydata(v, [], [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]); me.update(); o = new('b', me, m); o.location = at
    if rot: o.rotation_euler = rot
    if b: bev(o, min(b, min(h) * .9), seg)
    return o


def spin(at, prof, m, seg=36, ax='x', b=0):
    """Bryła obrotowa: profil [(promień, wzdłuż osi)]."""
    bm = bmesh.new(); R = []
    for r, t in prof: R.append([bm.verts.new((t, r * math.cos(a), r * math.sin(a)) if ax == 'x' else (r * math.cos(a), t, r * math.sin(a))) for a in [i / seg * 2 * math.pi for i in range(seg)]])
    for a, c in zip(R, R[1:]):
        for i in range(seg): bm.faces.new((a[i], a[(i + 1) % seg], c[(i + 1) % seg], c[i]))
    for q in (R[0], R[-1]):
        if abs(prof[0 if q is R[0] else -1][0]) > 1e-4: bm.faces.new(q)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); me = bpy.data.meshes.new('s'); bm.to_mesh(me); bm.free(); o = new('s', me, m); o.location = at; return o


def ball(at, r, m, seg=24, rot=(0, 0, 0)):
    bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=seg // 2, radius=1); me = bpy.data.meshes.new('k'); bm.to_mesh(me); bm.free(); o = new('k', me, m); o.location = at; o.scale = r; o.rotation_euler = rot; return o


def tanuki():
    """Figura tanuki przed barem: 1,35 m, kapelusz ze słomy, brzuch, butelka i rachunek."""
    ball((0, .10, 0), (.34, .12, .30), 'braz'); ball((0, .50, -.02), (.37, .44, .32), 'braz', 32); ball((0, .50, .10), (.30, .38, .26), 'brzuch', 32); ball((0, .985, .03), (.235, .205, .21), 'braz', 32); ball((0, .925, .20), (.115, .085, .11), 'brzuch'); ball((0, .955, .30), (.040, .030, .025), 'czarny', 16)
    for s in (-1, 1):
        ball((s * .085, 1.03, .200), (.036, .038, .026), 'brzuch', 16); ball((s * .083, 1.03, .220), (.024, .027, .014), 'czarny', 12); ball((s * .17, 1.16, .0), (.065, .075, .035), 'braz', 16); ball((s * .17, .07, .22), (.13, .075, .17), 'braz'); ball((s * .36, .66, .10), (.105, .22, .12), 'braz', 24, (-.35, 0, s * .30)); ball((s * .33, .50, .26), (.075, .070, .075), 'braz', 16)
    spin((0, 1.13, -.06), [(.47, -.045), (.46, -.02), (.30, .075), (.12, .165), (0, .20)], 'slom', 40, 'y'); CUR[-1].rotation_euler = (-.42, 0, 0)
    spin((-.36, .44, .30), [(.0, -.14), (.075, -.13), (.085, -.02), (.05, .06), (.028, .09), (.03, .15), (0, .155)], 'bialy', 24, 'y'); box((.34, .36, .36), (.085, .135, .012), 'papier', .004, (-.1, .1, 0)); spin((0, .78, .02), [(.225, -.02), (.245, 0), (.225, .02)], 'tyl', 32, 'y')


def grab(name):
    """Zbiera bryły po modyfikatorach w jedną listę wierzchołków z gładkimi normalnymi."""
    dg = bpy.context.evaluated_depsgraph_get(); V, I, seen = [], [], {}
    for o in CUR:
        e = o.evaluated_get(dg); me = e.to_mesh(); M = o.matrix_world.copy(); N = M.to_3x3().inverted_safe().transposed(); me.calc_loop_triangles(); col, ab = P[o['m']]; flip = M.determinant() < 0; me.shade_smooth()
        bm = bmesh.new(); bm.from_mesh(me); [setattr(q, 'smooth', q.is_manifold and q.calc_face_angle(3) < math.radians(38)) for q in bm.edges]; bm.to_mesh(me); bm.free(); me.calc_loop_triangles(); cn = me.corner_normals
        for t in me.loop_triangles:
            L = list(t.loops); L = L[::-1] if flip else L
            for l in L:
                v = M @ me.vertices[me.loops[l].vertex_index].co; n = (N @ Vector(cn[l].vector)).normalized(); u = (v.z, v.y) if abs(n.x) > .6 else (v.x, v.y) if abs(n.z) > .6 else (v.x, v.z); k = (o['m'], *[round(q, 4) for q in v], *[round(q, 2) for q in n]); i = seen.get(k)
                if i is None: i = seen[k] = len(V); V.append((*v, *n, *u, *col, *ab))
                I.append(i)
        e.to_mesh_clear()
    return V, I


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True); info, data, at = {}, array('f'), 0; show = 0
    for name, fn in (*auta.CARS.items(), ('tanuki', tanuki)):
        if name in auta.CARS:
            A, F = fn(); g = np.round(A[F[:, 0], 13]) == 21; V, G = auta.cut(A, F[g]); I = G.ravel(); data.frombytes(V.astype('<f4').tobytes()); data.frombytes(I.astype('<f4').tobytes()); info[name + '_g'] = {'v': len(V), 'i': len(I), 'at': at}; at += len(V) * 15 + len(I); A, F = auta.cut(A, F[~g]); V, I = A, F.ravel(); data.frombytes(A.astype('<f4').tobytes()); data.frombytes(I.astype('<f4').tobytes())
        else:
            CUR.clear(); fn(); bpy.context.view_layer.update(); V, I = grab(name); [data.extend(v) for v in V]; data.extend([float(i) for i in I])
        info[name] = {'v': len(V), 'i': len(I), 'at': at}; at += len(V) * 15 + len(I); print(name, len(V), 'wierzchołków', len(I) // 3, 'trójkątów')
        if 'podglad' in ARG:
            e = bpy.data.objects.new('r', None); bpy.context.scene.collection.objects.link(e); [setattr(o, 'parent', e) for o in CUR]; e.location = ((show % 4) * 3.4, 0, -(show // 4) * 6.5); show += 1
        else: [bpy.data.objects.remove(o) for o in list(bpy.data.objects)]
    with open(OUT + 'ulica.bin', 'wb') as f: data.tofile(f)
    json.dump(info, open(OUT + 'ulica.json', 'w')); print('ulica.bin', os.path.getsize(OUT + 'ulica.bin') // 1024, 'kB')
    if 'podglad' in ARG:
        s = bpy.context.scene; s.render.engine = 'CYCLES'; s.cycles.samples = 48; s.cycles.use_denoising = True; w = bpy.data.worlds.new('w'); s.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (.55, .6, .7, 1)
        for o in bpy.data.objects:
            if o.type != 'MESH' or 'm' not in o or o.hide_render: continue
            c, a = P[o['m']]; m = bpy.data.materials.new('m'); m.use_nodes = True; b = m.node_tree.nodes['Principled BSDF'].inputs; b['Base Color'].default_value = (*((.05, .22, .10) if o['m'] == 'lak' else c), 1); b['Metallic'].default_value = a[1]; b['Roughness'].default_value = a[3]; b['Coat Weight'].default_value = .5 if a[2] == 23 and a[3] < .3 else 0
            if a[2] == 24: b['Emission Color'].default_value = (*c, 1); b['Emission Strength'].default_value = 1
            o.data.materials.clear(); o.data.materials.append(m); o.data.shade_smooth()
        me = bpy.data.meshes.new('p'); me.from_pydata([(-20, 0, -20), (30, 0, -20), (30, 0, 20), (-20, 0, 20)], [], [(0, 3, 2, 1)]); o = bpy.data.objects.new('p', me); s.collection.objects.link(o)
        l = bpy.data.lights.new('l', 'SUN'); l.energy = 3; l.angle = .2; o = bpy.data.objects.new('l', l); o.rotation_euler = (-.8, .5, 0); s.collection.objects.link(o); c = bpy.data.cameras.new('c'); c.lens = 40; o = bpy.data.objects.new('c', c); at = Vector((11.5, 7.0, 9.5)); to = Vector((5.0, .2, -2.8)); z = (at - to).normalized(); x = Vector((0, 1, 0)).cross(z).normalized(); y = z.cross(x); o.matrix_world = Matrix(((x.x, y.x, z.x, at.x), (x.y, y.y, z.y, at.y), (x.z, y.z, z.z, at.z), (0, 0, 0, 1))); s.collection.objects.link(o); s.camera = o; s.render.resolution_x = 1600; s.render.resolution_y = 950; s.render.filepath = 'C:/UE5/DriftApex/Saved/Bench/ulica.png'; bpy.ops.render.render(write_still=True)


main()
