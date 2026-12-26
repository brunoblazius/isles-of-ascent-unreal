"""Pecas do barco livre (montagem como no Raft), no estilo do kit de madeira da casa (blender/Construcao/Casa_Madeira.blend).
Grade de 3 m, metros, conves em z = 2. A Base ocupa um quadrado (origem no centro). As pecas de borda (Costado, Popa, Proa) tem a origem
no meio da borda do quadrado e saem para +X; o Canto tem a origem na quina e fecha o quarto de volta entre +X e +Y.
Tudo que fica no conves (mastros, timao, ancora...) tem a origem no piso. A madeira e a textura da casa (T_Madeira_Tabuas), escurecida por ESCURO.
Rode em blender/Itens/Barco_Modular.blend."""
import bpy, bmesh, math, re, random
import numpy as np
from mathutils import Vector, Matrix
D = bpy.data.objects; V = Vector; UP = V((0, 0, 1)); ESCURO = .50; DECK = 2.0; ALTO = 3.0; rng = random.Random(7)
def load(f, names, troca=('', '')):
    s = open(bpy.path.abspath('//../scripts/' + f), encoding='utf-8').read()
    if troca[0]: s = s.replace(*troca)                                      # aqui a corda e o material 2
    for n in names:
        a = s.index('def ' + n + '('); m = re.search(r'\n(?=[^\s])', s[a:]); exec(s[a:a + m.start()], globals())
load('veleiro_vela.py', ('tube', 'sag', 'coil'), (', 1, uvl', ', 2, uvl')); load('veleiro_jogo.py', ('drop', 'mesh_obj'))

# ---------------------------------------------------------------- materiais
def img(p, data=False):
    i = bpy.data.images.load(bpy.path.abspath(p), check_existing=True)
    if data: i.colorspace_settings.name = 'Non-Color'
    return i
def mat(name, col=None, nor=None, rough=.8, mul=1.0, flat=None, metal=0, emit=0):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; nt.nodes.clear(); N = nt.nodes.new; L = nt.links.new
    o = N('ShaderNodeOutputMaterial'); b = N('ShaderNodeBsdfPrincipled'); L(b.outputs[0], o.inputs[0]); b.inputs['Roughness'].default_value = rough; b.inputs['Metallic'].default_value = metal
    if flat: b.inputs['Base Color'].default_value = (*flat, 1)
    if emit: b.inputs['Emission Color'].default_value = (*flat, 1); b.inputs['Emission Strength'].default_value = emit
    if col:
        t = N('ShaderNodeTexImage'); t.image = img(col); x = N('ShaderNodeVectorMath'); x.operation = 'SCALE'; x.inputs['Scale'].default_value = mul; L(t.outputs[0], x.inputs[0]); L(x.outputs[0], b.inputs['Base Color'])
    if nor: t = N('ShaderNodeTexImage'); t.image = img(nor, True); n = N('ShaderNodeNormalMap'); L(t.outputs[0], n.inputs['Color']); L(n.outputs[0], b.inputs['Normal'])
    return m
MAD = mat('Madeira_Barco', '//Modular/T_Madeira_Tabuas_C.png', '//Modular/T_Madeira_Tabuas_N.png', .8, ESCURO)
CASA = mat('Madeira_Casa', '//Modular/T_Madeira_Tabuas_C.png', '//Modular/T_Madeira_Tabuas_N.png', .8, 1)
FERRO = mat('Ferro', flat=(.035, .033, .03), rough=.55, metal=.6); CORDA = mat('M_Corda', '//Export/T_Corda_BaseColor.png', '//Export/T_Corda_Normal.png', .9)
PANO = mat('Pano_Barco', '//Export/T_VeleiroG_Vela_BaseColor.png', '//Export/T_VeleiroG_Vela_Normal.png', .92); LUZ = mat('M_Lampiao_Luz', flat=(1, .5, .08), emit=1.5)
MATS = (MAD, FERRO, CORDA, PANO, LUZ); NS = 0

# ---------------------------------------------------------------- pecas basicas
def row(length, wide=1):
    """Uma tabua da textura: 9 fileiras de alto a baixo, fibra em U, na mesma escala da casa (0.23 por metro)."""
    k = .23 if length > 1.6 else .33; lu = min(.95, length * k); return rng.uniform(0, 1 - lu), rng.randrange(9) / 9 + .012, lu / max(length, 1e-6), .087 * min(1, max(.35, wide))
def plank(bm, uvl, A, B, t, slot=0, bev=.008):
    """Tabua entre a beira A e a beira B (listas de pontos), com t de espessura para dentro."""
    n = len(A); d = [0]
    for i in range(1, n): d.append(d[-1] + ((A[i] + B[i]) / 2 - (A[i - 1] + B[i - 1]) / 2).length)
    u0, v0, k, dv = row(d[-1], (B[0] - A[0]).length / .2); R = []
    for i in range(n):
        T = (A[min(i + 1, n - 1)] + B[min(i + 1, n - 1)] - A[max(i - 1, 0)] - B[max(i - 1, 0)]).normalized(); N = T.cross((B[i] - A[i])).normalized() * t
        R.append([bm.verts.new(p) for p in (A[i], B[i], B[i] - N, A[i] - N)])
    F = []; vv = ((0, 1), (1, .8), (.8, .1), (.2, 0))
    for i in range(n - 1):
        for j in range(4):
            f = bm.faces.new((R[i][j], R[i + 1][j], R[i + 1][(j + 1) % 4], R[i][(j + 1) % 4])); F.append(f); a, b = vv[j]
            for l, (s, q) in zip(f.loops, ((i, a), (i + 1, a), (i + 1, b), (i, b))): l[uvl].uv = (u0 + d[s] * k, v0 + q * dv)
    for c, i in ((R[0], 0), (R[-1][::-1], n - 1)):
        f = bm.faces.new(c); F.append(f)
        for l, (a, b) in zip(f.loops, ((0, 0), (0, 1), (.02, 1), (.02, 0))): l[uvl].uv = (u0 + d[i] * k * .97 + a, v0 + b * dv)
    for f in F: f.material_index = slot
    if bev: bmesh.ops.bevel(bm, geom=list({e for f in F for e in f.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > .7}), offset=bev, segments=1, affect='EDGES', clamp_overlap=True)
def beam(bm, uvl, a, b, w, h, up=UP, slot=0, bev=.012):
    """Viga de a ate b, w de largura e h de altura, centrada no eixo."""
    a, b = V(a), V(b); d = (b - a).normalized(); s = d.cross(V(up)).normalized(); u = s.cross(d); lo, hi = -u * h / 2, u * h / 2; q = s * w / 2
    plank(bm, uvl, [a + lo + q, b + lo + q], [a + hi + q, b + hi + q], w, slot, bev)
def bolt(bm, uvl, p, n, r=.03): p, n = V(p), V(n).normalized(); tube(bm, [p, p + n * .015, p + n * .025], lambda f: (r, r * .9, r * .4)[round(f * 2)], 1, uvl, None, 8)
def spar_(bm, uvl, pts, r, sides=12):
    L = sum((b - a).length for a, b in zip(pts, pts[1:])); u0, v0, k, _ = row(L); tube(bm, pts, r, 0, uvl, lambda f, q: (u0 + f * L * k, v0 + .087 * abs(2 * q - 1)), sides)
def hoop(bm, uvl, z, r, x=0, h=.09): tube(bm, [V((x, 0, z + d)) for d in (-h / 2, -h / 2, h / 2, h / 2)], lambda f: (r, r + .025, r + .025, r)[round(f * 3)], 1, uvl, None, 16)

# ---------------------------------------------------------------- casco
LADO = np.array(((0, .38), (.24, .58), (.42, .94), (.54, 1.38), (.61, 1.84), (.66, 2.30), (.69, 2.75)))   # quanto o costado sai da borda, altura
def dobra(P):
    q = np.vstack((2 * P[0] - P[1], P, 2 * P[-1] - P[-2])); return np.vstack([r for i in range(1, len(q) - 2) for r in (q[i], (9 * (q[i] + q[i + 1]) - q[i - 1] - q[i + 2]) / 16)] + [q[-2]])
LADO = dobra(LADO); NL = len(LADO) - 1; VERD = 8; ZV = LADO[VERD, 1]
def fora(z): return float(np.interp(z, LADO[:, 1], LADO[:, 0]))
def tabuas(bm, uvl, F, i0, i1, ts, lap=.02):
    """Tabuas entre as linhas i0..i1 de F(i, t) -> ponto; F(i, t, d) desloca d para fora. t cresce para a esquerda de quem olha de fora."""
    for i in range(i0, i1): plank(bm, uvl, [F(i, t, lap if i > i0 else 0) - UP * (lap if i > i0 else 0) for t in ts], [F(i + 1, t, 0) for t in ts], .055)
def faixa(bm, uvl, F, i, w, h, ts, d=0, dz=0):
    P = [F(i, t, d + w / 2) + UP * (dz - h / 2) for t in ts]; Q = [F(i, t, d - w / 2) + UP * (dz - h / 2) for t in ts]; plank(bm, uvl, P, Q, h, 0, .014)
def costela(bm, uvl, F, t):
    a, b = F(VERD, t, -.10), F(NL, t, -.10); a.z = DECK - .02; n = F(VERD, t, 1) - F(VERD, t, 0); beam(bm, uvl, a, b, .10, .09, n)
reto = lambda i, t, d=0: V((LADO[i, 0] + d, (t - .5) * 3, LADO[i, 1]))
curvo = lambda i, t, d=0: V(((LADO[i, 0] + d) * math.cos(t * math.pi / 2), (LADO[i, 0] + d) * math.sin(t * math.pi / 2), LADO[i, 1]))
def piso_borda(bm, uvl, y0, y1):
    e = np.linspace(.005, fora(DECK) - .06, 4)
    for a, b in zip(e, e[1:]): plank(bm, uvl, [V((a + .004, y1, DECK)), V((a + .004, y0, DECK))], [V((b - .004, y1, DECK)), V((b - .004, y0, DECK))], .06)
def m_base(bm, uvl):
    e = np.linspace(-1.5, 1.5, 16)
    for a, b in zip(e, e[1:]):
        plank(bm, uvl, [V((-1.5, a + .005, DECK)), V((1.5, a + .005, DECK))], [V((-1.5, b - .005, DECK)), V((1.5, b - .005, DECK))], .06)
    for a, b in zip(e[::3], e[3::3]): plank(bm, uvl, [V((1.5, a + .005, .38)), V((-1.5, a + .005, .38))], [V((1.5, b - .005, .38)), V((-1.5, b - .005, .38))], .06)
    for k in range(4):
        R = Matrix.Rotation(k * math.pi / 2, 3, 'Z'); r = lambda *p: R @ V(p)
        beam(bm, uvl, r(1.43, -1.5, DECK - .14), r(1.43, 1.5, DECK - .14), .14, .16); beam(bm, uvl, r(1.43, -1.5, .46), r(1.43, 1.5, .46), .14, .16); beam(bm, uvl, r(1.42, 1.42, .40), r(1.42, 1.42, DECK - .08), .16, .16, V((1, 0, 0)))
        z = np.linspace(.54, DECK - .22, 7)
        for a, b in zip(z, z[1:]): plank(bm, uvl, [r(1.40, 1.36, a + .003), r(1.40, -1.36, a + .003)][::-1], [r(1.40, 1.36, b - .003), r(1.40, -1.36, b - .003)][::-1], .04)
        for y in (-.5, .5): beam(bm, uvl, r(1.43, y, .5), r(1.43, y, DECK - .2), .10, .09, r(1, 0, 0))
def m_costado(alto, vao=None):
    def f(bm, uvl):
        top = NL if alto else VERD + 1; I = ((0, 1),) if not vao else ((0, vao[0]), (vao[1], 1)); tabuas(bm, uvl, reto, 0, VERD + 1 if vao else top, (0, 1)); piso_borda(bm, uvl, -1.5, 1.5)
        for a, b in I:
            if vao: tabuas(bm, uvl, reto, VERD + 1, NL, (a, b), 0)
            faixa(bm, uvl, reto, top, .24, .07, (a, b), -.03, .03)
            if alto: [costela(bm, uvl, reto, t) for t in np.linspace(a + .02, b - .02, 2 if vao else 4)]
        faixa(bm, uvl, reto, VERD, .11, .15, (0, 1), .05, -.02); [bolt(bm, uvl, reto(VERD, t, .105) - UP * .02, (1, 0, 0)) for t in (.02, .35, .65, .98)]
        for t in (.008, .992): plank(bm, uvl, [reto(i, t + .014, .03) for i in range(0, VERD, 2)], [reto(i, t - .014, .03) for i in range(0, VERD, 2)], .05)            # cobre a emenda
        if vao: beam(bm, uvl, (fora(DECK) - .05, (vao[0] - .5) * 3, DECK - .05), (fora(DECK) - .05, (vao[1] - .5) * 3, DECK - .05), .14, .10); [beam(bm, uvl, reto(VERD, t, -.03), reto(NL, t, -.03) + UP * .35, .13, .13, V((1, 0, 0))) for t in vao]
    return f
def m_canto(bm, uvl):
    ts = np.linspace(0, 1, 7); tabuas(bm, uvl, curvo, 1, NL, ts); faixa(bm, uvl, curvo, NL, .24, .07, ts, -.03, .03); faixa(bm, uvl, curvo, VERD, .11, .15, ts, .05, -.02); costela(bm, uvl, curvo, .5)
    f0 = fora(DECK) - .06; n = 6
    for k in range(3):                                                                        # piso em leque
        a, b = f0 * k / 3, f0 * (k + 1) / 3; C = lambda r: [V((r * math.cos(t), r * math.sin(t), DECK)) for t in np.linspace(math.pi / 2, 0, n)]; plank(bm, uvl, C(max(a, .01)), C(b - .006), .06)
    plank(bm, uvl, [V((.01 * math.cos(t), .01 * math.sin(t), .385)) for t in np.linspace(0, math.pi / 2, n)], [V((.25 * math.cos(t), .25 * math.sin(t), .56)) for t in np.linspace(0, math.pi / 2, n)], .03, 0, 0)
def m_proa(cel):
    """Proa para um barco de cel quadrados de largura."""
    W = 1.5 * cel; nb = 5 * cel; L = np.vstack((np.column_stack((np.linspace(.10, W, nb + 1)[:-1], np.full(nb, .37))), np.column_stack((W + LADO[:, 0], LADO[:, 1])))); n = len(L) - 1; v = nb + VERD; comp = 1 + .42 * (cel - 1)
    def P(i, t, d=0):
        y, z = L[i]; s = max(0, (z - .37) / 2.38); xs = (2.35 + 2.0 * s ** .8) * comp; s2 = .30 * (W - y) / W if i < nb else 0
        return V(((xs - s2) * t, .05 + (y - .05) * (1 - t ** 2.3) + d, z + (.40 * (1 - s) + .60 * s) * t ** 2.2))
    def f(bm, uvl):
        ts = np.linspace(0, 1, 11)
        for sg in (1, -1):
            F = (lambda i, t, d=0: P(i, 1 - t, d)) if sg > 0 else (lambda i, t, d=0: V((P(i, t, d).x, -P(i, t, d).y, P(i, t, d).z)))
            tabuas(bm, uvl, F, 0, n, ts, .015); faixa(bm, uvl, F, n, .24, .07, ts, -.03, .03); faixa(bm, uvl, F, v, .11, .15, ts, .05, -.02)
            for t in np.linspace(.03, .72, 4 + cel): a, b = P(v, t, -.10), P(n, t, -.10); a.z = DECK - .02; a.y *= sg; b.y *= sg; beam(bm, uvl, a, b, .10, .09, V((0, sg, 0)))
        I = [P(v, t) for t in np.linspace(0, 1, 50)][::-1]; X, Y = [p.x for p in I], [p.y - .06 for p in I]; lim = W + fora(DECK) - .06; e = np.linspace(-lim, lim, round(2 * lim / .2) + 1); xs = lambda y: max(.0, float(np.interp(abs(y), Y, X)) - .03)
        for a, b in zip(e, e[1:]):
            if min(xs(a), xs(b)) > .05 or max(xs(a), xs(b)) > .2: plank(bm, uvl, [V((0, a + .005, DECK)), V((max(xs(a), .04), a + .005, DECK))], [V((0, b - .005, DECK)), V((max(xs(b), .04), b - .005, DECK))], .06)
        e0 = P(0, 1); roda = [V((e0.x - .5, 0, e0.z - .16))] + [P(i, 1) for i in (0, nb, nb + 2, nb + 4, nb + 6, nb + 8, nb + 10, n)]; ult = roda[-1]; roda = [V((p.x, 0, p.z)) for p in roda] + [V((ult.x + .30, 0, ult.z + .50))]; N = []
        for i, p in enumerate(roda): T = (roda[min(i + 1, len(roda) - 1)] - roda[max(i - 1, 0)]).normalized(); N.append(V((T.z, 0, -T.x)) * .17)
        plank(bm, uvl, [p + q + V((0, -.09, 0)) for p, q in zip(roda, N)], [p + q + V((0, .09, 0)) for p, q in zip(roda, N)], -.32, 0, .02)
        for i in (nb + 2, nb + 6, nb + 10): p = P(i, 1); beam(bm, uvl, (p.x - .30, 0, p.z - .02), (p.x + .10, 0, p.z + .08), .27, .06, UP, 1, .006)
    f.P, f.v, f.n = P, v, n
    return f
def m_popa(cel):
    """Popa com espelho reto e leme, para cel quadrados de largura; sai 1,5 m para +X."""
    W = 1.5 * cel; ts = np.linspace(0, 1, 5); G = lambda i, t: V((1.35 * t + .22 * t * (LADO[i, 1] - .38) / 2.37, (W + LADO[i, 0]) * (1 - .10 * t * t * (1 - .5 * LADO[i, 1] / 2.75)), LADO[i, 1] + (.42 * (1 - i / NL) ** 1.6 + .12 * i / NL) * t * t))
    def f(bm, uvl):
        for sg in (1, -1):
            F = (lambda i, t, d=0: G(i, 1 - t) + V((0, d, 0))) if sg > 0 else (lambda i, t, d=0: V((G(i, t).x, -G(i, t).y - d, G(i, t).z)))
            tabuas(bm, uvl, F, 0, NL, ts); faixa(bm, uvl, F, NL, .24, .07, ts, -.03, .03); faixa(bm, uvl, F, VERD, .11, .15, ts, .05, -.02)
            for t in (.05, .5, .92): a, b = G(VERD, t), G(NL, t); beam(bm, uvl, (a.x, sg * (a.y - .1), DECK - .02), (b.x, sg * (b.y - .1), b.z), .10, .09, V((0, sg, 0)))
        E = [G(i, 1) for i in range(NL + 1)]
        for a, b in zip(E, E[1:]): plank(bm, uvl, [V((a.x + .02, -a.y, a.z + .002)), V((a.x + .02, a.y, a.z + .002))], [V((b.x + .02, -b.y, b.z - .002)), V((b.x + .02, b.y, b.z - .002))], .06)
        for sg in (1, -1): beam(bm, uvl, (E[0].x + .05, sg * (E[0].y - .05), E[0].z), (E[-1].x + .05, sg * (E[-1].y - .03), E[-1].z), .14, .10, V((1, 0, 0)))
        beam(bm, uvl, (E[-1].x, -E[-1].y - .1, E[-1].z + .03), (E[-1].x, E[-1].y + .1, E[-1].z + .03), .24, .07); a, b = E[VERD], E[VERD]; beam(bm, uvl, (a.x + .07, -a.y - .1, a.z - .02), (a.x + .07, a.y + .1, a.z - .02), .11, .15)
        lim = W + fora(DECK) - .14; e = np.linspace(-lim, lim, round(2 * lim / .2) + 1); x1 = E[VERD].x - .02
        for a, b in zip(e, e[1:]): plank(bm, uvl, [V((0, a + .005, DECK)), V((x1, a + .005, DECK))], [V((0, b - .005, DECK)), V((x1, b - .005, DECK))], .06)
        plank(bm, uvl, [V((0, W, .38)), V((E[0].x, E[0].y, E[0].z))][::-1], [V((0, -W, .38)), V((E[0].x, -E[0].y, E[0].z))][::-1], -.05, 0, 0)
        x0 = E[0].x + .10; beam(bm, uvl, (x0, 0, .20), (x0 + .24, 0, 2.55), .10, .13, V((1, 0, 0)))
        for k in range(4): q = k * .2; beam(bm, uvl, (x0 + .14 + q, 0, .22 - .02 * k), (x0 + .28 + q * .6, 0, 1.70 - .12 * k), .07, .195, V((1, 0, 0)))
        for z in (.55, 1.25): beam(bm, uvl, (x0 + .02, 0, z), (x0 + .80, 0, z - .02), .11, .06, UP, 1, .005)
    f.G = G
    return f
# ---------------------------------------------------------------- mastros e velas (origem no conves, no meio do modulo)
def pano(bm, uvl, P, nu=22, nv=18, uv=(.03, .50, .77, .97)):
    for s in (1, -1):
        G = [[bm.verts.new(P(i / nu, j / nv)) for j in range(nv + 1)] for i in range(nu + 1)]
        for i in range(nu):
            for j in range(nv):
                q = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)][::s]; f = bm.faces.new([G[a][b] for a, b in q]); f.smooth = True; f.material_index = 3
                for l, (a, b) in zip(f.loops, q): l[uvl].uv = (uv[0] + (uv[2] - uv[0]) * a / nu, uv[1] + (uv[3] - uv[1]) * b / nv)
    bm.normal_update()
def mastro(bm, uvl, H, r=.15):
    spar_(bm, uvl, [V((0, 0, z)) for z in np.linspace(0, H, 8)], lambda f: r * (1 - .38 * f), 14)
    for s in ((.27, 0), (-.27, 0), (0, .27), (0, -.27)): d = V((*s, 0)); beam(bm, uvl, d - d.cross(UP) * 1.3 + UP * .07, d + d.cross(UP) * 1.3 + UP * .07, .17, .14)
    for z in (.45, H * .62, H - .35): hoop(bm, uvl, z, r * (1 - .38 * z / H))
    tube(bm, [V((0, 0, H + z)) for z in (0, .04, .08, .16, .22, .25)], lambda f: (.09, .13, .13, .10, .05, .01)[round(f * 5)], 0, uvl, lambda f, k: (.1 + f * .05, .02 + .06 * k), 12)
    for s in (1, -1):
        for x in (-.95, .95): e = V((x, s * 1.36, .16)); beam(bm, uvl, (x, s * 1.36, 0), (x, s * 1.36, .14), .16, .16, V((1, 0, 0))); t_ = V((0, s * .06, H * .80)); tube(bm, [t_, t_.lerp(e, .5), e], .018, 2, uvl); coil(bm, e, V((1, 0, 0)), .075, .02, uvl, 3, 12)
def vela_redonda(bm, uvl):
    """So o que gira com o vento, em volta do mastro."""
    H = 7.6; W0, W1, Z0, Z1 = 2.15, 1.85, 2.15, 6.35
    def P(u, v): w = W0 + (W1 - W0) * v; b = (4 * u * (1 - u)) ** .7 * math.sin(math.pi * (.12 + .82 * (1 - v))) ; return V((.24 + .62 * b, (u - .5) * 2 * w * (1 - .05 * math.sin(math.pi * v)), Z0 + (Z1 - Z0) * v + .28 * 4 * u * (1 - u) * (1 - v)))
    pano(bm, uvl, P)
    for e in (lambda t: P(0, t), lambda t: P(1, t), lambda t: P(t, 0)): tube(bm, [e(t) for t in np.linspace(0, 1, 18)], .02, 2, uvl)
    spar_(bm, uvl, [V((.21, y, Z1 + .08)) for y in np.linspace(-2.2, 2.2, 7)], lambda f: .055 + .045 * math.sin(math.pi * f), 10)
    for y in np.linspace(-1.75, 1.75, 8): coil(bm, V((.21, y, Z1 + .06)), V((0, 1, 0)), .115, .016, uvl, 2, 12)
    coil(bm, V((.10, 0, Z1 + .06)), UP, .20, .026, uvl, 4, 16)
    for s in (0, 1): c = P(s, 0); tube(bm, sag(c, V((-1.25, (s * 2 - 1) * 1.36, .06)), .06), .017, 2, uvl); tube(bm, [V((.21, (s * 2 - 1) * 2.12, Z1 + .1)), V((0, 0, H - .3))], .014, 2, uvl)
def m_redonda(bm, uvl): mastro(bm, uvl, 7.6); vela_redonda(bm, uvl); flamula(bm, uvl, 7.6)
def flamula(bm, uvl, H):
    P = lambda u, v: V((-.12 - 1.7 * u, .12 * math.sin(6 * u) * u ** .5, H - .30 + (v - .5) * .42 * (1 - u) ** .8 - .14 * u)); pano(bm, uvl, P, 14, 2, (.01, .02, .05, .16))
def vela_carangueja(bm, uvl):
    H = 7.6; A, B, C, E = V((-.24, 0, 2.35)), V((-3.7, 0, 2.55)), V((-3.1, 0, 7.0)), V((-.24, 0, 5.75))
    P = lambda u, v: A.lerp(B, u).lerp(E.lerp(C, u), v) + V((.18 * math.sin(math.pi * v) * u, .42 * (4 * u * (1 - u)) ** .8 * math.sin(math.pi * (.1 + .8 * v)), 0)); pano(bm, uvl, P)
    for a, b in ((A, B), (E, C)): d = (b - a).normalized(); spar_(bm, uvl, [a.lerp(b, f) + UP * (.07 if a is E else -.07) for f in np.linspace(-.03, 1.06, 6)], .072, 10); [coil(bm, a.lerp(b, f), d, .10, .016, uvl, 2, 12) for f in np.linspace(.08, .94, 7)]
    for u in (0, 1): tube(bm, [P(u, t) for t in np.linspace(0, 1, 16)], .02, 2, uvl)
    for z in np.linspace(2.7, 5.5, 6): coil(bm, V((-.03, 0, z)), UP, .20, .016, uvl, 1, 16)
    tube(bm, [C, V((0, 0, H - .3))], .014, 2, uvl); tube(bm, sag(B.lerp(A, .12), V((-2.6, 0, .05)), .04), .02, 2, uvl)
def m_carangueja(bm, uvl): mastro(bm, uvl, 7.6); vela_carangueja(bm, uvl); flamula(bm, uvl, 7.6)
def m_gurupes(bm, uvl):
    """Origem no conves da proa, na emenda; estai ate o mastro do modulo de tras."""
    a, b = V((2.0, 0, .62)), V((6.3, 0, 2.05)); spar_(bm, uvl, [a.lerp(b, f) for f in np.linspace(0, 1, 6)], lambda f: .12 - .045 * f, 12); beam(bm, uvl, (2.05, 0, -.02), (2.05, 0, .92), .26, .26, V((1, 0, 0)))
    for f in (.45, .52, .93): coil(bm, a.lerp(b, f), b - a, .125 - .03 * f, .022, uvl, 3, 14)
    t = V((-1.5, 0, 6.6)); q = b.lerp(a, .05); tube(bm, [q, q.lerp(t, .5), t], .02, 2, uvl); A, B, C = q.lerp(t, .06), q.lerp(t, .80), V((.6, .30, 1.15))
    P = lambda u, v: A.lerp(C, u).lerp(B, v) + V((0, .38 * 4 * u * (1 - u) * (1 - v) * math.sin(math.pi * (.15 + .7 * v)), .15 * 4 * u * (1 - u) * (1 - v))); pano(bm, uvl, P, 16, 18); tube(bm, [P(1, t_) for t_ in np.linspace(0, 1, 14)], .016, 2, uvl); tube(bm, [P(t_, 0) for t_ in np.linspace(0, 1, 14)], .016, 2, uvl)
def m_escada(bm, uvl):
    """Escada do costado; origem no conves, na borda do vao."""
    for x in (-.27, .27): beam(bm, uvl, (x, .20, .05), (x, .10, -1.75), .07, .06, V((0, 1, 0)))
    for z in np.linspace(-.12, -1.6, 6): beam(bm, uvl, (-.30, .20 + z * .055, z), (.30, .20 + z * .055, z), .09, .05)
def m_mastro(bm, uvl): mastro(bm, uvl, 7.6); flamula(bm, uvl, 7.6)
def m_gavea(bm, uvl):
    """Cesto da gavea: veste o mastro; origem no conves."""
    z = 6.62; n = 10; R = lambda r, h: [V((r * math.cos(t), r * math.sin(t), h)) for t in np.arange(n) * 2 * math.pi / n]; a, b = R(.62, z), R(.80, z + .95)
    for i in range(n):
        j = (i + 1) % n; plank(bm, uvl, [a[i].lerp(a[j], .04), b[i].lerp(b[j], .04)][::-1], [a[i].lerp(a[j], .96), b[i].lerp(b[j], .96)][::-1], .035); g = [V((.16 * p.normalized().x, .16 * p.normalized().y, z)) for p in (V((a[i].x, a[i].y, 0)), V((a[j].x, a[j].y, 0)))]; plank(bm, uvl, [g[0], a[i] * 1], [g[1], a[j] * 1], .04)
    for h, r in ((z + .12, .665), (z + .82, .80)): tube(bm, [V((r * math.cos(t), r * math.sin(t), h)) for t in np.linspace(0, 2 * math.pi, 28, endpoint=False)], .02, 1, uvl, None, 6, closed=True)
    for t in np.arange(4) * math.pi / 2 + .4: d = V((math.cos(t), math.sin(t), 0)); beam(bm, uvl, d * .14 + UP * (z - .55), d * .56 + UP * (z - .04), .07, .07, V((-d.y, d.x, 0)))
def m_ancora(bm, uvl):
    """Sarilho com a ancora pendurada para +X, na borda alta."""
    for s in (1, -1): beam(bm, uvl, (-.25, s * .42, 0), (-.25, s * .42, .85), .12, .12, V((1, 0, 0)))
    spar_(bm, uvl, [V((-.25, y, .62)) for y in (-.50, -.2, .2, .50)], .11, 10); [coil(bm, V((-.25, 0, .62)), V((0, 1, 0)), .13, .024, uvl, 9, 16)]
    for t in (0, math.pi / 2): beam(bm, uvl, V((-.25, .56, .62)) + V((math.cos(t), 0, math.sin(t))) * .3, V((-.25, .56, .62)) - V((math.cos(t), 0, math.sin(t))) * .3, .05, .05, V((0, 1, 0)))
    x = 1.02; tube(bm, [V((-.25, 0, .75)), V((.55, 0, .95)), V((.92, 0, .92)), V((x, 0, .70))], .022, 2, uvl); tube(bm, [V((x, .07 * math.cos(t), .62 + .07 * math.sin(t))) for t in np.linspace(0, 2 * math.pi, 14, endpoint=False)], .016, 1, uvl, None, 6, closed=True)
    beam(bm, uvl, (x, 0, .56), (x, 0, -.45), .07, .07, V((1, 0, 0)), 1, .01); beam(bm, uvl, (x, -.32, .38), (x, .32, .38), .07, .07, UP, 0); tube(bm, [V((x, .42 * math.sin(t), -.05 - .40 * math.cos(t))) for t in np.linspace(-1.25, 1.25, 11)], lambda f: .045 - .02 * abs(2 * f - 1), 1, uvl, None, 8)
    for s in (1, -1): beam(bm, uvl, (x, s * .43, -.26), (x, s * .36, -.02), .13, .04, V((1, 0, 0)), 1, .008)
def m_barril(bm, uvl):
    n = 14; r = lambda z: .27 + .075 * math.sin(math.pi * z / .92)
    for i in range(n):
        a, b = (2 * math.pi * k / n for k in (i, i + 1)); zs = np.linspace(0, .92, 6); A = [V((r(z) * math.cos(a), r(z) * math.sin(a), z)) for z in zs]; B = [V((r(z) * math.cos(b), r(z) * math.sin(b), z)) for z in zs]; plank(bm, uvl, A[::-1], B[::-1], .03, 0, .006)
    for z in (.10, .30, .62, .82): tube(bm, [V((0, 0, z + d)) for d in (-.028, -.028, .028, .028)], lambda f: (r(z) - .02, r(z) + .012, r(z) + .012, r(z) - .02)[round(f * 3)], 1, uvl, None, 20)
    for y in np.linspace(-.18, .18, 4): w = math.sqrt(max(.01, .25 ** 2 - y * y)); beam(bm, uvl, (-w, y, .87), (w, y, .87), .118, .03)
def m_caixote(bm, uvl):
    h = .38
    for k in range(4):
        R = Matrix.Rotation(k * math.pi / 2, 3, 'Z'); r = lambda *p: R @ V(p)
        for z in (.10, .30, .50, .70): beam(bm, uvl, r(h - .03, -h, z), r(h - .03, h, z), .04, .185, UP)
        beam(bm, uvl, r(h, h, 0), r(h, h, .80), .10, .10, V((1, 0, 0))); beam(bm, uvl, r(h + .01, -h, .08), r(h + .01, h, .72), .04, .10, r(0, -1, 1))
    for y in np.linspace(-.30, .30, 4): beam(bm, uvl, (-h, y, .79), (h, y, .79), .19, .04)
def m_bandeira(bm, uvl):
    beam(bm, uvl, (0, 0, 0), (0, 0, .10), .30, .30, V((1, 0, 0))); spar_(bm, uvl, [V((0, 0, z)) for z in np.linspace(0, 3.2, 5)], lambda f: .05 - .02 * f, 10); P = lambda u, v: V((.05 + 1.25 * u, .10 * math.sin(6 * u) * u ** .5, 2.35 + .75 * v - .08 * u)); pano(bm, uvl, P, 14, 4, (.01, .02, .05, .16))
def m_poste(bm, uvl): beam(bm, uvl, (0, 0, 0), (0, 0, 1.5), .13, .13, V((1, 0, 0))); beam(bm, uvl, (0, 0, 1.52), (.0001, 0, 1.58), .30, .30, V((1, 0, 0)))

PECAS = {'Base': m_base, 'Costado': m_costado(True), 'Costado_Entrada': m_costado(True, (.34, .66)), 'Costado_Baixo': m_costado(False), 'Canto': m_canto,
    'Proa_1': m_proa(1), 'Proa_2': m_proa(2), 'Proa_3': m_proa(3), 'Popa_1': m_popa(1), 'Popa_2': m_popa(2), 'Popa_3': m_popa(3),
    'Mastro': m_mastro, 'Mastro_Redonda': m_redonda, 'Mastro_Carangueja': m_carangueja, 'Gurupes': m_gurupes, 'Gavea': m_gavea,
    'Escada': m_escada, 'Poste': m_poste, 'Ancora': m_ancora, 'Barril': m_barril, 'Caixote': m_caixote, 'Bandeira': m_bandeira}
for o in [o for o in D if o.name.startswith('SM_Barco_')]: D.remove(o)
for n, f in PECAS.items():
    o = mesh_obj('SM_Barco_' + n, f, MATS); b = bmesh.new(); b.from_mesh(o.data); bmesh.ops.recalc_face_normals(b, faces=[q for q in b.faces if q.material_index != 3]); print(n, [round(x, 2) for x in o.dimensions], sum(len(p.verts) - 2 for p in b.faces)); b.to_mesh(o.data); b.free()
