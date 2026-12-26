"""Cadeia do ferro: forja de pedra, bigorna, rocha de minerio, minerio, barra e pregos. Rode em blender/Itens/Ferro.blend.
Tudo montado aqui, em metros, frente em -Y; os materiais sao procedurais e viram textura (cor com sombra, e normal)."""
import bpy, bmesh, math, random, numpy as np
from mathutils import Vector, Matrix, noise
D = bpy.data.objects; OUT = bpy.path.abspath('//Export/')
for o in list(D): D.remove(o)
for m in list(bpy.data.materials): bpy.data.materials.remove(m)
for i in list(bpy.data.images): bpy.data.images.remove(i)
R = random.Random(7)

# ---- materiais: cor base variada por ruido, arestas claras e sombra nos cantos
def mat(name, dark, light, scale=6, edge=.35, bump=.25, vein=None, stretch=(1, 1, 1), warp=0):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear(); N = nt.nodes.new; L = nt.links.new
    out = N('ShaderNodeOutputMaterial'); bs = N('ShaderNodeBsdfPrincipled'); em = N('ShaderNodeEmission'); bs.inputs['Roughness'].default_value = .8
    geo = N('ShaderNodeNewGeometry'); tc = N('ShaderNodeTexCoord'); mp = N('ShaderNodeMapping'); mp.inputs['Scale'].default_value = stretch; L(tc.outputs['Object'], mp.inputs[0])
    n1 = N('ShaderNodeTexNoise'); n1.inputs['Scale'].default_value = scale; n1.inputs['Detail'].default_value = 6; n1.inputs['Distortion'].default_value = warp; L(mp.outputs[0], n1.inputs['Vector'])
    r1 = N('ShaderNodeValToRGB'); r1.color_ramp.elements[0].position = .32; r1.color_ramp.elements[1].position = .68
    r1.color_ramp.elements[0].color = (*dark, 1); r1.color_ramp.elements[1].color = (*light, 1); L(n1.outputs[0], r1.inputs[0]); col = r1.outputs[0]
    def mix(kind, f, a, b):
        x = N('ShaderNodeMix'); x.data_type = 'RGBA'; x.blend_type = kind; s = [i for i in x.inputs if i.type == 'RGBA']; fac = next(i for i in x.inputs if i.type == 'VALUE')
        if hasattr(f, 'links'): L(f, fac)
        else: fac.default_value = f
        for i, v in zip(s, (a, b)):
            if hasattr(v, 'links'): L(v, i)
            else: i.default_value = (*v, 1)
        return next(o for o in x.outputs if o.type == 'RGBA')
    h = n1.outputs[0]
    isl = N('ShaderNodeValToRGB'); isl.color_ramp.elements[0].color = (.72, .72, .74, 1); isl.color_ramp.elements[1].color = (1.18, 1.14, 1.08, 1); L(geo.outputs['Random Per Island'], isl.inputs[0]); col = mix('MULTIPLY', 1, col, isl.outputs[0])
    if vein:
        v = N('ShaderNodeTexNoise'); v.inputs['Scale'].default_value = vein[1]; v.inputs['Detail'].default_value = 3; v.inputs['Distortion'].default_value = 1.2; L(tc.outputs['Object'], v.inputs['Vector'])
        r = N('ShaderNodeValToRGB'); r.color_ramp.elements[0].position = vein[2]; r.color_ramp.elements[1].position = vein[2] + .035; L(v.outputs[0], r.inputs[0]); col = mix('MIX', r.outputs[0], col, vein[0])
    pt = N('ShaderNodeValToRGB'); pt.color_ramp.elements[0].position = .50; pt.color_ramp.elements[1].position = .60; L(geo.outputs['Pointiness'], pt.inputs[0])
    ed = N('ShaderNodeMath'); ed.operation = 'MULTIPLY'; ed.inputs[1].default_value = edge; L(pt.outputs[0], ed.inputs[0]); col = mix('SCREEN', ed.outputs[0], col, tuple(min(1, c * 1.5 + .1) for c in light))
    ao = N('ShaderNodeAmbientOcclusion'); ao.inputs['Distance'].default_value = .16; ra = N('ShaderNodeValToRGB'); ra.color_ramp.elements[0].color = (.30, .27, .27, 1); ra.color_ramp.elements[1].position = .85; L(ao.outputs['AO'], ra.inputs[0]); col = mix('MULTIPLY', 1, col, ra.outputs[0])
    b = N('ShaderNodeBump'); b.inputs['Strength'].default_value = bump; b.inputs['Distance'].default_value = .03; L(h, b.inputs['Height']); L(b.outputs[0], bs.inputs['Normal'])
    L(col, bs.inputs['Base Color']); L(col, em.inputs[0]); L(bs.outputs[0], out.inputs[0]); m['bs'], m['em'] = bs.name, em.name
    return m
PEDRA = mat('PEDRA', (.050, .049, .052), (.165, .157, .150), 7); FULIGEM = mat('FULIGEM', (.012, .011, .010), (.05, .042, .038), 9, .1); CARVAO = mat('CARVAO', (.010, .010, .012), (.055, .045, .042), 14, .5, .5, vein=((1.0, .22, .03), 9, .60))
MADEIRA = mat('MADEIRA', (.12, .055, .022), (.34, .175, .075), 9, .4, .3, stretch=(9, 9, 1)); TOPO = mat('TOPO', (.30, .17, .08), (.52, .33, .17), 12, .3); CASCA = mat('CASCA', (.055, .030, .016), (.17, .095, .05), 10, .4, .6, stretch=(6, 6, 1))
FERRO = mat('FERRO', (.022, .025, .031), (.070, .078, .092), 11, .5, .12); COURO = mat('COURO', (.10, .035, .015), (.24, .10, .045), 12, .35); CORDA = mat('CORDA', (.30, .19, .09), (.55, .39, .21), 30, .3)
MINERIO = mat('MINERIO', (.055, .052, .056), (.17, .16, .158), 7, .5, .8, vein=((.30, .075, .018), 4.2, .575)); PEPITA = mat('PEPITA', (.055, .045, .043), (.17, .125, .105), 9, .5, .6, vein=((.38, .10, .022), 9, .56)); BARRA = mat('BARRA', (.060, .068, .082), (.17, .19, .215), 10, .7, .1)

# ---- pecas
def obj(name, bm, m, smooth=35):
    me = bpy.data.meshes.new(name); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free(); o = D.new(name, me); bpy.context.scene.collection.objects.link(o); me.materials.append(m)
    me.polygons.foreach_set('use_smooth', [True] * len(me.polygons)); me.set_sharp_from_angle(angle=math.radians(smooth)); return o
def stone(c, size, yaw=0, tilt=0, m=None, rough=.10, cuts=4, seed=None, bev=.32):
    """Pedra talhada: cubo chanfrado, amassado por ruido."""
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1); bmesh.ops.subdivide_edges(bm, edges=bm.edges, cuts=cuts, use_grid_fill=True); s = Vector((R.uniform(0, 99),) * 3) if seed is None else Vector((seed,) * 3)
    for v in bm.verts:
        p = v.co * 2; q = p.normalized() * max(abs(p.x), abs(p.y), abs(p.z)); p = p.lerp(q, bev) * .5; p = p * (1 + rough * noise.noise(p * 2.6 + s) * 2); v.co = Vector((p.x * size[0], p.y * size[1], p.z * size[2]))
    bm.transform(Matrix.Translation(c) @ Matrix.Rotation(yaw, 4, 'Z') @ Matrix.Rotation(tilt, 4, 'X')); return obj('P', bm, m or PEDRA, 40)
def lathe(prof, m, seg=20, M=Matrix(), wob=0, sm=40):
    bm = bmesh.new(); rings = [[bm.verts.new(M @ Vector((r * (1 + wob * noise.noise(Vector((math.cos(a) * 2, math.sin(a) * 2, z * 3)))) * math.cos(a), r * (1 + wob * noise.noise(Vector((math.cos(a) * 2, math.sin(a) * 2, z * 3)))) * math.sin(a), z))) for a in np.linspace(0, 2 * math.pi, seg, endpoint=False)] for r, z in prof]
    for a, b in zip(rings, rings[1:]):
        for i in range(seg): bm.faces.new((a[i], a[(i + 1) % seg], b[(i + 1) % seg], b[i]))
    bm.faces.new(rings[0][::-1]); bm.faces.new(rings[-1]); return obj('P', bm, m, sm)
def loft(secs, m, bev=.008, sm=35):
    """Secoes com o mesmo numero de pontos, em ordem."""
    bm = bmesh.new(); V = [[bm.verts.new(p) for p in s] for s in secs]; n = len(V[0])
    for a, b in zip(V, V[1:]):
        for i in range(n): bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
    bm.faces.new(V[0][::-1]); bm.faces.new(V[-1]); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if bev: bmesh.ops.bevel(bm, geom=[e for e in bm.edges if e.calc_face_angle(0) > .5], offset=bev, segments=2, profile=.6, affect='EDGES')
    return obj('P', bm, m, sm)
def rect(x, hy, hz, z=0, y=0): return [Vector((x, y - hy, z - hz)), Vector((x, y + hy, z - hz)), Vector((x, y + hy, z + hz)), Vector((x, y - hy, z + hz))]
def rectz(z, hx, hy, x=0, y=0): return [Vector((x - hx, y - hy, z)), Vector((x + hx, y - hy, z)), Vector((x + hx, y + hy, z)), Vector((x - hx, y + hy, z))]
AXIS = lambda a, b: Matrix.Translation(a) @ (b - a).to_track_quat('Z', 'Y').to_matrix().to_4x4()

def forja():
    P = []; z = 0; k = 0
    HS = [.20, .19, .18, .18, .17, .17, .16, .16, .15, .15, .14]; RS = [.66, .65, .64, .62, .60, .54, .46, .39, .34, .31, .30]
    for h, r in zip(HS, RS):
        zc = z + h / 2; n = max(7, round(2 * math.pi * r / .34)); a0 = k * .43
        for i in range(n):
            a = a0 + 2 * math.pi * i / n; w = 2 * math.pi * r / n
            if .36 < zc < .92 and abs((a + math.pi / 2 + math.pi) % (2 * math.pi) - math.pi) < .60: continue
            d = .26 if z < .9 else .20
            P.append(stone((r * math.cos(a) * 1.0, r * math.sin(a), zc), (d, w * 1.03, h * 1.06), a, 0, cuts=3))
        z += h; k += 1
    P += [stone((s * .40, -.52, .64), (.22, .26, .60), s * .15, 0, cuts=4) for s in (-1, 1)] + [stone((0, -.56, .99), (1.02, .27, .20), 0, .04, cuts=5), stone((0, -.62, .335), (.88, .34, .11), 0, 0, cuts=4)]
    P.append(lathe([(.50, .30), (.50, .95), (.40, 1.2), (.24, 1.5), (.22, z - .03)], FULIGEM, 20))
    o = P[-1]; bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.calc_center_median().y < -.30 and f.calc_center_median().z < .95 or len(f.verts) > 4 and f.calc_center_median().z > 1], context='FACES'); bmesh.ops.reverse_faces(bm, faces=bm.faces); bm.to_mesh(o.data); bm.free()
    for i in range(46):
        a = R.uniform(0, 6.283); r = .42 * math.sqrt(R.random()); q = R.uniform(.07, .13); P.append(stone((r * math.cos(a), r * math.sin(a) - .08, .39 + .09 * (1 - r / .42)), (q, q, q * .8), R.uniform(0, 3), R.uniform(0, 1), CARVAO, .16, 1, bev=.5))
    # fole do lado: duas tabuas, couro em pregas e bico para dentro da parede
    M = Matrix.Translation((.98, .02, .56)) @ Matrix.Rotation(math.radians(8), 4, 'Y'); L = []
    leaf = lambda x: .06 + .20 * math.sin(min(1, max(0, (x + .30) / .62)) * math.pi * .72)
    for zz, t in ((-.13, .018), (.13, .018)):
        xs = np.linspace(-.28, .36, 8); L.append(loft([rect(x, leaf(x), t, zz * (x + .30) / .62) for x in xs], MADEIRA, .006))
    for f in range(4):
        u = -1 + 2 * (f + .5) / 4; xs = np.linspace(-.26, .33, 8); L.append(loft([rect(x, leaf(x) * (.97 if f % 2 else .86), .034 * (x + .32) / .62 + .004, u * .115 * (x + .30) / .62) for x in xs], COURO, 0, 60))
    L += [lathe([(.045, 0), (.03, .22)], FERRO, 10, AXIS(Vector((-.27, 0, 0)), Vector((-.6, 0, -.03)))), lathe([(.02, 0), (.024, .1), (.02, .22)], MADEIRA, 8, AXIS(Vector((.34, 0, .13)), Vector((.6, 0, .19))))]
    for o in L: o.data.transform(M)
    P += L + [lathe([(.05, 0), (.045, .40)], CASCA, 10, Matrix.Translation((x, y, 0)), .1) for x, y in ((.84, -.14), (.84, .18), (1.22, .02))] + [loft([rect(x, .20, .02, .42, .02) for x in (.76, 1.30)], MADEIRA, .006)]
    return P
def bigorna():
    P = [lathe([(.33, 0), (.31, .04), (.285, .12), (.275, .40), (.28, .455)], CASCA, 26, wob=.10), lathe([(.268, .40), (.268, .468), (.25, .474)], TOPO, 26, wob=.10)]
    P += [lathe([(.293, z - .022), (.301, z - .022), (.301, z + .022), (.293, z + .022)], FERRO, 26, wob=.10) for z in (.12, .37)]
    z0 = .47; S = [(0, .21, .125), (.05, .21, .125), (.085, .14, .085), (.13, .10, .062), (.19, .115, .07), (.225, .20, .078), (.245, .235, .08), (.335, .24, .08)]
    P.append(loft([rectz(z0 + z, hx, hy, -.02) for z, hx, hy in S], FERRO, .010))
    P.append(lathe([(.074, 0), (.070, .06), (.055, .14), (.034, .22), (.010, .285)], FERRO, 16, AXIS(Vector((.20, 0, z0 + .262)), Vector((.5, 0, z0 + .30)))))
    P.append(loft([rect(x, y, .030, z0 + .303) for x, y in ((-.25, .078), (-.36, .062))], FERRO, .006))
    H = [loft([rect(x, .030, .030) for x in (-.075, .075)], FERRO, .007), lathe([(.013, -.05), (.016, .12), (.014, .32)], MADEIRA, 10, Matrix.Rotation(math.radians(90), 4, 'X'))]
    for o in H: o.data.transform(Matrix.Translation((-.06, .02, z0 + .368)) @ Matrix.Rotation(math.radians(28), 4, 'Z'))
    # tenaz encostada no toco
    T = [lathe([(.010, 0), (.010, .62)], FERRO, 8, AXIS(Vector((s * .05 - .12, -.36, .02)), Vector((-.12 - s * .025, -.29, .62)))) for s in (-1, 1)]
    return P + H + T
def rocha(seed=3):
    """Varios blocos lascados encaixados, com faces planas."""
    P = []
    for k, (c, r) in enumerate((((0, 0, .38), .56), ((.46, .12, .24), .38), ((-.44, -.10, .26), .40), ((.10, -.40, .20), .32), ((-.12, .36, .30), .38))):
        noise.seed_set(seed + k); PL = [noise.random_unit_vector() for _ in range(26)]; cut = [.66 + .24 * noise.random() for _ in PL]; bm = bmesh.new(); bmesh.ops.create_icosphere(bm, subdivisions=5, radius=1)
        for v in bm.verts:
            d = v.co.normalized(); t = min([1.0] + [q / d.dot(p) for p, q in zip(PL, cut) if d.dot(p) > .3]); p = d * t * (1 + .035 * noise.noise(d * 6)); v.co = Vector((p.x * 1.1, p.y, p.z * 1.1)) * r + Vector(c)
        bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(5), verts=bm.verts, edges=bm.edges); bmesh.ops.triangulate(bm, faces=bm.faces); o = obj('P', bm, MINERIO, 22); m = o.modifiers.new('d', 'DECIMATE'); m.ratio = .3; bpy.context.view_layer.objects.active = o; bpy.ops.object.modifier_apply(modifier='d'); P.append(o)
    return P
def pepitas():
    return [stone(c, s, y, t, PEPITA, .22, 5, sd, .62) for c, s, y, t, sd in (((-.10, 0, .10), (.24, .20, .19), .3, .2, 3), ((.11, .05, .085), (.20, .18, .165), 1.1, -.2, 12), ((.03, -.13, .07), (.17, .15, .135), 2.0, .3, 21))]
def barras():
    out = []
    for x, y, z, a in ((-.075, 0, 0, 0), (.075, 0, 0, 0), (0, 0, .066, 0)):
        o = loft([rectz(0, .058, .15), rectz(.062, .044, .134)], BARRA, .009); o.data.transform(Matrix.Translation((x, y, z)) @ Matrix.Rotation(a, 4, 'Z')); out.append(o)
    return out
def pregos():
    out = []
    for i, (x, y, a, z) in enumerate(((0, 0, .5, .012), (.02, .015, -.5, .026), (-.02, -.02, 1.5, .040), (.03, -.02, 2.4, .034), (-.03, .02, 2.9, .020))):
        d = Vector((math.cos(a), math.sin(a), .06)); c = Vector((x, y, z)); M = AXIS(c - d * .075, c + d * .075)
        for s in ([[(-w, -w, h), (w, -w, h), (w, w, h), (-w, w, h)] for w, h in ((.0008, 0), (.0062, .03), (.0072, .135))], [[(-w, -w, h), (w, -w, h), (w, w, h), (-w, w, h)] for w, h in ((.017, .133), (.018, .139), (.011, .148))]):
            o = loft([[Vector(p) for p in q] for q in s], BARRA, .001); o.data.transform(M); out.append(o)
    return out

# ---- junta, abre UV e grava as texturas
def finish(name, parts, size, bake=True):
    sc = bpy.context.scene
    for x in bpy.context.selected_objects: x.select_set(False)
    for p in parts: p.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]; bpy.ops.object.join(); o = bpy.context.view_layer.objects.active; o.name = name; o.data.name = name
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.uv.smart_project(angle_limit=math.radians(62), island_margin=.003); bpy.ops.object.mode_set(mode='OBJECT')
    sc.render.engine = 'CYCLES'; sc.cycles.samples = 12; sc.cycles.use_denoising = False
    for x in D: x.hide_render = x is not o
    I = {}
    for kind, tp in (('BaseColor', 'EMIT'), ('Normal', 'NORMAL')):
        im = bpy.data.images.new(f'T_{name}_{kind}', size, size); im.colorspace_settings.name = 'Non-Color' if tp == 'NORMAL' else 'sRGB'; I[kind] = im
        for m in o.data.materials:
            nt = m.node_tree; n = nt.nodes.get('ALVO') or nt.nodes.new('ShaderNodeTexImage'); n.name = 'ALVO'; n.image = im; nt.nodes.active = n
            out = next(q for q in nt.nodes if q.type == 'OUTPUT_MATERIAL'); nt.links.new(nt.nodes[m['em' if tp == 'EMIT' else 'bs']].outputs[0], out.inputs[0])
        bpy.ops.object.bake(type=tp, margin=6); im.filepath_raw = OUT + im.name + '.png'; im.file_format = 'PNG'; im.save()
    m = bpy.data.materials.new('M_' + name); m.use_nodes = True; nt = m.node_tree; bs = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'); bs.inputs['Roughness'].default_value = .75
    a = nt.nodes.new('ShaderNodeTexImage'); a.image = I['BaseColor']; nt.links.new(a.outputs[0], bs.inputs['Base Color']); b = nt.nodes.new('ShaderNodeTexImage'); b.image = I['Normal']; nm = nt.nodes.new('ShaderNodeNormalMap'); nt.links.new(b.outputs[0], nm.inputs['Color']); nt.links.new(nm.outputs[0], bs.inputs['Normal'])
    o.data.materials.clear(); o.data.materials.append(m)
    for p in o.data.polygons: p.material_index = 0
    print(name, sum(len(p.vertices) - 2 for p in o.data.polygons), [round(q, 2) for q in o.dimensions]); return o


# ---- colisao simples e exportacao
def export(o, hulls, name):
    loc, sc = o.location.copy(), o.scale.copy(); o.location = (0, 0, 0); o.scale = (1, 1, 1); H = []
    for i, vs in enumerate(hulls):
        n = f'UCX_{name}_{i:02d}'; bm = bmesh.new()
        for v in vs: bm.verts.new(v)
        bmesh.ops.convex_hull(bm, input=bm.verts); bmesh.ops.delete(bm, geom=[v for v in bm.verts if not v.link_faces], context='VERTS'); me = bpy.data.meshes.new(n); bm.to_mesh(me); bm.free(); u = D.new(n, me); bpy.context.scene.collection.objects.link(u); H.append(u)
    for x in bpy.context.selected_objects: x.select_set(False)
    for x in [o] + H: x.select_set(True)
    n0 = o.name; o.name = name; bpy.context.view_layer.objects.active = o; bpy.context.view_layer.update()
    bpy.ops.export_scene.fbx(filepath=OUT + name + '.fbx', use_selection=True, object_types={'MESH'}, apply_scale_options='FBX_SCALE_NONE', mesh_smooth_type='FACE', add_leaf_bones=False, path_mode='STRIP')
    for u in H: D.remove(u)
    o.name = n0; o.location = loc; o.scale = sc; print(name, 'colisao', len(H))
CIL = lambda r0, r1, z0, z1, x=0, y=0, n=10: [(x + r * math.cos(a), y + r * math.sin(a), z) for r, z in ((r0, z0), (r1, z1)) for a in np.linspace(0, 2 * math.pi, n, endpoint=False)]
CX = lambda x0, x1, y0, y1, z0, z1: [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
COL = {'SM_Station_Forja': [CIL(.76, .72, 0, 1.0), CIL(.72, .40, 1.0, 1.9), CX(.70, 1.32, -.24, .28, 0, .78)],
       'SM_Station_Bigorna': [CIL(.33, .29, 0, .47), CX(-.36, .30, -.09, .09, .47, .80), CX(.25, .46, -.05, .05, .70, .80)],
       'SM_Rocha_Ferro': [CIL(.55, .30, 0, .95), CIL(.38, .22, 0, .62, .44, .12), CIL(.38, .22, 0, .64, -.42, -.10)]}
