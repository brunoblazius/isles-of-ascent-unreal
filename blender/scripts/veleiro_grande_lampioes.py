"""Lampioes da popa do veleiro grande, no tamanho das imagens de referencia (Reference/Veleiro_Grande).
Os do Meshy sairam com 1 m de altura: aqui eles saem do casco e entram dois feitos a parte, de vidro aceso.
Rode no Veleiro_Grande_Aguia.blend depois de veleiro_grande.py e antes de veleiro_grande_exporta.py. Pode rodar de novo."""
import bpy, bmesh, math, re
import numpy as np
from mathutils import Vector
D = bpy.data.objects
def load(f, names):
    s = open(bpy.path.abspath('//../scripts/' + f), encoding='utf-8').read()
    for n in names:
        a = s.index('def ' + n + '('); m = re.search(r'\n(?=[^\s])', s[a:]); exec(s[a:a + m.start()], globals())
load('veleiro_vela.py', ('tube',)); load('veleiro_jogo.py', ('drop', 'mesh_obj', 'loft'))
CX, CY, BASE, PED = -6.48, 1.17, 3.85, .80            # centro, topo do pedestal e quanto o pedestal encolhe
casco = D['SM_VeleiroG_Casco']
if not casco.get('lampioes_fora'):
    bm = bmesh.new(); bm.from_mesh(casco.data); perto = lambda c, r: abs(c.x - CX) < r and abs(abs(c.y) - CY) < r
    # cada peca solta que chega acima do pedestal, dentro da area, e do lampiao
    bm.verts.ensure_lookup_table(); visto = set(); fora = []
    for v0 in bm.verts:
        if v0.index in visto: continue
        pilha, ilha = [v0], []; visto.add(v0.index)
        while pilha:
            v = pilha.pop(); ilha.append(v)
            for e in v.link_edges:
                w = e.other_vert(v)
                if w.index not in visto: visto.add(w.index); pilha.append(w)
        if all(perto(v.co, .42) for v in ilha) and min(v.co.z for v in ilha) > 3.795: fora += ilha
    fora = set(fora) | {v for v in bm.verts if perto(v.co, .42) and v.co.z > 3.835}
    bmesh.ops.delete(bm, geom=list(fora), context='VERTS')
    for v in bm.verts:
        if perto(v.co, .33) and v.co.z > 3.645: s = 1 if v.co.y > 0 else -1; v.co.x = CX + (v.co.x - CX) * PED; v.co.y = s * CY + (v.co.y - s * CY) * PED
    bm.to_mesh(casco.data); bm.free(); casco['lampioes_fora'] = 1; print('tirados', len(fora))
luz = bpy.data.materials.get('M_Lampiao_Luz') or bpy.data.materials.new('M_Lampiao_Luz'); luz.use_nodes = True
b = next(n for n in luz.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); b.inputs['Base Color'].default_value = (1, .62, .16, 1); b.inputs['Emission Color'].default_value = (1, .55, .12, 1); b.inputs['Emission Strength'].default_value = 1.6
MATS = tuple(bpy.data.materials[n] for n in ('M_VeleiroG_Vela', 'M_Corda', 'M_VeleiroG_Tabuas')) + (luz,)
METAL = (.03, .05, .47, .20)
def prism(bm, uvl, c, secs, slot, n=6, uv=METAL):
    """secs: (altura, raio); fechado em cima e embaixo, faces planas."""
    R = [[bm.verts.new(c + Vector((r * math.cos(t), r * math.sin(t), z))) for t in np.arange(n) * 2 * math.pi / n] for z, r in secs]
    F = [([a[i], a[(i + 1) % n], b_[(i + 1) % n], b_[i]], ((0, k), (1, k), (1, k + 1), (0, k + 1))) for k, (a, b_) in enumerate(zip(R, R[1:])) for i in range(n)]
    F += [(R[0][::-1], None), (R[-1], None)]; m = len(R) - 1
    for vs, q in F:
        f = bm.faces.new(vs); f.material_index = slot; f.smooth = False
        for j, l in enumerate(f.loops):
            u, v = q[j] if q else (.5 + .4 * math.cos(j * 2 * math.pi / n), m * (.5 + .4 * math.sin(j * 2 * math.pi / n)))
            l[uvl].uv = (uv[0] + (uv[2] - uv[0]) * u, uv[1] + (uv[3] - uv[1]) * v / m)
H0, H1, R0, R1 = .075, .355, .118, .160               # vidro: de baixo ate em cima, raios
raio = lambda z: R0 + (R1 - R0) * (z - H0) / (H1 - H0)
def lampioes(bm, uvl):
    iron = lambda f, k: (.03 + .4 * f, .05 + .15 * k)
    for s in (-1, 1):
        c = Vector((CX, s * CY, BASE)); up = lambda z: Vector((0, 0, z))
        q = [[c + Vector((a * r, b * r, z)) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for z, r in ((-.055, .235), (-.012, .235), (0, .222))]   # tampa de madeira do pedestal
        loft(bm, uvl, q, 2, (0, .27, 1, .98))
        prism(bm, uvl, c, ((0, .150), (.03, .150), (.045, .125), (H0, .128)), 2)
        prism(bm, uvl, c, ((H0 - .005, R0 - .012), (H1 + .005, R1 - .012)), 3, uv=(0, 0, 1, 1))
        for z, h in ((H0 + .008, .012), ((H0 + H1) / 2, .009), (H1 - .008, .012)): prism(bm, uvl, c, ((z - h, raio(z) - .004), (z - h * .6, raio(z) + .012), (z + h * .6, raio(z) + .012), (z + h, raio(z) - .004)), 2)
        for t in np.arange(6) * math.pi / 3:
            d = Vector((math.cos(t), math.sin(t), 0)); tube(bm, [c + d * raio(z) + up(z) for z in (H0, (H0 + H1) / 2, H1)], .013, 2, uvl, iron, 6)
        prism(bm, uvl, c, ((H1, .150), (H1 + .012, .195), (H1 + .030, .195), (H1 + .095, .120), (H1 + .135, .065), (H1 + .150, .060)), 2)
        prism(bm, uvl, c, ((H1 + .150, .042), (H1 + .185, .042), (H1 + .192, .058), (H1 + .205, .058), (H1 + .225, .02)), 2, 10)
        q = [c + up(H1 + .245) + Vector((0, .034 * math.cos(t), .034 * math.sin(t))) for t in np.linspace(0, 2 * math.pi, 14, endpoint=False)]; tube(bm, q, .008, 2, uvl, iron, 6, closed=True)
o = mesh_obj('SM_VeleiroG_Lampioes', lampioes, MATS)
print('lampioes', [round(d, 2) for d in o.dimensions], sum(len(p.vertices) - 2 for p in o.data.polygons), [m.name for m in o.data.materials])
