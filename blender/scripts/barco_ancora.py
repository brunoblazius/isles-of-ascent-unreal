"""Separa a ancora do sarilho, para ela descer no jogo. Rodar sem interface:
blender -b blender/Itens/Barco_Modular.blend -P blender/scripts/barco_ancora.py   (nao salva o .blend)
SM_Barco_Ancora continua inteira (fantasma e icone). Sai: SM_Barco_Ancora_Sarilho e SM_Barco_Ancora_Solta (origem no nó da corda)."""
import bpy, bmesh
from mathutils import Vector
D = bpy.data.objects; C = bpy.context.scene.collection; OUT = bpy.path.abspath('//Export/'); NO = Vector((1.02, 0, .70))
o = D['SM_Barco_Ancora']; print('INFO', [m.name for m in o.data.materials])
def ilhas(bm):
    visto = set()
    for v in bm.verts:
        if v in visto: continue
        pilha, I = [v], []; visto.add(v)
        while pilha:
            q = pilha.pop(); I.append(q)
            for e in q.link_edges:
                w = e.other_vert(q)
                if w not in visto: visto.add(w); pilha.append(w)
        yield I
def parte(nome, solta):
    me = o.data.copy(); bm = bmesh.new(); bm.from_mesh(me); fora = [v for I in ilhas(bm) if (min(v.co.x for v in I) > .5) != solta for v in I]
    bmesh.ops.delete(bm, geom=fora, context='VERTS')
    if solta: bmesh.ops.translate(bm, vec=-NO, verts=bm.verts)
    bm.to_mesh(me); bm.free(); q = D.new(nome, me); C.objects.link(q); L = [q]
    if not solta:
        ux = bpy.data.meshes.new('u'); b = bmesh.new(); bmesh.ops.create_cube(b, size=1)
        for v in b.verts: v.co = Vector((-.25 + v.co.x * .34, .035 + v.co.y * 1.17, .45 + v.co.z * .9))
        b.to_mesh(ux); b.free(); u = D.new('UCX_%s_00' % nome, ux); C.objects.link(u); L.append(u)
    for x in list(bpy.context.view_layer.objects): x.select_set(False)
    for x in L: x.select_set(True)
    bpy.context.view_layer.objects.active = q
    bpy.ops.export_scene.fbx(filepath=OUT + nome + '.fbx', use_selection=True, object_types={'MESH'}, apply_scale_options='FBX_SCALE_NONE', mesh_smooth_type='FACE', add_leaf_bones=False, path_mode='STRIP')
    print('INFO', nome, len(me.vertices), [round(x, 2) for x in q.dimensions])
parte('SM_Barco_Ancora_Sarilho', False); parte('SM_Barco_Ancora_Solta', True)
