# Fit_Feet_Couro: collapse the feet (below 30 cm) to 5% of their width around the axis of the leather boot itself,
# measured from the boot mesh (the left Meshy boot points ~15 degrees outward from the foot bones).
# Run in Blender with Personagens_Estilizados.blend open, then export SKM_Base_M.fbx (shape keys at 0).
import bpy, numpy as np
bo = bpy.data.objects['CL4_Pes_Botas']
P = np.array([tuple(bo.matrix_world @ v.co) for v in bo.data.vertices])
body = bpy.data.objects['BB2_Body']; kb = body.data.shape_keys.key_blocks
n = len(body.data.vertices)
def get(k):
    a = np.zeros(n * 3); kb[k].data.foreach_get('co', a); return a.reshape(-1, 3)
B = get('Basis'); Lg = get('Fit_Legs_Couro') - B
new = B + Lg
for sx in (1, -1):
    S = P[P[:, 0] * sx > 0]; pts = []
    for z0 in np.arange(0.28, 0.10, -0.03):            # shaft: slices along z
        T = S[np.abs(S[:, 2] - z0) < 0.015]
        pts.append([(T[:, 0].min() + T[:, 0].max()) / 2, (T[:, 1].min() + T[:, 1].max()) / 2, z0])
    F = S[S[:, 2] < 0.09]
    for y0 in np.arange(F[:, 1].max() - 0.04, F[:, 1].min() + 0.04, -0.025):   # foot: slices along y
        T = F[np.abs(F[:, 1] - y0) < 0.0125]
        pts.append([(T[:, 0].min() + T[:, 0].max()) / 2, y0, (T[:, 2].min() + T[:, 2].max()) / 2])
    poly = np.array(pts)
    sel = (B[:, 2] < 0.34) & (B[:, 0] * sx > 0.02)
    Q = B[sel]; core = np.zeros_like(Q); dmin = np.full(len(Q), 1e9)
    for a, b in zip(poly[:-1], poly[1:]):
        d = b - a; t = np.clip(((Q - a) @ d) / (d @ d + 1e-12), 0, 1); c = a + t[:, None] * d
        dd = np.linalg.norm(Q - c, axis=1); m = dd < dmin; dmin[m] = dd[m]; core[m] = c[m]
    w = np.clip((0.30 - Q[:, 2]) / 0.05, 0, 1); k = 1 - 0.95 * w
    idx = np.nonzero(sel)[0]
    new[idx] = (core + (Q - core) * k[:, None]) * w[:, None] + (B[idx] + Lg[idx]) * (1 - w[:, None])
kb['Fit_Feet_Couro'].data.foreach_set('co', (new - Lg).ravel()); body.data.update()
