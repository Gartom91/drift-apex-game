# Skany przedmiotów z ulicy (Poly Haven, licencja CC0; pobrane do C:/UE5/Pobrane/PolyHaven_ulica): klimatyzatory, butle, kosze, worki, skrzynki, doniczki.
# "C:/Program Files/Blender Foundation/Blender 5.3/blender.exe" -b --factory-startup -P Tools/skany.py     → Intermediate/Export/skany.{json,bin} (15 liczb na wierzchołek jak ulica.bin) i jeden wspólny obraz tex/skan_{c,n}.png (32 pola po 1024)
import bpy, json, os, struct, time, zlib, numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); SRC = 'C:/UE5/Pobrane/PolyHaven_ulica'; OUT = ROOT + '/Intermediate/Export'; T0 = time.time(); COLS, ROWS, S = 8, 4, 1024
# nazwa: (plik, obiekty zaczynające się od, przesunięcie w układzie gry x, y, z, co z odwrotną stroną)
IT = {'klima': ('exterior_aircon_unit', ['exterior_aircon_unit'], (.49, -.30, .23)), 'klimar': ('exterior_aircon_unit', ['exterior_aircon_unit_rusted'], (-.51, -.30, .23)), 'butla': ('small_lpg_tank', None, (0, 0, 0)), 'worek': ('trashbag', None, (0, 0, 0)), 'kosz': ('metal_trash_can', ['metal_trash_can', 'metal_trash_can_handle_left', 'metal_trash_can_handle_right', 'metal_trash_can_lid'], (-.45, 0, 0)), 'koszr': ('metal_trash_can', ['metal_trash_can_rust', 'metal_trash_can_rust_handle_left', 'metal_trash_can_rust_handle_right', 'metal_trash_can_rust_lid'], (.52, 0, 0)),
      'skrzynka1': ('plastic_crate_01', None, (0, 0, 0)), 'skrzynka2': ('plastic_crate_02', None, (0, 0, 0)), 'skrzynka3': ('plastic_crate_03', None, (0, 0, 0)), 'karton': ('cardboard_box_01', None, (0, .008, 0)), 'krzeslo': ('plastic_monobloc_chair_01', None, (0, 0, 0)), 'stolek': ('metal_stool_02', None, (0, 0, 0)), 'wozek': ('hand_truck', None, (0, 0, -.25)), 'gasnica': ('korean_fire_extinguisher_01', None, (0, 0, 0)), 'donica': ('planter_box_01', None, (0, 0, 0)), 'roslina': ('potted_plant_02', None, (0, 0, 0)), 'drzewko': ('potted_plant_01', ['potted_plant_01_leaves', 'potted_plant_01_pot', 'potted_plant_01_stem'], (0, 0, 0)),
      'szafa1': ('utility_box_01', None, (0, 0, 0)), 'szafa2': ('utility_box_02', None, (0, 0, 0)), 'kamera': ('security_camera_01', None, (0, 0, .30)), 'rozdzielnia': ('power_box_01', None, (0, 0, .055)), 'roleta': ('rollershutter_door', ['rollershutter_door'], (0, 0, 0)), 'roletag': ('rollershutter_door', ['rollershutter_door_graffiti'], (-2.0, 0, 0)), 'wlaz': ('water_manhole_cover', None, (0, -.036, 0))}
def pix(uri, dirn):
    im = bpy.data.images.load(os.path.join(dirn, uri)); im.colorspace_settings.name = 'Non-Color'; w, h = im.size; a = np.empty(w * h * 4, np.float32); im.pixels.foreach_get(a); bpy.data.images.remove(im); a = a.reshape(h, w, 4)[..., :3]; k = w // S; return a[:S * k, :S * k].reshape(S, k, S, k, 3).mean((1, 3)) # wiersz 0 = dół obrazu
Ca = np.full((ROWS * S, COLS * S, 4), .5, np.float32); Na = np.full((ROWS * S, COLS * S, 4), .5, np.float32); tile = {}
def slot(f, mat):
    """Pole wspólnego obrazu dla materiału; barwa i metaliczność, normalna, chropowatość i cień wgłębień."""
    key = (f, mat['name'], json.dumps(mat.get('pbrMetallicRoughness', {}), sort_keys=True), mat.get('normalTexture', {}).get('index'))
    if key in tile: return tile[key]
    d = f'{SRC}/{f}'; J = GL[f]; uri = lambda t: J['images'][J['textures'][t['index']]['source']]['uri'].replace('%20', ' '); p = mat.get('pbrMetallicRoughness', {}); n = len(tile); assert n < COLS * ROWS, 'za mało pól'; x, y = (n % COLS) * S, (n // COLS) * S
    base = uri(p['baseColorTexture']) if 'baseColorTexture' in p else None; c = pix(base, d) if base else np.ones((S, S, 3), np.float32) * np.sqrt(np.array(p.get('baseColorFactor', [.5, .5, .5, 1])[:3]))
    if base and 'opacity' in base: c = .03 + .52 * c # siatka przed wentylatorem: między drutami ciemno
    elif f == 'exterior_aircon_unit' and mat.get('alphaMode') == 'BLEND': g = pix([q for q in os.listdir(d + '/textures') if 'opacity' in q][0], d + '/textures'); c = .03 + .52 * g
    m = pix(uri(p['metallicRoughnessTexture']), d) if 'metallicRoughnessTexture' in p else np.ones((S, S, 3), np.float32) * [1, p.get('roughnessFactor', .5), p.get('metallicFactor', 0)]; mono = m.std(-1).max() < .02 # sama chropowatość
    nn = pix(uri(mat['normalTexture']), d) if 'normalTexture' in mat else np.ones((S, S, 3), np.float32) * .5; Ca[y:y + S, x:x + S, :3] = c; Ca[y:y + S, x:x + S, 3] = 0 if mono else m[..., 2]; Na[y:y + S, x:x + S, :2] = nn[..., :2]; Na[y:y + S, x:x + S, 2] = m[..., 1]; Na[y:y + S, x:x + S, 3] = 1 if mono else m[..., 0]; tile[key] = n; print(n, f, mat['name'], base, 'bez metalu' if mono else ''); return n
GL = {f: json.load(open(f'{SRC}/{f}/{f}.gltf', encoding='utf-8')) for f in {q[0] for q in IT.values()}}; OUTJ, BUF, at = {}, [], 0
bpy.ops.wm.read_factory_settings(use_empty=True); have = {}
for name, (f, only, off) in IT.items():
    if f not in have: old = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=f'{SRC}/{f}/{f}.gltf'); bpy.context.view_layer.update(); have[f] = [o for o in bpy.data.objects if o not in old and o.type == 'MESH']
    V, F, n = [], [], 0
    for o in have[f]:
        nm = o.name
        if only and nm not in only: continue
        if 'pebbles' in nm: continue
        if 'dirt' in nm: md = o.modifiers.new('d', 'DECIMATE'); md.ratio = .08
        e = o.evaluated_get(bpy.context.evaluated_depsgraph_get()); me = e.to_mesh(); me.calc_loop_triangles(); L = len(me.loops); li = np.empty(L, np.int32); me.loops.foreach_get('vertex_index', li); co = np.empty(len(me.vertices) * 3, np.float32); me.vertices.foreach_get('co', co); co = co.reshape(-1, 3); no = np.empty(L * 3, np.float32); me.corner_normals.foreach_get('vector', no); no = no.reshape(-1, 3); uv = np.empty(L * 2, np.float32); me.uv_layers[0].data.foreach_get('uv', uv); uv = uv.reshape(-1, 2)
        tr = np.empty(len(me.loop_triangles) * 3, np.int32); me.loop_triangles.foreach_get('loops', tr); tr = tr.reshape(-1, 3); mi = np.empty(len(me.loop_triangles), np.int32); me.loop_triangles.foreach_get('material_index', mi); M = np.array(o.matrix_world); P = co[li] @ M[:3, :3].T + M[:3, 3]; N = no @ np.linalg.inv(M[:3, :3]); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
        P = np.c_[P[:, 0], P[:, 2], -P[:, 1]] + off; N = np.c_[N[:, 0], N[:, 2], -N[:, 1]] # układ gry: x, góra, przód
        for q, mm in enumerate(me.materials):
            t = tr[mi == q]
            if not len(t): continue
            src = next(z for z in GL[f]['materials'] if z['name'] == mm.name.split('.')[0]) if not any(z['name'] == mm.name for z in GL[f]['materials']) else next(z for z in GL[f]['materials'] if z['name'] == mm.name)
            if 'glass' in mm.name and 'camera' not in mm.name: continue
            k = slot(f, src); u, idx = np.unique(t.ravel(), return_inverse=True); U = uv[u]
            if U.min() < -.01 or U.max() > 1.01: print('  UWAGA uv poza polem', name, nm, U.min(0), U.max(0)); U = U - np.floor(U)
            W = np.c_[P[u], N[u], (np.clip(U[:, 0], .001, .999) + k % COLS) / COLS, (np.clip(U[:, 1], .001, .999) + k // COLS) / ROWS, np.ones((len(u), 3)), np.zeros((len(u), 4))].astype(np.float32)
            W, inv = np.unique(np.round(W, 5), axis=0, return_inverse=True); fi = inv.ravel()[idx].reshape(-1, 3); fi = fi[(fi[:, 0] != fi[:, 1]) & (fi[:, 1] != fi[:, 2]) & (fi[:, 0] != fi[:, 2])]; V.append(W); F.append(fi + n); n += len(W)
            if 'leaves' in mm.name: B = W.copy(); B[:, 3:6] *= -1; V.append(B); F.append(fi[:, ::-1] + n); n += len(B)
        e.to_mesh_clear()
    V, F = np.concatenate(V), np.concatenate(F); lo, hi = V[:, :3].min(0), V[:, :3].max(0); OUTJ[name] = {'at': at, 'v': len(V), 'i': F.size, 'lo': lo.round(3).tolist(), 'hi': hi.round(3).tolist()}; BUF += [V.ravel().astype('<f4'), F.ravel().astype('<f4')]; at += V.size + F.size; print(name, len(V), 'wierzch.', len(F), 'tr.', lo.round(2), hi.round(2))
np.concatenate(BUF).tofile(OUT + '/skany.bin'); json.dump(OUTJ, open(OUT + '/skany.json', 'w'))
def png(path, a):
    a = np.clip(a * 255 + .5, 0, 255).astype(np.uint8)[::-1]; h, w, c = a.shape; raw = np.concatenate([np.zeros((h, 1), np.uint8), a.reshape(h, -1)], 1).tobytes(); ch = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d)); open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, {1: 0, 3: 2, 4: 6}[c], 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw, 1)) + ch(b'IEND', b''))
for k, A in (('c', Ca), ('n', Na)): png(f'{OUT}/tex/skan_{k}.png', A[..., :3]); png(f'{OUT}/tex/skan_{k}_a.png', np.repeat(A[..., 3:], 3, -1))
print(len(tile), 'pól,', round(at * 4 / 1e6, 1), 'MB,', round(time.time() - T0, 1), 's')
