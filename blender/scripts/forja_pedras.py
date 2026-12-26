"""Forja de Pedra feita com as mesmas pedras da ilha (SM_Stone_1..3 e a textura T_Stone_Set_1). Rode em blender/Itens/Forja.blend.
Fole, brasas e fuligem vem de ferro_modelos.py e continuam com textura propria (slot M_SM_Station_Forja); as pedras usam o slot Pedra_Ilha."""
import bpy, bmesh, math, random, numpy as np
from mathutils import Vector, Matrix
P0 = bpy.path.abspath('//../scripts/ferro_modelos.py'); G = {'__name__': 'x', 'bpy': bpy}; exec(compile(open(P0, encoding='utf-8').read(), P0, 'exec'), G)
D = bpy.data.objects; PD = bpy.path.abspath('//Pedras/'); R = random.Random(5); NOME = 'SM_Station_Forja'

# ---- pedras da ilha, normalizadas para caber num cubo de lado 1
m = bpy.data.materials.new('Pedra_Ilha'); m.use_nodes = True; nt = m.node_tree; bs = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'); bs.inputs['Roughness'].default_value = .85
a = nt.nodes.new('ShaderNodeTexImage'); a.image = bpy.data.images.load(PD + 'T_Stone_Set_1_BC.png'); nt.links.new(a.outputs[0], bs.inputs['Base Color'])
SRC = []
for i in (1, 2, 3):
    old = set(D); bpy.ops.import_scene.fbx(filepath=PD + f'SM_Stone_{i}.fbx'); new = [o for o in D if o not in old]
    o = next(q for q in new if q.type == 'MESH' and not q.name.startswith('UCX')); me = o.data.copy(); me.transform(o.matrix_world)
    v = np.array([p.co for p in me.vertices]); c = (v.min(0) + v.max(0)) / 2; s = v.max(0) - v.min(0)
    me.transform(Matrix.Diagonal((*(1 / s), 1)) @ Matrix.Translation(-Vector(c))); me.materials.clear(); me.materials.append(m)
    for l in list(me.uv_layers)[1:]: me.uv_layers.remove(l)
    me.uv_layers[0].name = 'UVMap'; SRC.append(me)
    for q in new: D.remove(q)
PEDRAS = []
def pedra(c, size, yaw=0, fat=1.16):
    """Bloco: uma pedra da ilha esticada para o tamanho pedido; girar de 180 em 180 graus varia a face da frente."""
    me = R.choice(SRC).copy(); f = Matrix.Rotation(math.pi * R.randint(0, 1), 4, 'Z') @ Matrix.Rotation(math.pi * R.randint(0, 1), 4, 'X')
    me.transform(Matrix.Translation(c) @ Matrix.Rotation(yaw + R.uniform(-.05, .05), 4, 'Z') @ Matrix.Rotation(R.uniform(-.04, .04), 4, 'Y') @ Matrix.Diagonal((*[q * fat for q in size], 1)) @ f)
    o = D.new('pedra', me); bpy.context.scene.collection.objects.link(o); PEDRAS.append(o)
def fiada(z, h, hx, hy, prof, larg, desloc, boca=None):
    """Uma fiada em volta do retangulo; as quinas se alternam entre as fiadas."""
    for lado in range(4):
        yaw = lado * math.pi / 2; frente = lado == 0; meio = hx if lado % 2 == 0 else hy; fora = hy if lado % 2 == 0 else hx
        L = 2 * meio + (prof if (lado + desloc) % 2 == 0 else -prof); n = max(1, round(L / larg)); cortes = [0] + [i + R.uniform(-.14, .14) for i in range(1, n)] + [n]
        for p, q in zip(cortes, cortes[1:]):
            x0, x1 = (p / n - .5) * L, (q / n - .5) * L
            if frente and boca:
                if x0 > -boca and x1 < boca: continue
                if x0 < boca < x1: x0 = boca
                if x0 < -boca < x1: x1 = -boca
                if x1 - x0 < .06: continue
            pedra(Matrix.Rotation(yaw, 4, 'Z') @ Vector(((x0 + x1) / 2, -fora, z + h / 2)), (x1 - x0, prof * R.uniform(.92, 1.12), h), yaw)
z = 0; BOCA = .34
for k, (h, hx, hy, bc) in enumerate(((.22, .58, .52, 0), (.17, .56, .50, 0), (.19, .55, .49, BOCA), (.18, .55, .49, BOCA), (.18, .54, .48, BOCA))):
    fiada(z, h, hx, hy, .24, .36, k, bc); z += h
pedra((0, -.51, z + .11), (1.10, .34, .29), 0, 1.14)          # verga inteirica sobre a boca
pedra((0, -.60, .36), (.92, .30, .11), 0, 1.1)                # soleira
for lado, (x, y, s) in enumerate(((-.45, .10, (.32, .80, .27)), (.45, .10, (.32, .80, .27)), (0, .44, (1.1, .32, .27)))): pedra((x, y, z + .11), s)
z += .21
for k, (h, hx, hy) in enumerate(((.17, .43, .37), (.16, .34, .30), (.16, .27, .25), (.15, .23, .22), (.15, .21, .20), (.15, .20, .19))):
    fiada(z, h, hx, hy, .20, .29, k); z += h
fiada(z, .11, .25, .24, .20, .34, 1); TOPO = z + .11

# ---- miolo escuro (argamassa), brasas e fole
P = G['forja'](); fica = [o for o in P if o.data.materials[0].name.split('.')[0] in ('CARVAO', 'MADEIRA', 'COURO', 'FERRO', 'CASCA')]
for o in P:
    if o not in fica: D.remove(o)
def caixa(c, s, afina=1):
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1); bm.transform(Matrix.Translation(c) @ Matrix.Diagonal((*s, 1)))
    for v in bm.verts:
        if v.co.z > c[2]: v.co.x *= afina; v.co.y *= afina
    return G['obj']('P', bm, G['FULIGEM'])
NUCLEO = [caixa((0, 0, .18), (1.08, .98, .34)), caixa((0, .43, .68), (1.02, .06, .74)), caixa((-.49, 0, .68), (.06, .90, .74)), caixa((.49, 0, .68), (.06, .90, .74)),
          caixa((-.42, -.42, .66), (.12, .10, .70)), caixa((.42, -.42, .66), (.12, .10, .70)), caixa((0, 0, 1.06), (.90, .84, .20)), caixa((0, 0, 1.33), (.68, .58, .36), .62), caixa((0, 0, 1.78), (.36, .34, .56))]
o = G['finish'](NOME, fica + NUCLEO, 1024); o.data.uv_layers[0].name = 'UVMap'; o.data.materials[0].name = 'M_' + NOME
for q in D: q.hide_render = False
for q in bpy.context.selected_objects: q.select_set(False)
for q in PEDRAS: q.select_set(True)
o.select_set(True); bpy.context.view_layer.objects.active = o; bpy.ops.object.join()
o.name = NOME; print('triangulos', sum(len(p.vertices) - 2 for p in o.data.polygons), [round(q, 2) for q in o.dimensions], [q.name for q in o.data.materials], 'topo', round(TOPO, 2), 'pedras', len(PEDRAS))
CX = G['CX']; HULLS = [CX(-.70, .70, -.66, .64, 0, 1.14), CX(-.48, .48, -.42, .42, 1.14, 1.5), CX(-.36, .36, -.34, .34, 1.5, TOPO + .02), CX(.70, 1.32, -.24, .28, 0, .78)]
def exporta():
    G['export'](D[NOME], HULLS, NOME)
def icone():
    """T_Icon_Forja: 384 px, fundo transparente."""
    sc = bpy.context.scene; o = D[NOME]; cam = D.new('cam_icone', bpy.data.cameras.new('cam_icone')); sc.collection.objects.link(cam); cam.data.lens = 98
    alvo = Vector((.36, 0, 1.10)); cam.location = alvo + Vector((3.4, -6.2, 2.5)); cam.rotation_euler = (alvo - cam.location).to_track_quat('-Z', 'Y').to_euler(); LZ = []
    for n, e, r in (('chave', 4.2, (.75, .25, .7)), ('contra', 1.6, (.9, -.2, -1.2))):
        l = D.new(n, bpy.data.lights.new(n, 'SUN')); l.data.energy = e; l.rotation_euler = r; sc.collection.objects.link(l); LZ.append(l)
    sc.camera = cam; sc.render.engine = 'CYCLES'; sc.cycles.samples = 64; sc.render.film_transparent = True; sc.render.resolution_x = sc.render.resolution_y = 384; sc.render.resolution_percentage = 100
    sc.view_settings.view_transform = 'Standard'; sc.render.image_settings.file_format = 'PNG'; sc.render.image_settings.color_mode = 'RGBA'; sc.render.filepath = bpy.path.abspath('//../../SourceArt/UI/Icons/T_Icon_Forja.png'); bpy.ops.render.render(write_still=True)
    for q in [cam] + LZ: D.remove(q)
