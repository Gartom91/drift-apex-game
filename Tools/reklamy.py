# Zdjęcia do reklam w Neonie, w całości własne: przedmioty zbudowane tutaj i sfotografowane w Cycles. Wynik: Intermediate/Export/reklamy/<nazwa>.png
# "C:/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b --factory-startup -P Tools/reklamy.py -- [nazwa ...]
import bpy, sys, os, math, random
from mathutils import Vector
OUT = 'C:/UE5/DriftApex/Intermediate/Export/reklamy/'; os.makedirs(OUT, exist_ok=True)
ARG = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
R = random.Random(7)


def clean():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s = bpy.context.scene; s.render.engine = 'CYCLES'; s.cycles.samples = 160; s.cycles.use_denoising = True; s.cycles.max_bounces = 14; s.cycles.transmission_bounces = 12
    try:
        P = bpy.context.preferences.addons['cycles'].preferences; P.compute_device_type = 'OPTIX'; P.get_devices(); [setattr(d, 'use', True) for d in P.devices]; s.cycles.device = 'GPU'
    except Exception as e: print('procesor:', e)
    s.view_settings.view_transform = 'AgX'; s.view_settings.look = 'AgX - Medium High Contrast'; w = bpy.data.worlds.new('w'); s.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (0, 0, 0, 1); return s


def mat(n, col, rough=.4, metal=0, trans=0, ior=1.45, em=0, coat=0, sss=0, bump=0, scale=20):
    m = bpy.data.materials.new(n); m.use_nodes = True; b = m.node_tree.nodes['Principled BSDF']; I = b.inputs
    I['Base Color'].default_value = (*col, 1); I['Roughness'].default_value = rough; I['Metallic'].default_value = metal; I['Transmission Weight'].default_value = trans; I['IOR'].default_value = ior; I['Coat Weight'].default_value = coat; I['Subsurface Weight'].default_value = sss
    if sss: I['Subsurface Radius'].default_value = (.12, .05, .03)
    if em: I['Emission Color'].default_value = (*col, 1); I['Emission Strength'].default_value = em
    if bump:
        T = m.node_tree; n1 = T.nodes.new('ShaderNodeTexNoise'); n1.inputs['Scale'].default_value = scale; n1.inputs['Detail'].default_value = 8; B = T.nodes.new('ShaderNodeBump'); B.inputs['Strength'].default_value = bump; B.inputs['Distance'].default_value = .02; T.links.new(n1.outputs[0], B.inputs['Height']); T.links.new(B.outputs[0], I['Normal'])
    return m


def mesh(n, v, f, m, smooth=True, sub=0):
    d = bpy.data.meshes.new(n); d.from_pydata(v, [], f); d.update(); o = bpy.data.objects.new(n, d); bpy.context.scene.collection.objects.link(o); d.materials.append(m)
    if smooth: d.shade_smooth()
    if sub: q = o.modifiers.new('s', 'SUBSURF'); q.levels = q.render_levels = sub
    return o


def lathe(n, prof, m, seg=96, sub=1, at=(0, 0, 0)):
    v, f = [], []
    for r, z in prof:
        for i in range(seg): a = i / seg * 2 * math.pi; v.append((r * math.cos(a), r * math.sin(a), z))
    for j in range(len(prof) - 1):
        for i in range(seg): k = (i + 1) % seg; f.append((j * seg + i, j * seg + k, (j + 1) * seg + k, (j + 1) * seg + i))
    o = mesh(n, v, f, m, True, sub); o.location = at; return o


def ball(at, r, m, sc=(1, 1, 1), rot=(0, 0, 0), seg=48):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=seg, ring_count=seg // 2, radius=r, location=at, rotation=rot); o = bpy.context.object; o.scale = sc; o.data.materials.append(m); o.data.shade_smooth(); return o


def box(at, sc, m, rot=(0, 0, 0), bev=.03):
    bpy.ops.mesh.primitive_cube_add(size=2, location=at, rotation=rot); o = bpy.context.object; o.scale = sc; bpy.ops.object.transform_apply(location=False, rotation=False); o.data.materials.append(m); q = o.modifiers.new('b', 'BEVEL'); q.width = bev; q.segments = 4; o.data.shade_smooth(); return o


def tube(pts, r, m, cyc=False):
    c = bpy.data.curves.new('t', 'CURVE'); c.dimensions = '3D'; c.bevel_depth = r; c.bevel_resolution = 5; s = c.splines.new('NURBS'); s.points.add(len(pts) - 1); s.use_cyclic_u = cyc; s.use_endpoint_u = True; s.order_u = 4
    for p, q in zip(s.points, pts): p.co = (*q, 1)
    o = bpy.data.objects.new('t', c); bpy.context.scene.collection.objects.link(o); c.materials.append(m); return o


def area(at, to, size, col, W, sy=None):
    l = bpy.data.lights.new('l', 'AREA'); l.shape = 'RECTANGLE'; l.size = size; l.size_y = sy or size; l.color = col; l.energy = W; o = bpy.data.objects.new('l', l); o.location = at; o.rotation_euler = (Vector(to) - Vector(at)).to_track_quat('-Z', 'Y').to_euler(); bpy.context.scene.collection.objects.link(o); return o


def shot(name, at, to, lens, w, h, f=0):
    s = bpy.context.scene; c = bpy.data.cameras.new('c'); c.lens = lens * (.70 if w > h else 1); o = bpy.data.objects.new('c', c); o.location = at; o.rotation_euler = (Vector(to) - Vector(at)).to_track_quat('-Z', 'Y').to_euler(); s.collection.objects.link(o); s.camera = o
    if f: c.dof.use_dof = True; c.dof.focus_distance = (Vector(to) - Vector(at)).length; c.dof.aperture_fstop = f
    s.render.resolution_x = w; s.render.resolution_y = h; s.render.filepath = OUT + name + '.png'; bpy.ops.render.render(write_still=True); print('gotowe', name)


def back(col, em=1, y=6, grad=None):
    """Tło z jasną plamą pośrodku."""
    m = bpy.data.materials.new('bg'); m.use_nodes = True; T = m.node_tree; T.nodes.clear(); o = T.nodes.new('ShaderNodeOutputMaterial'); e = T.nodes.new('ShaderNodeEmission'); g = T.nodes.new('ShaderNodeTexGradient'); g.gradient_type = 'SPHERICAL'; c = T.nodes.new('ShaderNodeTexCoord'); p = T.nodes.new('ShaderNodeMapping'); p.inputs['Scale'].default_value = (.16, .16, .16); r = T.nodes.new('ShaderNodeValToRGB'); r.color_ramp.elements[0].color = (*(grad or (0, 0, 0)), 1); r.color_ramp.elements[1].color = (*col, 1); r.color_ramp.elements[1].position = .9; e.inputs[1].default_value = em
    T.links.new(c.outputs['Object'], p.inputs[0]); T.links.new(p.outputs[0], g.inputs[0]); T.links.new(g.outputs[0], r.inputs[0]); T.links.new(r.outputs[0], e.inputs[0]); T.links.new(e.outputs[0], o.inputs[0])
    b = mesh('bg', [(-20, 0, -12), (20, 0, -12), (20, 0, 12), (-20, 0, 12)], [(0, 1, 2, 3)], m, False); b.location = (0, y, 1.2); return b


def floor(col=(.02, .02, .02), rough=.12, z=0): return mesh('fl', [(-20, -20, z), (20, -20, z), (20, 20, z), (-20, 20, z)], [(0, 1, 2, 3)], mat('fl', col, rough), False)


def label(txt, at, size, m, rot=(math.pi / 2, 0, 0), font='C:/Windows/Fonts/YuGothB.ttc', bend=0):
    c = bpy.data.curves.new('x', 'FONT'); c.body = txt; c.size = size; c.align_x = 'CENTER'; c.align_y = 'CENTER'; c.extrude = .002; c.font = bpy.data.fonts.load(font); o = bpy.data.objects.new('x', c); o.location = at; o.rotation_euler = rot; bpy.context.scene.collection.objects.link(o); c.materials.append(m); return o


def whisky(w, h, name, tall):
    clean(); back((1.0, .38, .07), .9, 7, (.03, .006, .001)); floor((.05, .022, .010), .10); gl = mat('g', (1, 1, 1), .0, 0, 1, 1.5); liq = mat('l', (.95, .36, .045), 0, 0, 1, 1.36); ice = mat('i', (1, 1, 1), .04, 0, 1, 1.31, bump=.25, scale=3)
    lathe('b', [(0, .02), (.40, .02), (.44, .06), (.44, 1.05), (.42, 1.22), (.27, 1.40), (.155, 1.50), (.145, 1.85), (.17, 1.87), (.17, 1.93), (.12, 1.93), (.115, 1.52), (.24, 1.37), (.385, 1.20), (.40, 1.04), (.40, .11), (0, .09)], gl); lathe('p', [(0, .095), (.396, .115), (.396, 1.04), (.38, 1.16), (0, 1.16)], liq); lathe('k', [(0, 1.88), (.165, 1.88), (.175, 1.90), (.175, 2.14), (.16, 2.17), (0, 2.17)], mat('k', (.02, .016, .014), .3, coat=1))
    pap = mat('e', (.80, .73, .58), .75, bump=.05, scale=60); n = 24; v, f = [], []
    for z in (.36, .98):
        for i in range(n + 1): a = -math.pi / 2 + (i / n - .5) * 2.0; v.append((.4435 * math.cos(a), .4435 * math.sin(a), z))
    f = [(i, i + 1, n + 2 + i, n + 1 + i) for i in range(n)]; mesh('lab', v, f, pap); ink = mat('ink', (.03, .018, .012), .5); gold = mat('au', (.75, .45, .14), .25, 1); label('山霧', (0, -.452, .74), .25, ink, font='C:/Windows/Fonts/YuGothB.ttc'); label('YAMAGIRI  12', (0, -.450, .54), .065, ink); label('SINGLE MALT WHISKY', (0, -.449, .45), .038, gold)
    G = (.92, -.32, 0) if not tall else (.62, -.62, 0); lathe('t', [(0, .01), (.27, .01), (.29, .04), (.315, .66), (.30, .665), (.278, .12), (0, .10)], gl, at=G); lathe('tl', [(0, .104), (.276, .124), (.288, .38), (0, .38)], liq, at=G)
    for i in range(3): box((G[0] + (-.08, .10, .0)[i], G[1] + (.06, .02, -.10)[i], (.27, .30, .44)[i]), (.095,) * 3, ice, (R.random(), R.random(), R.random() * 3), .02)
    area((-3, -2.4, 3.4), (0, 0, .8), 1.6, (1, .82, .62), 260); area((2.8, -.4, 1.6), (0, 0, .8), .5, (1, .72, .45), 120, 2.6); area((-2.6, 1.6, 1.4), (0, 0, .9), .5, (1, .9, .8), 150, 3); shot(name, (.1, -6.4, 1.15) if tall else (-.15, -5.4, 1.0), (.12, 0, .98) if tall else (.72, 0, .92), 70 if tall else 60, w, h, 2.8)


def ramen(w, h, name):
    clean(); back((.55, .06, .02), .6, 6, (.02, .003, .002)); floor((.10, .035, .016), .28); por = mat('p', (.62, .045, .025), .12, coat=1); inn = mat('w', (.80, .76, .68), .2, coat=.6); lathe('m', [(0, 0), (.46, 0), (.46, .10), (.60, .16), (1.02, .55), (1.18, .95), (1.20, 1.0)], por); lathe('m2', [(1.20, 1.0), (1.165, 1.0), (1.14, .94), (.98, .55), (0, .30)], inn); lathe('ob', [(1.206, .985), (1.21, 1.005), (1.19, 1.02), (1.16, 1.005)], mat('zl', (.8, .5, .15), .2, 1))
    br = mat('br', (.52, .20, .045), .05, 0, .35, 1.34, coat=1, bump=.05, scale=5); lathe('z', [(0, .86), (1.11, .86)], br); nd = mat('nd', (.90, .66, .24), .32, sss=.35, coat=.5)
    for k in range(150):
        a = R.random() * 6.28; q = R.random() ** .6 * .62 - .05; x, y = math.cos(a) * q + .05, math.sin(a) * q - .10; d = R.random() * 6.28; P = []
        for j in range(9): d += (R.random() - .5) * 1.3; x += math.cos(d) * .11; y += math.sin(d) * .11; e = math.hypot(x, y); x, y = (x, y) if e < .95 else (x * .9, y * .9); P.append((x, y, .87 + .10 * (1 - min(e, 1) ** 2) + R.random() * .05))
        tube(P, .021, nd)
    pork = mat('po', (.50, .22, .12), .35, sss=.3, coat=.4, bump=.3, scale=9); fat = mat('fa', (.86, .66, .50), .3, sss=.5, coat=.6)
    for i in range(3): X = (-.52 + .20 * i, -.38 - .04 * i, 1.0 + .05 * i); o = lathe('c', [(0, -.035), (.29, -.035), (.31, 0), (.29, .035), (0, .035)], pork, at=X); o.rotation_euler = (.42, -.22, 0); o = lathe('c2', [(.27, .037), (.305, .02), (.314, 0), (.305, -.02), (.27, -.037), (.25, .040)], fat, at=X); o.rotation_euler = (.42, -.22, 0); o = lathe('c3', [(.13, .037), (.165, .042), (.18, .037)], fat, at=X); o.rotation_euler = (.42, -.22, 0)
    wh = mat('wh', (.90, .87, .80), .22, sss=.4, coat=.5); yo = mat('yo', (1.0, .40, .03), .12, sss=.4, coat=1)
    for X, a in (((.44, -.36, 1.0), .35), ((.70, -.02, .98), .1)): o = lathe('e', [(0, -.17), (.11, -.145), (.19, -.06), (.20, 0), (0, 0)], wh, at=X); o.scale = (1, 1.3, 1); o.rotation_euler = (a, 0, .4); o = lathe('y', [(0, .022), (.07, .020), (.115, .004), (.12, -.01)], yo, at=X); o.scale = (1, 1.2, 1); o.rotation_euler = (a, 0, .4)
    no = mat('no', (.012, .020, .010), .45, bump=.5, scale=40)
    for i in range(3): box((.06 + .20 * i, .60 - .06 * i, 1.22), (.21, .006, .36), no, (-.20, .1 * i, -.25 * i), .002)
    gr = mat('gr', (.13, .42, .05), .35, sss=.2)
    for i in range(130): a, q = R.random() * 6.28, R.random() ** .5 * .34; o = lathe('s', [(.026, -.012), (.034, -.012), (.034, .012), (.026, .012), (.026, -.012)], gr, 14, 0, (.02 + math.cos(a) * q, -.02 + math.sin(a) * q, 1.045 + .05 * (1 - q / .34) + R.random() * .03)); o.rotation_euler = (R.random() * 2, R.random() * 2, 0)
    wd = mat('wd', (.28, .10, .04), .3, coat=.6)
    for d in (0, .09): tube([(1.0 + d, -1.3, 1.08), (.3 + d, .3, 1.12), (-.1 + d, 1.3, 1.15)], .022, wd)
    area((-2.6, 2.6, 3.0), (0, 0, .9), 1.6, (1, .90, .76), 330); area((3, -1.4, 2.4), (0, 0, .9), 1.4, (1, .62, .36), 130); area((0, -3.4, 3.2), (0, 0, .9), 2, (1, .95, .9), 60)
    shot(name, (-.1, -4.4, 2.95), (.34 if w > h else 0, 0, .82), 62 if w > h else 58, w, h, 4)


def can(w, h, name):
    clean(); back((.10, .75, .95), 1.5, 6, (.004, .05, .14)); floor((.02, .10, .14), .06); alu = mat('al', (.85, .87, .90), .22, 1); R0 = .52
    m = bpy.data.materials.new('pusz'); m.use_nodes = True; T = m.node_tree; b = T.nodes['Principled BSDF']; b.inputs['Metallic'].default_value = .85; b.inputs['Roughness'].default_value = .20; tc = T.nodes.new('ShaderNodeTexCoord'); wv = T.nodes.new('ShaderNodeTexWave'); wv.bands_direction = 'DIAGONAL'; wv.inputs['Scale'].default_value = 1.1; wv.inputs['Distortion'].default_value = 1.2; rp = T.nodes.new('ShaderNodeValToRGB'); rp.color_ramp.interpolation = 'CONSTANT'; E = rp.color_ramp.elements; E[0].color = (.02, .20, .75, 1); E[1].color = (.80, .92, 1, 1); E[1].position = .62; e = E.new(.80); e.color = (1, .10, .18, 1); T.links.new(tc.outputs['Object'], wv.inputs[0]); T.links.new(wv.outputs[1], rp.inputs[0]); T.links.new(rp.outputs[0], b.inputs['Base Color'])
    def one(x, y, tilt):
        P = [lathe('c', [(.40, .10), (R0, .22), (R0, 1.72), (.42, 1.90)], m), lathe('d', [(0, .05), (.36, .05), (.40, .02), (.41, .10)], alu), lathe('g', [(.42, 1.90), (.44, 1.93), (.42, 1.96), (.40, 1.90), (0, 1.89)], alu)]; wt = mat('bi', (.95, .97, 1), .2, em=.25); P += [label('ラムネ', (0, -R0 - .004, 1.12), .30, wt), label('RAMUNE-X', (0, -R0 - .004, .80), .13, wt)]
        dr = mat('kr', (1, 1, 1), 0, 0, 1, 1.33)
        for i in range(240): a, z = -math.pi / 2 + (R.random() - .5) * 2.9, .3 + R.random() * 1.4; q = .008 + .026 * R.random() ** 3; P.append(ball((math.cos(a) * (R0 + .002), math.sin(a) * (R0 + .002), z), q, dr, (1, 1, 1.25), seg=12))
        r = bpy.data.objects.new('r', None); bpy.context.scene.collection.objects.link(r)
        for o in P: o.parent = r
        r.location = (x, y, 0); r.rotation_euler = (0, tilt, 0)
    one(0, 0, .10); ic = mat('ic', (1, 1, 1), .06, 0, 1, 1.31, bump=.3, scale=3)
    for i in range(16): a = i * 2.4; q = .75 + .55 * R.random(); box((math.cos(a) * q * 1.5, math.sin(a) * q * .7 + .1, .13), (.15,) * 3, ic, (R.random() * 3, R.random() * 3, R.random() * 3), .03)
    area((-2.5, -2.2, 2.8), (0, 0, 1), 1.2, (1, 1, 1), 200, 2.6); area((2.6, -.6, 1.8), (0, 0, 1), .5, (.6, .9, 1), 170, 3); shot(name, (0, -5.4, 1.15), (.62 if w > h else 0, 0, .98), 62 if w > h else 60, w, h, 4)


def perfume(w, h, name):
    clean(); back((.95, .12, .55), 1.1, 6, (.05, .004, .10)); floor((.10, .01, .08), .05); gl = mat('g', (1, .92, .97), 0, 0, 1, 1.5); box((0, 0, .72), (.56, .22, .66), gl, bev=.09); box((0, 0, .60), (.47, .14, .46), mat('l', (1, .22, .42), 0, 0, 1, 1.36), bev=.05); lathe('s', [(0, 1.38), (.16, 1.38), (.16, 1.52), (0, 1.52)], mat('au', (.92, .62, .30), .16, 1)); box((0, 0, 1.76), (.24, .24, .24), mat('k', (.02, .01, .02), .05, coat=1), bev=.03); wt = mat('t', (.98, .80, .55), .2, 1); label('月紅', (0, -.232, .80), .24, wt, font='C:/Windows/Fonts/YuGothB.ttc'); label('LUNE ROUGE', (0, -.232, .56), .085, wt, font='C:/Windows/Fonts/georgia.ttf')
    pt = mat('pl', (.85, .02, .10), .35, sss=.3)
    for i in range(46):
        a, q = R.random() * 6.28, 1.0 + R.random() * 1.8; o = ball((math.cos(a) * q, math.sin(a) * q * .7, .03 + R.random() * .02), .13 + .06 * R.random(), pt, (1, .72, .12), (R.random() * .5, R.random() * .5, R.random() * 6), 20)
    area((-2.4, -2, 3), (0, 0, .9), 1.4, (1, .9, .95), 170); area((2.6, .4, 1.6), (0, 0, .9), .4, (.55, .5, 1), 190, 3); area((-2.4, 1.6, 1.2), (0, 0, .9), .4, (1, .5, .8), 150, 3); shot(name, (0, -5.4, 1.05), (.75 if w > h else 0, 0, .95), 62 if w > h else 56, w, h, 3.2)


def face(m, S=1.0):
    """Biała maska: wysokość lica z sumy łagodnych wypukłości, oczy i usta to ciemne wcięcia."""
    nu, nv = 200, 240; v, f = [], []; g = lambda x, z, a, b, s, t, k=0: math.exp(-(((x - a) * math.cos(k) + (z - b) * math.sin(k)) / s) ** 2 - ((-(x - a) * math.sin(k) + (z - b) * math.cos(k)) / t) ** 2)
    for j in range(nv + 1):
        t = j / nv * 2 - 1
        for i in range(nu + 1):
            u = i / nu * 2 - 1; W = .74 * (1 - .20 * max(-t, 0) ** 1.6 - .06 * max(t, 0) ** 2) * math.sqrt(max(0, 1 - abs(t) ** 2.7)); x = u * W; z = t; d = .62 * math.sqrt(max(0, 1 - u * u * .96)) * (1 - .30 * abs(t) ** 2.4); ax = abs(x)
            d += .23 * g(x, z, 0, -.10, .085, .10) + .15 * g(x, z, 0, .10, .065, .24) + .05 * g(ax, z, .10, -.13, .06, .06) + .12 * g(ax, z, .25, .37, .20, .07, -.35) + .11 * g(ax, z, .38, -.06, .17, .15) - .15 * g(ax, z, .27, .18, .15, .075, -.15) + .05 * g(ax, z, .27, .17, .10, .035, -.12) + .08 * g(x, z, 0, -.74, .20, .13) - .06 * g(ax, z, .30, -.38, .10, .20)
            d += .075 * g(x, z, 0, -.35, .25, .045) + .065 * g(x, z, 0, -.52, .20, .045) - .16 * g(x, z, 0, -.435, .23, .030); v.append((x * S, -d * S, z * S))
    for j in range(nv):
        for i in range(nu): a = j * (nu + 1) + i; f.append((a, a + 1, a + nu + 2, a + nu + 1))
    o = mesh('maska', v, f, m); dk = mat('ocz', (.004, .004, .004), .3); o.data.materials.append(dk)
    for p in o.data.polygons:
        x, y, z = [q / S for q in p.center]; ax = abs(x); e = ((ax - .27) * math.cos(.18) + (z - .172) * math.sin(.18)) / .115; q = (-(ax - .27) * math.sin(.18) + (z - .172) * math.cos(.18)) / (.036 * (1 - .35 * e)); s = (x / .235) ** 2 + ((z + .435 - .03 * (x / .235) ** 2) / .032) ** 2
        if e * e + q * q < 1 or s < 1: p.material_index = 1
    return o


def mask(w, h, name, red=False):
    clean(); back((.08, .08, .085) if not red else (.75, .015, .01), .8, 6, (0, 0, 0)); wh = mat('b', (.80, .78, .72) if not red else (.86, .82, .74), .34, sss=.12, coat=.35, bump=.06, scale=7); o = face(wh, .92); o.location = (0, 0, 1.55); cl = mat('plaszcz', (.045, .045, .05), .85, bump=.6, scale=14)
    P = [(.98, 2.62), (1.10, 2.30), (1.12, 1.7), (1.02, 1.0), (.98, .55), (1.5, .28), (2.1, -.2), (2.5, -1.2), (2.7, -3)]; v, f, n = [], [], 90
    for r, z in [(.02, 2.78), (.55, 2.74)] + P:
        for i in range(n + 1): a = -math.pi / 2 + .62 + (2 * math.pi - 1.24) * i / n if z > .5 else -math.pi / 2 + 2 * math.pi * i / n; q = r * (1 + .035 * math.sin(a * 9 + z * 2) + .02 * math.sin(a * 23 + z)); v.append((q * math.cos(a), q * math.sin(a) * .92 + .25, z))
    f = [(j * (n + 1) + i, j * (n + 1) + i + 1, (j + 1) * (n + 1) + i + 1, (j + 1) * (n + 1) + i) for j in range(len(P) + 1) for i in range(n)]; c = mesh('kaptur', v, f, cl, True, 2); q = c.modifiers.new('g', 'SOLIDIFY'); q.thickness = .05; ball((0, .35, 1.55), .78, mat('cien', (.004, .004, .004), 1), (1, .7, 1.2))
    if red:
        hn = mat('rog', (.62, .40, .16), .25, .6)
        for s in (-1, 1): tube([(s * .34, -.35, 2.25), (s * .52, -.50, 2.55), (s * .78, -.35, 2.85), (s * .82, -.10, 3.2)], .075, hn)
    k = (1, 1, 1) if not red else (1, .86, .74); area((-2.6, -3.0, 3.6), (0, 0, 1.6), 1.0, k, 330); area((2.8, .6, 2.6), (0, .2, 1.6), .5, k if not red else (1, .2, .1), 260, 2.6); area((-2.4, 2.2, 2.6), (0, 0, 1.6), .5, k, 140, 2.6); shot(name, (.25, -7.2, 1.55), (.35 if w > h else 0, 0, 1.32 if w > h else 1.25), 62 if w > h else 60, w, h, 4)


def cat(w, h, name):
    """Kot zapraszający szczęście."""
    clean(); back((1, .62, .06), 1.4, 6, (.55, .10, .01)); floor((.45, .03, .02), .1); wh = mat('b', (.90, .88, .84), .12, coat=1); rd = mat('c', (.75, .02, .02), .15, coat=1); go = mat('z', (.95, .60, .12), .18, 1); bk = mat('k', (.01, .01, .012), .08, coat=1); pk = mat('r', (.90, .32, .30), .3)
    ball((0, .05, .72), .74, wh, (1, .86, 1.02)); ball((0, 0, 1.72), .62, wh, (1.10, .90, .92))
    for s in (-1, 1):
        o = lathe('u', [(.24, 0), (.15, .22), (.03, .42), (0, .44)], wh, 40, 1, (s * .38, .05, 2.12)); o.scale = (1, .55, 1); o.rotation_euler = (0, s * .38, 0); o = lathe('u2', [(.16, 0), (.09, .16), (0, .30)], pk, 40, 1, (s * .385, -.045, 2.15)); o.scale = (1, .45, 1); o.rotation_euler = (0, s * .38, 0); ball((s * .24, -.50, 1.80), .085, bk, (.8, .5, 1.15)); ball((s * .24 - .02, -.545, 1.84), .022, mat('bl', (1, 1, 1), .1, em=1)); ball((s * .38, -.44, 1.60), .085, pk, (1, .3, .6)); ball((s * .34, -.42, .13), .22, wh, (1, 1.3, .6))
        for k in (-1, 0, 1): tube([(s * .20, -.55, 1.60 + k * .02), (s * .38, -.56, 1.61 + k * .05), (s * .58, -.46, 1.60 + k * .09)], .007, bk)
    ball((0, -.56, 1.68), .045, rd, (1.2, .7, .8)); tube([(-.13, -.545, 1.585), (-.06, -.575, 1.555), (0, -.58, 1.60), (.06, -.575, 1.555), (.13, -.545, 1.585)], .011, bk); lathe('ob', [(.48, 1.18), (.56, 1.22), (.56, 1.30), (.48, 1.33)], rd); ball((0, -.62, 1.16), .11, go)
    tube([(.56, -.12, .95), (.86, -.30, 1.25), (.84, -.38, 1.75)], .15, wh); ball((.83, -.42, 1.92), .20, wh, (1, .9, 1.05)); tube([(-.55, -.2, .9), (-.50, -.62, .72), (-.18, -.74, .70)], .13, wh); o = ball((0, -.84, .55), .34, go, (.74, .16, 1.1)); label('千万両', (0, -.905, .56), .15, bk, font='C:/Windows/Fonts/YuGothB.ttc')
    for i in range(70): a, q = R.random() * 6.28, .9 + R.random() * 1.6; o = lathe('mo', [(0, 0), (.13, 0), (.14, .012), (.13, .025), (0, .025)], go, 28, 0, (math.cos(a) * q, math.sin(a) * q * .8, .02 + R.random() * .10)); o.rotation_euler = (R.random() * .7, R.random() * .7, 0)
    area((-2.6, -3, 3.6), (0, 0, 1.1), 1.8, (1, .95, .86), 380); area((3, -.6, 2.4), (0, 0, 1.2), 1, (1, .75, .45), 170, 2.4); shot(name, (0, -6.6, 1.5), (.8 if w > h else 0, 0, 1.2), 62 if w > h else 60, w, h, 5.6)


def wheel(w, h, name):
    clean(); back((.10, .13, .20), .7, 6, (.002, .003, .006)); floor((.012, .013, .016), .06); rb = mat('g', (.012, .012, .013), .62, bump=.3, scale=50); br = mat('z', (.62, .40, .12), .22, 1); dk = mat('d', (.30, .31, .33), .25, 1); rd = mat('zac', (.75, .02, .015), .25, coat=1); E = bpy.data.objects.new('r', None); bpy.context.scene.collection.objects.link(E); L = []
    L.append(lathe('op', [(.72, -.20), (.80, -.25), (.95, -.26), (1.02, -.20), (1.03, 0), (1.02, .20), (.95, .26), (.80, .25), (.72, .20)], rb, 160)); L.append(lathe('ob', [(.72, .22), (.745, .235), (.73, .245), (.69, .22), (.66, .06), (.64, -.18), (.70, -.21)], br, 160)); L.append(lathe('ta', [(.20, .02), (.56, .02), (.56, -.03), (.20, -.03)], dk, 120)); L.append(lathe('pi', [(0, .16), (.10, .155), (.13, .12), (.17, .06), (.17, -.1)], br))
    for i in range(10):
        a = i / 10 * 2 * math.pi
        for d in (-.11, .11): p = lambda r, z, o: (math.cos(a + o) * r, math.sin(a + o) * r, z); L.append(tube([p(.12, .11, d * .5), p(.30, .13, d * .8), p(.52, .15, d), p(.69, .19, d * 1.1)], .027, br))
    L.append(box((.40, .0, .0), (.10, .22, .09), rd, bev=.03))
    for i in range(24): a = i / 24 * 6.283; L.append(box((math.cos(a) * 1.025, math.sin(a) * 1.025, 0), (.012, .05, .19), rb, (0, 0, a), .004))
    for o in L: o.parent = E
    E.rotation_euler = (math.pi / 2, 0, .42); E.location = (0, 0, 1.03); area((-3, -2, 3.2), (0, 0, 1), .5, (1, 1, 1), 260, 3.4); area((2.6, -2.6, 1.2), (0, 0, 1), .4, (.55, .75, 1), 150, 2.6); area((0, 2.2, 3.4), (0, 0, 1), 2.4, (1, .75, .5), 170, .4); shot(name, (.2, -5.6, 1.0), (.85 if w > h else 0, 0, 1.02), 62 if w > h else 58, w, h, 4)


ALL = {
    'whisky': lambda: whisky(1024, 512, 'whisky', False), 'whisky_v': lambda: whisky(512, 1024, 'whisky_v', True), 'ramen': lambda: ramen(1024, 512, 'ramen'), 'ramen_v': lambda: ramen(512, 768, 'ramen_v'), 'can': lambda: can(1024, 512, 'can'), 'can_v': lambda: can(512, 1024, 'can_v'),
    'perfume': lambda: perfume(1024, 512, 'perfume'), 'perfume_v': lambda: perfume(512, 1024, 'perfume_v'), 'maska': lambda: mask(1024, 512, 'maska'), 'maska_v': lambda: mask(512, 1024, 'maska_v', True), 'kot': lambda: cat(1024, 512, 'kot'), 'kot_v': lambda: cat(512, 1024, 'kot_v'), 'kolo': lambda: wheel(1024, 512, 'kolo')}
for k in ARG or ALL: ALL[k]()
