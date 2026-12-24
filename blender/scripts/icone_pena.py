"""Icone da Pena: uma pena modelada aqui mesmo, com o estudio de icones do projeto."""
import bpy, sys, math, os
sys.path.append(os.path.dirname(os.path.abspath(__file__))); import ioa_icons
for o in list(bpy.data.objects): bpy.data.objects.remove(o)
ioa_icons.setup_scene()
N, M = 60, 10; V = []; F = []; C = []
def curve(t): return .10 * math.sin(t * 1.5) * t
def half(t):
    if t < .22: return 0.004
    u = (t - .22) / .78; return .125 * math.sin(math.pi * min(u * .93 + .05, 1)) ** .62
for i in range(N + 1):
    t = i / N; w = half(t)
    for j in range(-M, M + 1):
        s = j / M; notch = .012 * (((i * 7) % 11) / 11) * abs(s) ** 3 + (.035 if j > 5 and i in (26, 27, 41) else 0)
        z = t + abs(s) * w * .75; V.append((curve(t) + s * max(w - notch, .003), .03 * s * s - .02 * abs(s), z))
        dark = .5 + .5 * math.sin(t * 34 - abs(s) * 3); b = (.42, .17, .05); d = (.10, .045, .02); g = (.78, .50, .20)
        k = min(max((dark - .55) * 3, 0), 1); col = [b[c] * (1 - k) + d[c] * k for c in range(3)]
        if t > .9: col = list(d)
        if t < .34: q = (.34 - t) / .12; q = min(q, 1); col = [col[c] * (1 - q) + g[c] * q for c in range(3)]
        C.append((*col, 1))
R = 2 * M + 1
for i in range(N):
    for j in range(R - 1): a = i * R + j; F.append((a, a + 1, a + R + 1, a + R))
me = bpy.data.meshes.new('Pena'); me.from_pydata(V, [], F); ob = bpy.data.objects.new('Pena', me); bpy.context.scene.collection.objects.link(ob)
at = me.color_attributes.new('Col', 'FLOAT_COLOR', 'POINT')
for i, c in enumerate(C): at.data[i].color = c
def mat(name, col=None):
    m = bpy.data.materials.new(name); m.use_nodes = True; b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'); b.inputs['Roughness'].default_value = .6
    if col: b.inputs['Base Color'].default_value = (*col, 1)
    else:
        a = m.node_tree.nodes.new('ShaderNodeVertexColor'); a.layer_name = 'Col'; m.node_tree.links.new(a.outputs['Color'], b.inputs['Base Color'])
    return m
me.materials.append(mat('pena')); [setattr(p, 'use_smooth', True) for p in me.polygons]
ob.modifiers.new('s', 'SOLIDIFY').thickness = .006
cu = bpy.data.curves.new('Raque', 'CURVE'); cu.dimensions = '3D'; cu.bevel_depth = .011; sp = cu.splines.new('POLY'); sp.points.add(N)
for i in range(N + 1): t = i / N; sp.points[i].co = (curve(t), -.012, t * 1.0 - .02, 1); sp.points[i].radius = 1.15 - t * .95
q = bpy.data.objects.new('Raque', cu); cu.materials.append(mat('raque', (.85, .74, .52))); bpy.context.scene.collection.objects.link(q)
for o in (ob, q): o.rotation_euler = (0, math.radians(38), 0)
bpy.context.view_layer.update()
bpy.ops.object.select_all(action='DESELECT'); q.select_set(True); bpy.context.view_layer.objects.active = q; bpy.ops.object.convert(target='MESH')
ioa_icons.render_icon(['Pena', 'Raque'], 'T_Icon_Pena.png', (0.15, -1, 0.1)); print('INFO icone')
