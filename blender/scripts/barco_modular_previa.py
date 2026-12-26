"""Previa do barco modular: monta exemplos com as pecas de barco_modular.py, mais pecas da casa, o timao, o lampiao e o personagem. So para imagens."""
import bpy, math
from mathutils import Vector, Matrix
D = bpy.data.objects; C = bpy.context.scene.collection
for c in [c for c in bpy.data.collections if c.name.startswith('Previa')]:
    for o in list(c.objects): D.remove(o)
    bpy.data.collections.remove(c)
for o in [o for o in D if o.name.startswith(('SRC_', 'TMP_'))]: D.remove(o)
def append(path, names):
    with bpy.data.libraries.load(bpy.path.abspath(path), link=False) as (a, b): b.objects = [n for n in names if n in a.objects]
    return {o.name.split('.')[0]: o for o in b.objects if o}
MAD, CASA = bpy.data.materials['Madeira_Barco'], bpy.data.materials['Madeira_Casa']
K = append('//../Construcao/Casa_Madeira.blend', ['SM_Mad_' + n for n in ('Parede', 'ParedePorta', 'ParedeJanela', 'Telhado1', 'Empena1', 'Degraus', 'Piso', 'GuardaCorpo', 'Porta', 'EscadaMao')])
AG = append('//Veleiro_Grande_Aguia.blend', ['SM_VeleiroG_Timao', 'SM_VeleiroG_Pedestal', 'SM_VeleiroG_Lampioes', 'BN_Rig', 'BN_Body', 'SKM_Novo_Couro_Colete', 'SKM_Novo_Couro_Calca', 'SKM_Novo_Couro_Bracadeiras', 'SKM_Novo_Couro_Botas'])
import bmesh
for n in ('SM_VeleiroG_Timao', 'SM_VeleiroG_Pedestal', 'SM_VeleiroG_Lampioes'):
    for i, m in enumerate(AG[n].data.materials):
        if m and 'Tabuas' in m.name and 'Lampioes' not in n:
            pass
L = AG['SM_VeleiroG_Lampioes'].data; bm = bmesh.new(); bm.from_mesh(L); bmesh.ops.delete(bm, geom=[v for v in bm.verts if v.co.y < 0 or v.co.z < 3.845], context='VERTS'); bmesh.ops.translate(bm, vec=(6.48, -1.17, -3.85), verts=bm.verts); bm.to_mesh(L); bm.free()
def grupo(name, at):
    c = bpy.data.collections.new('Previa_' + name); C.children.link(c); at = Vector(at)
    def put(o, p, yaw=0, mat=None):
        n = D.new('PV_' + o.name, o.data); c.objects.link(n); n.location = at + Vector(p); n.rotation_euler = (0, 0, math.radians(yaw))
        if mat:
            for i, sl in enumerate(n.material_slots):
                if sl.material and 'adeira' in sl.material.name: sl.link = 'OBJECT'; sl.material = mat
        return n
    return put
B = lambda n: D['SM_Barco_' + n]
for o in [o for o in D if o.name.startswith('SM_Barco_')]: o.hide_render = True; o.hide_set(True)
for k in list(K.values()) + [AG[n] for n in ('SM_VeleiroG_Timao', 'SM_VeleiroG_Pedestal', 'SM_VeleiroG_Lampioes')]: k.name = 'SRC_' + k.name
def timao(put, x, z): put(AG['SM_VeleiroG_Timao'], (x, 0, z + 1.0)); put(AG['SM_VeleiroG_Pedestal'], (x + 4.86, 0, z - 2.72))
def barco(put, cel, vaos=(), baixo=(), sem=()):
    """cel: quadrados (i, j); poe a base e fecha cada borda livre com costado e cada quina com canto."""
    S = set(cel)
    for i, j in S:
        put(B('Base'), (3 * i, 3 * j, 0))
        for k, (dx, dy) in enumerate(((1, 0), (0, 1), (-1, 0), (0, -1))):
            if (i + dx, j + dy) in S or (i, j, k) in sem: continue
            put(B('Costado_Entrada' if (i, j, k) in vaos else 'Costado_Baixo' if (i, j, k) in baixo else 'Costado'), (3 * i + 1.5 * dx, 3 * j + 1.5 * dy, 0), 90 * k)
        for k, (dx, dy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
            if (i + dx, j) in S or (i, j + dy) in S: continue
            e = {(1, 1): (0, 1), (-1, 1): (1, 2), (-1, -1): (2, 3), (1, -1): (3, 0)}[dx, dy]
            if any((i, j, q) in sem for q in e): continue
            put(B('Canto'), (3 * i + 1.5 * dx, 3 * j + 1.5 * dy, 0), 90 * k)
LAMP = AG['SM_VeleiroG_Lampioes']; H = lambda n: K['SM_Mad_' + n]
# 1 quadrado de largura
P = grupo('Pequeno', (0, 0, 0)); barco(P, [(0, 0), (1, 0)], vaos=((1, 0, 1), (1, 0, 3)), sem=((0, 0, 2), (1, 0, 0))); P(B('Popa_1'), (-1.5, 0, 0), 180); P(B('Proa_1'), (4.5, 0, 0)); P(B('Mastro_Carangueja'), (3, 0, 2)); P(B('Gurupes'), (4.5, 0, 2))
timao(P, -.9, 2); [P(LAMP, (-2.95, s * 1.75, 2.93)) for s in (1, -1)]; P(B('Barril'), (.9, -1.2, 2)); P(B('Caixote'), (1.0, 1.2, 2), 12); P(B('Escada'), (3, 2.02, 2)); P(B('Ancora'), (5.6, 1.0, 2), 68)
# 2 quadrados de largura, cabine com pecas da casa
G = grupo('Grande', (0, 20, 0)); barco(G, [(i, j) for i in range(4) for j in (0, 1)], vaos=((2, 0, 3), (2, 1, 1)), sem=[(0, j, 2) for j in (0, 1)] + [(3, j, 0) for j in (0, 1)]); G(B('Popa_2'), (-1.5, 1.5, 0), 180); G(B('Proa_2'), (10.5, 1.5, 0))
G(B('Mastro_Redonda'), (4.5, 1.5, 2)); G(B('Mastro_Redonda'), (9, 1.5, 2)); G(B('Gavea'), (9, 1.5, 2)); G(B('Escada'), (6, -2.02, 2), 180); G(B('Ancora'), (11.8, -1.1, 2), -72); [G(B('Barril'), (7.4 + .7 * k, 4.2, 2)) for k in range(3)]; G(B('Caixote'), (3.4, -1.0, 2)); G(B('Caixote'), (3.4, -1.0, 2.83), 20)
for j in (0, 1): G(H('Piso'), (0, 3 * j, 5), 0, MAD); G(H('ParedePorta' if j else 'Parede'), (1.5, 3 * j, 2), 90, MAD); G(H('ParedeJanela'), (-1.5, 3 * j, 2), 90, MAD); G(H('GuardaCorpo'), (0, -1.45 if j == 0 else 4.45, 5), 0, MAD); G(H('GuardaCorpo'), (1.45, 3 * j, 5), 90, MAD)
G(H('ParedeJanela'), (0, -1.5, 2), 180, MAD); G(H('ParedeJanela'), (0, 4.5, 2), 0, MAD); AG['SM_VeleiroG_Timao'].location.y = 0; G(AG['SM_VeleiroG_Timao'], (.1, 1.5, 6)); G(AG['SM_VeleiroG_Pedestal'], (4.96, 1.5, 5 - 2.72)); [G(LAMP, (-1.3, y, 6.0)) for y in (-1.45, 4.45)]; G(B('Bandeira'), (-1.2, 1.5, 5), 180); G(H('EscadaMao'), (1.75, 0, 2), 90, MAD)
# formato livre: plataforma aberta em L, sem costado
R = grupo('Livre', (0, 42, 0)); C_ = [(0, 0), (1, 0), (2, 0), (0, 1), (1, 1), (2, 1), (0, 2)]; [R(B('Base'), (3 * i, 3 * j, 0)) for i, j in C_]; R(B('Mastro_Redonda'), (3, 1.5, 2)); timao(R, -.4, 2)
for x, y, a in ((-1.45, 0, 90), (-1.45, 3, 90), (0, 7.45, 0), (1.45, 6, 90), (0, -1.45, 0), (3, -1.45, 0), (6, -1.45, 0), (6, 4.45, 0)): R(H('GuardaCorpo'), (x, y, 2), a, MAD)
for a, b in (((-1.5, 6), 90), ((1.5, 6), 90)): R(H('Parede'), (*a, 2), b, MAD)
R(H('Parede'), (0, 7.5, 2), 0, MAD); R(H('ParedePorta'), (0, 4.5, 2), 0, MAD); R(H('Telhado1'), (0, 6, 5), 0, MAD); [R(H('Empena1'), (x, 6, 5), 0, MAD) for x in (-1.5, 1.5)]; [R(B('Barril'), (6.6, 3.2 + .7 * k, 2)) for k in range(2)]; R(B('Caixote'), (5.6, 3.8, 2), 15); R(B('Escada'), (7.35, 1.5, 2), -90); R(B('Bandeira'), (7.1, -1.1, 2), 180)
# amostra da madeira: casa e barco lado a lado
Q = grupo('Madeira', (0, -40, 0)); Q(K['SM_Mad_Parede'], (0, 0, 0), 0, CASA); Q(K['SM_Mad_Parede'], (3.3, 0, 0), 0, MAD); Q(K['SM_Mad_Piso'], (0, -1.7, 0), 0, CASA); Q(K['SM_Mad_Piso'], (3.3, -1.7, 0), 0, MAD)
# folha de pecas, em pe diante da camera
F = grupo('Pecas', (0, -110, 0)); fila = [(-15, 9.2, 'Mastro'), (-11, 9.2, 'Mastro_Redonda'), (-4.6, 9.2, 'Mastro_Carangueja'), (-1.5, 9.2, 'Gurupes'), (7.5, 5.0, 'Gavea'), (10.0, 9.2, 'Bandeira'), (12.4, 9.2, 'Ancora'), (14.6, 9.2, 'Barril'), (16.2, 9.2, 'Caixote'),
    (-15, 4.4, 'Base'), (-11.6, 4.4, 'Costado'), (-8.0, 4.4, 'Costado_Entrada'), (-4.4, 4.4, 'Costado_Baixo'), (-1.4, 4.4, 'Canto'), (1.8, 4.4, 'Popa_1'), (8.2, 4.4, 'Popa_2'), (-13, -.4, 'Proa_1'), (-4, -.4, 'Proa_2'), (8.5, -.4, 'Proa_3')]
for x, z, n in fila: F(B(n), (x, 0, z), {'Mastro_Redonda': -60, 'Costado': -70, 'Costado_Entrada': -70, 'Costado_Baixo': -70, 'Canto': -100, 'Popa_1': -65, 'Popa_2': -65, 'Base': 20, 'Proa_1': -28, 'Proa_2': -28, 'Proa_3': -28, 'Ancora': -60}.get(n, 0))
F(AG['SM_VeleiroG_Timao'], (13.2, 0, 7.2), -50); F(LAMP, (15.4, 0, 6.2)); F(B('Escada'), (16.8, 0, 7.8))
rig = AG['BN_Rig']
for o in [AG[n] for n in AG if n.startswith(('BN_', 'SKM_'))]:
    if o.name not in C.objects: C.objects.link(o)
    o.name = 'TMP_' + o.name
rig.location = rig.location + Vector((4.86 - .9, 0, 2 - 2.72))
# luz, mar e ceu
s = bpy.data.lights.new('TMP_Sol', 'SUN'); s.energy = 3.6; s.angle = .03; s.color = (1, .95, .86); o = D.new('TMP_Sol', s); C.objects.link(o); o.rotation_euler = (math.radians(48), 0, math.radians(35))
w = bpy.data.worlds.get('Previa') or bpy.data.worlds.new('Previa'); w.use_nodes = True; b = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND'); b.inputs[0].default_value = (.42, .62, .82, 1); b.inputs[1].default_value = .75; bpy.context.scene.world = w
me = bpy.data.meshes.new('TMP_Mar'); me.from_pydata([(-300, -300, .95), (300, -300, .95), (300, 300, .95), (-300, 300, .95)], [], [(0, 1, 2, 3)]); o = D.new('TMP_Mar', me); C.objects.link(o)
m = bpy.data.materials.get('Mar') or bpy.data.materials.new('Mar'); m.use_nodes = True; b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); b.inputs['Base Color'].default_value = (.02, .16, .22, 1); b.inputs['Roughness'].default_value = .18
if not any(n.type == 'TEX_NOISE' for n in m.node_tree.nodes):
    t = m.node_tree.nodes.new('ShaderNodeTexNoise'); t.inputs['Scale'].default_value = 60; u = m.node_tree.nodes.new('ShaderNodeBump'); u.inputs['Strength'].default_value = .35; m.node_tree.links.new(t.outputs[0], u.inputs['Height']); m.node_tree.links.new(u.outputs[0], b.inputs['Normal'])
me.materials.append(m)
cam = bpy.data.cameras.new('TMP_Cam'); co = D.new('TMP_Cam', cam); C.objects.link(co); sc = bpy.context.scene; sc.camera = co; sc.render.resolution_x, sc.render.resolution_y = 1600, 1000
for v in ('Standard', 'AgX'):
    try: sc.view_settings.view_transform = v; break
    except TypeError: pass
def shot(name, eye, at, lens=35, mar=True):
    D['TMP_Mar'].hide_render = not mar; co.location = eye; co.rotation_euler = (Vector(at) - Vector(eye)).to_track_quat('-Z', 'Y').to_euler(); cam.lens = lens; sc.render.filepath = OUTDIR + name + '.png'; sc.render.image_settings.file_format = 'PNG'; bpy.ops.render.render(write_still=True)
OUTDIR = r'C:/Users/Bruno Blazius/AppData/Local/Temp/claude/s/655987477378/scratchpad/modular/'
def only(n, gente=False):
    for c in bpy.data.collections:
        if c.name.startswith('Previa_'): c.hide_render = bool(n) and c.name != 'Previa_' + n
    for o in D:
        if o.name.startswith(('TMP_BN', 'TMP_SKM')): o.hide_render = not gente
def imagens(quais=('peq', 'peq2', 'gra', 'gra2', 'livre', 'pecas')):
    T = {'peq': ('Pequeno', True, (15, -14, 7), (2.6, 0, 4.3), 33), 'peq2': ('Pequeno', True, (-7.5, 7.5, 6), (1.5, 0, 2.8), 28), 'gra': ('Grande', False, (25, 3, 9.5), (5.2, 21.5, 4.2), 37), 'gra2': ('Grande', False, (-10, 34, 11), (3.5, 21.5, 4.0), 32),
        'livre': ('Livre', True, (18, 50, 8.5), (2.6, 44.6, 3.4), 30), 'pecas': ('Pecas', False, (1, -146, 10), (.8, -110, 7.2), 34), 'mad': ('Madeira', False, (1.6, -48, 3.2), (1.6, -40.5, 1.3), 32), 'casco': ('Pequeno', True, (7, -7.5, 3.6), (2.0, -1, 2.0), 33)}
    for q in quais: n, g, e, a, l = T[q]; only(n, g); shot(q, e, a, l, n not in ('Pecas', 'Madeira'))
    only(None, True)
