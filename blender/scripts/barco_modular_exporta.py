"""Colisao, exportacao e icones das pecas do barco livre (rodar no Barco_Modular.blend, depois de barco_modular.py e barco_modular_previa.py,
no mesmo espaco de nomes). Metros, +X para fora do casco; no Unreal o Y sai espelhado."""
import os
OUT = bpy.path.abspath('//Export/'); ICO = bpy.path.abspath('//Export/Icones_Barco/'); os.makedirs(ICO, exist_ok=True)
for x in [x for x in D if x.name.startswith(('UCX_', 'EXP_'))]: D.remove(x)
def caixa(x0, x1, y0, y1, z0, z1): return [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
def cilindro(r, z0, z1, x=0, y=0): return [(x + r * math.cos(t), y + r * math.sin(t), z) for z in (z0, z1) for t in np.linspace(0, 2 * math.pi, 8, endpoint=False)]
SOBE = .30                                                                 # a borda da colisao passa da visivel: nao se cai correndo
def col_proa(cel):
    f = PECAS['Proa_%d' % cel]; ts = np.linspace(0, 1, 6); fora_ = [f.P(f.v, t) for t in ts]; H = [[(p.x, s * p.y, z) for p in fora_ for s in (1, -1) for z in (.9, DECK)]]
    for s in (1, -1):
        for a, b in zip(ts, ts[1:]):
            q = []
            for t in (a, b):
                for i, d in ((f.v, 0), (f.n, 0), (f.v, -.24), (f.n, -.24)): p = f.P(i, t, d); q.append((p.x, s * max(p.y, .0), p.z + (SOBE if i == f.n else -.3)))
            H.append(q)
    return H
def col_popa(cel):
    f = PECAS['Popa_%d' % cel]; g = f.G; a, b = g(VERD, 0), g(VERD, 1); H = [[(p.x, s * p.y, z) for p in (a, b) for s in (1, -1) for z in (.7, DECK)]]
    for s in (1, -1): H.append([(p.x, s * (p.y - d), p.z + e) for i, e in ((VERD, -.3), (NL, SOBE)) for t in (0, 1) for p in (g(i, t),) for d in (0, .24)])
    q0, q1 = g(VERD, 1), g(NL, 1); H.append([(p.x + d, s * p.y, p.z + e) for p, e in ((q0, -.3), (q1, SOBE)) for s in (1, -1) for d in (.05, -.12)]); return H
f0, f1 = fora(DECK), fora(2.75); MURO = lambda y0, y1: [(x, y, z) for z, x1 in ((DECK - .3, f0), (2.75 + SOBE, f1)) for x in (x1, x1 - .24) for y in (y0, y1)]
faixa_ = [(0, y, z) for y in (-1.5, 1.5) for z in (.4, DECK)] + [(f0, y, z) for y in (-1.5, 1.5) for z in (1.3, DECK)]
arco = lambda r, t: (r * math.cos(t), r * math.sin(t)); AN = np.linspace(0, math.pi / 2, 4); mast = [cilindro(.17, 0, 7.7), caixa(-.35, .35, -.35, .35, 0, .15)]
COL = {'Base': [caixa(-1.5, 1.5, -1.5, 1.5, .38, DECK)], 'Costado': [faixa_, MURO(-1.5, 1.5)], 'Costado_Entrada': [faixa_, MURO(-1.5, -.48), MURO(.48, 1.5)], 'Costado_Baixo': [faixa_],
    'Canto': [[(0, 0, z) for z in (.6, DECK)] + [(*arco(f0, t), z) for t in AN for z in (1.3, DECK)]] + [[(*arco(r - d, t), z) for t in (a, b) for r, z in ((f0, DECK - .3), (f1, 2.75 + SOBE)) for d in (0, .24)] for a, b in zip(AN, AN[1:])],
    **{'Proa_%d' % c: col_proa(c) for c in (1, 2, 3)}, **{'Popa_%d' % c: col_popa(c) for c in (1, 2, 3)}, 'Mastro': mast,
    'Gurupes': [caixa(1.9, 2.2, -.15, .15, 0, .95), [(x, y, z + d) for x, z in ((2.0, .62), (6.3, 2.05)) for y in (-.1, .1) for d in (-.1, .1)]], 'Gavea': [cilindro(.8, 6.6, 7.55)],
    'Escada': [caixa(-.3, .3, .08, .24, -1.75, .05)], 'Ancora': [caixa(-.42, -.08, -.55, .62, 0, .9)], 'Barril': [cilindro(.34, 0, .92)], 'Caixote': [caixa(-.42, .42, -.42, .42, 0, .81)],
    'Bandeira': [caixa(-.08, .08, -.08, .08, 0, 3.2)], 'Lampiao': [caixa(-.1, .1, -.1, .1, 0, 1.55), caixa(-.2, .2, -.2, .2, 1.5, 2.25)], 'Timao': [caixa(-.12, .45, -.3, .3, 0, 1.5)]}
def junta(nome, partes):
    """Copias unidas numa malha so, com a origem em zero."""
    L = []
    for o, at in partes:
        t = o.copy(); t.data = o.data.copy(); C.objects.link(t); t.matrix_world = Matrix.Translation(at); t.data.transform(t.matrix_world); t.matrix_world = Matrix(); L.append(t)
    uv = L[0].data.uv_layers.active.name
    for x in list(bpy.context.selected_objects): x.select_set(False)
    for t in L: t.data.uv_layers.active.name = uv; t.hide_set(False); t.select_set(True)
    bpy.context.view_layer.objects.active = L[0]
    if len(L) > 1: bpy.ops.object.join()
    L[0].name = 'EXP_' + nome; return L[0]
def exporta(nome, o, cascos):
    U = []; velho = D.get(nome)
    if velho: velho.name = nome + '_ORIG'
    o.name = nome; o.data.materials.update()
    for k, vs in enumerate(cascos):
        n = 'UCX_%s_%02d' % (nome, k); me = bpy.data.meshes.new(n); me.from_pydata([tuple(map(float, v)) for v in vs], [], []); b = bmesh.new(); b.from_mesh(me); bmesh.ops.convex_hull(b, input=b.verts); b.to_mesh(me); b.free(); x = D.new(n, me); C.objects.link(x); U.append(x)
    for x in list(bpy.context.selected_objects): x.select_set(False)
    for x in [o] + U: x.hide_set(False); x.select_set(True)
    bpy.context.view_layer.objects.active = o; bpy.context.view_layer.update()
    bpy.ops.export_scene.fbx(filepath=OUT + nome + '.fbx', use_selection=True, object_types={'MESH'}, apply_scale_options='FBX_SCALE_NONE', mesh_smooth_type='FACE', add_leaf_bones=False, path_mode='STRIP')
    cs = [Vector(c) for c in o.bound_box]; print(nome, len(U), 'col', sum(len(p.vertices) - 2 for p in o.data.polygons), [m.name for m in o.data.materials if m], [round(min(c[i] for c in cs), 2) for i in range(3)], [round(max(c[i] for c in cs), 2) for i in range(3)])
    for x in U: D.remove(x)
    D.remove(o)
    if velho: velho.name = nome
Z = Vector(); V0 = lambda n: junta(n, [(D['SM_Barco_' + n], Z)])
for n in ('Base', 'Costado', 'Costado_Entrada', 'Costado_Baixo', 'Canto', 'Proa_1', 'Proa_2', 'Proa_3', 'Popa_1', 'Popa_2', 'Popa_3', 'Gurupes', 'Gavea', 'Escada', 'Ancora', 'Barril', 'Caixote', 'Bandeira'): exporta('SM_Barco_' + n, V0(n), COL[n])
for n, f in (('Mastro', lambda b, u: mastro(b, u, 7.6)), ('Vela_Redonda', vela_redonda), ('Vela_Carangueja', vela_carangueja)):
    t = mesh_obj('TMPX_' + n, f, MATS); b = bmesh.new(); b.from_mesh(t.data); bmesh.ops.recalc_face_normals(b, faces=[q for q in b.faces if q.material_index != 3]); b.to_mesh(t.data); b.free()
    e = junta(n, [(t, Z)]); D.remove(t); exporta('SM_Barco_' + n, e, COL.get(n, []))
exporta('SM_Barco_Lampiao', junta('Lampiao', [(D['SM_Barco_Poste'], Z), (LAMP, Vector((0, 0, 1.58)))]), COL['Lampiao'])
exporta('SM_Barco_Timao', junta('Timao', [(AG['SM_VeleiroG_Pedestal'], Vector((4.86, 0, -2.72)))]), COL['Timao'])

# icones: cada peca sozinha, fundo transparente
def icones():
    S = bpy.context.scene; esconde = {o: o.hide_render for o in D}; S.render.film_transparent = True; rx, ry = S.render.resolution_x, S.render.resolution_y; S.render.resolution_x = S.render.resolution_y = 256
    for o in D:
        if o.type != 'LIGHT': o.hide_render = True
    for n in ('Base', 'Costado', 'Costado_Entrada', 'Costado_Baixo', 'Canto', 'Proa_1', 'Proa_2', 'Proa_3', 'Popa_1', 'Popa_2', 'Popa_3', 'Mastro', 'Mastro_Redonda', 'Mastro_Carangueja', 'Gurupes', 'Gavea', 'Escada', 'Ancora', 'Barril', 'Caixote', 'Bandeira', 'Lampiao', 'Timao'):
        partes = [(D['SM_Barco_Poste'], Z), (LAMP, Vector((0, 0, 1.58)))] if n == 'Lampiao' else [(AG['SM_VeleiroG_Pedestal'], Vector((4.86, 0, -2.72))), (AG['SM_VeleiroG_Timao'], Vector((0, 0, 1)))] if n == 'Timao' else [(D['SM_Barco_' + n], Z)]
        o = junta('ICO', partes); o.hide_render = False; cs = [Vector(c) for c in o.bound_box]; c = sum(cs, Vector()) / 8
        d = Vector((.75, -1, .55)) if not n.startswith('Popa') and not n.startswith('Costado') and n != 'Canto' else Vector((1, -.8, .5)) if n != 'Canto' else Vector((.6, 1, .5)); d.normalize()
        co.data.type = 'ORTHO'; co.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler(); co.location = c + d * 40; bpy.context.view_layer.update(); m = co.matrix_world.inverted(); q = [m @ Vector(v.co) for v in o.data.vertices]
        x0, x1, y0, y1 = min(p.x for p in q), max(p.x for p in q), min(p.y for p in q), max(p.y for p in q); co.data.ortho_scale = max(x1 - x0, y1 - y0) * 1.1; co.location += co.matrix_world.to_3x3() @ Vector(((x0 + x1) / 2, (y0 + y1) / 2, 0))
        S.render.filepath = ICO + 'T_Icon_Barco_%s.png' % n; S.render.image_settings.file_format = 'PNG'; S.render.image_settings.color_mode = 'RGBA'; bpy.ops.render.render(write_still=True); D.remove(o)
    co.data.type = 'PERSP'; S.render.film_transparent = False; S.render.resolution_x, S.render.resolution_y = rx, ry; S.render.image_settings.color_mode = 'RGB'
    for o, h in esconde.items():
        try: o.hide_render = h
        except ReferenceError: pass
icones()
