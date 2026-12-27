"""Faixa de malha ao longo da costa das ilhas, onde o material M_Mar_Arrebentacao desenha as ondas quebrando.
UV0.y = distancia em metros ate a linha da agua (positiva no mar, negativa na areia).
1) python blender/scripts/praia_faixa.py        (numpy + scipy: calcula a malha a partir do relevo medido no Unreal)
2) blender -b --factory-startup -P blender/scripts/praia_faixa.py   (exporta os FBX)
Relevo: SourceArt/Terreno/costa_*.f32, float32, 1 m, medido com tracados no mapa. Se o terreno da costa mudar, medir de novo."""
import os, sys
import numpy as np
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); T = os.path.join(R, 'SourceArt', 'Terreno'); NPZ = os.path.join(T, 'praia_malha.npz')
ILHAS = (('Casa', 'costa_ilha_casa.f32', 0, 0, 36000), ('Ferro', 'costa_ilha_ferro.f32', -112000, 62000, 13200))   # centro e meia largura, cm
FORA, DENTRO, PEDACO, TOPO, INCL = 15., 7., 12000., 170., .62   # m no mar, m na areia, cm por pedaco, altura maxima (cm), subida maxima
try: import bpy
except ImportError: bpy = None
if bpy is None:
    from scipy import ndimage as nd
    from scipy.spatial import cKDTree
    saida = {}
    for nome, arq, cx, cy, meia in ILHAS:
        z = np.fromfile(os.path.join(T, arq), '<f4').astype(float); n = int(round(len(z) ** .5)); z = z.reshape(n, n); passo = 2 * meia / (n - 1)
        zs = nd.gaussian_filter(np.clip(z, -600, 600), 1.); mar, _ = nd.label(zs < 0); mar = mar == mar[0, 0]; terra = ~mar   # lagoas de dentro contam como terra
        P = []
        for eixo in (0, 1):
            a = [slice(None)] * 2; b = [slice(None)] * 2; a[eixo] = slice(0, -1); b[eixo] = slice(1, None); a, b = tuple(a), tuple(b)
            j, i = np.nonzero(mar[a] != mar[b]); za, zb = zs[a][j, i], zs[b][j, i]; f = np.clip(za / np.where(abs(za - zb) < 1e-3, 1e-3, za - zb), 0, 1)
            P.append(np.stack([i + (f if eixo == 1 else 0), j + (f if eixo == 0 else 0)], 1))
        P = np.concatenate(P); J, I = np.mgrid[0:n, 0:n]; d = cKDTree(P).query(np.stack([I.ravel(), J.ravel()], 1))[0].reshape(n, n) * passo / 100 * np.where(mar, 1, -1)
        gy, gx = np.gradient(zs, passo); incl = nd.gaussian_filter(np.hypot(gx, gy), 2.5); perto = nd.maximum_filter(np.where(abs(d) < 3, incl, 0), int(1200 / passo) | 1)
        ok = (d < FORA) & (d > -DENTRO) & (z < TOPO) & (z > -900); quads = ok[:-1, :-1] & ok[1:, :-1] & ok[:-1, 1:] & ok[1:, 1:]; quads &= perto[:-1, :-1] < INCL
        jq, iq = np.nonzero(quads); alt = np.where(d > 0, np.maximum(z, 0) + 6, np.maximum(z, 0) + 6)
        x0, y0 = cx - meia, cy - meia; ch = np.floor((x0 + iq * passo) / PEDACO).astype(int) * 1000 + np.floor((y0 + jq * passo) / PEDACO).astype(int)
        print('INFO', nome, 'passo', passo, 'costa ~', round(len(P) * passo / 100 / 1.27), 'm; quadrados', len(jq), 'cortados por penhasco', int(((perto[:-1, :-1] >= INCL) & (abs(d[:-1, :-1]) < .7)).sum()), 'pedacos', len(np.unique(ch)))
        for k, c in enumerate(np.unique(ch)):
            s = ch == c; q = np.stack([jq[s] * n + iq[s], jq[s] * n + iq[s] + 1, (jq[s] + 1) * n + iq[s] + 1, (jq[s] + 1) * n + iq[s]], 1); u, inv = np.unique(q, return_inverse=True)
            saida[f'{nome}_{k:02d}_v'] = np.stack([x0 + (u % n) * passo, y0 + (u // n) * passo, alt.ravel()[u]], 1).astype('f4'); saida[f'{nome}_{k:02d}_f'] = inv.reshape(q.shape).astype('i4'); saida[f'{nome}_{k:02d}_d'] = d.ravel()[u].astype('f4')
    np.savez_compressed(NPZ, **saida); print('INFO vertices', sum(len(v) for k, v in saida.items() if k.endswith('_v')))
else:
    D = np.load(NPZ); X = os.path.join(R, 'blender', 'Itens', 'Export', 'SM_Praia_Ondas.fbx'); os.makedirs(os.path.dirname(X), exist_ok=True)
    for o in list(bpy.data.objects): bpy.data.objects.remove(o)
    mat = bpy.data.materials.new('Praia')
    for k in sorted(x[:-2] for x in D.files if x.endswith('_v')):
        v, f, d = D[k + '_v'] / 100, D[k + '_f'], D[k + '_d']; v = v * [1, -1, 1]   # o Unreal inverte o Y
        me = bpy.data.meshes.new('SM_Praia_' + k); me.from_pydata(v.tolist(), [], f[:, ::-1].tolist()); uv = me.uv_layers.new(name='UVMap'); li = np.empty(len(me.loops), int); me.loops.foreach_get('vertex_index', li)
        uv.data.foreach_set('uv', np.stack([np.zeros(len(li)), 1 - d[li]], 1).ravel()); me.materials.append(mat); me.shade_smooth(); o = bpy.data.objects.new(me.name, me); bpy.context.collection.objects.link(o)
        n = np.empty(len(me.polygons) * 3); me.polygons.foreach_get('normal', n); print('INFO', me.name, len(v), 'normal z', round(n[2::3].mean(), 2))
    bpy.ops.export_scene.fbx(filepath=X, apply_unit_scale=True, apply_scale_options='FBX_SCALE_NONE', mesh_smooth_type='FACE', bake_anim=False, object_types={'MESH'})
